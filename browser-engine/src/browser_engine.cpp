#include "safeview/browser_engine.h"

#include <string>

namespace safeview::browser_engine {
namespace {

class StubOffscreenBrowser final : public OffscreenBrowser {
 public:
  explicit StubOffscreenBrowser(const OffscreenConfig& config) : config_(config) {}

  void navigate(const char* url) override {
    (void)url;
  }

  void goBack() override {}

  void goForward() override {}

  void reload() override {}

  void setFocus(bool focused) override {
    (void)focused;
  }

  void resize(uint32_t width, uint32_t height) override {
    (void)width;
    (void)height;
  }

  void setDeviceScaleFactor(float scale) override {
    (void)scale;
  }

  void sendMouseMove(const MouseEvent& event, bool mouse_leave) override {
    (void)event;
    (void)mouse_leave;
  }

  void sendMouseDown(const MouseEvent& event,
                     MouseButton button,
                     int click_count) override {
    (void)event;
    (void)button;
    (void)click_count;
  }

  void sendMouseUp(const MouseEvent& event,
                   MouseButton button,
                   int click_count) override {
    (void)event;
    (void)button;
    (void)click_count;
  }

  void sendMouseWheel(const MouseEvent& event,
                      int delta_x,
                      int delta_y) override {
    (void)event;
    (void)delta_x;
    (void)delta_y;
  }

  void sendKeyEvent(const KeyEvent& event) override { (void)event; }

  void setFrameCallback(FrameCallback callback) override {
    frame_callback_ = std::move(callback);
  }

  void setAudioCallback(AudioCallback callback) override {
    audio_callback_ = std::move(callback);
  }

  void tick() override {
    // Stub: no rendering or audio output. This ensures no OS presentation.
  }

 private:
  OffscreenConfig config_{};
  FrameCallback frame_callback_;
  AudioCallback audio_callback_;
};

}  // namespace

const char* Version() {
  return "0.1.0";
}

const char* BackendName() {
#ifdef SAFEVIEW_BROWSER_BACKEND
  return SAFEVIEW_BROWSER_BACKEND;
#else
  return "stub";
#endif
}

#if !defined(SAFEVIEW_USE_CEF)
bool InitializeRuntime(const RuntimeConfig& config) {
  (void)config;
  return true;
}

bool InitializeRuntimeWithArgs(const RuntimeConfig& config, int argc, char** argv) {
  (void)config;
  (void)argc;
  (void)argv;
  return true;
}

void ShutdownRuntime() {}

void DoMessageLoopWork() {}

bool IsContextInitialized() {
  return true;
}

void RunAfterContextInitialized(std::function<void()> callback) {
  if (callback) {
    callback();
  }
}
#endif

#if defined(SAFEVIEW_USE_CEF)
std::unique_ptr<OffscreenBrowser> CreateCefOffscreenBrowser(const OffscreenConfig& config);
#else
std::unique_ptr<OffscreenBrowser> CreateCefOffscreenBrowser(const OffscreenConfig& config) {
  (void)config;
  return nullptr;
}
#endif

std::unique_ptr<OffscreenBrowser> CreateOffscreenBrowser(const OffscreenConfig& config) {
  if (BackendName() == std::string("cef")) {
    if (auto cef = CreateCefOffscreenBrowser(config)) {
      return cef;
    }
  }
  return std::make_unique<StubOffscreenBrowser>(config);
}

}  // namespace safeview::browser_engine
