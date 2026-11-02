#include <windows.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include "xbox/xbox_logger.h"
#include "xbox/xbox_console_renderer.h"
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

    enum class AppState {
        BLACK_SCREEN_LOADING,
        RUNNING_PREFLIGHT,
        LAUNCHING_BALLISTICA,
        GAME_RUNNING,
        ERROR_HALTED
    };

    struct App : winrt::implements<App, IFrameworkViewSource, IFrameworkView> {
    private:
        bool m_windowClosed{false};
        bool m_windowVisible{true};

        AppState m_appState{AppState::BLACK_SCREEN_LOADING};
        int m_loadingFrames{0};
        std::string m_errorMessage{""};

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
        float  m_timeSec{0.0f};

        bool   m_ballisticaInited{false};

        CoreWindow m_window{nullptr};

    public:
        IFrameworkView CreateView() {
            return *this;
        }

        void Initialize(CoreApplicationView const& applicationView) {
            applicationView.Activated({ this, &App::OnActivated });
            CoreApplication::Suspending({ this, &App::OnSuspending });
            CoreApplication::Resuming({ this, &App::OnResuming });
        }

        void OnSuspending(IInspectable const&, winrt::Windows::ApplicationModel::SuspendingEventArgs const& args) {
            auto deferral = args.SuspendingOperation().GetDeferral();
            BootLog("[App] CoreApplication::Suspending received");
            deferral.Complete();
        }

        void OnResuming(IInspectable const&, IInspectable const&) {
            BootLog("[App] CoreApplication::Resuming received");
        }

        void SetWindow(CoreWindow const& window) {
            BootLog("[App] SetWindow called");
            m_window = window;
            window.PointerCursor(CoreCursor(CoreCursorType::Arrow, 0));
            window.Closed({ this, &App::OnWindowClosed });
            window.VisibilityChanged({ this, &App::OnVisibilityChanged });

            // Intercept Xbox system back navigation (Gamepad B button)
            // If unhandled, Windows UWP will suspend or terminate the app to return to Dashboard!
            try {
                auto nav = winrt::Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
                nav.BackRequested([](winrt::Windows::Foundation::IInspectable const&, winrt::Windows::UI::Core::BackRequestedEventArgs const& args) {
                    BootLog("[App] Intercepted SystemNavigationManager::BackRequested (Gamepad B / Back) - Handled to prevent app suspension");
                    args.Handled(true);
                });
            } catch (...) {
                BootLog("[App] Warning: Failed to hook SystemNavigationManager::BackRequested");
            }

            // Force true full-screen bounds without TV overscan margins
            try {
                auto view = winrt::Windows::UI::ViewManagement::ApplicationView::GetForCurrentView();
                view.SetDesiredBoundsMode(winrt::Windows::UI::ViewManagement::ApplicationViewBoundsMode::UseCoreWindow);
            } catch (...) {}
        }

        void Load(winrt::hstring const&) {
            BootLog("[App] Load called - Initializing ANGLE & display shaders");
            if (m_window) {
                InitANGLE(m_window);
                InitGLResources();
                XboxConsoleRenderer::Instance().InitGL();
            }
            m_appState = AppState::BLACK_SCREEN_LOADING;
            m_loadingFrames = 0;
            BootLog("[App] Display prepared for instant window activation");
        }

        bool CheckFile(const wchar_t* relPath, const char* desc) {
            DWORD dwAttrib = GetFileAttributesW(relPath);
            bool ok = (dwAttrib != INVALID_FILE_ATTRIBUTES && !(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
            BootLog("[Preflight] Check %s (%ls): %s", desc, relPath, ok ? "OK" : "MISSING");
            return ok;
        }

        bool CheckDir(const wchar_t* relPath, const char* desc) {
            DWORD dwAttrib = GetFileAttributesW(relPath);
            bool ok = (dwAttrib != INVALID_FILE_ATTRIBUTES && (dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
            BootLog("[Preflight] Check %s (%ls): %s", desc, relPath, ok ? "OK" : "MISSING");
            return ok;
        }

        bool RunPreflight() {
            BootLog("==================================================");
            BootLog("[Preflight] Starting BombSquad Xbox Environment Verification...");

            // 1. Python Runtime
            bool hasPythonZip = CheckFile(L"python313.zip", "Python 3.13 Standard Library Zip");
            bool hasPythonDll = CheckFile(L"python313.dll", "Python 3.13 Embedded DLL");
            bool hasPthFile   = CheckFile(L"python313._pth", "Python Search Path Configuration");

            // 2. Python Game Scripts
            bool hasPythonDir = CheckDir(L"ba_data\\python", "Ballistica Python Root");
            bool hasBaBase    = CheckDir(L"ba_data\\python\\babase", "Ballistica babase Package");
            bool hasBaClassic = CheckDir(L"ba_data\\python\\baclassic", "Ballistica baclassic Package");
            bool hasEfro      = CheckDir(L"ba_data\\python\\efro", "Ballistica efro Package");
            bool hasBaCommon  = CheckDir(L"ba_data\\python\\bacommon", "Ballistica bacommon Package");
            bool hasSitePkgs  = CheckDir(L"ba_data\\python-site-packages", "Ballistica Site Packages");

            // 3. Game Media Assets
            bool hasFontsDir  = CheckDir(L"ba_data\\fonts", "Ballistica Fonts Directory");
            bool hasFontSmall = CheckFile(L"ba_data\\fonts\\fontSmall0.fdata", "Primary Font (fontSmall0.fdata)");
            bool hasDataDir   = CheckDir(L"ba_data\\data", "Game Data Directory");
            bool hasLangData  = CheckFile(L"ba_data\\data\\langdata.json", "Language Data (langdata.json)");
            bool hasAudioDir  = CheckDir(L"ba_data\\audio", "Audio Directory");
            bool hasTextures  = CheckDir(L"ba_data\\textures", "Textures Directory");
            bool hasMeshes    = CheckDir(L"ba_data\\meshes", "3D Meshes Directory");

            // 4. Audio Libraries
            bool hasOpenAL    = CheckFile(L"OpenAL32.dll", "OpenAL Soft DLL");
            bool hasVorbis    = CheckFile(L"libvorbis.dll", "Vorbis DLL");
            bool hasVorbisF   = CheckFile(L"libvorbisfile.dll", "VorbisFile DLL");
            bool hasOgg       = CheckFile(L"ogg.dll", "Ogg DLL");

            // 5. ANGLE / Direct3D 11 Renderer Info
            const char* glVendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
            const char* glRenderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
            const char* glVersion = reinterpret_cast<const char*>(glGetString(GL_VERSION));
            BootLog("[Preflight] GL_VENDOR: %s", glVendor ? glVendor : "Unknown");
            BootLog("[Preflight] GL_RENDERER: %s", glRenderer ? glRenderer : "Unknown");
            BootLog("[Preflight] GL_VERSION: %s", glVersion ? glVersion : "Unknown");

            bool allOk = hasPythonZip && hasPythonDll && hasPthFile &&
                         hasPythonDir && hasBaBase && hasBaClassic && hasEfro && hasBaCommon && hasSitePkgs &&
                         hasFontsDir && hasFontSmall && hasDataDir && hasLangData &&
                         hasAudioDir && hasTextures && hasMeshes &&
                         hasOpenAL && hasVorbis && hasVorbisF && hasOgg;

            if (allOk) {
                BootLog("[Preflight] SUCCESS: All critical files and media assets verified!");
                BootLog("==================================================");
                return true;
            } else {
                BootLog("[Preflight] WARNING / FAILURE: Some critical files or assets are missing!");
                BootLog("==================================================");
                m_errorMessage = "Missing required game files or assets. Check boot_log.txt.";
                return false;
            }
        }

        void RenderLoadingScreen(bool isError) {
            if (m_eglDisplay == EGL_NO_DISPLAY || m_eglSurface == EGL_NO_SURFACE) return;

            m_timeSec += 0.016f;
            XboxConsoleRenderer::Instance().SetHalted(isError, m_errorMessage);
            XboxConsoleRenderer::Instance().Render(16.0f / 9.0f, m_timeSec);

            eglSwapBuffers(m_eglDisplay, m_eglSurface);
        }

        void Run() {
            CoreWindow window = CoreWindow::GetForCurrentThread();
            window.Activate();
            BootLog("[App] CoreWindow activated - Black screen now visible on TV");

            // Render first black loading frame immediately
            RenderLoadingScreen(false);

            // Main event and render loop
            while (!m_windowClosed) {
                if (m_windowVisible) {
                    window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);

                    switch (m_appState) {
                        case AppState::BLACK_SCREEN_LOADING: {
                            RenderLoadingScreen(false);
                            m_loadingFrames++;
                            // Show black loading screen for ~15 frames to let HDMI handshake settle
                            if (m_loadingFrames >= 15) {
                                m_appState = AppState::RUNNING_PREFLIGHT;
                            }
                            break;
                        }

                        case AppState::RUNNING_PREFLIGHT: {
                            RenderLoadingScreen(false);
                            bool passed = RunPreflight();
                            if (passed) {
                                m_appState = AppState::LAUNCHING_BALLISTICA;
                            } else {
                                BootLog("[App] Preflight failed. Transitioning to safe error state (app stays open).");
                                m_appState = AppState::ERROR_HALTED;
                            }
                            break;
                        }

                        case AppState::LAUNCHING_BALLISTICA: {
#if defined(BA_XBOX_BUILD)
                            try {
                                BootLog("[App] Launching ballistica::MonolithicMain...");
                                RenderLoadingScreen(false);
                                auto bounds = window.Bounds();
                                EGLint surfaceWidth = 0, surfaceHeight = 0;
                                if (m_eglDisplay != EGL_NO_DISPLAY && m_eglSurface != EGL_NO_SURFACE) {
                                    eglQuerySurface(m_eglDisplay, m_eglSurface, EGL_WIDTH, &surfaceWidth);
                                    eglQuerySurface(m_eglDisplay, m_eglSurface, EGL_HEIGHT, &surfaceHeight);
                                }
                                float w = (surfaceWidth > 0) ? static_cast<float>(surfaceWidth) : bounds.Width;
                                float h = (surfaceHeight > 0) ? static_cast<float>(surfaceHeight) : bounds.Height;
                                BootLog("[App] Passing display dimensions %.0fx%.0f to Ballistica", w, h);
                                ballistica::xbox::AppAdapterXbox::SetSharedEGL(m_eglDisplay, m_eglContext, m_eglSurface, m_eglConfig, w, h);

                                ballistica::core::CoreConfig config;
                                ballistica::MonolithicMain(config);
                                if (XboxConsoleRenderer::Instance().IsHalted()) {
                                    BootLog("[App] ballistica::MonolithicMain encountered fatal halt.");
                                    m_appState = AppState::ERROR_HALTED;
                                } else {
                                    BootLog("[App] ballistica::MonolithicMain finished successfully!");
                                    m_ballisticaInited = true;
                                    m_appState = AppState::GAME_RUNNING;
                                }
                            } catch (const std::exception& e) {
                                BootLog("[App] FATAL EXCEPTION in MonolithicMain: %s", e.what());
                                m_errorMessage = e.what();
                                m_appState = AppState::ERROR_HALTED;
                            } catch (...) {
                                BootLog("[App] FATAL UNKNOWN EXCEPTION in MonolithicMain");
                                m_errorMessage = "Unknown native exception in MonolithicMain";
                                m_appState = AppState::ERROR_HALTED;
                            }
#else
                            m_appState = AppState::GAME_RUNNING;
#endif
                            break;
                        }

                        case AppState::GAME_RUNNING: {
                            if (XboxConsoleRenderer::Instance().IsHalted()) {
                                m_appState = AppState::ERROR_HALTED;
                                RenderLoadingScreen(true);
                                break;
                            }
#if defined(BA_XBOX_BUILD)
                            if (m_ballisticaInited && ballistica::xbox::g_app_adapter_xbox) {
                                ballistica::xbox::g_app_adapter_xbox->PollXboxGamepads();
                                bool rendered = ballistica::xbox::g_app_adapter_xbox->DoFrame();
                                if (!rendered && !ballistica::xbox::g_app_adapter_xbox->HasRenderedGameFrame()) {
                                    // Game is still booting Python/audio/assets; keep live console animated!
                                    RenderLoadingScreen(false);
                                }
                            } else {
                                RenderLoadingScreen(false);
                            }
#else
                            UpdateAndRender();
#endif
                            break;
                        }

                        case AppState::ERROR_HALTED: {
                            // Render error indicator; NEVER exit or close the app!
                            RenderLoadingScreen(true);
                            break;
                        }
                    }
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

            PropertySet surfaceProps;
            surfaceProps.Insert(winrt::hstring(EGLNativeWindowTypeProperty), window);

            // Configure native 4K UHD surface (3840x2160) for Xbox Series X
            try {
                winrt::Windows::Foundation::Size renderSize{ 3840.0f, 2160.0f };
                surfaceProps.Insert(winrt::hstring(L"EGLRenderSurfaceSizeProperty"), winrt::box_value(renderSize));
                BootLog("[App] Configured ANGLE for native 4K UHD (3840x2160)");
            } catch (...) {
                BootLog("[App] Warning: Failed to set 4K render surface size property, falling back to window bounds");
            }

            m_eglSurface = eglCreateWindowSurface(m_eglDisplay, m_eglConfig, reinterpret_cast<EGLNativeWindowType>(winrt::get_abi(surfaceProps)), nullptr);
            if (m_eglSurface == EGL_NO_SURFACE) return;

            eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);

            // Default swap interval to 0 to unlock high refresh rates (120+ FPS)
            eglSwapInterval(m_eglDisplay, 0);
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
