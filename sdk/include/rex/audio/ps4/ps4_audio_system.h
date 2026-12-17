/**
 * @file        rex/audio/ps4/ps4_audio_system.h
 * @brief       Audio output for PS4 through sceAudioOut
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <memory>
#include <mutex>
#include <queue>
#include <stack>
#include <vector>

#include <rex/audio/audio_driver.h>
#include <rex/audio/audio_system.h>
#include <rex/audio/downmix.h>
#include <rex/thread.h>

namespace rex::audio::ps4 {

class PS4AudioDriver final : public AudioDriver {
 public:
  static constexpr uint32_t kChannels = 6;
  static constexpr uint32_t kChannelSamples = 256;
  static constexpr uint32_t kFrameSamples = kChannels * kChannelSamples;

  PS4AudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore);
  ~PS4AudioDriver() override;

  void SubmitFrame(uint32_t frame_ptr) override;

  // Adds one queued frame, folded to stereo, to stereo_out (kChannelSamples * 2 floats).
  bool MixFrameInto(float* stereo_out, const StereoFold& fold, float gain);

  size_t QueuedFrames();
  void RequestFrame();

 private:
  rex::thread::Semaphore* semaphore_;
  std::mutex frames_mutex_;
  std::queue<float*> frames_queued_;
  std::stack<float*> frames_unused_;
};

class PS4AudioSystem final : public AudioSystem {
 public:
  explicit PS4AudioSystem(runtime::FunctionDispatcher* function_dispatcher);
  ~PS4AudioSystem() override;

  static bool IsAvailable() { return true; }
  static std::unique_ptr<AudioSystem> Create(runtime::FunctionDispatcher* function_dispatcher);

  X_STATUS CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                        AudioDriver** out_driver) override;
  void DestroyDriver(AudioDriver* driver) override;

 private:
  struct Output;

  bool StartOutput();
  void StopOutput();
  void OutputThreadMain();

  std::unique_ptr<Output> output_;
  std::mutex drivers_mutex_;
  std::vector<PS4AudioDriver*> drivers_;
};

}  // namespace rex::audio::ps4
