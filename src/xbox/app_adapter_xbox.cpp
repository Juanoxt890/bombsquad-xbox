#include "app_adapter_xbox.h"

#include <cmath>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include "ballistica/shared/foundation/event_loop.h"
#include "ballistica/core/core.h"
#include "ballistica/core/platform/support/min_sdl.h"
#include "ballistica/base/base.h"
#include "ballistica/base/logic/logic.h"
#include "ballistica/base/input/input.h"
#include "ballistica/base/input/device/joystick_input.h"
#include "ballistica/base/graphics/graphics.h"
#include "ballistica/base/graphics/graphics_server.h"
#include "ballistica/base/graphics/support/graphics_settings.h"
#include "ballistica/base/graphics/support/graphics_client_context.h"
#include "ballistica/base/graphics/gl/renderer_gl.h"
#include "xbox_logger.h"

namespace ballistica::xbox {

AppAdapterXbox* g_app_adapter_xbox = nullptr;

static EGLDisplay s_sharedEglDisplay = EGL_NO_DISPLAY;
static EGLContext s_sharedEglContext = EGL_NO_CONTEXT;
static EGLSurface s_sharedEglSurface = EGL_NO_SURFACE;
static EGLConfig  s_sharedEglConfig  = nullptr;
static float      s_sharedWidth      = 1920.0f;
static float      s_sharedHeight     = 1080.0f;

void AppAdapterXbox::SetSharedEGL(EGLDisplay display, EGLContext context, EGLSurface surface, EGLConfig config, float width, float height) {
    s_sharedEglDisplay = display;
    s_sharedEglContext = context;
    s_sharedEglSurface = surface;
    s_sharedEglConfig = config;
    s_sharedWidth = width;
    s_sharedHeight = height;
    if (g_app_adapter_xbox) {
        g_app_adapter_xbox->AdoptEGL(display, context, surface, config, width, height);
    }
}

void AppAdapterXbox::AdoptEGL(EGLDisplay display, EGLContext context, EGLSurface surface, EGLConfig config, float width, float height) {
    m_eglDisplay = display;
    m_eglContext = context;
    m_eglSurface = surface;
    m_eglConfig = config;
    m_width = width;
    m_height = height;
    m_ownsEgl = false;
    eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);
}

AppAdapterXbox::AppAdapterXbox()
    : m_eglDisplay(EGL_NO_DISPLAY),
      m_eglContext(EGL_NO_CONTEXT),
      m_eglSurface(EGL_NO_SURFACE),
      m_eglConfig(nullptr),
      m_width(1920.0f),
      m_height(1080.0f),
      m_ownsEgl(true) {
    g_app_adapter_xbox = this;

    if (s_sharedEglSurface != EGL_NO_SURFACE) {
        AdoptEGL(s_sharedEglDisplay, s_sharedEglContext, s_sharedEglSurface, s_sharedEglConfig, s_sharedWidth, s_sharedHeight);
    }

    try {
        auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (window) {
            m_dispatcher = window.Dispatcher();
        }
    } catch (...) {}
}

