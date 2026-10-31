// Released under the MIT License. See LICENSE for details.

#include "ballistica/base/support/base_build_switches.h"

#include "ballistica/base/app_platform/app_platform.h"
#include "ballistica/base/graphics/graphics.h"
#include "ballistica/core/core.h"
#include "app_adapter_xbox.h"

namespace ballistica::base {

auto BaseBuildSwitches::CreatePlatform() -> AppPlatform* {
  auto platform = new AppPlatform();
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
