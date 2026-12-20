// PS4 port (2026-12-20): what each guest thread is waiting on, for hang reports. Every kernel wait
// records its object here (one slot per host thread, lock-free); RexGuestWaitDump() writes them all
// out, with the owner of each critical section a thread is blocked on.
#pragma once

#include <cstdint>

namespace rex::system::waittrace {

enum class Kind : uint8_t { kNone, kObject, kMultiple, kSignalAndWait, kDelay };

// The calling thread waits for the scope.
class Scope {
 public:
  Scope(Kind kind, uint32_t guest_object, uint32_t handle, uint32_t type, uint32_t count);
  ~Scope();
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;
};

// The calling thread blocks on this critical section (guest address) until CritSecDone().
void CritSec(uint32_t cs_guest);
void CritSecDone();
// A guest thread starting: gets a slot even if it never waits (it may own the lock others wait on).
void ThreadStarting();

}  // namespace rex::system::waittrace

extern "C" void RexGuestWaitDump(const char* path, const char* reason);
