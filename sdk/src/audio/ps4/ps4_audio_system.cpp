/**
 * @file        audio/ps4/ps4_audio_system.cpp
 * @brief       Audio output for PS4 through sceAudioOut (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * One sceAudioOut port, 48 kHz S16 stereo, 256 samples per call: exactly one game audio frame (6 channels x 256
 * samples, folded to stereo). sceAudioOutOutput blocks until the previous buffer has been taken, so the output thread
 * is paced by the hardware (one call every 5.333 ms) and needs no timer. Like the Switch's "pump", the game is asked
 * for a frame (its semaphore is released) whenever its queue is below the target, which keeps a small cushion.
 */

#include <rex/audio/ps4/ps4_audio_system.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

#include <rex/assert.h>
#include <rex/audio/conversion.h>
#include <rex/cvar.h>
#include <rex/logging.h>

#include <orbis/AudioOut.h>

REXCVAR_DEFINE_BOOL(audio_mute, false, "Audio", "Mute audio output");
REXCVAR_DEFINE_INT32(audio_ps4_frames_in_queue, 6, "Audio",
                     "Game audio frames kept queued before sceAudioOut (cushion; 6 = 32 ms); read when the audio "
                     "is opened");

extern "C" int scePthreadSetprio(pthread_t thread, int prio);

namespace rex::audio::ps4 {

namespace {

constexpr uint32_t kSampleRate = 48000;
constexpr int32_t kUserIdSystem = 0xFF;  // SCE_USER_SERVICE_USER_ID_SYSTEM
constexpr size_t kMinQueuedFrames = 2;

}  // namespace

/* --- driver ------------------------------------------------------------------ */

PS4AudioDriver::PS4AudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore)
    : AudioDriver(memory), semaphore_(semaphore) {}

PS4AudioDriver::~PS4AudioDriver() {
  std::lock_guard<std::mutex> guard(frames_mutex_);
  while (!frames_unused_.empty()) {
    delete[] frames_unused_.top();
    frames_unused_.pop();
  }
  while (!frames_queued_.empty()) {
    delete[] frames_queued_.front();
    frames_queued_.pop();
  }
}

void PS4AudioDriver::SubmitFrame(uint32_t frame_ptr) {
  const auto input_frame = memory_->TranslateVirtual<float*>(frame_ptr);
  float* output_frame;
  {
    std::lock_guard<std::mutex> guard(frames_mutex_);
    if (frames_unused_.empty()) {
      output_frame = new float[kFrameSamples];
    } else {
      output_frame = frames_unused_.top();
      frames_unused_.pop();
    }
  }
  std::memcpy(output_frame, input_frame, kFrameSamples * sizeof(float));
  std::lock_guard<std::mutex> guard(frames_mutex_);
  frames_queued_.push(output_frame);
}

bool PS4AudioDriver::MixFrameInto(float* stereo_out, const StereoFold& fold, float gain) {
  float* frame;
  {
    std::lock_guard<std::mutex> guard(frames_mutex_);
    if (frames_queued_.empty()) {
      return false;
    }
    frame = frames_queued_.front();
    frames_queued_.pop();
  }
  std::array<float, kChannelSamples * 2> folded;
  conversion::sequential_6_BE_to_interleaved_2_LE(folded.data(), frame, kChannelSamples, fold, gain);
  for (size_t i = 0; i < folded.size(); ++i) {
    stereo_out[i] += folded[i];
  }
  std::lock_guard<std::mutex> guard(frames_mutex_);
  frames_unused_.push(frame);
  return true;
}

size_t PS4AudioDriver::QueuedFrames() {
  std::lock_guard<std::mutex> guard(frames_mutex_);
  return frames_queued_.size();
}

void PS4AudioDriver::RequestFrame() {
  semaphore_->Release(1, nullptr);
}

/* --- system ------------------------------------------------------------------ */

struct PS4AudioSystem::Output {
  std::thread thread;
  std::atomic<bool> running{false};
  int32_t port = -1;
  size_t frames_in_queue = 6;
  std::array<float, PS4AudioDriver::kChannelSamples * 2> mix{};
  alignas(64) std::array<int16_t, PS4AudioDriver::kChannelSamples * 2> samples[2]{};
};

std::unique_ptr<AudioSystem> PS4AudioSystem::Create(runtime::FunctionDispatcher* function_dispatcher) {
  return std::make_unique<PS4AudioSystem>(function_dispatcher);
}

PS4AudioSystem::PS4AudioSystem(runtime::FunctionDispatcher* function_dispatcher)
    : AudioSystem(function_dispatcher) {}

