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
 *     chunks) and maps it, MAP_FIXED, into every view that covers those offsets. The mirrors are the same physical
 *     pages: nothing is copied and nothing faults in later (the Switch maps each chunk on first touch because
 *     Horizon caps mappable memory; Orbis does not, as far as SMW's lazy mapping of 64 KiB chunks has shown).
 *   - Permissions are per window page in a table of our own (QueryProtect without /proc/self/maps, which Orbis lacks)
 *     and applied with sceKernelMprotect where there is backing. Pages without backing stay unmapped: an access there
 *     faults, as an access to uncommitted memory should.
 *   - Decommit only takes access away (as on Linux and the Switch): the backing is shared by the mirrors.
 *
 * To check on a console: mapping the same direct memory at several addresses (the mirrors). Orbis allows it for the
 * app's own allocations as far as is known (libkernel exports sceKernelMapDirectMemory for any range the app
 * allocated); if it does not, RexGmCommit logs the failing view and the guest stops there, not somewhere later.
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

// Applies the table's permissions to [p, p + len) of the window, where it has backing. Caller holds the lock.
bool ApplyAccess(uint8_t* p, size_t len, size_t offset) {
  size_t i = 0;
  while (i < len) {
    // A run of pages with the same access and the same backing state.
    const size_t first = PageIndex(p + i);
    const uint8_t a = g.access[first];
    const bool backed = HasBacking(offset + i);
    size_t n = kPage;
    while (i + n < len && g.access[PageIndex(p + i + n)] == a && HasBacking(offset + i + n) == backed) {
      n += kPage;
    }
    if (backed) {
      g_calls.fetch_add(1, std::memory_order_relaxed);
      if (sceKernelMprotect(p + i, n, ToProt(a)) != 0) {
        return Fail(0xFFFF0010u);
      }
    }
    i += n;
  }
  return true;
}

// Maps the direct memory run [phys, phys + len) at mapping offset `offset` into every view covering it.
bool MapIntoViews(size_t offset, size_t len, off_t phys) {
  for (const View& v : g.views) {
    const size_t lo = std::max(offset, v.offset);
    const size_t hi = std::min(offset + len, v.offset + v.length);
    if (lo >= hi) {
      continue;
    }
    void* addr = v.base + (lo - v.offset);
    g_calls.fetch_add(1, std::memory_order_relaxed);
    const int32_t r = sceKernelMapDirectMemory(&addr, hi - lo, 0, kMapFixed, phys + off_t(lo - offset), 0);
    if (r != 0) {
      std::fprintf(stderr, "guest memory: mapping 0x%zX bytes of direct memory into the view at %p failed (0x%08X)\n",
                   hi - lo, static_cast<void*>(v.base + (lo - v.offset)), uint32_t(r));
      return Fail(uint32_t(r));
    }
    g.mapped += hi - lo;
    if (!ApplyAccess(v.base + (lo - v.offset), hi - lo, lo)) {
      return false;
    }
  }
  return true;
}

// mk9-lauta (2026-12-18): the guest's mirrors map the same direct memory at several addresses, which Orbis refuses
// (EBUSY, 0x80020010, on the second mapping; first console run of the game) unless the process has enabled direct
// memory aliasing. sceKernelEnableDmemAliasing is only in libkernel's dmem_aliasing variants, not in the libkernel
// every app gets, so it is looked up at run time: calling an import whose module is not loaded ends the app silently.
void Trace(const char* format, ...) __attribute__((format(printf, 1, 2)));
void Trace(const char* format, ...) {
  char line[256];
  va_list args;
  va_start(args, format);
  std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  ps4_boot_trace(line);
}

void EnableDmemAliasing() {
  static const char* const kModules[] = {
      "/system/common/lib/libkernel_dmem_aliasing2.sprx",
      "/system/common/lib/libkernel_dmem_aliasing.sprx",
      "/system/priv/lib/libkernel_dmem_aliasing2.sprx",
      "/system/priv/lib/libkernel_dmem_aliasing.sprx",
  };
  for (const char* path : kModules) {
    int32_t start_result = 0;
    const int32_t handle = int32_t(sceKernelLoadStartModule(path, 0, nullptr, 0, nullptr, &start_result));
    Trace("guest memory: loading %s -> 0x%x", path, unsigned(handle));
    if (handle < 0) {
      continue;
    }
    void* fn = nullptr;
    const int32_t found = sceKernelDlsym(handle, "sceKernelEnableDmemAliasing", &fn);
    Trace("guest memory: sceKernelEnableDmemAliasing -> 0x%x (%p)", unsigned(found), fn);
    if (found != 0 || !fn) {
      continue;
    }
    const int32_t enabled = reinterpret_cast<int32_t (*)()>(fn)();
    Trace("guest memory: direct memory aliasing enabled -> 0x%x", unsigned(enabled));
    if (enabled == 0) {
      return;
    }
  }
  Trace("guest memory: direct memory aliasing NOT enabled: the guest's mirrors will fail to map");
}

}  // namespace

