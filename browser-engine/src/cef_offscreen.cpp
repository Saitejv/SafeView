#include "safeview/browser_engine.h"

#if defined(SAFEVIEW_USE_CEF)
#include "include/cef_app.h"
#include "include/cef_audio_handler.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_render_handler.h"
#include "include/cef_task.h"
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace safeview::browser_engine {

#if defined(SAFEVIEW_USE_CEF)

namespace {

std::atomic<uint64_t> g_osr_frame_count{0};
std::atomic<uint64_t> g_osr_gpu_frame_count{0};
std::atomic<uint64_t> g_audio_packet_count{0};

uint64_t NowNs() {
  auto now = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

size_t CountNonZeroBytes(const uint8_t* data, size_t size) {
  size_t count = 0;
  if (!data || size == 0) {
    return 0;
  }
  for (size_t i = 0; i < size; ++i) {
    if (data[i] != 0) {
      ++count;
    }
  }
  return count;
}

void LogFirstPixel(const void* buffer) {
  if (!buffer) {
    return;
  }
  const auto* bytes = static_cast<const uint8_t*>(buffer);
  std::fprintf(stderr,
               "[SafeView][CEF] First pixel BGRA=(%u,%u,%u,%u)\n",
               bytes[0], bytes[1], bytes[2], bytes[3]);
}

class CefRunOnceTask final : public CefTask {
 public:
  explicit CefRunOnceTask(std::function<void()> task) : task_(std::move(task)) {}

  void Execute() override {
    if (task_) {
      task_();
    }
  }

 private:
  std::function<void()> task_;

  IMPLEMENT_REFCOUNTING(CefRunOnceTask);
};

class CefOffscreenClient final : public CefClient,
                                 public CefRenderHandler,
                                 public CefLifeSpanHandler,
                                 public CefAudioHandler {
 public:
  CefOffscreenClient(OffscreenConfig config,
                     FrameCallback* frame_callback,
                     std::vector<uint8_t>* staging,
                     AudioCallback* audio_callback,
                     std::vector<float>* audio_staging,
                     CefRefPtr<CefBrowser>* browser_out)
      : config_(config),
        frame_callback_(frame_callback),
        staging_(staging),
        audio_callback_(audio_callback),
        audio_staging_(audio_staging),
        browser_out_(browser_out),
        width_(static_cast<int>(config.width)),
        height_(static_cast<int>(config.height)),
        device_scale_factor_(config.device_scale_factor) {}

  CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefAudioHandler> GetAudioHandler() override { return this; }

  bool GetAudioParameters(CefRefPtr<CefBrowser> browser,
                          CefAudioParameters& params) override {
    (void)browser;
    params.sample_rate = 48000;
    params.channel_layout = CEF_CHANNEL_LAYOUT_STEREO;
    params.frames_per_buffer = 480;
    std::fprintf(stderr,
                 "[SafeView][CEF] GetAudioParameters rate=%d layout=%d frames=%d\n",
                 params.sample_rate,
                 static_cast<int>(params.channel_layout),
                 params.frames_per_buffer);
    if (audio_callback_) {
      AudioBufferDescriptor meta{};
      meta.sample_rate = static_cast<uint32_t>(params.sample_rate);
      meta.channels = 2;
      meta.timestamp_ns = NowNs();
      meta.interleaved = nullptr;
      meta.frame_count = 0;
      (*audio_callback_)(meta);
    }
    return true;
  }

  void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override {
    (void)browser;
    const int width = width_.load(std::memory_order_relaxed);
    const int height = height_.load(std::memory_order_relaxed);
    rect = CefRect(0, 0, width, height);
  }

  bool GetScreenInfo(CefRefPtr<CefBrowser> browser, CefScreenInfo& screen_info) override {
    (void)browser;
    const int width = width_.load(std::memory_order_relaxed);
    const int height = height_.load(std::memory_order_relaxed);
    float scale = device_scale_factor_.load(std::memory_order_relaxed);
    if (scale <= 0.0f) {
      scale = 1.0f;
    }
    screen_info.device_scale_factor = scale;
    screen_info.rect = CefRect(0, 0, width, height);
    screen_info.available_rect = screen_info.rect;
    return true;
  }

  void OnPaint(CefRefPtr<CefBrowser> browser,
               PaintElementType type,
               const RectList& dirtyRects,
               const void* buffer,
               int width,
               int height) override {
    (void)browser;
    (void)type;
    (void)dirtyRects;
    if (!frame_callback_ || !(*frame_callback_)) {
      return;
    }
    if (!buffer || width <= 0 || height <= 0) {
      return;
    }
    const uint64_t frame_index =
        g_osr_frame_count.fetch_add(1, std::memory_order_relaxed);
    if (frame_index == 0) {
      std::fprintf(stderr,
                   "[SafeView][CEF] First OSR frame %dx%d received. dirtyRects=%zu type=%d\n",
                   width,
                   height,
                   dirtyRects.size(),
                   static_cast<int>(type));
      LogFirstPixel(buffer);
    }

    const size_t row_bytes = static_cast<size_t>(width) * 4;
    const size_t total_bytes = row_bytes * static_cast<size_t>(height);
    staging_->resize(total_bytes);
    std::memcpy(staging_->data(), buffer, total_bytes);
    if (frame_index < 5) {
      const size_t sample_bytes = std::min<size_t>(4096, total_bytes);
      const size_t nonzero = CountNonZeroBytes(staging_->data(), sample_bytes);
      std::fprintf(stderr,
                   "[SafeView][CEF] OSR frame %llu sample_nonzero=%zu/%zu\n",
                   static_cast<unsigned long long>(frame_index),
                   nonzero,
                   sample_bytes);
    }

    FrameDescriptor frame{};
    frame.width = static_cast<uint32_t>(width);
    frame.height = static_cast<uint32_t>(height);
    frame.timestamp_ns = NowNs();
    frame.cpu_buffer = staging_->data();
    frame.cpu_stride = static_cast<uint32_t>(row_bytes);
    (*frame_callback_)(frame);
  }

  void OnAcceleratedPaint(CefRefPtr<CefBrowser> browser,
                          PaintElementType type,
                          const RectList& dirtyRects,
                          const CefAcceleratedPaintInfo& info) override {
    (void)browser;
    (void)type;
    (void)dirtyRects;
    if (!frame_callback_ || !(*frame_callback_)) {
      return;
    }
    const uint64_t frame_index =
        g_osr_gpu_frame_count.fetch_add(1, std::memory_order_relaxed);
    if (frame_index == 0) {
      std::fprintf(stderr,
                   "[SafeView][CEF] First accelerated OSR frame received.\n");
    }

    FrameDescriptor frame{};
    const uint32_t info_width = static_cast<uint32_t>(info.extra.coded_size.width);
    const uint32_t info_height = static_cast<uint32_t>(info.extra.coded_size.height);
    frame.width = info_width > 0 ? info_width : config_.width;
    frame.height = info_height > 0 ? info_height : config_.height;
    frame.timestamp_ns = NowNs();
    frame.gpu_texture = info.shared_texture_io_surface;
    frame.gpu_format = static_cast<uint32_t>(info.format);
    (*frame_callback_)(frame);
  }

  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
    if (browser_out_) {
      *browser_out_ = browser;
    }
    if (browser) {
      CefRefPtr<CefBrowserHost> host = browser->GetHost();
      if (host) {
        host->SetFocus(true);
        host->SetAudioMuted(false);
        if (config_.windowless_frame_rate > 0) {
          host->SetWindowlessFrameRate(config_.windowless_frame_rate);
        }
        host->WasResized();
        host->Invalidate(PET_VIEW);
      }
    }
  }

  void OnAudioStreamStarted(CefRefPtr<CefBrowser> browser,
                            const CefAudioParameters& params,
                            int channels) override {
    (void)browser;
    std::fprintf(stderr,
                 "[SafeView][CEF] Audio stream started rate=%d layout=%d channels=%d\n",
                 params.sample_rate,
                 static_cast<int>(params.channel_layout),
                 channels);
    if (audio_callback_) {
      AudioBufferDescriptor meta{};
      meta.sample_rate = static_cast<uint32_t>(params.sample_rate);
      meta.channels = static_cast<uint32_t>(channels);
      meta.timestamp_ns = NowNs();
      meta.interleaved = nullptr;
      meta.frame_count = 0;
      (*audio_callback_)(meta);
    }
    audio_sample_rate_ = params.sample_rate;
    audio_channels_ = channels;
  }

  void OnAudioStreamPacket(CefRefPtr<CefBrowser> browser,
                           const float** data,
                           int frames,
                           int64_t pts) override {
    (void)browser;
    (void)pts;
    if (!audio_callback_ || !(*audio_callback_)) {
      return;
    }
    if (!data || frames <= 0 || audio_channels_ <= 0) {
      return;
    }
    if (g_audio_packet_count.fetch_add(1, std::memory_order_relaxed) == 0) {
      std::fprintf(stderr,
                   "[SafeView][CEF] First audio packet received (%d frames, %d ch).\n",
                   frames,
                   audio_channels_);
    }
    if (frames > 0 && audio_channels_ > 0 && data) {
      float peak = 0.0f;
      for (int ch = 0; ch < audio_channels_; ++ch) {
        for (int frame = 0; frame < frames; ++frame) {
          const float sample = data[ch][frame];
          const float abs_sample = sample < 0.0f ? -sample : sample;
          if (abs_sample > peak) {
            peak = abs_sample;
          }
        }
      }
      if (g_audio_packet_count.load(std::memory_order_relaxed) < 5) {
        std::fprintf(stderr,
                     "[SafeView][CEF] Audio packet peak=%.4f frames=%d ch=%d\n",
                     peak,
                     frames,
                     audio_channels_);
      }
    }
    const size_t total_samples = static_cast<size_t>(frames) * static_cast<size_t>(audio_channels_);
    audio_staging_->resize(total_samples);
    for (int frame = 0; frame < frames; ++frame) {
      for (int ch = 0; ch < audio_channels_; ++ch) {
        (*audio_staging_)[static_cast<size_t>(frame) * audio_channels_ + ch] = data[ch][frame];
      }
    }

    AudioBufferDescriptor buffer{};
    buffer.sample_rate = static_cast<uint32_t>(audio_sample_rate_);
    buffer.channels = static_cast<uint32_t>(audio_channels_);
    buffer.timestamp_ns = NowNs();
    buffer.interleaved = audio_staging_->data();
    buffer.frame_count = static_cast<uint32_t>(frames);
    (*audio_callback_)(buffer);
  }

  void OnAudioStreamStopped(CefRefPtr<CefBrowser> browser) override {
    (void)browser;
    std::fprintf(stderr, "[SafeView][CEF] Audio stream stopped.\n");
  }

  void OnAudioStreamError(CefRefPtr<CefBrowser> browser,
                          const CefString& message) override {
    (void)browser;
    std::fprintf(stderr, "[SafeView][CEF] Audio stream error: %s\n",
                 message.ToString().c_str());
  }

  void SetSize(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) {
      return;
    }
    width_.store(static_cast<int>(width), std::memory_order_relaxed);
    height_.store(static_cast<int>(height), std::memory_order_relaxed);
  }

  void SetDeviceScaleFactor(float scale) {
    if (scale <= 0.0f) {
      scale = 1.0f;
    }
    device_scale_factor_.store(scale, std::memory_order_relaxed);
  }

 private:
  OffscreenConfig config_{};
  FrameCallback* frame_callback_ = nullptr;
  std::vector<uint8_t>* staging_ = nullptr;
  AudioCallback* audio_callback_ = nullptr;
  std::vector<float>* audio_staging_ = nullptr;
  CefRefPtr<CefBrowser>* browser_out_ = nullptr;
  std::atomic<int> width_{0};
  std::atomic<int> height_{0};
  std::atomic<float> device_scale_factor_{1.0f};
  int audio_sample_rate_ = 0;
  int audio_channels_ = 0;

  IMPLEMENT_REFCOUNTING(CefOffscreenClient);
};

class CefOffscreenBrowser final : public OffscreenBrowser {
 public:
  explicit CefOffscreenBrowser(const OffscreenConfig& config) : config_(config) {}

  void navigate(const char* url) override {
    if (!browser_) {
      CreateBrowser(url);
      return;
    }
    browser_->GetMainFrame()->LoadURL(url ? url : "about:blank");
    browser_->GetHost()->Invalidate(PET_VIEW);
  }

  void goBack() override {
    RunWithHost([](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser> browser) {
      if (browser) {
        browser->GoBack();
      }
      if (host) {
        host->Invalidate(PET_VIEW);
      }
    });
  }

  void goForward() override {
    RunWithHost([](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser> browser) {
      if (browser) {
        browser->GoForward();
      }
      if (host) {
        host->Invalidate(PET_VIEW);
      }
    });
  }

  void reload() override {
    RunWithHost([](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser> browser) {
      if (browser) {
        browser->Reload();
      }
      if (host) {
        host->Invalidate(PET_VIEW);
      }
    });
  }

  void setFocus(bool focused) override {
    RunWithHost([focused](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser>) {
      if (host) {
        host->SetFocus(focused);
      }
    });
  }

  void resize(uint32_t width, uint32_t height) override {
    RunWithHost([this, width, height](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser>) {
      if (client_) {
        client_->SetSize(width, height);
      }
      if (host) {
        host->WasResized();
        host->Invalidate(PET_VIEW);
      }
    });
  }

  void setDeviceScaleFactor(float scale) override {
    config_.device_scale_factor = scale;
    if (client_) {
      client_->SetDeviceScaleFactor(scale);
    }
    RunWithHost([](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser>) {
      if (host) {
        host->NotifyScreenInfoChanged();
      }
    });
  }

  void sendMouseMove(const MouseEvent& event, bool mouse_leave) override {
    RunWithHost([event, mouse_leave](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser>) {
      if (!host) {
        return;
      }
      CefMouseEvent mouse_event;
      mouse_event.x = event.x;
      mouse_event.y = event.y;
      mouse_event.modifiers = event.modifiers;
      host->SendMouseMoveEvent(mouse_event, mouse_leave);
    });
  }

  void sendMouseDown(const MouseEvent& event,
                     MouseButton button,
                     int click_count) override {
    RunWithHost([event, button, click_count](CefRefPtr<CefBrowserHost> host,
                                             CefRefPtr<CefBrowser>) {
      if (!host) {
        return;
      }
      CefMouseEvent mouse_event;
      mouse_event.x = event.x;
      mouse_event.y = event.y;
      mouse_event.modifiers = event.modifiers;
      CefBrowserHost::MouseButtonType cef_button = CefBrowserHost::MouseButtonType::MBT_LEFT;
      switch (button) {
        case MouseButton::kMiddle:
          cef_button = CefBrowserHost::MouseButtonType::MBT_MIDDLE;
          break;
        case MouseButton::kRight:
          cef_button = CefBrowserHost::MouseButtonType::MBT_RIGHT;
          break;
        case MouseButton::kLeft:
        default:
          cef_button = CefBrowserHost::MouseButtonType::MBT_LEFT;
          break;
      }
      host->SendMouseClickEvent(mouse_event, cef_button, false, click_count);
    });
  }

  void sendMouseUp(const MouseEvent& event,
                   MouseButton button,
                   int click_count) override {
    RunWithHost([event, button, click_count](CefRefPtr<CefBrowserHost> host,
                                             CefRefPtr<CefBrowser>) {
      if (!host) {
        return;
      }
      CefMouseEvent mouse_event;
      mouse_event.x = event.x;
      mouse_event.y = event.y;
      mouse_event.modifiers = event.modifiers;
      CefBrowserHost::MouseButtonType cef_button = CefBrowserHost::MouseButtonType::MBT_LEFT;
      switch (button) {
        case MouseButton::kMiddle:
          cef_button = CefBrowserHost::MouseButtonType::MBT_MIDDLE;
          break;
        case MouseButton::kRight:
          cef_button = CefBrowserHost::MouseButtonType::MBT_RIGHT;
          break;
        case MouseButton::kLeft:
        default:
          cef_button = CefBrowserHost::MouseButtonType::MBT_LEFT;
          break;
      }
      host->SendMouseClickEvent(mouse_event, cef_button, true, click_count);
    });
  }

  void sendMouseWheel(const MouseEvent& event,
                      int delta_x,
                      int delta_y) override {
    RunWithHost([event, delta_x, delta_y](CefRefPtr<CefBrowserHost> host,
                                          CefRefPtr<CefBrowser>) {
      if (!host) {
        return;
      }
      CefMouseEvent mouse_event;
      mouse_event.x = event.x;
      mouse_event.y = event.y;
      mouse_event.modifiers = event.modifiers;
      host->SendMouseWheelEvent(mouse_event, delta_x, delta_y);
    });
  }

  void sendKeyEvent(const KeyEvent& event) override {
    RunWithHost([event](CefRefPtr<CefBrowserHost> host, CefRefPtr<CefBrowser>) {
      if (!host) {
        return;
      }
      CefKeyEvent key_event;
      switch (event.type) {
        case KeyEventType::kKeyUp:
          key_event.type = KEYEVENT_KEYUP;
          break;
        case KeyEventType::kChar:
          key_event.type = KEYEVENT_CHAR;
          break;
        case KeyEventType::kKeyDown:
        default:
          key_event.type = KEYEVENT_KEYDOWN;
          break;
      }
      key_event.modifiers = event.modifiers;
      key_event.windows_key_code = event.key_code;
      key_event.native_key_code = event.native_key_code;
      key_event.is_system_key = event.is_system_key;
      key_event.character = event.character;
      key_event.unmodified_character = event.character;
      host->SendKeyEvent(key_event);
    });
  }

  void setFrameCallback(FrameCallback callback) override {
    frame_callback_ = std::move(callback);
  }

  void setAudioCallback(AudioCallback callback) override {
    audio_callback_ = std::move(callback);
  }

  void tick() override {
    if (browser_) {
      if (!did_initial_resize_) {
        browser_->GetHost()->WasResized();
        did_initial_resize_ = true;
      }
      browser_->GetHost()->Invalidate(PET_VIEW);
    }
  }

 private:
  using HostAction = std::function<void(CefRefPtr<CefBrowserHost>, CefRefPtr<CefBrowser>)>;

  void RunWithHost(HostAction action) {
    if (!action) {
      return;
    }
    if (!browser_) {
      return;
    }
    if (!CefCurrentlyOn(TID_UI)) {
      CefPostTask(TID_UI, new CefRunOnceTask([this, action]() {
        if (browser_) {
          action(browser_->GetHost(), browser_);
        }
      }));
      return;
    }
    action(browser_->GetHost(), browser_);
  }

  void CreateBrowser(const char* url) {
    pending_url_ = url ? url : "about:blank";
    if (!IsContextInitialized()) {
      RunAfterContextInitialized([this]() { CreateBrowserOnUiThread(); });
      return;
    }
    if (!CefCurrentlyOn(TID_UI)) {
      CefPostTask(TID_UI, new CefRunOnceTask([this]() { CreateBrowserOnUiThread(); }));
      return;
    }
    CreateBrowserOnUiThread();
  }

  void CreateBrowserOnUiThread() {
    if (browser_) {
      return;
    }
    CefWindowInfo window_info;
    window_info.SetAsWindowless(nullptr);
    if (config_.gpu_accel) {
      window_info.shared_texture_enabled = 1;
    }

    CefBrowserSettings settings;
    settings.windowless_frame_rate =
        config_.windowless_frame_rate > 0 ? config_.windowless_frame_rate : 60;
    // Force an opaque background to validate pixel output.
    settings.background_color = CefColorSetARGB(0xFF, 0xFF, 0xFF, 0xFF);

    CefRefPtr<CefOffscreenClient> client = new CefOffscreenClient(config_,
                                                                   &frame_callback_,
                                                                   &staging_buffer_,
                                                                   &audio_callback_,
                                                                   &audio_staging_,
                                                                   &browser_);
    client_ = client;
    CefBrowserHost::CreateBrowser(window_info,
                                  client,
                                  pending_url_.c_str(),
                                  settings,
                                  nullptr,
                                  nullptr);
  }

  OffscreenConfig config_{};
  FrameCallback frame_callback_;
  AudioCallback audio_callback_;
  std::vector<uint8_t> staging_buffer_;
  std::vector<float> audio_staging_;
  std::string pending_url_ = "about:blank";
  CefRefPtr<CefOffscreenClient> client_;
  CefRefPtr<CefBrowser> browser_;
  bool did_initial_resize_ = false;
};

}  // namespace

std::unique_ptr<OffscreenBrowser> CreateCefOffscreenBrowser(const OffscreenConfig& config) {
  return std::make_unique<CefOffscreenBrowser>(config);
}

#else

std::unique_ptr<OffscreenBrowser> CreateCefOffscreenBrowser(const OffscreenConfig& config) {
  (void)config;
  return nullptr;
}

#endif

}  // namespace safeview::browser_engine
