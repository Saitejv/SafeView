#include <cassert>
#include <string>

#include "safeview/browser_engine.h"
#include "safeview/interception_core.h"

int main() {
  std::string core_version = safeview::interception_core::Version();
  std::string engine_version = safeview::browser_engine::Version();
  std::string backend_name = safeview::browser_engine::BackendName();

  assert(!core_version.empty());
  assert(!engine_version.empty());
  assert(!backend_name.empty());

  if (backend_name != "cef") {
    safeview::browser_engine::OffscreenConfig config{};
    auto browser = safeview::browser_engine::CreateOffscreenBrowser(config);
    assert(browser != nullptr);
  }
  return 0;
}
