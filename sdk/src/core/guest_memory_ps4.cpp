/*
 * Guest memory on the PS4 (mk9-lauta, 2026-12-17): the same API as guest_memory_switch.h, on Orbis' direct memory.
 *
 * ReXGlue's Xbox 360 memory map wants (see guest_memory_switch.h):
 *   1. one contiguous reservation of 0x120000000 (4.5 GB) of virtual space,
 *   2. several windows (views) over the same memory: physical memory is seen at 0xA0000000, 0xC0000000 and
 *      0xE0000000 as well as in its own view,
 *   3. page permissions, for MMIO and for watching writes.
 *
 * Linux gets all three from a sparse shared memory file mapped once per view. Orbis has no sparse memory: an app's
 * memory is the direct memory pool (about 4.5 GiB, shared with the GPU, so with RADV's buffers and images) plus a
 * small flexible pool. But unlike Horizon it has real permissions (sceKernelMprotect) and fixed mappings inside a
 * range the app reserved. So:
 *
 *   - The window is reserved with sceKernelReserveVirtualRange: address space only.
 *   - Commit allocates direct memory for the offsets that have none yet (one allocation per run of missing 64 KiB
 *     chunks). Orbis maps a piece of direct memory at ONE address only (EBUSY otherwise; first console run of the
 *     game), so each chunk is mapped, MAP_FIXED, into one of the views that cover it, its owner: the view that
 *     committed it (not the raw physical view, which the physical heaps commit first). An access through another
 *     view faults, and the exception handler moves the chunk there (RexGmFaultInOp) and retries. Nothing is copied:
 *     the data stays in its direct memory.
 *   - Permissions are per window page in a table of our own (QueryProtect without /proc/self/maps, which Orbis lacks)
 *     and applied with sceKernelMprotect where there is backing. Pages without backing stay unmapped: an access there
 *     faults, as an access to uncommitted memory should.
 *   - Decommit only takes access away (as on Linux and the Switch): the backing is shared by the mirrors.
 */
#include <rex/platform.h>

#if REX_PLATFORM_PS4

#include "guest_memory_switch.h"

#include <sys/mman.h>
#include <sys/types.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

extern "C" {
int32_t sceKernelReserveVirtualRange(void** addr, size_t len, int32_t flags, size_t alignment);
int32_t sceKernelAllocateDirectMemory(off_t search_start, off_t search_end, size_t len, size_t alignment,
                                      int32_t memory_type, off_t* phys_out);
int32_t sceKernelReleaseDirectMemory(off_t start, size_t len);
size_t sceKernelGetDirectMemorySize(void);
int32_t sceKernelMapDirectMemory(void** addr, size_t len, int32_t prot, int32_t flags, off_t phys, size_t alignment);
int32_t sceKernelMprotect(const void* addr, size_t len, int prot);
int32_t sceKernelMunmap(void* addr, size_t len);
uint32_t sceKernelLoadStartModule(const char* path, size_t argc, const void* argv, uint32_t flags, void* opt,
                                  void* result);
int32_t sceKernelDlsym(int32_t handle, const char* symbol, void** address);
void ps4_boot_trace(const char* stage);
}

