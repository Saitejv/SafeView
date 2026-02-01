#include "safeview/browser_engine.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <cerrno>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

using namespace safeview::browser_engine;

namespace {

constexpr uint32_t kWidth = 640;
constexpr uint32_t kHeight = 360;
constexpr auto kTimeout = std::chrono::seconds(6);
constexpr int kSkipReturnCode = 125;

bool BufferHasNonZero(const uint8_t* data, size_t size) {
  if (!data || size == 0) {
    return false;
  }
  const size_t step = size / 1024 + 1;
  for (size_t i = 0; i < size; i += step) {
    if (data[i] != 0) {
      return true;
    }
  }
  return false;
}

bool CanCreateUnixSocket() {
  const char* tmp_dir = std::getenv("TMPDIR");
  std::string base = tmp_dir && tmp_dir[0] != '\0' ? tmp_dir : "/tmp";
  if (!base.empty() && base.back() == '/') {
    base.pop_back();
  }
  std::string templ = base + "/safeview-sock-XXXXXX";
  std::vector<char> templ_buf(templ.begin(), templ.end());
  templ_buf.push_back('\0');
  char* dir_path = mkdtemp(templ_buf.data());
  if (!dir_path) {
    return true;
  }
  std::string socket_path = std::string(dir_path) + "/singleton.sock";
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    rmdir(dir_path);
    return true;
  }
  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", socket_path.c_str());
  int rc = bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
  int err = errno;
  close(fd);
  unlink(socket_path.c_str());
  rmdir(dir_path);
  if (rc == 0) {
    return true;
  }
  if (err == EPERM) {
    return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (!CanCreateUnixSocket()) {
    std::fprintf(stderr,
                 "CEF OSR smoke: skipping (unix sockets not permitted)\n");
    return kSkipReturnCode;
  }

  RuntimeConfig runtime_config{};
  runtime_config.external_message_pump = true;
  if (!InitializeRuntimeWithArgs(runtime_config, argc, argv)) {
    return 1;
  }

  OffscreenConfig config{};
  config.width = kWidth;
  config.height = kHeight;

  std::mutex mutex;
  std::condition_variable cv;
  std::atomic<bool> got_frame{false};
  std::atomic<bool> got_nonzero{false};
  std::atomic<bool> got_audio{false};
  uint64_t frame_count = 0;
  uint64_t audio_packets = 0;

  auto browser = CreateOffscreenBrowser(config);
  if (!browser) {
    ShutdownRuntime();
    return 1;
  }

  browser->setFrameCallback([&](const FrameDescriptor& frame) {
    if (!frame.cpu_buffer || frame.cpu_stride == 0 || frame.width == 0 || frame.height == 0) {
      return;
    }
    const size_t total_bytes = static_cast<size_t>(frame.cpu_stride) * frame.height;
    const bool nonzero = BufferHasNonZero(frame.cpu_buffer, total_bytes);
    {
      std::lock_guard<std::mutex> lock(mutex);
      frame_count++;
      if (nonzero) {
        got_nonzero.store(true, std::memory_order_relaxed);
      }
      got_frame.store(true, std::memory_order_relaxed);
    }
    cv.notify_all();
  });

  browser->setAudioCallback([&](const AudioBufferDescriptor& buffer) {
    if (!buffer.interleaved || buffer.frame_count == 0) {
      return;
    }
    {
      std::lock_guard<std::mutex> lock(mutex);
      audio_packets++;
      got_audio.store(true, std::memory_order_relaxed);
    }
    cv.notify_all();
  });

  const std::string html =
      "data:text/html,"  
      "<html><body style='margin:0;background:rgb(255,255,255);'>"
      "<div style='width:100%;height:100%;background:rgb(255,255,255);color:#000;font-size:48px;'>SafeView OSR</div>"
      "<audio id='beep' autoplay loop src='data:audio/wav;base64,UklGRlQAAABXQVZFZm10IBAAAAABAAEAESsAACJWAAACABAAZGF0YQwAAAAAAP//AP//AP//AP//AP//AP//AP//AP//AP//AP//AP//AP//AP//AP//'></audio>"
      "<script>const ctx=new (window.AudioContext||window.webkitAudioContext)();"
      "const o=ctx.createOscillator();const g=ctx.createGain();g.gain.value=0.1;"
      "o.frequency.value=440;o.connect(g);g.connect(ctx.destination);o.start();ctx.resume();</script>"
      "</body></html>";

  browser->navigate(html.c_str());

  const auto start = std::chrono::steady_clock::now();
  while (std::chrono::steady_clock::now() - start < kTimeout) {
    DoMessageLoopWork();
    browser->tick();
    if (got_frame.load(std::memory_order_relaxed) && got_audio.load(std::memory_order_relaxed)) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  const bool frame_ok = got_frame.load(std::memory_order_relaxed);
  const bool nonzero_ok = got_nonzero.load(std::memory_order_relaxed);
  const bool audio_ok = got_audio.load(std::memory_order_relaxed);

  std::fprintf(stdout,
               "CEF OSR smoke: frames=%llu nonzero=%s audio=%llu audio_ok=%s\n",
               static_cast<unsigned long long>(frame_count),
               nonzero_ok ? "yes" : "no",
               static_cast<unsigned long long>(audio_packets),
               audio_ok ? "yes" : "no");

  ShutdownRuntime();

  if (!frame_ok) {
    return 2;
  }
  if (!nonzero_ok) {
    return 3;
  }
  if (!audio_ok) {
    return 4;
  }
  return 0;
}
