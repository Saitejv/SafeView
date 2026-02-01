#include "safeview/browser_engine.h"

#if defined(SAFEVIEW_USE_CEF)

#include "include/cef_app.h"
#include "include/cef_command_line.h"
#include "include/internal/cef_string.h"
#include "include/cef_task.h"
#include "include/cef_sandbox_mac.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <limits.h>
#endif

#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>
#include <cstdlib>
#include <unistd.h>
#include <utility>
#include <vector>

namespace safeview::browser_engine {
namespace {

std::atomic<bool> g_context_initialized{false};
std::mutex g_context_mutex;
std::vector<std::function<void()>> g_context_callbacks;
std::string g_root_cache_path{};

void AppendDisableFeatures(std::string& list, const char* features) {
  if (!features || features[0] == '\0') {
    return;
  }
  if (!list.empty() && list.back() != ',') {
    list.append(",");
  }
  list.append(features);
}

bool HasSwitchArg(const std::vector<std::string>& args, const char* name) {
  const std::string needle(name);
  const std::string prefix = needle + "=";
  for (const auto& arg : args) {
    if (arg == needle || arg.rfind(prefix, 0) == 0) {
      return true;
    }
  }
  return false;
}

std::string* FindSwitchArg(std::vector<std::string>& args, const char* name) {
  const std::string needle(name);
  const std::string prefix = needle + "=";
  for (auto& arg : args) {
    if (arg == needle || arg.rfind(prefix, 0) == 0) {
      return &arg;
    }
  }
  return nullptr;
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

class CefRuntimeApp final : public CefApp, public CefBrowserProcessHandler {
 public:
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
    return this;
  }

  void OnContextInitialized() override {
    g_context_initialized.store(true);
    std::vector<std::function<void()>> callbacks;
    {
      std::lock_guard<std::mutex> lock(g_context_mutex);
      callbacks.swap(g_context_callbacks);
    }
    for (auto& callback : callbacks) {
      if (callback) {
        callback();
      }
    }
  }

  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override {
    (void)process_type;
    std::fprintf(stderr, "[SafeView][CEF] OnBeforeCommandLineProcessing type=%s\n",
                 process_type.ToString().c_str());
    const char* enable_gpu = std::getenv("SAFEVIEW_ENABLE_GPU");
    const char* mute_audio = std::getenv("SAFEVIEW_MUTE_AUDIO");
    const char* single_process = std::getenv("SAFEVIEW_SINGLE_PROCESS");
    const char* disable_app_shim = std::getenv("SAFEVIEW_DISABLE_APP_SHIM");
    const bool gpu_enabled =
        enable_gpu && enable_gpu[0] != '\0' && enable_gpu[0] != '0';
    const bool single_process_enabled =
        (single_process && single_process[0] != '\0' && single_process[0] != '0');
    const bool disable_app_shim_enabled =
        !disable_app_shim || disable_app_shim[0] == '\0' || disable_app_shim[0] != '0';
    std::string profile_path =
        g_root_cache_path.empty()
            ? "/tmp/safeview-cef-profile-" + std::to_string(getpid())
            : g_root_cache_path;
    // Enforce no-DRM and offscreen-focused defaults.
    command_line->AppendSwitch("disable-encrypted-media");
    command_line->AppendSwitch("disable-widevine-cdm");
    command_line->AppendSwitch("disable-cdm");
    command_line->AppendSwitch("no-sandbox");
    command_line->AppendSwitchWithValue("autoplay-policy", "no-user-gesture-required");
    if (mute_audio && mute_audio[0] != '\0' && mute_audio[0] != '0') {
      command_line->AppendSwitch("mute-audio");
    }
    command_line->AppendSwitch("enable-begin-frame-scheduling");
    std::string disable_features =
        command_line->HasSwitch("disable-features")
            ? command_line->GetSwitchValue("disable-features").ToString()
            : std::string();
    if (command_line->HasSwitch("disable-features")) {
      command_line->RemoveSwitch("disable-features");
    }
    // Avoid background throttling that can tank OSR video frame rates.
    command_line->AppendSwitch("disable-renderer-backgrounding");
    command_line->AppendSwitch("disable-background-timer-throttling");
    command_line->AppendSwitch("disable-backgrounding-occluded-windows");
    AppendDisableFeatures(disable_features,
                          "CalculateNativeWinOcclusion,IntensiveWakeUpThrottling");
    if (disable_app_shim_enabled) {
      // Avoid macOS app shim/shortcut helper crashes (ChromeWebAppShortcutCopierMain).
      command_line->AppendSwitch("disable-app-shim");
      command_line->AppendSwitch("disable-app-list");
      command_line->AppendSwitch("disable-apps");
      command_line->AppendSwitch("disable-default-apps");
      command_line->AppendSwitch("disable-extensions");
      command_line->AppendSwitch("disable-component-update");
      command_line->AppendSwitch("disable-sync");
    command_line->AppendSwitch("disable-background-networking");
    command_line->AppendSwitch("disable-domain-reliability");
      AppendDisableFeatures(
          disable_features,
          "AppShim,MacAppShim,AppShimUI,MacAppShimUI,"
          "DesktopPWAs,DesktopPWAsWithoutExtensions,IsolatedWebApps,WebAppProvider,"
          "WebAppShortcut,WebAppSync,ShortcutApp,ShortcutAppShim,"
          "VizDisplayCompositor,UseSkiaRenderer");
    }
    // Reduce noisy GCM/FCM registration errors in offline/no-push setups.
    AppendDisableFeatures(
        disable_features,
        "PushMessaging,BackgroundSync,PeriodicBackgroundSync,NotificationTriggers,"
        "GCM,GoogleCloudMessaging,CloudMessaging");
    // Avoid Keychain prompts from Chromium Safe Storage during development.
    command_line->AppendSwitch("use-mock-keychain");
    command_line->AppendSwitch("no-first-run");
    command_line->AppendSwitch("no-default-browser-check");
    command_line->AppendSwitch("no-process-singleton");
    AppendDisableFeatures(disable_features, "ProcessSingleton");
    if (!disable_features.empty()) {
      command_line->AppendSwitchWithValue("disable-features", disable_features);
    }
    command_line->AppendSwitchWithValue("user-data-dir", profile_path);
    if (single_process_enabled) {
      command_line->AppendSwitch("single-process");
      command_line->AppendSwitch("in-process-gpu");
    }
    if (!gpu_enabled) {
      // Default to software rendering to avoid GPU process crashes on macOS 26.
      command_line->AppendSwitch("disable-gpu");
      command_line->AppendSwitch("disable-gpu-compositing");
      command_line->AppendSwitch("disable-gpu-rasterization");
      command_line->AppendSwitch("disable-accelerated-2d-canvas");
      command_line->AppendSwitch("disable-accelerated-video-decode");
      command_line->AppendSwitch("disable-accelerated-video-encode");
      command_line->AppendSwitch("disable-gpu-sandbox");
      command_line->AppendSwitch("disable-gpu-process-crash-limit");
      command_line->AppendSwitch("disable-gpu-watchdog");
      command_line->AppendSwitch("use-gl=swiftshader");
      command_line->AppendSwitch("use-angle=swiftshader");
    }
  }

  IMPLEMENT_REFCOUNTING(CefRuntimeApp);
};

bool g_initialized = false;
RuntimeConfig g_runtime_config{};

#if defined(__APPLE__)
bool PathExists(const std::string& path) {
  return access(path.c_str(), F_OK) == 0;
}

bool IsAppBundlePath(const std::string& path) {
  if (path.size() < 4 || path.rfind(".app") != path.size() - 4) {
    return false;
  }
  return PathExists(path + "/Contents/Info.plist");
}

std::string GetMainBundlePath() {
  CFBundleRef bundle = CFBundleGetMainBundle();
  if (!bundle) {
    return {};
  }
  CFURLRef url = CFBundleCopyBundleURL(bundle);
  if (!url) {
    return {};
  }
  char path[PATH_MAX] = {};
  bool ok = CFURLGetFileSystemRepresentation(
      url, true, reinterpret_cast<UInt8*>(path), sizeof(path));
  CFRelease(url);
  if (!ok) {
    return {};
  }
  return std::string(path);
}
#endif

}  // namespace

bool InitializeRuntimeWithArgs(const RuntimeConfig& config, int argc, char** argv) {
  if (g_initialized) {
    return true;
  }

  g_runtime_config = config;

  const pid_t pid = getpid();
  g_root_cache_path = "/tmp/safeview-cef-root-cache-" + std::to_string(pid);
  const std::string cache_path = g_root_cache_path + "/cache";
  {
    std::error_code ec;
    std::filesystem::create_directories(cache_path, ec);
  }
  std::string profile_path = g_root_cache_path;

  std::vector<std::string> argv_storage;
  std::vector<char*> argv_ptrs;
  if (argc > 0 && argv) {
    argv_storage.reserve(static_cast<size_t>(argc) + 4);
    for (int i = 0; i < argc; ++i) {
      argv_storage.emplace_back(argv[i] ? argv[i] : "");
    }
    if (!HasSwitchArg(argv_storage, "--no-process-singleton")) {
      argv_storage.emplace_back("--no-process-singleton");
    }
    if (!profile_path.empty() &&
        !HasSwitchArg(argv_storage, "--user-data-dir")) {
      argv_storage.emplace_back("--user-data-dir=" + profile_path);
    }
    std::string* disable_features_arg =
        FindSwitchArg(argv_storage, "--disable-features");
    if (disable_features_arg) {
      if (disable_features_arg->find('=') == std::string::npos) {
        disable_features_arg->append("=ProcessSingleton");
      } else {
        disable_features_arg->append(",ProcessSingleton");
      }
    } else {
      argv_storage.emplace_back("--disable-features=ProcessSingleton");
    }

    argv_ptrs.reserve(argv_storage.size());
    for (auto& arg : argv_storage) {
      argv_ptrs.push_back(arg.data());
    }
    argc = static_cast<int>(argv_ptrs.size());
    argv = argv_ptrs.data();
  }

  CefMainArgs main_args(argc, argv);
  CefRefPtr<CefRuntimeApp> app(new CefRuntimeApp());

  int exit_code = CefExecuteProcess(main_args, app, nullptr);
  if (exit_code >= 0) {
    return false;
  }

  CefSettings settings;
  settings.windowless_rendering_enabled = 1;
  settings.external_message_pump = config.external_message_pump ? 1 : 0;
  settings.no_sandbox = 1;
  settings.log_severity = LOGSEVERITY_VERBOSE;
  const std::string log_path = "/tmp/safeview-cef-" + std::to_string(getpid()) + ".log";
  cef_string_from_utf8(log_path.c_str(), log_path.size(), &settings.log_file);
  cef_string_from_utf8(cache_path.c_str(), cache_path.size(), &settings.cache_path);
  cef_string_from_utf8(g_root_cache_path.c_str(), g_root_cache_path.size(),
                       &settings.root_cache_path);

#if defined(__APPLE__)
  if (const char* helper_override = std::getenv("SAFEVIEW_HELPER_PATH")) {
    if (helper_override[0] != '\0' && PathExists(helper_override)) {
      cef_string_from_utf8(helper_override, std::strlen(helper_override),
                           &settings.browser_subprocess_path);
    }
  }

  std::string bundle_path;
  if (const char* bundle_override = std::getenv("SAFEVIEW_MAIN_BUNDLE_PATH")) {
    if (bundle_override[0] != '\0') {
      bundle_path = bundle_override;
    }
  }
  if (bundle_path.empty()) {
    bundle_path = GetMainBundlePath();
  }
  bool set_paths = false;
  if (IsAppBundlePath(bundle_path)) {
    const std::string framework_path =
        bundle_path + "/Contents/Frameworks/Chromium Embedded Framework.framework";
    const std::string helper_path =
        bundle_path + "/Contents/Frameworks/SafeView Helper.app/Contents/MacOS/SafeView Helper";
    const std::string resources_path = framework_path + "/Resources";
    const std::string locales_path = resources_path + "/locales";

    if (PathExists(framework_path)) {
      cef_string_from_utf8(bundle_path.c_str(), bundle_path.size(),
                           &settings.main_bundle_path);
      cef_string_from_utf8(framework_path.c_str(), framework_path.size(),
                           &settings.framework_dir_path);
      if (!settings.browser_subprocess_path.length && PathExists(helper_path)) {
        cef_string_from_utf8(helper_path.c_str(), helper_path.size(),
                             &settings.browser_subprocess_path);
      }
      if (PathExists(resources_path)) {
        cef_string_from_utf8(resources_path.c_str(), resources_path.size(),
                             &settings.resources_dir_path);
        if (PathExists(locales_path)) {
          cef_string_from_utf8(locales_path.c_str(), locales_path.size(),
                               &settings.locales_dir_path);
        }
      }
      set_paths = true;
    }
  }

  if (!set_paths) {
    std::string cef_root;
    if (const char* env_cef_root = std::getenv("CEF_ROOT")) {
      cef_root = env_cef_root;
    } else if (const char* env_dyld = std::getenv("DYLD_FRAMEWORK_PATH")) {
      cef_root = env_dyld;
    }
    if (!cef_root.empty()) {
      std::string framework_dir = cef_root;
      if (cef_root.rfind("/Chromium Embedded Framework.framework") ==
          cef_root.size() - std::string("/Chromium Embedded Framework.framework").size()) {
        framework_dir = cef_root;
      } else if (cef_root.rfind("/Release") == cef_root.size() - 8 ||
                 cef_root.rfind("/Debug") == cef_root.size() - 6) {
        framework_dir = cef_root + "/Chromium Embedded Framework.framework";
      } else {
        framework_dir = cef_root + "/Release/Chromium Embedded Framework.framework";
      }
      const std::string resources_path = framework_dir + "/Resources";
      const std::string locales_path = resources_path + "/locales";
      if (PathExists(framework_dir)) {
        cef_string_from_utf8(framework_dir.c_str(), framework_dir.size(),
                             &settings.framework_dir_path);
        if (PathExists(resources_path)) {
          cef_string_from_utf8(resources_path.c_str(), resources_path.size(),
                               &settings.resources_dir_path);
          if (PathExists(locales_path)) {
            cef_string_from_utf8(locales_path.c_str(), locales_path.size(),
                                 &settings.locales_dir_path);
          }
        }
      }
    }
  }
#endif

  g_initialized = CefInitialize(main_args, settings, app, nullptr);
  return g_initialized;
}

bool InitializeRuntime(const RuntimeConfig& config) {
  return InitializeRuntimeWithArgs(config, 0, nullptr);
}

void ShutdownRuntime() {
  if (!g_initialized) {
    return;
  }
  CefShutdown();
  g_initialized = false;
  g_context_initialized.store(false);
  std::lock_guard<std::mutex> lock(g_context_mutex);
  g_context_callbacks.clear();
}

void DoMessageLoopWork() {
  if (g_initialized && g_runtime_config.external_message_pump) {
    CefDoMessageLoopWork();
  }
}

bool IsContextInitialized() {
  return g_context_initialized.load();
}

void RunAfterContextInitialized(std::function<void()> callback) {
  if (!callback) {
    return;
  }
  if (g_context_initialized.load()) {
    if (CefCurrentlyOn(TID_UI)) {
      callback();
    } else {
      CefPostTask(TID_UI, new CefRunOnceTask(std::move(callback)));
    }
    return;
  }
  std::lock_guard<std::mutex> lock(g_context_mutex);
  g_context_callbacks.emplace_back(std::move(callback));
}

}  // namespace safeview::browser_engine

#else

namespace safeview::browser_engine {

bool InitializeRuntime(const RuntimeConfig& config) {
  return InitializeRuntimeWithArgs(config, 0, nullptr);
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

}  // namespace safeview::browser_engine

#endif
