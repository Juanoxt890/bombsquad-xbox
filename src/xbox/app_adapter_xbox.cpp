#include "app_adapter_xbox.h"

#include <cmath>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Foundation.Collections.h>
#include "ballistica/base/base.h"
#include "ballistica/base/input/input.h"
#include "ballistica/base/graphics/graphics_server.h"
#include "ballistica/base/graphics/support/graphics_client_context.h"

namespace ballistica::xbox {

AppAdapterXbox* g_app_adapter_xbox = nullptr;

AppAdapterXbox::AppAdapterXbox()
    : m_eglDisplay(EGL_NO_DISPLAY),
      m_eglContext(EGL_NO_CONTEXT),
      m_eglSurface(EGL_NO_SURFACE),
      m_eglConfig(nullptr),
      m_width(1920.0f),
      m_height(1080.0f) {
    g_app_adapter_xbox = this;

    try {
        auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (window) {
            m_dispatcher = window.Dispatcher();
        }
    } catch (...) {}
}

AppAdapterXbox::~AppAdapterXbox() {
    if (m_eglDisplay != EGL_NO_DISPLAY) {
        eglMakeCurrent(m_eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (m_eglSurface != EGL_NO_SURFACE) {
            eglDestroySurface(m_eglDisplay, m_eglSurface);
        }
        if (m_eglContext != EGL_NO_CONTEXT) {
            eglDestroyContext(m_eglDisplay, m_eglContext);
        }
        eglTerminate(m_eglDisplay);
    }
    if (g_app_adapter_xbox == this) {
        g_app_adapter_xbox = nullptr;
    }
}

void AppAdapterXbox::InitANGLE(winrt::Windows::UI::Core::CoreWindow const& window) {
    if (m_eglSurface != EGL_NO_SURFACE) return;

    try {
        m_dispatcher = window.Dispatcher();
        auto bounds = window.Bounds();
        m_width = bounds.Width;
        m_height = bounds.Height;
    } catch (...) {}

    const EGLint configAttributes[] = {
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };

    const EGLint contextAttributes[] = {
        EGL_CONTEXT_CLIENT_VERSION, 2,
        EGL_NONE
    };

    const EGLint defaultDisplayAttributes[] = {
        EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE,
        EGL_ANGLE_DISPLAY_ALLOW_RENDER_TO_BACK_BUFFER, EGL_TRUE,
        EGL_PLATFORM_ANGLE_ENABLE_AUTOMATIC_TRIM_ANGLE, EGL_TRUE,
        EGL_NONE,
    };

    PFNEGLGETPLATFORMDISPLAYEXTPROC eglGetPlatformDisplayEXT = 
        reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));

    if (eglGetPlatformDisplayEXT) {
        m_eglDisplay = eglGetPlatformDisplayEXT(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, defaultDisplayAttributes);
    }
    if (m_eglDisplay == EGL_NO_DISPLAY) {
        m_eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    }

    if (m_eglDisplay == EGL_NO_DISPLAY) return;

    if (!eglInitialize(m_eglDisplay, nullptr, nullptr)) return;

    EGLint numConfigs = 0;
    if (!eglChooseConfig(m_eglDisplay, configAttributes, &m_eglConfig, 1, &numConfigs) || numConfigs == 0) return;

    m_eglContext = eglCreateContext(m_eglDisplay, m_eglConfig, EGL_NO_CONTEXT, contextAttributes);
    if (m_eglContext == EGL_NO_CONTEXT) return;

    winrt::Windows::Foundation::Collections::PropertySet surfaceProps;
    surfaceProps.Insert(winrt::hstring(EGLNativeWindowTypeProperty), window);

    m_eglSurface = eglCreateWindowSurface(m_eglDisplay, m_eglConfig, reinterpret_cast<EGLNativeWindowType>(winrt::get_abi(surfaceProps)), nullptr);
    if (m_eglSurface == EGL_NO_SURFACE) return;

    eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);
}

void AppAdapterXbox::OnMainThreadStartApp() {
    AppAdapter::OnMainThreadStartApp();
    try {
        auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (window && !IsInitialized()) {
            InitANGLE(window);
        }
    } catch (...) {}
}

void AppAdapterXbox::SwapBuffers() {
    if (m_eglDisplay != EGL_NO_DISPLAY && m_eglSurface != EGL_NO_SURFACE) {
        eglSwapBuffers(m_eglDisplay, m_eglSurface);
    }
}

void AppAdapterXbox::DoFrame() {
    if (!IsInitialized()) return;
    if (base::g_base && base::g_base->graphics_server) {
        if (base::g_base->graphics_server->TryRender()) {
            SwapBuffers();
        }
    }
}

void AppAdapterXbox::OnScreenSizeChange() {
    try {
        auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (window) {
            auto bounds = window.Bounds();
            m_width = bounds.Width;
            m_height = bounds.Height;
        }
    } catch (...) {}
}

void AppAdapterXbox::PollXboxGamepads() {
    if (!base::g_base || !base::g_base->input) return;

    try {
        auto gamepads = winrt::Windows::Gaming::Input::Gamepad::Gamepads();
        for (auto const& pad : gamepads) {
            auto reading = pad.GetCurrentReading();
            // Gamepad input handling
        }
    } catch (...) {}
}

auto AppAdapterXbox::GetGraphicsClientContext() -> base::GraphicsClientContext* {
    return nullptr;
}

void AppAdapterXbox::DoPushMainThreadRunnable(Runnable* runnable) {
    if (!runnable) return;
    if (m_dispatcher) {
        try {
            m_dispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal, [runnable]() {
                runnable->RunAndLogErrors();
                delete runnable;
            });
            return;
        } catch (...) {}
    }
    runnable->RunAndLogErrors();
    delete runnable;
}

} // namespace ballistica::xbox