namespace {

// Orbis' page size is 16 KiB: protection and mappings work in those (rex::memory::page_size() on the PS4).
constexpr size_t kPage = 0x4000;
// Direct memory is allocated and mapped in 64 KiB pieces (its alignment; SMW maps 64 KiB chunks too).
constexpr size_t kChunk = 0x10000;
constexpr int32_t kMapFixed = 0x10;      // SCE_KERNEL_MAP_FIXED (FreeBSD's MAP_FIXED)
constexpr int32_t kMemoryTypeWb = 0;     // SCE_KERNEL_WB_ONION: CPU cached, what SMW uses for guest memory
constexpr int kProtCpuRead = 0x1;
constexpr int kProtCpuRw = 0x3;

struct View {
  uint8_t* base;
  size_t offset;
  size_t length;
};

struct State {
  std::mutex lock;
  uint8_t* base = nullptr;
  size_t size = 0;
  std::vector<View> views;
  // Per 64 KiB chunk of the mapping's offsets: its direct memory address, or -1.
  std::vector<off_t> chunk_phys;
  // Per 64 KiB chunk: the view it is mapped in (MapChunk), or -1.
  std::vector<int8_t> owner;
  size_t moves = 0;
  // Per 16 KiB page of the window: the logical access (RexGmAccess).
  std::vector<uint8_t> access;
  size_t committed = 0;
  size_t chunks = 0;
  size_t mapped = 0;
  uint32_t last_result = 0;
  // The direct memory allocations, to give back at shutdown.
  std::vector<std::pair<off_t, size_t>> allocations;
};

State g;

// Whether this thread holds g.lock: a fault taken while holding it must not wait for it (the handler would hang the
// thread for good, silently).
thread_local bool t_holding = false;
struct Locked {
  Locked() {
    g.lock.lock();
    t_holding = true;
  }
  ~Locked() {
    t_holding = false;
    g.lock.unlock();
  }
};

std::atomic<uint64_t> g_faults{0};
std::atomic<uint64_t> g_retries{0};
std::atomic<uint64_t> g_commit_calls{0};

std::atomic<uint64_t> g_calls{0};
std::atomic<uint64_t> g_failures{0};

int ToProt(uint8_t access) {
  switch (access) {
    case REX_GM_WRITE:
      return kProtCpuRw;
    case REX_GM_READ:
      return kProtCpuRead;
    default:
      return 0;
  }
}

size_t PageIndex(const uint8_t* p) { return size_t(p - g.base) / kPage; }

bool Fail(uint32_t result) {
  g.last_result = result;
  g_failures.fetch_add(1, std::memory_order_relaxed);
  return false;
}

// The view a window address belongs to, or nullptr. Caller holds the lock.
const View* FindView(uint64_t window_address) {
  for (const View& v : g.views) {
    const uint64_t b = reinterpret_cast<uint64_t>(v.base);
    if (window_address >= b && window_address < b + v.length) {
      return &v;
    }
  }
  return nullptr;
}

bool HasBacking(size_t offset) {
  const size_t c = offset / kChunk;
  return c < g.chunk_phys.size() && g.chunk_phys[c] >= 0;
}

// The view index a window address belongs to, or -1. Caller holds the lock.
int FindViewIndex(uint64_t window_address) {
  for (size_t i = 0; i < g.views.size(); ++i) {
    const uint64_t b = reinterpret_cast<uint64_t>(g.views[i].base);
    if (window_address >= b && window_address < b + g.views[i].length) {
      return int(i);
    }
  }
  return -1;
}

uint8_t* ViewAddress(int view, size_t offset) { return g.views[view].base + (offset - g.views[view].offset); }

// Applies the table's permissions to [p, p + len) of view `view`, where that view holds the backing (owns the
// chunk). Caller holds the lock.
bool ApplyAccess(int view, uint8_t* p, size_t len, size_t offset) {
  auto mapped_here = [&](size_t o) {
    const size_t c = o / kChunk;
    return c < g.owner.size() && g.owner[c] == view;
  };
  size_t i = 0;
  while (i < len) {
    // A run of pages with the same access and the same mapped state.
    const size_t first = PageIndex(p + i);
    const uint8_t a = g.access[first];
    const bool here = mapped_here(offset + i);
    size_t n = kPage;
    while (i + n < len && g.access[PageIndex(p + i + n)] == a && mapped_here(offset + i + n) == here) {
      n += kPage;
    }
    if (here) {
      g_calls.fetch_add(1, std::memory_order_relaxed);
      if (sceKernelMprotect(p + i, n, ToProt(a)) != 0) {
        return Fail(0xFFFF0010u);
      }
    }
    i += n;
  }
  return true;
}

void Trace(const char* format, ...) __attribute__((format(printf, 1, 2)));
void Trace(const char* format, ...) {
  char line[256];
  va_list args;
  va_start(args, format);
  std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  ps4_boot_trace(line);
}

// Puts the reservation back over one chunk of a view (taking its mapping away without leaving a hole that the
// allocator or the driver could take). Caller holds the lock.
bool Unmap(uint8_t* p, size_t len) {
  void* addr = p;
  g_calls.fetch_add(1, std::memory_order_relaxed);
  int32_t r = sceKernelReserveVirtualRange(&addr, len, kMapFixed, 0);
  if (r != 0) {
    sceKernelMunmap(p, len);
    addr = p;
    r = sceKernelReserveVirtualRange(&addr, len, kMapFixed, 0);
  }
  if (r != 0 || addr != p) {
    static int reported = 0;
    if (reported++ < 4) {
      Trace("guest memory: unmapping %p failed (0x%08x)", static_cast<void*>(p), unsigned(r));
    }
    return Fail(uint32_t(r));
  }
  return true;
}

// Moves the mapping of chunk `c` into view `view` (which must cover it). Caller holds the lock.
//
// Orbis maps a piece of direct memory at one address only (a second mapping fails with EBUSY, 0x80020010: first
// console run of the game; the aliasing switch, sceKernelEnableDmemAliasing, lives in libkernel_dmem_aliasing*.sprx,
// which retail firmware does not have for apps). So each 64 KiB chunk is mapped in ONE of the views that cover it,
// its owner, and an access through another view faults and moves it there (RexGmFaultInOp). The views are mirrors
// of the same memory on the Xbox 360, so nothing is lost: the data stays in the direct memory, only its address
// changes.
bool MapChunk(size_t c, int view) {
  const int old = g.owner[c];
  if (old == view) {
    return true;
  }
  const size_t offset = c * kChunk;
  if (old >= 0) {
    if (!Unmap(ViewAddress(old, offset), kChunk)) {
      return false;
    }
    g.owner[c] = -1;
    g.mapped -= kChunk;
  }
  void* addr = ViewAddress(view, offset);
  g_calls.fetch_add(1, std::memory_order_relaxed);
  const int32_t r = sceKernelMapDirectMemory(&addr, kChunk, 0, kMapFixed, g.chunk_phys[c], 0);
  if (r != 0) {
    static int reported = 0;
    if (reported++ < 8) {
      Trace("guest memory: mapping chunk 0x%zx into the view at %p failed (0x%08x)", offset,
            static_cast<void*>(g.views[view].base), unsigned(r));
    }
    return Fail(uint32_t(r));
  }
  g.owner[c] = int8_t(view);
  g.mapped += kChunk;
  if (old >= 0) {
    ++g.moves;
    // Chunks moving back and forth between two views cost two faults per round: count them in the boot trace.
    if ((g.moves & (g.moves - 1)) == 0 || g.moves % 100000 == 0) {
      Trace("guest memory: %zu moves between views (last: chunk 0x%zx from the view at +0x%zx to +0x%zx)", g.moves,
            offset, size_t(g.views[old].base - g.base), size_t(g.views[view].base - g.base));
    }
  }
  return ApplyAccess(view, ViewAddress(view, offset), kChunk, offset);
}

// Whether commits through this view should take the chunks: not the raw physical view (the physical heaps commit
// it first, then the 0xA0000000/0xC0000000/0xE0000000 view the guest uses) nor the GPU writeback view.
bool TakesOwnershipOnCommit(int view) {
  return view >= 0 && g.views[view].base != g.base + 0x100000000ull && g.views[view].base != g.base + 0x7F000000ull;
}

bool CommitLocked(size_t offset, size_t length, int view) {
  if (!g.base) {
    return Fail(0xFFFF0013u);
  }
  const size_t first = offset / kChunk;
  const size_t last = (offset + length + kChunk - 1) / kChunk;
  if (last > g.chunk_phys.size()) {
    return Fail(0xFFFF0014u);
  }
  for (size_t c = first; c < last;) {
    if (g.chunk_phys[c] >= 0) {
      ++c;
      continue;
    }
    size_t n = 1;
    while (c + n < last && g.chunk_phys[c + n] < 0) {
      ++n;
    }
    off_t phys = 0;
    const size_t run = n * kChunk;
    if (sceKernelAllocateDirectMemory(0, off_t(sceKernelGetDirectMemorySize()), run, kChunk, kMemoryTypeWb,
                                      &phys) != 0) {
      return Fail(REX_GM_ERR_NOMEM);
    }
    g.allocations.emplace_back(phys, run);
    // Direct memory is not zeroed for us: through a private writable mapping first, as committed memory must read 0.
    void* scratch = nullptr;
    if (sceKernelMapDirectMemory(&scratch, run, kProtCpuRw, 0, phys, kChunk) != 0) {
      return Fail(0xFFFF0015u);
    }
    std::memset(scratch, 0, run);
    sceKernelMunmap(scratch, run);
    for (size_t i = 0; i < n; ++i) {
      g.chunk_phys[c + i] = phys + off_t(i * kChunk);
    }
    g.committed += run;
    g.chunks += n;
    c += n;
  }
  if (TakesOwnershipOnCommit(view)) {
    for (size_t c = first; c < last; ++c) {
      if (!MapChunk(c, view)) {
        return false;
      }
    }
  }
  return true;
}

}  // namespace

