#include <windows.h>
#include <wrl.h>
#include <windows.applicationmodel.core.h>
#include <windows.applicationmodel.activation.h>
#include <windows.ui.core.h>

using namespace Windows::ApplicationModel::Core;
using namespace Windows::ApplicationModel::Activation;
using namespace Windows::UI::Core;
using namespace Windows::Foundation;

namespace BombSquad {
    ref class App sealed : public IFrameworkView {
    public:
        virtual void Initialize(CoreApplicationView^ applicationView) {
            applicationView->Activated += ref new TypedEventHandler<CoreApplicationView^, IActivatedEventArgs^>(this, &App::OnActivated);
        }

        virtual void SetWindow(CoreWindow^ window) {
            window->PointerCursor = ref new CoreCursor(CoreCursorType::Arrow, 0);
        }

        virtual void Load(Platform::String^ entryPoint) {}

        virtual void Run() {
            CoreWindow^ window = CoreWindow::GetForCurrentThread();
            window->Activate();
            window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessUntilQuit);
        }

        virtual void Uninitialize() {}

    private:
        void OnActivated(CoreApplicationView^ applicationView, IActivatedEventArgs^ args) {
            CoreWindow::GetForCurrentThread()->Activate();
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
