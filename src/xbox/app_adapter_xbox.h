#pragma once

#include <windows.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Gaming.Input.h>

#define GL_GLEXT_PROTOTYPES 1
#define EGL_EGLEXT_PROTOTYPES 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <angle_windowsstore.h>

#ifndef EGL_PLATFORM_ANGLE_ANGLE
#define EGL_PLATFORM_ANGLE_ANGLE 0x3202
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_ANGLE 0x3203
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE 0x3208
#endif
#ifndef EGL_ANGLE_DISPLAY_ALLOW_RENDER_TO_BACK_BUFFER
#define EGL_ANGLE_DISPLAY_ALLOW_RENDER_TO_BACK_BUFFER 0x320B
#endif
#ifndef EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE
#define EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE 0x320F
#endif

#include <unordered_map>
#include "ballistica/base/app_adapter/app_adapter.h"
#include "ballistica/base/graphics/support/graphics_settings.h"

namespace ballistica::base {
class JoystickInput;
}

namespace ballistica::xbox {

struct GraphicsSettingsXbox : public base::GraphicsSettings {
    base::VSyncRequest vsync{base::VSyncRequest::kNever};
    int max_fps{0};
};

class AppAdapterXbox : public base::AppAdapter {
public:
    AppAdapterXbox();
    virtual ~AppAdapterXbox();

    void InitANGLE(winrt::Windows::UI::Core::CoreWindow const& window);
    void AdoptEGL(EGLDisplay display, EGLContext context, EGLSurface surface, EGLConfig config, float width, float height);
    static void SetSharedEGL(EGLDisplay display, EGLContext context, EGLSurface surface, EGLConfig config, float width, float height);
    void SwapBuffers();
    void PollXboxGamepads();
    auto DoFrame() -> bool;

    // AppAdapter overrides
    auto ManagesMainThreadEventLoop() const -> bool override { return false; }
    void OnMainThreadStartApp() override;
    void OnScreenSizeChange() override;
    auto GetGraphicsSettings() -> base::GraphicsSettings* override;
    void ApplyGraphicsSettings(const base::GraphicsSettings* settings) override;
    auto GetGraphicsClientContext() -> base::GraphicsClientContext* override;
    void DoPushMainThreadRunnable(Runnable* runnable) override;
    void DoPushGraphicsContextRunnable(Runnable* runnable) override;

    void DoBackQuit() override;
    void DoSoftQuit() override;
    void TerminateApp() override;

    void ProcessPendingCalls();

    bool HasRenderedGameFrame() const;
    bool IsInitialized() const { return m_eglSurface != EGL_NO_SURFACE; }
    float GetWidth() const { return m_width; }
    float GetHeight() const { return m_height; }

private:
    EGLDisplay m_eglDisplay;
    EGLContext m_eglContext;
    EGLSurface m_eglSurface;
    EGLConfig  m_eglConfig;

    float m_width;
    float m_height;
    bool  m_ownsEgl{true};

    winrt::Windows::UI::Core::CoreDispatcher m_dispatcher{nullptr};

    std::vector<Runnable*> m_graphicsCalls;
    std::mutex m_graphicsCallsMutex;
    std::vector<Runnable*> m_mainCalls;
    std::mutex m_mainCallsMutex;

    // Gamepad input tracking
    struct GamepadState {
        base::JoystickInput* joystick{nullptr};
        uint32_t buttons{0};
        int16_t thumbLX{0};
        int16_t thumbLY{0};
        int16_t thumbRX{0};
        int16_t thumbRY{0};
        int16_t triggerL{0};
        int16_t triggerR{0};
    };
    std::unordered_map<uint64_t, GamepadState> m_gamepads;
};

extern AppAdapterXbox* g_app_adapter_xbox;

} // namespace ballistica::xbox
