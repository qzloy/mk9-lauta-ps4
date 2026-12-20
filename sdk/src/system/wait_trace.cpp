// PS4 port (2026-12-20): see wait_trace.h.
#include <rex/system/wait_trace.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

#include <fcntl.h>
#include <unistd.h>

#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/system/xthread.h>

namespace rex::system::waittrace {
namespace {

constexpr int kSlots = 160;

struct Slot {
  std::atomic<uint32_t> used{0};
  uint32_t thread_id = 0;   // the XThread's id (0: a host thread)
  uint32_t kthread = 0;     // its guest object (what a critical section's owner field holds)
  char name[48] = {};
  std::atomic<uint8_t> kind{0};
  std::atomic<uint32_t> object{0}, handle{0}, type{0}, count{0}, cs{0};
  std::atomic<int64_t> since{0};  // steady clock, ns
  std::atomic<uint64_t> waits{0};
};
Slot g_slots[kSlots];
std::atomic<int> g_count{0};
thread_local Slot* t_slot = nullptr;
thread_local bool t_full = false;

int64_t NowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void Describe(Slot* s) {
  XThread* t = XThread::IsInThread() ? XThread::GetCurrentThread() : nullptr;
  if (!t) {
    snprintf(s->name, sizeof(s->name), "(host thread)");
    return;
  }
  s->thread_id = t->thread_id();
  s->kthread = t->guest_object();
  snprintf(s->name, sizeof(s->name), "%s", t->thread_name().c_str());
}

Slot* MySlot() {
  if (t_slot) return t_slot;
  if (t_full) return nullptr;
  const int i = g_count.fetch_add(1);
  if (i >= kSlots) {
    t_full = true;
    return nullptr;
  }
  Slot* s = &g_slots[i];
  Describe(s);
  s->used.store(1, std::memory_order_release);
  t_slot = s;
  return s;
}

}  // namespace

Scope::Scope(Kind kind, uint32_t guest_object, uint32_t handle, uint32_t type, uint32_t count) {
  Slot* s = MySlot();
  if (!s) return;
  // The guest may rename a thread after it starts: refresh now and then.
  if ((s->waits.fetch_add(1, std::memory_order_relaxed) & 1023) == 1) Describe(s);
  s->object.store(guest_object, std::memory_order_relaxed);
  s->handle.store(handle, std::memory_order_relaxed);
  s->type.store(type, std::memory_order_relaxed);
  s->count.store(count, std::memory_order_relaxed);
  s->since.store(NowNs(), std::memory_order_relaxed);
  s->kind.store(static_cast<uint8_t>(kind), std::memory_order_release);
}

Scope::~Scope() {
  if (t_slot) t_slot->kind.store(0, std::memory_order_release);
}

void CritSec(uint32_t cs_guest) {
  if (Slot* s = MySlot()) s->cs.store(cs_guest, std::memory_order_release);
}
void CritSecDone() {
  if (t_slot) t_slot->cs.store(0, std::memory_order_release);
}
void ThreadStarting() {
  if (Slot* s = MySlot()) Describe(s);
}

}  // namespace rex::system::waittrace

using namespace rex::system::waittrace;

extern "C" void RexGuestWaitDump(const char* path, const char* reason) {
  const int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd < 0) return;
  std::string out = std::string("==== ") + reason + "\n";
  char line[320];
  static const char* kKinds[] = {"running", "waits on", "waits on several, first", "signals and waits on",
                                 "sleeps"};
  static const char* kTypes[] = {"undefined", "enumerator", "event", "file", "io completion", "module",
                                 "mutant", "notify listener", "semaphore", "session", "socket",
                                 "symbolic link", "thread", "timer"};
  const int64_t now = NowNs();
  const int n = std::min(g_count.load(), kSlots);
  rex::memory::Memory* memory = nullptr;
  if (auto* ks = rex::system::kernel_state()) memory = ks->memory();
  for (int i = 0; i < n; i++) {
    Slot& s = g_slots[i];
    if (!s.used.load(std::memory_order_acquire)) continue;
    const uint8_t kind = s.kind.load(std::memory_order_acquire);
    const uint32_t type = s.type.load();
    int len = snprintf(line, sizeof(line), "T%u kthread %08X '%s': %s", s.thread_id, s.kthread, s.name,
                       kind < 5 ? kKinds[kind] : "?");
    if (kind != 0 && kind != 4) {
      len += snprintf(line + len, sizeof(line) - len, " %s %08X (handle %08X, %u objects)",
                      type < 14 ? kTypes[type] : "?", s.object.load(), s.handle.load(), s.count.load());
    }
    if (kind != 0)
      len += snprintf(line + len, sizeof(line) - len, " for %.1f s",
                      (now - s.since.load()) / 1e9);
    out.append(line, std::min<int>(len, sizeof(line) - 1));
    out += "\n";
    const uint32_t cs = s.cs.load(std::memory_order_acquire);
    if (cs && memory) {
      // X_RTL_CRITICAL_SECTION: lock_count (host order) at 0x10, recursion (be) 0x14, owner (be) 0x18.
      const uint8_t* p = memory->TranslateVirtual<const uint8_t*>(cs);
      int32_t lock_count;
      uint32_t rec_be, owner_be;
      memcpy(&lock_count, p + 0x10, 4);
      memcpy(&rec_be, p + 0x14, 4);
      memcpy(&owner_be, p + 0x18, 4);
      const uint32_t owner = __builtin_bswap32(owner_be);
      const char* owner_name = "not a known thread";
      char owner_buf[96];
      for (int j = 0; j < n; j++) {
        if (g_slots[j].used.load() && g_slots[j].kthread == owner && owner) {
          snprintf(owner_buf, sizeof(owner_buf), "T%u '%s'", g_slots[j].thread_id, g_slots[j].name);
          owner_name = owner_buf;
          break;
        }
      }
      len = snprintf(line, sizeof(line),
                     "   blocked on critical section %08X: owner %08X (%s), recursion %d, lock count %d\n",
                     cs, owner, owner_name, static_cast<int32_t>(__builtin_bswap32(rec_be)), lock_count);
      out.append(line, std::min<int>(len, sizeof(line) - 1));
    }
  }
  if (write(fd, out.data(), out.size()) < 0) {
  }
  close(fd);
}
