#include <windows.h>
#include <wrl.h>
#include <wrl/client.h>
#include <windows.applicationmodel.core.h>
#include <windows.applicationmodel.activation.h>
#include <windows.ui.core.h>
#include <windows.gaming.input.h>
#include <cmath>

#define GL_GLEXT_PROTOTYPES 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <angle_windowsstore.h>

using namespace Windows::ApplicationModel::Core;
using namespace Windows::ApplicationModel::Activation;
using namespace Windows::UI::Core;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::Gaming::Input;
using namespace Microsoft::WRL;

namespace BombSquad {
    ref class App sealed : public IFrameworkView {
    private:
        bool m_windowClosed;
        bool m_windowVisible;

        EGLDisplay m_eglDisplay;
        EGLContext m_eglContext;
        EGLSurface m_eglSurface;
        EGLConfig  m_eglConfig;

        GLuint m_program;
        GLint  m_posAttrib;
        GLint  m_colAttrib;
        GLint  m_angleUniform;
        GLint  m_offsetUniform;
        GLint  m_aspectUniform;

        GLuint m_vbo;
        float  m_angle;
        float  m_posX;
        float  m_posY;
        float  m_colorCycle;

    public:
        App() : 
            m_windowClosed(false), 
            m_windowVisible(true),
            m_eglDisplay(EGL_NO_DISPLAY),
            m_eglContext(EGL_NO_CONTEXT),
            m_eglSurface(EGL_NO_SURFACE),
            m_eglConfig(nullptr),
            m_program(0),
            m_vbo(0),
            m_angle(0.0f),
            m_posX(0.0f),
            m_posY(0.0f),
            m_colorCycle(0.0f)
        {}

        virtual void Initialize(CoreApplicationView^ applicationView) {
            applicationView->Activated += ref new TypedEventHandler<CoreApplicationView^, IActivatedEventArgs^>(this, &App::OnActivated);
        }

        virtual void SetWindow(CoreWindow^ window) {
            window->PointerCursor = ref new CoreCursor(CoreCursorType::Arrow, 0);
            window->Closed += ref new TypedEventHandler<CoreWindow^, CoreWindowEventArgs^>(this, &App::OnWindowClosed);
            window->VisibilityChanged += ref new TypedEventHandler<CoreWindow^, VisibilityChangedEventArgs^>(this, &App::OnVisibilityChanged);

            InitANGLE(window);
            InitGLResources();
        }

        virtual void Load(Platform::String^ entryPoint) {}

        virtual void Run() {
            CoreWindow^ window = CoreWindow::GetForCurrentThread();
            window->Activate();

            // Ciclo continuo de renderizado ANGLE / OpenGL ES en Xbox Series S/X
            while (!m_windowClosed) {
                if (m_windowVisible) {
                    window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
                    UpdateAndRender();
                } else {
                    window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending);
                }
            }

            CleanupGL();
        }

        virtual void Uninitialize() {}

    private:
        void OnActivated(CoreApplicationView^ applicationView, IActivatedEventArgs^ args) {
            CoreWindow::GetForCurrentThread()->Activate();
        }

        void OnWindowClosed(CoreWindow^ sender, CoreWindowEventArgs^ args) {
            m_windowClosed = true;
        }

        void OnVisibilityChanged(CoreWindow^ sender, VisibilityChangedEventArgs^ args) {
            m_windowVisible = args->Visible;
        }

        void InitANGLE(CoreWindow^ window) {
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

            // Asociar CoreWindow al PropertySet de ANGLE
            auto surfaceProps = ref new PropertySet();
            surfaceProps->Insert(ref new Platform::String(EGLNativeWindowTypeProperty), window);

            m_eglSurface = eglCreateWindowSurface(m_eglDisplay, m_eglConfig, reinterpret_cast<IInspectable*>(surfaceProps), nullptr);
            if (m_eglSurface == EGL_NO_SURFACE) return;

            eglMakeCurrent(m_eglDisplay, m_eglSurface, m_eglSurface, m_eglContext);
        }

        GLuint CompileShader(GLenum type, const char* source) {
            GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            return shader;
        }