PS4AudioSystem::~PS4AudioSystem() {
  StopOutput();
}

X_STATUS PS4AudioSystem::CreateDriver([[maybe_unused]] size_t index, rex::thread::Semaphore* semaphore,
                                      AudioDriver** out_driver) {
  assert_not_null(out_driver);
  if (!output_ && !StartOutput()) {
    return X_STATUS_UNSUCCESSFUL;
  }
  auto driver = new PS4AudioDriver(memory_, semaphore);
  {
    std::lock_guard<std::mutex> guard(drivers_mutex_);
    drivers_.push_back(driver);
  }
  *out_driver = driver;
  return X_STATUS_SUCCESS;
}

void PS4AudioSystem::DestroyDriver(AudioDriver* driver) {
  assert_not_null(driver);
  auto ps4_driver = static_cast<PS4AudioDriver*>(driver);
  {
    std::lock_guard<std::mutex> guard(drivers_mutex_);
    drivers_.erase(std::remove(drivers_.begin(), drivers_.end(), ps4_driver), drivers_.end());
  }
  delete ps4_driver;
}

bool PS4AudioSystem::StartOutput() {
  auto output = std::make_unique<Output>();
  output->frames_in_queue = size_t(std::clamp(REXCVAR_GET(audio_ps4_frames_in_queue), 2, 32));

  static bool audio_out_initialized = false;
  if (!audio_out_initialized) {
    int32_t rc = sceAudioOutInit();
    // 0x8026000E: already initialized (by the system or an earlier run); not an error.
    if (rc < 0 && uint32_t(rc) != 0x8026000Eu) {
      REXLOG_ERROR("PS4AudioSystem: sceAudioOutInit failed: 0x{:08X}", uint32_t(rc));
      return false;
    }
    audio_out_initialized = true;
  }
  output->port = sceAudioOutOpen(kUserIdSystem, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, PS4AudioDriver::kChannelSamples,
                                 kSampleRate, ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
  if (output->port < 0) {
    REXLOG_ERROR("PS4AudioSystem: sceAudioOutOpen failed: 0x{:08X}", uint32_t(output->port));
    return false;
  }
  REXLOG_INFO("PS4AudioSystem: sceAudioOut port {}, 48 kHz stereo, {} frames queued", output->port,
              output->frames_in_queue);
  output_ = std::move(output);
  output_->running = true;
  output_->thread = std::thread([this] { OutputThreadMain(); });
  return true;
}

void PS4AudioSystem::StopOutput() {
  if (!output_) {
    return;
  }
  output_->running = false;
  if (output_->thread.joinable()) {
    output_->thread.join();
  }
  if (output_->port >= 0) {
    sceAudioOutOutput(output_->port, nullptr);  // drain
    sceAudioOutClose(output_->port);
  }
  output_.reset();
}

void PS4AudioSystem::OutputThreadMain() {
  Output& output = *output_;
  // Audio must not starve behind the guest threads: the highest normal priority (256 = highest, 767 = lowest).
  scePthreadSetprio(pthread_self(), 256);
  size_t which = 0;
  while (output.running.load(std::memory_order_relaxed)) {
    output.mix.fill(0.0f);
    const StereoFold fold = GetStereoFold();
    const float gain = GetOutputGain();
    {
      std::lock_guard<std::mutex> guard(drivers_mutex_);
      for (PS4AudioDriver* driver : drivers_) {
        driver->MixFrameInto(output.mix.data(), fold, gain);
        const size_t queued = driver->QueuedFrames();
        if (queued <= output.frames_in_queue) {
          driver->RequestFrame();
        }
        if (queued < kMinQueuedFrames) {
          driver->RequestFrame();  // the queue has emptied: one more to catch up
        }
      }
    }
    int16_t* samples = output.samples[which].data();
    which ^= 1;
    if (REXCVAR_GET(audio_mute)) {
      std::memset(samples, 0, output.samples[0].size() * sizeof(int16_t));
    } else {
      for (size_t i = 0; i < output.mix.size(); ++i) {
        const float value = std::isfinite(output.mix[i]) ? output.mix[i] : 0.0f;
        samples[i] = int16_t(std::lrint(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
      }
    }
    // Blocks until the port has taken the previous buffer: this paces the loop at 48 kHz.
    const int32_t rc = sceAudioOutOutput(output.port, samples);
    if (rc < 0) {
      REXLOG_ERROR("PS4AudioSystem: sceAudioOutOutput failed: 0x{:08X}", uint32_t(rc));
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }
}

}  // namespace rex::audio::ps4
