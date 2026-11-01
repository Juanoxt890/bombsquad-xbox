#include <windows.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Core.h>
#include "xbox/xbox_logger.h"
#include <winrt/Windows.Gaming.Input.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <cmath>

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

#if defined(BA_XBOX_BUILD)
#include "xbox/app_adapter_xbox.h"
#include "ballistica/shared/ballistica.h"
#include "ballistica/core/support/core_config.h"
#endif

using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::ApplicationModel::Activation;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::Gaming::Input;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Foundation::Collections;

namespace BombSquad {

    struct App : winrt::implements<App, IFrameworkViewSource, IFrameworkView> {
    private:
        bool m_windowClosed{false};
        bool m_windowVisible{true};

        EGLDisplay m_eglDisplay{EGL_NO_DISPLAY};
        EGLContext m_eglContext{EGL_NO_CONTEXT};
        EGLSurface m_eglSurface{EGL_NO_SURFACE};
        EGLConfig  m_eglConfig{nullptr};

        GLuint m_program{0};
        GLint  m_posAttrib{-1};
        GLint  m_colAttrib{-1};
        GLint  m_angleUniform{-1};
        GLint  m_offsetUniform{-1};
        GLint  m_aspectUniform{-1};

        GLuint m_vbo{0};
        float  m_angle{0.0f};
        float  m_posX{0.0f};
        float  m_posY{0.0f};
        float  m_colorCycle{0.0f};

        bool   m_ballisticaInited{false};

        CoreWindow m_window{nullptr};

    public:
        IFrameworkView CreateView() {
            return *this;
        }

        void Initialize(CoreApplicationView const& applicationView) {
            applicationView.Activated({ this, &App::OnActivated });
        }

        void SetWindow(CoreWindow const& window) {
            BootLog("[App] SetWindow called");
            m_window = window;
            window.PointerCursor(CoreCursor(CoreCursorType::Arrow, 0));
            window.Closed({ this, &App::OnWindowClosed });
            window.VisibilityChanged({ this, &App::OnVisibilityChanged });
        }

        void Load(winrt::hstring const&) {
            BootLog("[App] Load called");
#if defined(BA_XBOX_BUILD)
            try {
                BootLog("[App] Starting ballistica::MonolithicMain...");
                ballistica::core::CoreConfig config;
                ballistica::MonolithicMain(config);
                BootLog("[App] ballistica::MonolithicMain completed successfully!");
                m_ballisticaInited = true;
            } catch (const std::exception& e) {
                BootLog("[App] FATAL EXCEPTION in MonolithicMain: %s", e.what());
                m_ballisticaInited = false;
            } catch (...) {
                BootLog("[App] FATAL UNKNOWN EXCEPTION in MonolithicMain");
                m_ballisticaInited = false;
            }
#endif
            if (!m_ballisticaInited && m_window) {
                BootLog("[App] Fallback: initializing ANGLE directly");
                InitANGLE(m_window);
                InitGLResources();
            }
        }

        void Run() {
            CoreWindow window = CoreWindow::GetForCurrentThread();
            window.Activate();

            // Continuous render & event processing loop for Xbox Series S/X
            while (!m_windowClosed) {
                if (m_windowVisible) {
                    window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);

#if defined(BA_XBOX_BUILD)
                    if (m_ballisticaInited && ballistica::xbox::g_app_adapter_xbox) {
                        ballistica::xbox::g_app_adapter_xbox->PollXboxGamepads();
                        ballistica::xbox::g_app_adapter_xbox->DoFrame();
                    } else {
                        UpdateAndRender();
                    }
#else
                    UpdateAndRender();
#endif
                } else {
                    window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending);
                }
            }