extern "C" {

uint8_t* RexGmInit(size_t size) {
  Locked l;
  if (g.base) {
    return g.base;
  }
  size = (size + kChunk - 1) & ~(kChunk - 1);
  void* addr = nullptr;
  const int32_t r = sceKernelReserveVirtualRange(&addr, size, 0, 0x200000);
  if (r != 0 || !addr) {
    Fail(uint32_t(r));
    return nullptr;
  }
  g.base = static_cast<uint8_t*>(addr);
  g.size = size;
  Trace("guest memory: window of 0x%zx bytes at %p", size, addr);
  g.chunk_phys.assign(size / kChunk, off_t(-1));
  g.owner.assign(size / kChunk, int8_t(-1));
  // Read-write until told otherwise, as on Linux (views mapped read-write in full) and the Switch (AccessOf): the
  // guest writes to pages no heap has protected (console run 6: an E0000000 page outside any allocation).
  g.access.assign(size / kPage, uint8_t(REX_GM_WRITE));
  return g.base;
}

void RexGmShutdown(void) {
  Locked l;
  if (!g.base) {
    return;
  }
  sceKernelMunmap(g.base, g.size);
  for (const auto& [phys, len] : g.allocations) {
    sceKernelReleaseDirectMemory(phys, len);
  }
  g.allocations.clear();
  g.views.clear();
  g.chunk_phys.clear();
  g.owner.clear();
  g.access.clear();
  g.base = nullptr;
  g.size = 0;
  g.committed = g.chunks = g.mapped = 0;
}

uint8_t* RexGmBase(void) { return g.base; }

size_t RexGmSize(void) { return g.size; }

bool RexGmWindowToOffset(uint64_t window_address, size_t* offset_out) {
  Locked l;
  const View* v = FindView(window_address);
  if (!v) {
    return false;
  }
  *offset_out = v->offset + size_t(window_address - reinterpret_cast<uint64_t>(v->base));
  return true;
}

bool RexGmAddView(uint8_t* base, size_t offset, size_t length) {
  Locked l;
  if (!g.base || base < g.base || base + length > g.base + g.size || (offset % kChunk) != 0 ||
      (reinterpret_cast<uintptr_t>(base) % kChunk) != 0) {
    return Fail(0xFFFF0011u);
  }
  if (g.views.size() >= 64) {
    return Fail(0xFFFF0017u);
  }
  // Nothing is mapped into it here: committed chunks come into a view when it commits them or faults on them.
  g.views.push_back({base, offset, length});
  return true;
}

bool RexGmCommit(size_t offset, size_t length, RexGmAccess access) {
  (void)access;  // the caller sets the view's permission with RexGmProtect right after
  Locked l;
  return CommitLocked(offset, length, -1);
}

// PS4: commits through a window address, so that the committing view gets the chunks (memory_switch.cpp).
bool RexGmCommitAt(uint64_t window_address, size_t length, RexGmAccess access) {
  (void)access;
  const uint64_t n = g_commit_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (n <= 24 || (n & (n - 1)) == 0) {
    Trace("guest memory: commit %llu: 0x%zx bytes at window +0x%llx", (unsigned long long)n, length,
          (unsigned long long)(window_address - reinterpret_cast<uint64_t>(g.base)));
  }
  Locked l;
  const int view = FindViewIndex(window_address);
  if (view < 0) {
    return Fail(0xFFFF0018u);
  }
  const View& v = g.views[view];
  return CommitLocked(v.offset + size_t(window_address - reinterpret_cast<uint64_t>(v.base)), length, view);
}

bool RexGmDecommit(size_t offset, size_t length) {
  // Access goes, backing stays: the mirrors share it (see the top of the file).
  Locked l;
  for (size_t i = 0; i < g.views.size(); ++i) {
    const View& v = g.views[i];
    const size_t lo = std::max(offset, v.offset);
    const size_t hi = std::min(offset + length, v.offset + v.length);
    if (lo >= hi) {
      continue;
    }
    uint8_t* p = v.base + (lo - v.offset);
    std::fill_n(g.access.begin() + PageIndex(p), (hi - lo) / kPage, uint8_t(REX_GM_NONE));
    if (!ApplyAccess(int(i), p, hi - lo, lo)) {
      return false;
    }
  }
  return true;
}

bool RexGmFaultIn(uint64_t window_address) { return RexGmFaultInOp(window_address, false); }

// PS4: called by the exception handler first. True if the access can be retried: the chunk was committed but mapped
// in another view (it is moved here), or another thread moved it here meanwhile. False for a real fault (no backing,
// no access, a watch: the page's permission refuses the operation), which then goes to the handlers.
bool RexGmFaultInOp(uint64_t window_address, bool is_write) {
  // Any fault of the process comes here first: outside the window, leave at once (without the lock).
  if (!g.base || window_address < uint64_t(reinterpret_cast<uintptr_t>(g.base)) ||
      window_address >= uint64_t(reinterpret_cast<uintptr_t>(g.base)) + g.size) {
    return false;
  }
  if (t_holding) {
    Trace("guest memory: fault at %p inside the guest memory lock", reinterpret_cast<void*>(window_address));
    return false;
  }
  const uint64_t n = g_faults.fetch_add(1, std::memory_order_relaxed) + 1;
  Locked l;
  const int view = FindViewIndex(window_address);
  if (view < 0) {
    return false;
  }
  const View& v = g.views[view];
  const size_t offset = v.offset + size_t(window_address - reinterpret_cast<uint64_t>(v.base));
  const uint8_t a = g.access[PageIndex(reinterpret_cast<uint8_t*>(window_address))];
  const size_t c = offset / kChunk;
  const bool backed = HasBacking(offset);
  if (n <= 16) {
    Trace("guest memory: fault %llu: %s at window +0x%llx (view +0x%zx), backing %d, access %u, chunk in view %d",
          (unsigned long long)n, is_write ? "write" : "read",
          (unsigned long long)(window_address - reinterpret_cast<uint64_t>(g.base)), size_t(v.base - g.base),
          int(backed), unsigned(a), backed ? int(g.owner[c]) : -1);
  }
  if (a == REX_GM_NONE) {
    return false;
  }
  if (!backed) {
    // Accessible but never committed. On Linux the views are a sparse file mapped read-write in full, so such an
    // access just works (the page appears, zeroed); the guest relies on it (console run 5: writes at 0x30000000,
    // retried forever). Same here: the chunk is committed now, in this view.
    static std::atomic<uint64_t> lazy{0};
    const uint64_t k = lazy.fetch_add(1, std::memory_order_relaxed) + 1;
    if (k <= 16 || (k & (k - 1)) == 0) {
      Trace("guest memory: committing on first touch (%llu): window +0x%llx", (unsigned long long)k,
            (unsigned long long)(c * kChunk - v.offset + size_t(v.base - g.base)));
    }
    return CommitLocked(c * kChunk, kChunk, -1) && MapChunk(c, view);
  }
  if (g.owner[c] == view) {
    if (!(a == REX_GM_WRITE || !is_write)) {
      return false;  // the page's permission refuses it: a watch, for the handlers
    }
    // Already here and allowed: another thread moved it here meanwhile, or the page's protection is out of step
    // with the table. The same thread retrying the same page again and again is the latter: put the protection
    // back, and give up (a real fault, for the handlers) rather than loop forever.
    static thread_local uint64_t last_page = ~uint64_t(0);
    static thread_local unsigned repeats = 0;
    const uint64_t page = window_address & ~uint64_t(kPage - 1);
    repeats = page == last_page ? repeats + 1 : 0;
    last_page = page;
    g_retries.fetch_add(1, std::memory_order_relaxed);
    if (repeats == 8) {
      Trace("guest memory: %s at +0x%llx keeps faulting with access %u: protection applied again",
            is_write ? "write" : "read", (unsigned long long)(window_address - reinterpret_cast<uint64_t>(g.base)),
            unsigned(a));
      ApplyAccess(view, ViewAddress(view, c * kChunk), kChunk, c * kChunk);
    } else if (repeats >= 64) {
      Trace("guest memory: giving up on +0x%llx", (unsigned long long)(window_address - reinterpret_cast<uint64_t>(g.base)));
      repeats = 0;
      return false;
    }
    return true;
  }
  return MapChunk(c, view);
}

bool RexGmProtect(uint8_t* address, size_t length, RexGmAccess access, RexGmAccess* out_old) {
  Locked l;
  if (!g.base || address < g.base || address + length > g.base + g.size) {
    return Fail(0xFFFF0016u);
  }
  uint8_t* p = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(address) & ~(kPage - 1));
  const size_t len = ((address + length - p) + kPage - 1) & ~(kPage - 1);
  if (out_old) {
    *out_old = static_cast<RexGmAccess>(g.access[PageIndex(p)]);
  }
  std::fill_n(g.access.begin() + PageIndex(p), len / kPage, uint8_t(access));
  const int view = FindViewIndex(reinterpret_cast<uint64_t>(p));
  if (view < 0) {
    return true;  // outside every view: only the table (nothing can be mapped there)
  }
  const View& v = g.views[view];
  return ApplyAccess(view, p, len, v.offset + size_t(p - v.base));
}

