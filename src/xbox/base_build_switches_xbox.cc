// Released under the MIT License. See LICENSE for details.

#include "ballistica/base/support/base_build_switches.h"

#include "ballistica/base/app_platform/app_platform.h"
#include "ballistica/base/graphics/graphics.h"
#include "ballistica/core/core.h"
#include "app_adapter_xbox.h"

#include "ballistica/base/graphics/gl/renderer_gl.h"

namespace ballistica::base {

void SysGLInit(RendererGL* renderer) {
  if (renderer) {
    renderer->CheckGLVersion();
  }
}

class AppPlatformXbox : public AppPlatform {
 public:
  AppPlatformXbox() = default;

  void SetupInterruptHandling() override {
    // Xbox UWP applications do not run inside a Win32 console and have no Ctrl+C/SIGINT signals.
    // Application lifecycle events (suspend, resume, close) are handled via CoreApplication.
  }

  auto SupportsOpenDirExternally() -> bool override { return false; }
  void OpenDirExternally(const std::string& path) override {}
  void OpenFileExternally(const std::string& path) override {}
};

auto BaseBuildSwitches::CreatePlatform() -> AppPlatform* {
  auto platform = new AppPlatformXbox();
  platform->PostInit();
  return platform;
}

auto BaseBuildSwitches::CreateGraphics() -> Graphics* {
  return new Graphics();
}

auto BaseBuildSwitches::CreateAppAdapter() -> AppAdapter* {
  assert(core::g_core);
  return new ballistica::xbox::AppAdapterXbox();
}

}  // namespace ballistica::base