extern "C" {

uint8_t* RexGmInit(size_t size) {
  std::lock_guard<std::mutex> l(g.lock);
  if (g.base) {
    return g.base;
  }
  EnableDmemAliasing();
  size = (size + kChunk - 1) & ~(kChunk - 1);
  void* addr = nullptr;
  const int32_t r = sceKernelReserveVirtualRange(&addr, size, 0, 0x200000);
  if (r != 0 || !addr) {
    Fail(uint32_t(r));
    return nullptr;
  }
  g.base = static_cast<uint8_t*>(addr);
  g.size = size;
  g.chunk_phys.assign(size / kChunk, off_t(-1));
  g.access.assign(size / kPage, uint8_t(REX_GM_NONE));
  return g.base;
}

void RexGmShutdown(void) {
  std::lock_guard<std::mutex> l(g.lock);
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
  g.access.clear();
  g.base = nullptr;
  g.size = 0;
  g.committed = g.chunks = g.mapped = 0;
}

uint8_t* RexGmBase(void) { return g.base; }

size_t RexGmSize(void) { return g.size; }

bool RexGmWindowToOffset(uint64_t window_address, size_t* offset_out) {
  std::lock_guard<std::mutex> l(g.lock);
  const View* v = FindView(window_address);
  if (!v) {
    return false;
  }
  *offset_out = v->offset + size_t(window_address - reinterpret_cast<uint64_t>(v->base));
  return true;
}

bool RexGmAddView(uint8_t* base, size_t offset, size_t length) {
  std::lock_guard<std::mutex> l(g.lock);
  if (!g.base || base < g.base || base + length > g.base + g.size || (offset % kChunk) != 0 ||
      (reinterpret_cast<uintptr_t>(base) % kChunk) != 0) {
    return Fail(0xFFFF0011u);
  }
  g.views.push_back({base, offset, length});
  // What is already committed shows up in the new view at once.
  for (size_t o = offset; o < offset + length;) {
    if (!HasBacking(o)) {
      o += kChunk;
      continue;
    }
    // One chunk at a time: neighbouring chunks need not be neighbours in direct memory.
    void* addr = base + (o - offset);
    if (sceKernelMapDirectMemory(&addr, kChunk, 0, kMapFixed, g.chunk_phys[o / kChunk], 0) != 0) {
      return Fail(0xFFFF0012u);
    }
    g.mapped += kChunk;
    if (!ApplyAccess(base + (o - offset), kChunk, o)) {
      return false;
    }
    o += kChunk;
  }
  return true;
}

bool RexGmCommit(size_t offset, size_t length, RexGmAccess access) {
  (void)access;  // the caller sets the view's permission with RexGmProtect right after
  std::lock_guard<std::mutex> l(g.lock);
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
    if (!MapIntoViews(c * kChunk, run, phys)) {
      return false;
    }
    c += n;
  }
  return true;
}

bool RexGmDecommit(size_t offset, size_t length) {
  // Access goes, backing stays: the mirrors share it (see the top of the file).
  std::lock_guard<std::mutex> l(g.lock);
  for (const View& v : g.views) {
    const size_t lo = std::max(offset, v.offset);
    const size_t hi = std::min(offset + length, v.offset + v.length);
    if (lo >= hi) {
      continue;
    }
    uint8_t* p = v.base + (lo - v.offset);
    std::fill_n(g.access.begin() + PageIndex(p), (hi - lo) / kPage, uint8_t(REX_GM_NONE));
    if (!ApplyAccess(p, hi - lo, lo)) {
      return false;
    }
  }
  return true;
}

bool RexGmFaultIn(uint64_t window_address) {
  // Nothing is mapped lazily on the PS4: a fault in the window is a real one (a watch, MMIO or a bad access).
  (void)window_address;
  return false;
}

bool RexGmProtect(uint8_t* address, size_t length, RexGmAccess access, RexGmAccess* out_old) {
  std::lock_guard<std::mutex> l(g.lock);
  if (!g.base || address < g.base || address + length > g.base + g.size) {
    return Fail(0xFFFF0016u);
  }
  uint8_t* p = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(address) & ~(kPage - 1));
  const size_t len = ((address + length - p) + kPage - 1) & ~(kPage - 1);
  if (out_old) {
    *out_old = static_cast<RexGmAccess>(g.access[PageIndex(p)]);
  }
  std::fill_n(g.access.begin() + PageIndex(p), len / kPage, uint8_t(access));
  const View* v = FindView(reinterpret_cast<uint64_t>(p));
  if (!v) {
    return true;  // outside every view: only the table (nothing can be mapped there)
  }
  return ApplyAccess(p, len, v->offset + size_t(p - v->base));
}

bool RexGmQueryProtect(uint8_t* address, size_t* length, RexGmAccess* out_access) {
  std::lock_guard<std::mutex> l(g.lock);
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
  std::lock_guard<std::mutex> l(g.lock);
  const View* v = FindView(window_address);
  if (!v) {
    return nullptr;
  }
  const size_t offset = v->offset + size_t(window_address - reinterpret_cast<uint64_t>(v->base));
  return HasBacking(offset) ? reinterpret_cast<void*>(window_address) : nullptr;
}

size_t RexGmCommittedBytes(void) { return g.committed; }

size_t RexGmChunkCount(void) { return g.chunks; }

size_t RexGmMappedBytes(void) { return g.mapped; }

int RexGmProtectionMode(void) { return 1; }  // real permissions

uint32_t RexGmLastResult(void) { return g.last_result; }

size_t RexGmSvcState(char* out, size_t cap) {
  const int n = std::snprintf(out, cap, "guest memory: %llu kernel calls, %llu failed",
                              (unsigned long long)g_calls.load(), (unsigned long long)g_failures.load());
  return n < 0 ? 0 : std::min(size_t(n), cap);
}

}  // extern "C"

#endif  // REX_PLATFORM_PS4
