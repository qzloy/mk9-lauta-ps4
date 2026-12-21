/**
 * @file        ui/windowed_app_main_ps4.cpp
 * @brief       Entry point of a ReXGlue app on PS4 (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include <unistd.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <chrono>

#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/platform/ps4_trace.h>
#include <rex/ui/windowed_app.h>
#include <rex/ui/windowed_app_context_ps4.h>

extern "C" size_t RexGmSvcState(char* out, size_t cap);
extern "C" __attribute__((weak)) size_t RexGpuHeartbeat(char* out, size_t cap);
// SMW's runtime (port/ps4_sampler.cpp): every thread's instruction pointer and stack, appended to a file.
extern "C" __attribute__((weak)) void ps4_dump_thread_stacks(const char* path, const char* reason);
// rex::system (wait_trace.h): what every guest thread waits on, with the owners of critical sections.
extern "C" __attribute__((weak)) void RexGuestWaitDump(const char* path, const char* reason);
extern "C" __attribute__((weak)) void ps4_sampler_start();  // mk9-lauta: profiler, samples.log every 10 s
namespace rex::ui::ps4 {
uint64_t VideoOutFlips();
}

namespace {
// mk9-lauta (2026-12-18): a line in the boot trace every 10 seconds, so that a run that seems stuck shows whether it
// is stuck (nothing moves) or slow (frames, commits or faults go up).
void StartHeartbeat() {
  std::thread([] {
    for (int seconds = 10;; seconds += 10) {
      std::this_thread::sleep_for(std::chrono::seconds(10));
      char memory[192];
      const size_t n = RexGmSvcState(memory, sizeof(memory) - 1);
      memory[n] = 0;
      char gpu[160] = "";
      if (RexGpuHeartbeat) {
        gpu[RexGpuHeartbeat(gpu, sizeof(gpu) - 1)] = 0;
      }
      REX_PS4_TRACE("alive %ds: %llu frames shown; %s; %s", seconds,
                    static_cast<unsigned long long>(rex::ui::ps4::VideoOutFlips()), memory, gpu);
      // Where every thread is, twice, for a run that stalls (2026-12-19: the game waits after its first frame).
      if ((seconds == 20 || seconds == 30 || seconds == 60) && RexGuestWaitDump) {
        char reason[48];
        std::snprintf(reason, sizeof(reason), "alive %ds", seconds);
        RexGuestWaitDump(REX_PS4_DATA_DIR "/waits.log", reason);
        REX_PS4_TRACE("alive %ds: guest thread waits written to waits.log", seconds);
      }
      if ((seconds == 30 || seconds == 60) && ps4_dump_thread_stacks) {
        char reason[48];
        std::snprintf(reason, sizeof(reason), "alive %ds", seconds);
        ps4_dump_thread_stacks(REX_PS4_DATA_DIR "/stacks.log", reason);
        REX_PS4_TRACE("alive %ds: thread stacks written to stacks.log", seconds);
      }
    }
  }).detach();
}
}  // namespace

namespace {

// A call into a system library whose module is not loaded ends the app with CE-34878-0 and no crash log (SMW's
// main loads the same ones; the IDs are the internal ones of libSceSysmodule).
void LoadSystemModules() {
  struct Module {
    const char* name;
    uint32_t id;
  };
  constexpr Module kModules[] = {
      {"SystemService", 0x80000010}, {"UserService", 0x80000011}, {"VideoOut", 0x80000022},
      {"AudioOut", 0x80000001},      {"Pad", 0x80000024},
  };
  for (const Module& module : kModules) {
    const int result = int(sceSysmoduleLoadModuleInternal(static_cast<OrbisSysModuleInternal>(module.id)));
    REX_PS4_TRACE("main: system module %s: %s (0x%x)", module.name, result == 0 ? "loaded" : "FAILED",
                  unsigned(result));
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  REX_PS4_TRACE("main: entered (%d arguments)", argc);
  LoadSystemModules();
  auto remaining = rex::cvar::Init(argc, argv);
  rex::cvar::ApplyEnvironment();
  REX_PS4_TRACE("main: settings read");
  rex::InitLoggingEarly();
  REX_PS4_TRACE("main: logging started");

  int result;
  {
    rex::ui::PS4WindowedAppContext app_context;
    if (!app_context.Initialize()) {
      REX_PS4_TRACE("main: app context failed");
      return EXIT_FAILURE;
    }
    REX_PS4_TRACE("main: app context ready");

    std::unique_ptr<rex::ui::WindowedApp> app = rex::ui::GetWindowedAppCreator()(app_context);
    REX_PS4_TRACE("main: app created");

    const auto& option_names = app->GetPositionalOptions();
    std::map<std::string, std::string> parsed;
    const size_t count = std::min(remaining.size(), option_names.size());
    for (size_t i = 0; i < count; ++i) {
      parsed[option_names[i]] = remaining[i];
    }
    app->SetParsedArguments(std::move(parsed));

    REX_PS4_TRACE("main: app initializing");
    StartHeartbeat();
    const bool initialized = app->OnInitialize();
    if (!initialized) {
      REX_PS4_TRACE("main: app initialization failed (see the app's log)");
      REXLOG_ERROR("PS4: app initialization failed");
    } else {
      REX_PS4_TRACE("main: app initialized, main loop");
      // mk9-lauta: the profiler (samples.log) only when the file /data/mk9-lauta/profile exists.
      if (ps4_sampler_start && access(REX_PS4_DATA_DIR "/profile", F_OK) == 0) {
        ps4_sampler_start();
      }
    }
    result = initialized ? app_context.RunMainMessageLoop() : EXIT_FAILURE;
    REX_PS4_TRACE("main: main loop left (%d)", result);

    app->InvokeOnDestroy();
    REX_PS4_TRACE("main: app destroyed");
  }
  rex::FlushLogging();
  std::fflush(nullptr);
  REX_PS4_TRACE("main: exit (%d)", result);
  // An app that ends its own process is a crash to the system (CE-34878-0 on the home screen, even with exit code
  // 0): the system closes it when asked, as homebrew does with LoadExec of "exit".
  const char* no_arguments[] = {nullptr};
  const int32_t exec_result = sceSystemServiceLoadExec("exit", no_arguments);
  REX_PS4_TRACE("main: LoadExec(exit) returned 0x%x, leaving by _Exit", unsigned(exec_result));
  // Leaves through the system: other threads (guest, GPU, audio) may still be alive.
  std::_Exit(result);
}

// SMW's crash logger (port/ps4_crashlog.cpp) calls this after it has written the host's stacks to crash.log: the
// runtime's own log may still hold lines in its buffer.
extern "C" void ps4_crash_guest_info() {
  rex::FlushLogging();
}
