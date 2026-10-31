#include "app_adapter_xbox.h"

#include <cmath>
#include "ballistica/base/base.h"
#include "ballistica/base/input/input.h"
#include "ballistica/base/graphics/support/graphics_client_context.h"
#include "ballistica/shared/foundation/input_types.h"

using namespace Windows::UI::Core;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::Gaming::Input;

namespace ballistica::xbox {

AppAdapterXbox::AppAdapterXbox()
    : m_eglDisplay(EGL_NO_DISPLAY),
      m_eglContext(EGL_NO_CONTEXT),
      m_eglSurface(EGL_NO_SURFACE),
      m_eglConfig(nullptr),
      m_width(1920.0f),
      m_height(1080.0f) {}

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
}

void AppAdapterXbox::InitANGLE(CoreWindow^ window) {
    m_width = static_cast<float>(window->Bounds.Width);
    m_height = static_cast<float>(window->Bounds.Height);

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

    auto surfaceProps = ref new PropertySet();
    surfaceProps->Insert(ref new Platform::String(EGLNativeWindowTypeProperty), window);

    m_eglSurface = eglCreateWindowSurface(m_eglDisplay, m_eglConfig, reinterpret_cast<IInspectable*>(surfaceProps), nullptr);
    if (m_eglSurface == EGL_NO_SURFACE) return;

    eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);
}

void AppAdapterXbox::SwapBuffers() {
    if (m_eglDisplay != EGL_NO_DISPLAY && m_eglSurface != EGL_NO_SURFACE) {
        eglSwapBuffers(m_eglDisplay, m_eglSurface);
    }
}

void AppAdapterXbox::OnScreenSizeChange() {
    CoreWindow^ window = CoreWindow::GetForCurrentThread();
    if (window != nullptr) {
        m_width = static_cast<float>(window->Bounds.Width);
        m_height = static_cast<float>(window->Bounds.Height);
        glViewport(0, 0, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height));
    }
}

base::GraphicsClientContext* AppAdapterXbox::GetGraphicsClientContext() {
    return new base::GraphicsClientContext();
}

void AppAdapterXbox::PollXboxGamepads() {
    // Mapeo nativo de mandos de Xbox Series S/X
    auto gamepads = Gamepad::Gamepads;
    for (unsigned int i = 0; i < gamepads->Size; ++i) {
        Gamepad^ pad = gamepads->GetAt(i);
        GamepadReading reading = pad->GetCurrentReading();

        // Enviar eventos de joystick si el motor está inicializado
        if (g_base != nullptr && g_base->input != nullptr) {
            // Thumbstick izquierdo (Movimiento X/Y)
            BAEvent axisX{};
            axisX.type = BA_JOYAXISMOTION;
            axisX.jaxis.which = static_cast<uint8_t>(i);
            axisX.jaxis.axis = 0;
            axisX.jaxis.value = static_cast<int16_t>(reading.LeftThumbstickX * 32767.0);
            g_base->input->PushJoystickEvent(axisX, nullptr);

            BAEvent axisY{};
            axisY.type = BA_JOYAXISMOTION;
            axisY.jaxis.which = static_cast<uint8_t>(i);
            axisY.jaxis.axis = 1;
            axisY.jaxis.value = static_cast<int16_t>(-reading.LeftThumbstickY * 32767.0);
            g_base->input->PushJoystickEvent(axisY, nullptr);

            // Botón A
            BAEvent btnA{};
            btnA.type = ((reading.Buttons & GamepadButtons::A) == GamepadButtons::A) 
                        ? BA_JOYBUTTONDOWN : BA_JOYBUTTONUP;
            btnA.jbutton.which = static_cast<uint8_t>(i);
            btnA.jbutton.button = 0;
            g_base->input->PushJoystickEvent(btnA, nullptr);
        }
    }
}

} // namespace ballistica::xbox