            CleanupGL();
        }

        void Uninitialize() {}

    private:
        void OnActivated(CoreApplicationView const&, IActivatedEventArgs const&) {
            CoreWindow::GetForCurrentThread().Activate();
        }

        void OnWindowClosed(CoreWindow const&, CoreWindowEventArgs const&) {
            m_windowClosed = true;
        }

        void OnVisibilityChanged(CoreWindow const&, VisibilityChangedEventArgs const& args) {
            m_windowVisible = args.Visible();
        }

        void InitANGLE(CoreWindow const& window) {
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

            PropertySet surfaceProps;
            surfaceProps.Insert(winrt::hstring(EGLNativeWindowTypeProperty), window);

            m_eglSurface = eglCreateWindowSurface(m_eglDisplay, m_eglConfig, reinterpret_cast<EGLNativeWindowType>(winrt::get_abi(surfaceProps)), nullptr);
            if (m_eglSurface == EGL_NO_SURFACE) return;

            eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);
        }

        void InitGLResources() {
            const char* vsSource = 
                "attribute vec2 aPosition;\n"
                "attribute vec3 aColor;\n"
                "uniform float uAngle;\n"
                "uniform vec2 uOffset;\n"
                "uniform float uAspect;\n"
                "varying vec3 vColor;\n"
                "void main() {\n"
                "    float c = cos(uAngle);\n"
                "    float s = sin(uAngle);\n"
                "    vec2 rotated = vec2(aPosition.x * c - aPosition.y * s, aPosition.x * s + aPosition.y * c);\n"
                "    gl_Position = vec4((rotated.x + uOffset.x) / uAspect, rotated.y + uOffset.y, 0.0, 1.0);\n"
                "    vColor = aColor;\n"
                "}\n";

            const char* fsSource = 
                "precision mediump float;\n"
                "varying vec3 vColor;\n"
                "void main() {\n"
                "    gl_FragColor = vec4(vColor, 1.0);\n"
                "}\n";

            GLuint vs = glCreateShader(GL_VERTEX_SHADER);
            glShaderSource(vs, 1, &vsSource, nullptr);
            glCompileShader(vs);

            GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
            glShaderSource(fs, 1, &fsSource, nullptr);
            glCompileShader(fs);

            m_program = glCreateProgram();
            glAttachShader(m_program, vs);
            glAttachShader(m_program, fs);
            glLinkProgram(m_program);

            glDeleteShader(vs);
            glDeleteShader(fs);

            m_posAttrib = glGetAttribLocation(m_program, "aPosition");
            m_colAttrib = glGetAttribLocation(m_program, "aColor");
            m_angleUniform = glGetUniformLocation(m_program, "uAngle");
            m_offsetUniform = glGetUniformLocation(m_program, "uOffset");
            m_aspectUniform = glGetUniformLocation(m_program, "uAspect");

            const int SEGMENTS = 24;
            const float RADIUS = 0.35f;
            float vertices[(SEGMENTS + 2) * 5];

            vertices[0] = 0.0f; vertices[1] = 0.0f;
            vertices[2] = 0.15f; vertices[3] = 0.15f; vertices[4] = 0.15f;

            for (int i = 0; i <= SEGMENTS; i++) {
                float theta = (2.0f * 3.14159265f * static_cast<float>(i)) / static_cast<float>(SEGMENTS);
                int idx = (i + 1) * 5;
                vertices[idx + 0] = RADIUS * cos(theta);
                vertices[idx + 1] = RADIUS * sin(theta);
                vertices[idx + 2] = 0.85f;
                vertices[idx + 3] = 0.25f;
                vertices[idx + 4] = 0.15f;
            }

            glGenBuffers(1, &m_vbo);
            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        }

        void PollXboxGamepad(float& moveX, float& moveY, float& speedMult) {
            auto gamepads = Gamepad::Gamepads();
            if (gamepads.Size() > 0) {
                Gamepad pad = gamepads.GetAt(0);
                GamepadReading reading = pad.GetCurrentReading();

                if (std::abs(reading.LeftThumbstickX) > 0.15) {
                    moveX = static_cast<float>(reading.LeftThumbstickX);
                }
                if (std::abs(reading.LeftThumbstickY) > 0.15) {
                    moveY = static_cast<float>(reading.LeftThumbstickY);
                }

                if ((reading.Buttons & GamepadButtons::A) == GamepadButtons::A) {
                    speedMult = 3.0f;
                }
            }
        }

        void UpdateAndRender() {
            if (m_eglDisplay == EGL_NO_DISPLAY || m_eglSurface == EGL_NO_SURFACE) return;

            float moveX = 0.0f;
            float moveY = 0.0f;
            float speedMult = 1.0f;
            PollXboxGamepad(moveX, moveY, speedMult);

            m_posX += moveX * 0.015f * speedMult;
            m_posY += moveY * 0.015f * speedMult;

            if (m_posX > 1.2f) m_posX = 1.2f;
            if (m_posX < -1.2f) m_posX = -1.2f;
            if (m_posY > 0.8f) m_posY = 0.8f;
            if (m_posY < -0.8f) m_posY = -0.8f;

            m_angle += 0.035f * speedMult;
            m_colorCycle += 0.02f;

            float r = 0.08f + 0.04f * sin(m_colorCycle);
            float g = 0.11f + 0.04f * cos(m_colorCycle * 0.7f);
            float b = 0.14f + 0.05f * sin(m_colorCycle * 1.3f);

            glClearColor(r, g, b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glUseProgram(m_program);

            glUniform1f(m_angleUniform, m_angle);
            glUniform2f(m_offsetUniform, m_posX, m_posY);
            glUniform1f(m_aspectUniform, 16.0f / 9.0f);

            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glEnableVertexAttribArray(m_posAttrib);
            glVertexAttribPointer(m_posAttrib, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);

            glEnableVertexAttribArray(m_colAttrib);
            glVertexAttribPointer(m_colAttrib, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));

            glDrawArrays(GL_TRIANGLE_FAN, 0, 26);

            glDisableVertexAttribArray(m_posAttrib);
            glDisableVertexAttribArray(m_colAttrib);

            eglSwapBuffers(m_eglDisplay, m_eglSurface);
        }

        void CleanupGL() {
            if (m_vbo != 0) {
                glDeleteBuffers(1, &m_vbo);
                m_vbo = 0;
            }
            if (m_program != 0) {
                glDeleteProgram(m_program);
                m_program = 0;
            }
            if (m_eglDisplay != EGL_NO_DISPLAY) {
                eglMakeCurrent(m_eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                if (m_eglSurface != EGL_NO_SURFACE) {
                    eglDestroySurface(m_eglDisplay, m_eglSurface);
                    m_eglSurface = EGL_NO_SURFACE;
                }
                if (m_eglContext != EGL_NO_CONTEXT) {
                    eglDestroyContext(m_eglDisplay, m_eglContext);
                    m_eglContext = EGL_NO_CONTEXT;
                }
                eglTerminate(m_eglDisplay);
                m_eglDisplay = EGL_NO_DISPLAY;
            }
        }
    };

} // namespace BombSquad

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    InitXboxLogger();
    BootLog("[Main] wWinMain entered");
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    try {
        auto packagePath = winrt::Windows::ApplicationModel::Package::Current().InstalledLocation().Path();
        BootLog("[Main] Package installed path: %ls", packagePath.c_str());
        SetCurrentDirectoryW(packagePath.c_str());
        BootLog("[Main] SetCurrentDirectoryW succeeded");
    } catch (...) {
        BootLog("[Main] Failed to get InstalledLocation or set CWD");
    }
    BootLog("[Main] Calling CoreApplication::Run...");
    CoreApplication::Run(winrt::make<BombSquad::App>());
    BootLog("[Main] CoreApplication::Run returned");
    CloseXboxLogger();
    return 0;
}

int __stdcall WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR, int nCmdShow) {
    return wWinMain(hInst, hPrev, nullptr, nCmdShow);
}