AppAdapterXbox::~AppAdapterXbox() {
    if (m_ownsEgl && m_eglDisplay != EGL_NO_DISPLAY) {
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

    const EGLint contextAttributes3[] = {
        EGL_CONTEXT_CLIENT_VERSION, 3,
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

    m_eglContext = eglCreateContext(m_eglDisplay, m_eglConfig, EGL_NO_CONTEXT, contextAttributes3);
    if (m_eglContext == EGL_NO_CONTEXT) {
        const EGLint contextAttributes2[] = {
            EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL_NONE
        };
        m_eglContext = eglCreateContext(m_eglDisplay, m_eglConfig, EGL_NO_CONTEXT, contextAttributes2);
    }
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

    // Inform logic thread of initial screen resolution
    if (base::g_base && base::g_base->logic && base::g_base->logic->event_loop()) {
        float w = (m_width > 0.0f) ? m_width : 1920.0f;
        float h = (m_height > 0.0f) ? m_height : 1080.0f;
        BootLog("[AppAdapterXbox] Dispatching initial screen resolution %.0fx%.0f to LogicThread", w, h);
        base::g_base->logic->event_loop()->PushCall([w, h] {
            if (base::g_base && base::g_base->graphics) {
                base::g_base->graphics->SetScreenResolution(w, h);
            }
        });
    }
}

void AppAdapterXbox::SwapBuffers() {
    if (m_eglDisplay != EGL_NO_DISPLAY && m_eglSurface != EGL_NO_SURFACE) {
        eglSwapBuffers(m_eglDisplay, m_eglSurface);
    }
}

void AppAdapterXbox::ProcessPendingCalls() {
    std::vector<Runnable*> gcalls;
    {
        std::lock_guard<std::mutex> lock(m_graphicsCallsMutex);
        if (!m_graphicsCalls.empty()) {
            gcalls.swap(m_graphicsCalls);
        }
    }
    for (auto* call : gcalls) {
        call->RunAndLogErrors();
        delete call;
    }

    std::vector<Runnable*> mcalls;
    {
        std::lock_guard<std::mutex> lock(m_mainCallsMutex);
        if (!m_mainCalls.empty()) {
            mcalls.swap(m_mainCalls);
        }
    }
    for (auto* call : mcalls) {
        call->RunAndLogErrors();
        delete call;
    }
}

static int s_renderedFrames = 0;

bool AppAdapterXbox::HasRenderedGameFrame() const {
    return s_renderedFrames > 0;
}

auto AppAdapterXbox::DoFrame() -> bool {
    if (!IsInitialized()) return false;

    // Process any pending graphics context calls (e.g. ApplySettings) before rendering
    ProcessPendingCalls();

    try {
        if (base::g_base && base::g_base->graphics_server) {
            auto* gs = base::g_base->graphics_server;
            if (gs->renderer_loaded()) {
                static int s_pollCount = 0;
                if (++s_pollCount % 180 == 1) {
                    BootLog("[AppAdapterXbox] DoFrame #%d: hold=%d, frames=%d",
                            s_pollCount, gs->render_hold(), s_renderedFrames);
                }
                if (gs->TryRender()) {
                    SwapBuffers();
                    if (s_renderedFrames++ == 0) {
                        BootLog("[AppAdapterXbox] First native 3D game frame rendered on Xbox display! Resolution: %.0fx%.0f", m_width, m_height);
                    }
                    return true;
                }
            }
        }
    } catch (const std::exception& e) {
        BootLog("[DoFrame] Exception: %s", e.what());
    } catch (...) {
        BootLog("[DoFrame] Unknown exception");
    }
    return false;
}

void AppAdapterXbox::OnScreenSizeChange() {
    if (m_eglDisplay != EGL_NO_DISPLAY && m_eglSurface != EGL_NO_SURFACE) {
        EGLint sw = 0, sh = 0;
        eglQuerySurface(m_eglDisplay, m_eglSurface, EGL_WIDTH, &sw);
        eglQuerySurface(m_eglDisplay, m_eglSurface, EGL_HEIGHT, &sh);
        if (sw > 0 && sh > 0) {
            m_width = static_cast<float>(sw);
            m_height = static_cast<float>(sh);
        }
    }

    if (base::g_base && base::g_base->logic && base::g_base->logic->event_loop()) {
        float w = (m_width > 0.0f) ? m_width : 3840.0f;
        float h = (m_height > 0.0f) ? m_height : 2160.0f;
        base::g_base->logic->event_loop()->PushCall([w, h] {
            if (base::g_base && base::g_base->graphics) {
                base::g_base->graphics->SetScreenResolution(w, h);
            }
        });
    }
}

auto AppAdapterXbox::GetGraphicsSettings() -> base::GraphicsSettings* {
    // Base constructor automatically fills resolution (pixel width/height)
    // and resolution_virtual (virtual 1280x720 base units) correctly!
    auto* s = new GraphicsSettingsXbox();
    if (base::g_base && base::g_base->graphics) {
        try {
            s->vsync = base::g_base->graphics->VSyncFromAppConfig();
        } catch (...) {
            s->vsync = base::VSyncRequest::kNever;
        }
    }
    return s;
}

void AppAdapterXbox::PollXboxGamepads() {
    if (!base::g_base || !base::g_base->input) return;

    try {
        using namespace winrt::Windows::Gaming::Input;
        auto gamepads = Gamepad::Gamepads();

        for (uint32_t i = 0; i < gamepads.Size(); ++i) {
            auto pad = gamepads.GetAt(i);
            uint64_t padId = reinterpret_cast<uint64_t>(winrt::get_abi(pad));
            auto& state = m_gamepads[padId];

            if (!state.joystick) {
                BootLog("[AppAdapterXbox] Creating JoystickInput for Xbox controller #%u", i);
                state.joystick = Object::NewDeferred<base::JoystickInput>(-1, "XInput Controller", true, false);
                base::g_base->input->PushAddInputDeviceCall(state.joystick, true);
            }

            auto reading = pad.GetCurrentReading();

            // 1. Process Buttons (changes)
            uint32_t curButtons = static_cast<uint32_t>(reading.Buttons);
            uint32_t prevButtons = state.buttons;
            uint32_t changedButtons = curButtons ^ prevButtons;

            if (changedButtons != 0) {
                // Button mapping matching Ballistica standard & XInput:
                // 0: A (Jump), 1: B (Bomb / Cancel), 2: X (Punch), 3: Y (Pickup)
                // 4: LeftShoulder, 5: RightShoulder, 6: View/Back, 7: Menu/Start
                struct ButtonMap {
                    GamepadButtons bit;
                    int sdlBtn;
                };
                static const ButtonMap maps[] = {
                    { GamepadButtons::A, 0 },
                    { GamepadButtons::B, 1 },
                    { GamepadButtons::X, 2 },
                    { GamepadButtons::Y, 3 },
                    { GamepadButtons::LeftShoulder, 4 },
                    { GamepadButtons::RightShoulder, 5 },
                    { GamepadButtons::View, 6 },
                    { GamepadButtons::Menu, 7 },
                    { GamepadButtons::LeftThumbstick, 8 },
                    { GamepadButtons::RightThumbstick, 9 },
                    { GamepadButtons::DPadUp, 10 },
                    { GamepadButtons::DPadDown, 11 },
                    { GamepadButtons::DPadLeft, 12 },
                    { GamepadButtons::DPadRight, 13 },
                };

                for (const auto& m : maps) {
                    uint32_t bitVal = static_cast<uint32_t>(m.bit);
                    if (changedButtons & bitVal) {
                        bool isDown = (curButtons & bitVal) != 0;
                        SDL_Event e{};
                        e.type = isDown ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
                        e.jbutton.button = static_cast<uint8_t>(m.sdlBtn);
                        base::g_base->input->PushJoystickEvent(e, state.joystick);
                    }
                }
                state.buttons = curButtons;
            }

            // 2. Process Thumbsticks (Analog axes)
            // Left Stick: Axis 0 (X), Axis 1 (Y - inverted in SDL: positive down)
            const double deadZone = 0.15;
            double lx = (std::abs(reading.LeftThumbstickX) > deadZone) ? reading.LeftThumbstickX : 0.0;
            double ly = (std::abs(reading.LeftThumbstickY) > deadZone) ? -reading.LeftThumbstickY : 0.0;

            int16_t curLX = static_cast<int16_t>(lx * 32767.0);
            int16_t curLY = static_cast<int16_t>(ly * 32767.0);

            if (std::abs(curLX - state.thumbLX) > 200) {
                SDL_Event e{};
                e.type = SDL_JOYAXISMOTION;
                e.jaxis.axis = 0;
                e.jaxis.value = curLX;
                base::g_base->input->PushJoystickEvent(e, state.joystick);
                state.thumbLX = curLX;
            }
            if (std::abs(curLY - state.thumbLY) > 200) {
                SDL_Event e{};
                e.type = SDL_JOYAXISMOTION;
                e.jaxis.axis = 1;
                e.jaxis.value = curLY;
                base::g_base->input->PushJoystickEvent(e, state.joystick);
                state.thumbLY = curLY;
            }

            // Triggers: Left Trigger (Axis 4), Right Trigger (Axis 5)
            int16_t curTL = static_cast<int16_t>(reading.LeftTrigger * 32767.0);
            int16_t curTR = static_cast<int16_t>(reading.RightTrigger * 32767.0);

            if (std::abs(curTL - state.triggerL) > 300) {
                SDL_Event e{};
                e.type = SDL_JOYAXISMOTION;
                e.jaxis.axis = 4;
                e.jaxis.value = curTL;
                base::g_base->input->PushJoystickEvent(e, state.joystick);
                state.triggerL = curTL;
            }
            if (std::abs(curTR - state.triggerR) > 300) {
                SDL_Event e{};
                e.type = SDL_JOYAXISMOTION;
                e.jaxis.axis = 5;
                e.jaxis.value = curTR;
                base::g_base->input->PushJoystickEvent(e, state.joystick);
                state.triggerR = curTR;
            }
        }
    } catch (...) {}
}

void AppAdapterXbox::ApplyGraphicsSettings(const base::GraphicsSettings* settings) {
    try {
        auto* gs = base::g_base ? base::g_base->graphics_server : nullptr;
        if (!gs) return;

        if (gs->renderer() && gs->renderer_loaded()) {
            BootLog("[AppAdapterXbox] Unloading previous RendererGL");
            gs->UnloadRenderer();
        }
        if (!gs->renderer()) {
            BootLog("[AppAdapterXbox] Creating RendererGL for Xbox Series ANGLE display");
            gs->set_renderer(new base::RendererGL());
        }

        if (settings) {
            gs->set_graphics_quality_requested(settings->graphics_quality);
            gs->set_texture_quality_requested(settings->texture_quality);
            if (m_eglDisplay != EGL_NO_DISPLAY) {
                auto* xsettings = static_cast<const GraphicsSettingsXbox*>(settings);
                bool vsyncOn = xsettings ? (xsettings->vsync == base::VSyncRequest::kAlways) : false;
                if (!vsyncOn) {
                    BootLog("[AppAdapterXbox] VSync disabled (eglSwapInterval 0) - Unlocked 120+ FPS");
                    eglSwapInterval(m_eglDisplay, 0);
                } else {
                    BootLog("[AppAdapterXbox] VSync enabled (eglSwapInterval 1)");
                    eglSwapInterval(m_eglDisplay, 1);
                }
            }
        }

        BootLog("[AppAdapterXbox] Loading RendererGL shaders & buffers (ES 3.0)...");
        gs->LoadRenderer();
        if (gs->renderer()) {
            gs->renderer()->OnScreenSizeChange();
        }
        BootLog("[AppAdapterXbox] RendererGL loaded successfully! Ready to render.");
    } catch (const std::exception& e) {
        BootLog("[AppAdapterXbox] FATAL EXCEPTION in ApplyGraphicsSettings: %s", e.what());
    } catch (...) {
        BootLog("[AppAdapterXbox] FATAL UNKNOWN EXCEPTION in ApplyGraphicsSettings");
    }
}

auto AppAdapterXbox::GetGraphicsClientContext() -> base::GraphicsClientContext* {
    BootLog("[AppAdapterXbox] Providing GraphicsClientContext to Ballistica");
    return new base::GraphicsClientContext();
}

void AppAdapterXbox::DoPushGraphicsContextRunnable(Runnable* runnable) {
    if (!runnable) return;
    if (core::g_core && core::g_core->InMainThread()) {
        runnable->RunAndLogErrors();
        delete runnable;
        return;
    }
    std::lock_guard<std::mutex> lock(m_graphicsCallsMutex);
    m_graphicsCalls.push_back(runnable);
}

void AppAdapterXbox::DoPushMainThreadRunnable(Runnable* runnable) {
    if (!runnable) return;
    if (core::g_core && core::g_core->InMainThread()) {
        runnable->RunAndLogErrors();
        delete runnable;
        return;
    }
    if (m_dispatcher) {
        try {
            m_dispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal, [runnable]() {
                runnable->RunAndLogErrors();
                delete runnable;
            });
            return;
        } catch (...) {}
    }
    std::lock_guard<std::mutex> lock(m_mainCallsMutex);
    m_mainCalls.push_back(runnable);
}

void AppAdapterXbox::DoBackQuit() {
    // In Xbox UWP, pressing back at root menu should never crash the app
    BootLog("[AppAdapterXbox] DoBackQuit received at root menu - ignoring gracefully");
}

void AppAdapterXbox::DoSoftQuit() {
    BootLog("[AppAdapterXbox] DoSoftQuit received - exiting app gracefully");
    try {
        winrt::Windows::ApplicationModel::Core::CoreApplication::Exit();
    } catch (...) {}
}

void AppAdapterXbox::TerminateApp() {
    BootLog("[AppAdapterXbox] TerminateApp received - exiting app gracefully");
    try {
        winrt::Windows::ApplicationModel::Core::CoreApplication::Exit();
    } catch (...) {}
}

} // namespace ballistica::xbox
