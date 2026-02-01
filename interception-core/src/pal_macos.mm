#include "safeview/pal/interfaces.h"

#include <chrono>

#import <AVFoundation/AVFoundation.h>
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>

namespace safeview::pal {

class MacGPUContext final : public GPUContext {
 public:
  MacGPUContext() : device_(MTLCreateSystemDefaultDevice()) {}

  void* nativeDevice() const override {
    return (__bridge void*)device_;
  }

 private:
  id<MTLDevice> device_ = nil;
};

class MacWindowPresenter final : public WindowPresenter {
 public:
  MacWindowPresenter(int width, int height, const char* title) {
    NSRect frame = NSMakeRect(100, 100, width, height);
    window_ = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:(NSWindowStyleMaskTitled |
                             NSWindowStyleMaskClosable |
                             NSWindowStyleMaskMiniaturizable |
                             NSWindowStyleMaskResizable)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    window_.title = [NSString stringWithUTF8String:title ? title : "SafeView"];
  }

  void* nativeWindow() const override {
    return (__bridge void*)window_;
  }

  void show() override {
    [window_ makeKeyAndOrderFront:nil];
  }

 private:
  NSWindow* window_ = nil;
};

class MacAudioOutput final : public AudioOutput {
 public:
  int sampleRate() const override {
    return 48000;
  }

  int channels() const override {
    return 2;
  }

  void start() override {}

  void stop() override {}
};

class MacHighResClock final : public HighResClock {
 public:
  double nowSeconds() const override {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<double>(now).count();
  }
};

std::unique_ptr<GPUContext> CreateGPUContext() {
  return std::make_unique<MacGPUContext>();
}

std::unique_ptr<WindowPresenter> CreateWindowPresenter(int width, int height, const char* title) {
  return std::make_unique<MacWindowPresenter>(width, height, title);
}

std::unique_ptr<AudioOutput> CreateAudioOutput() {
  return std::make_unique<MacAudioOutput>();
}

std::unique_ptr<HighResClock> CreateHighResClock() {
  return std::make_unique<MacHighResClock>();
}

}  // namespace safeview::pal