bool RexGmQueryProtect(uint8_t* address, size_t* length, RexGmAccess* out_access) {
  Locked l;
  if (!g.base || address < g.base || address >= g.base + g.size) {
    return false;
  }
  const size_t first = PageIndex(address);
  const uint8_t a = g.access[first];
  size_t i = first + 1;
  while (i < g.access.size() && g.access[i] == a) {
    ++i;
  }
  *out_access = static_cast<RexGmAccess>(a);
  *length = (i - first) * kPage - (reinterpret_cast<uintptr_t>(address) & (kPage - 1));
  return true;
}

void* RexGmShadowFor(uint64_t window_address) {
  // No shadow alias: the window itself is readable wherever it has backing and read access.
  Locked l;
  const View* v = FindView(window_address);
  if (!v) {
    return nullptr;
  }
  const size_t offset = v->offset + size_t(window_address - reinterpret_cast<uint64_t>(v->base));
  return HasBacking(offset) ? reinterpret_cast<void*>(window_address) : nullptr;
}

// PS4: the host address for a raw physical-view address (Memory::TranslatePhysical). Where the chunk is mapped in a
// guest view of physical memory (0xA0000000, 0xC0000000 or 0xE0000000) and that page is writable (not watched),
// the address there: the host's reads and writes then do not pull the chunk away from the guest (two faults each
// time). Watched pages keep the raw view, whose writes bypass the watch as they do on Linux. Lock-free: the owner
// and access tables are read without the lock; a stale answer only costs a fault.
uint8_t* RexGmPhysicalHost(uint8_t* raw) noexcept {
  if (!g.base || raw < g.base || raw >= g.base + g.size) {
    return raw;
  }
  const size_t offset = size_t(raw - g.base);
  const int view = __atomic_load_n(&g.owner[offset / kChunk], __ATOMIC_RELAXED);
  if (view < 0 || !TakesOwnershipOnCommit(view)) {
    return raw;
  }
  const View& v = g.views[view];
  if (offset < v.offset || offset >= v.offset + v.length) {
    return raw;
  }
  uint8_t* p = v.base + (offset - v.offset);
  // mk9-lauta (2026-12-20, build 15): read-only (watched) pages too. Keeping those in the raw view made the GPU's
  // reads of the ring buffer and of watched data pull the chunk out of the guest's view and the guest pull it back:
  // 4.7 million moves in 15 minutes of play (5,500 a second, around 0xFFCA0000), the game below full speed. A host
  // write to a watched page now faults into the watch handlers, which invalidate and unprotect it as for the guest.
  return __atomic_load_n(&g.access[PageIndex(p)], __ATOMIC_RELAXED) != REX_GM_NONE ? p : raw;
}

size_t RexGmCommittedBytes(void) { return g.committed; }

size_t RexGmChunkCount(void) { return g.chunks; }

size_t RexGmMappedBytes(void) { return g.mapped; }

int RexGmProtectionMode(void) { return 1; }  // real permissions

uint32_t RexGmLastResult(void) { return g.last_result; }

size_t RexGmSvcState(char* out, size_t cap) {
  const int n = std::snprintf(out, cap,
                              "guest memory: %zu MB committed, %llu commits, %llu faults, %zu moves between views, "
                              "%llu retries, %llu kernel calls, %llu failed",
                              g.committed >> 20, (unsigned long long)g_commit_calls.load(),
                              (unsigned long long)g_faults.load(), g.moves, (unsigned long long)g_retries.load(),
                              (unsigned long long)g_calls.load(), (unsigned long long)g_failures.load());
  return n < 0 ? 0 : std::min(size_t(n), cap);
}

}  // extern "C"

#endif  // REX_PLATFORM_PS4