        void InitGLResources() {
            if (m_eglDisplay == EGL_NO_DISPLAY || m_eglContext == EGL_NO_CONTEXT) return;

            const char* vertexShaderSource = 
                "attribute vec2 a_pos;\n"
                "attribute vec3 a_color;\n"
                "varying vec3 v_color;\n"
                "uniform vec2 u_offset;\n"
                "uniform float u_angle;\n"
                "uniform float u_aspect;\n"
                "void main() {\n"
                "    float c = cos(u_angle);\n"
                "    float s = sin(u_angle);\n"
                "    vec2 rotated = vec2(a_pos.x * c - a_pos.y * s, a_pos.x * s + a_pos.y * c);\n"
                "    vec2 p = rotated + u_offset;\n"
                "    p.x /= u_aspect;\n"
                "    gl_Position = vec4(p, 0.0, 1.0);\n"
                "    v_color = a_color;\n"
                "}\n";

            const char* fragmentShaderSource = 
                "precision mediump float;\n"
                "varying vec3 v_color;\n"
                "void main() {\n"
                "    gl_FragColor = vec4(v_color, 1.0);\n"
                "}\n";

            GLuint vs = CompileShader(GL_VERTEX_SHADER, vertexShaderSource);
            GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

            m_program = glCreateProgram();
            glAttachShader(m_program, vs);
            glAttachShader(m_program, fs);
            glLinkProgram(m_program);

            glDeleteShader(vs);
            glDeleteShader(fs);

            m_posAttrib     = glGetAttribLocation(m_program, "a_pos");
            m_colAttrib     = glGetAttribLocation(m_program, "a_color");
            m_angleUniform  = glGetUniformLocation(m_program, "u_angle");
            m_offsetUniform = glGetUniformLocation(m_program, "u_offset");
            m_aspectUniform = glGetUniformLocation(m_program, "u_aspect");

            // Geometría: Bomba estilizada con mecha (2 estrellas / hexágono + chispa)
            // Cada vértice: X, Y, R, G, B
            const float vertices[] = {
                // Triángulo superior 1 (Cuerpo Bomba - Naranja BombSquad)
                0.0f,  0.45f,   1.0f, 0.45f, 0.0f,
               -0.35f, 0.0f,    0.9f, 0.2f,  0.0f,
                0.35f, 0.0f,    1.0f, 0.6f,  0.1f,

                // Triángulo inferior 1 (Cuerpo Bomba)
                0.0f, -0.45f,   0.8f, 0.15f, 0.0f,
                0.35f, 0.0f,    1.0f, 0.6f,  0.1f,
               -0.35f, 0.0f,    0.9f, 0.2f,  0.0f,

                // Triángulo horizontal 1 (Alas estilizadas)
               -0.45f,  0.25f,  1.0f, 0.8f,  0.0f,
                0.45f,  0.25f,  1.0f, 0.8f,  0.0f,
                0.0f,  -0.25f,  0.7f, 0.1f,  0.0f,

                // Mecha con Chispa superior
                0.0f,   0.45f,  0.6f, 0.4f,  0.2f,
               -0.08f,  0.65f,  1.0f, 1.0f,  0.2f,
                0.08f,  0.65f,  1.0f, 0.2f,  0.0f,

                0.0f,   0.72f,  1.0f, 1.0f,  1.0f,
               -0.08f,  0.65f,  1.0f, 1.0f,  0.2f,
                0.08f,  0.65f,  1.0f, 0.2f,  0.0f
            };

            glGenBuffers(1, &m_vbo);
            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        }

        void UpdateAndRender() {
            if (m_eglDisplay == EGL_NO_DISPLAY || m_eglSurface == EGL_NO_SURFACE) return;

            CoreWindow^ window = CoreWindow::GetForCurrentThread();
            float width = static_cast<float>(window->Bounds.Width);
            float height = static_cast<float>(window->Bounds.Height);
            if (height <= 0.0f) height = 1.0f;
            float aspect = width / height;

            // 1. Control con Gamepad Xbox (si el usuario mueve la palanca o presiona botones)
            float speed = 0.025f;
            if (Gamepad::Gamepads->Size > 0) {
                Gamepad^ pad = Gamepad::Gamepads->GetAt(0);
                GamepadReading reading = pad->GetCurrentReading();

                // Palanca izquierda mueve la bomba
                if (std::abs(reading.LeftThumbstickX) > 0.15) {
                    m_posX += static_cast<float>(reading.LeftThumbstickX) * 0.02f;
                }
                if (std::abs(reading.LeftThumbstickY) > 0.15) {
                    m_posY += static_cast<float>(reading.LeftThumbstickY) * 0.02f;
                }

                // Botón A o B acelera la rotación
                if ((reading.Buttons & GamepadButtons::A) == GamepadButtons::A) {
                    speed = 0.08f;
                }
            }

            m_angle += speed;
            m_colorCycle += 0.015f;

            // 2. Renderizado OpenGL ES
            glViewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));

            // Fondo dinámico azul petróleo BombSquad
            float bgPulse = 0.02f * std::sin(m_colorCycle);
            glClearColor(0.082f + bgPulse, 0.114f + bgPulse, 0.141f + bgPulse, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            if (m_program && m_vbo) {
                glUseProgram(m_program);

                glUniform1f(m_angleUniform, m_angle);
                glUniform2f(m_offsetUniform, m_posX, m_posY);
                glUniform1f(m_aspectUniform, aspect);

                glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

                glEnableVertexAttribArray(m_posAttrib);
                glVertexAttribPointer(m_posAttrib, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(0));

                glEnableVertexAttribArray(m_colAttrib);
                glVertexAttribPointer(m_colAttrib, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

                glDrawArrays(GL_TRIANGLES, 0, 15);

                glDisableVertexAttribArray(m_posAttrib);
                glDisableVertexAttribArray(m_colAttrib);
            }

            // Presentar el frame procesado por ANGLE a la GPU de Xbox
            eglSwapBuffers(m_eglDisplay, m_eglSurface);
        }

        void CleanupGL() {
            if (m_program) {
                glDeleteProgram(m_program);
                m_program = 0;
            }
            if (m_vbo) {
                glDeleteBuffers(1, &m_vbo);
                m_vbo = 0;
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

    ref class AppSource sealed : public IFrameworkViewSource {
    public:
        virtual IFrameworkView^ CreateView() {
            return ref new App();
        }
    };
}

[Platform::MTAThread]
int main(Platform::Array<Platform::String^>^ args) {
    auto appSource = ref new BombSquad::AppSource();
    CoreApplication::Run(appSource);
    return 0;
}
