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
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <angle_windowsstore.h>

#include "ballistica/base/app_adapter/app_adapter.h"

namespace ballistica::xbox {

class AppAdapterXbox : public base::AppAdapter {
public:
    AppAdapterXbox();
    virtual ~AppAdapterXbox();

    void InitANGLE(winrt::Windows::UI::Core::CoreWindow const& window);
    void SwapBuffers();
    void PollXboxGamepads();

    // AppAdapter overrides
    auto ManagesMainThreadEventLoop() const -> bool override { return false; }
    void OnScreenSizeChange() override;
    auto GetGraphicsClientContext() -> base::GraphicsClientContext* override;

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
};

extern AppAdapterXbox* g_app_adapter_xbox;

} // namespace ballistica::xbox
