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

#include "ballistica/base/app_adapter/app_adapter.h"

namespace ballistica::xbox {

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
    void ApplyGraphicsSettings(const base::GraphicsSettings* settings) override;
    auto GetGraphicsClientContext() -> base::GraphicsClientContext* override;
    void DoPushMainThreadRunnable(Runnable* runnable) override;
    void DoPushGraphicsContextRunnable(Runnable* runnable) override;

    void ProcessPendingCalls();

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
};

extern AppAdapterXbox* g_app_adapter_xbox;

} // namespace ballistica::xbox
