#pragma once

#include <memory>

namespace safeview::pal {

class GPUContext {
 public:
  virtual ~GPUContext() = default;
  virtual void* nativeDevice() const = 0;
};

class WindowPresenter {
 public:
  virtual ~WindowPresenter() = default;
  virtual void* nativeWindow() const = 0;
  virtual void show() = 0;
};

class AudioOutput {
 public:
  virtual ~AudioOutput() = default;
  virtual int sampleRate() const = 0;
  virtual int channels() const = 0;
  virtual void start() = 0;
  virtual void stop() = 0;
};

class HighResClock {
 public:
  virtual ~HighResClock() = default;
  virtual double nowSeconds() const = 0;
};

std::unique_ptr<GPUContext> CreateGPUContext();
std::unique_ptr<WindowPresenter> CreateWindowPresenter(int width, int height, const char* title);
std::unique_ptr<AudioOutput> CreateAudioOutput();
std::unique_ptr<HighResClock> CreateHighResClock();

}  // namespace safeview::pal
