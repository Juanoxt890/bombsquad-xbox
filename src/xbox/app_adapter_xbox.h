#pragma once

#include <windows.h>
#include <windows.applicationmodel.core.h>
#include <windows.applicationmodel.activation.h>
#include <windows.ui.core.h>
#include <windows.gaming.input.h>

#define GL_GLEXT_PROTOTYPES 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <angle_windowsstore.h>

#include "ballistica/base/app_adapter/app_adapter.h"

namespace ballistica::xbox {

class AppAdapterXbox : public base::AppAdapter {
public:
    AppAdapterXbox();
    virtual ~AppAdapterXbox();

    void InitANGLE(Windows::UI::Core::CoreWindow^ window);
    void SwapBuffers();
    void PollXboxGamepads();

    // AppAdapter overrides
    auto ManagesMainThreadEventLoop() const -> bool override { return false; }
    void OnScreenSizeChange() override;
    auto GetGraphicsClientContext() -> base::GraphicsClientContext* override;

    bool IsInitialized() const { return m_eglSurface != EGL_NO_SURFACE; }

private:
    EGLDisplay m_eglDisplay;
    EGLContext m_eglContext;
    EGLSurface m_eglSurface;
    EGLConfig  m_eglConfig;

    float m_width;
    float m_height;
};

} // namespace ballistica::xbox
