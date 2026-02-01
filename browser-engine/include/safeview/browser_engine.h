#pragma once

#include <functional>
#include <memory>
#include <cstdint>

namespace safeview::browser_engine {

const char* Version();
const char* BackendName();

struct FrameDescriptor {
  uint32_t width = 0;
  uint32_t height = 0;
  uint64_t timestamp_ns = 0;
  void* gpu_texture = nullptr;  // API-specific handle, e.g. Metal texture or IOSurface.
  uint32_t gpu_format = 0;  // Backend-specific format enum (e.g. cef_color_type_t).
  const uint8_t* cpu_buffer = nullptr;  // BGRA8 by default.
  uint32_t cpu_stride = 0;
};

struct AudioBufferDescriptor {
  uint32_t sample_rate = 0;
  uint32_t channels = 0;
  uint64_t timestamp_ns = 0;
  const float* interleaved = nullptr;
  uint32_t frame_count = 0;
};

enum class MouseButton {
  kLeft,
  kMiddle,
  kRight
};

enum class KeyEventType {
  kKeyDown,
  kKeyUp,
  kChar
};

struct MouseEvent {
  int x = 0;
  int y = 0;
  uint32_t modifiers = 0;
};

struct KeyEvent {
  KeyEventType type = KeyEventType::kKeyDown;
  int key_code = 0;
  int native_key_code = 0;
  uint32_t modifiers = 0;
  bool is_system_key = false;
  uint16_t character = 0;
};

using FrameCallback = std::function<void(const FrameDescriptor&)>;
using AudioCallback = std::function<void(const AudioBufferDescriptor&)>;

struct OffscreenConfig {
  uint32_t width = 1280;
  uint32_t height = 720;
  float device_scale_factor = 1.0f;
  uint32_t windowless_frame_rate = 60;
  bool gpu_accel = true;
  bool drm_disabled = true;
};

struct RuntimeConfig {
  bool external_message_pump = true;
};

class OffscreenBrowser {
 public:
  virtual ~OffscreenBrowser() = default;
  virtual void navigate(const char* url) = 0;
  virtual void goBack() = 0;
  virtual void goForward() = 0;
  virtual void reload() = 0;
  virtual void setFocus(bool focused) = 0;
  virtual void resize(uint32_t width, uint32_t height) = 0;
  virtual void setDeviceScaleFactor(float scale) = 0;
  virtual void sendMouseMove(const MouseEvent& event, bool mouse_leave) = 0;
  virtual void sendMouseDown(const MouseEvent& event,
                             MouseButton button,
                             int click_count) = 0;
  virtual void sendMouseUp(const MouseEvent& event,
                           MouseButton button,
                           int click_count) = 0;
  virtual void sendMouseWheel(const MouseEvent& event,
                              int delta_x,
                              int delta_y) = 0;
  virtual void sendKeyEvent(const KeyEvent& event) = 0;
  virtual void setFrameCallback(FrameCallback callback) = 0;
  virtual void setAudioCallback(AudioCallback callback) = 0;
  virtual void tick() = 0;
};

bool InitializeRuntime(const RuntimeConfig& config);
bool InitializeRuntimeWithArgs(const RuntimeConfig& config, int argc, char** argv);
void ShutdownRuntime();
void DoMessageLoopWork();
bool IsContextInitialized();
void RunAfterContextInitialized(std::function<void()> callback);

std::unique_ptr<OffscreenBrowser> CreateOffscreenBrowser(const OffscreenConfig& config);

}  // namespace safeview::browser_engine
