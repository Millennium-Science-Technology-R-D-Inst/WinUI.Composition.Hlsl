#include "XamlWorkaround.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"

namespace winrt::SurfaceInputSample::implementation
{
    void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
    {
        m_window = winrt::make<MainWindow>();
        m_window.Activate();
    }
}
