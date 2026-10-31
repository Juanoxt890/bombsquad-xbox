#ifndef BALLISTICA_SHARED_BUILDCONFIG_BUILDCONFIG_XBOX_H_
#define BALLISTICA_SHARED_BUILDCONFIG_BUILDCONFIG_XBOX_H_

#define BA_VARIANT "generic"
#define BA_VARIANT_GENERIC 1
#define BA_XBOX_BUILD 1

#define BA_PLATFORM_WINDOWS 1
#define BA_OPENGL_IS_ES 1
#define BA_USE_ANGLE 1
#define BA_MINSDL_BUILD 1
#define BA_SDL_BUILD 0
#define BA_ENABLE_SDL_JOYSTICKS 0
#define BA_ENABLE_STDIO_CONSOLE 0

#include "ballistica/shared/buildconfig/buildconfig_windows_common.h"
#include "ballistica/shared/buildconfig/buildconfig_common.h"

#endif  // BALLISTICA_SHARED_BUILDCONFIG_BUILDCONFIG_XBOX_H_
