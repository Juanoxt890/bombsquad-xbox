#include <windows.h>
#include <wrl.h>
#include <wrl/client.h>
#include <d3d11_2.h>
#include <dxgi1_3.h>
#include <windows.applicationmodel.core.h>
#include <windows.applicationmodel.activation.h>
#include <windows.ui.core.h>

using namespace Windows::ApplicationModel::Core;
using namespace Windows::ApplicationModel::Activation;
using namespace Windows::UI::Core;
using namespace Windows::Foundation;
using namespace Microsoft::WRL;

namespace BombSquad {
    ref class App sealed : public IFrameworkView {
    private:
        bool m_windowClosed;
        bool m_windowVisible;

        ComPtr<ID3D11Device> m_d3dDevice;
        ComPtr<ID3D11DeviceContext> m_d3dContext;
        ComPtr<IDXGISwapChain1> m_swapChain;
        ComPtr<ID3D11RenderTargetView> m_renderTargetView;

    public:
        App() : m_windowClosed(false), m_windowVisible(true) {}

        virtual void Initialize(CoreApplicationView^ applicationView) {
            applicationView->Activated += ref new TypedEventHandler<CoreApplicationView^, IActivatedEventArgs^>(this, &App::OnActivated);
        }

        virtual void SetWindow(CoreWindow^ window) {
            window->PointerCursor = ref new CoreCursor(CoreCursorType::Arrow, 0);
            window->Closed += ref new TypedEventHandler<CoreWindow^, CoreWindowEventArgs^>(this, &App::OnWindowClosed);
            window->VisibilityChanged += ref new TypedEventHandler<CoreWindow^, VisibilityChangedEventArgs^>(this, &App::OnVisibilityChanged);

            InitDirectX(window);
        }

        virtual void Load(Platform::String^ entryPoint) {}

        virtual void Run() {
            CoreWindow^ window = CoreWindow::GetForCurrentThread();
            window->Activate();

            // Ciclo principal continuo de renderizado en Xbox
            while (!m_windowClosed) {
                if (m_windowVisible) {
                    window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
                    RenderFrame();
                } else {
                    window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending);
                }
            }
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

        void InitDirectX(CoreWindow^ window) {
            D3D_FEATURE_LEVEL featureLevels[] = {
                D3D_FEATURE_LEVEL_11_1,
                D3D_FEATURE_LEVEL_11_0,
                D3D_FEATURE_LEVEL_10_1
            };

            D3D_FEATURE_LEVEL featureLevel;
            UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

            D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_HARDWARE,
                0,
                flags,
                featureLevels,
                ARRAYSIZE(featureLevels),
                D3D11_SDK_VERSION,
                &m_d3dDevice,
                &featureLevel,
                &m_d3dContext
            );

            if (!m_d3dDevice) return;

            ComPtr<IDXGIDevice3> dxgiDevice;
            m_d3dDevice.As(&dxgiDevice);

            ComPtr<IDXGIAdapter> adapter;
            dxgiDevice->GetAdapter(&adapter);

            ComPtr<IDXGIFactory2> factory;
            adapter->GetParent(IID_PPV_ARGS(&factory));

            DXGI_SWAP_CHAIN_DESC1 swapChainDesc = { 0 };
            swapChainDesc.Width = static_cast<UINT>(window->Bounds.Width);
            swapChainDesc.Height = static_cast<UINT>(window->Bounds.Height);
            swapChainDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            swapChainDesc.Stereo = false;
            swapChainDesc.SampleDesc.Count = 1;
            swapChainDesc.SampleDesc.Quality = 0;
            swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            swapChainDesc.BufferCount = 2;
            swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            swapChainDesc.Scaling = DXGI_SCALING_NONE;
            swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

            factory->CreateSwapChainForCoreWindow(
                m_d3dDevice.Get(),
                reinterpret_cast<IUnknown*>(window),
                &swapChainDesc,
                nullptr,
                &m_swapChain
            );

            if (m_swapChain) {
                ComPtr<ID3D11Texture2D> backBuffer;
                m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
                if (backBuffer) {
                    m_d3dDevice->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_renderTargetView);
                }
            }
        }

        void RenderFrame() {
            if (!m_d3dContext || !m_swapChain || !m_renderTargetView) return;

            // Color de fondo temático de BombSquad (Azul Oscuro / Petróleo)
            const float clearColor[4] = { 0.082f, 0.114f, 0.141f, 1.0f }; // #151D24

            m_d3dContext->OMSetRenderTargets(1, m_renderTargetView.GetAddressOf(), nullptr);
            m_d3dContext->ClearRenderTargetView(m_renderTargetView.Get(), clearColor);

            m_swapChain->Present(1, 0);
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
