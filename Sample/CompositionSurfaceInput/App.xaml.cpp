#include "XamlWorkaround.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"

import winrt.Microsoft.UI.Windowing;

namespace winrt::SurfaceInputSample::implementation
{
    void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
    {
        m_window = winrt::make<MainWindow>();
        m_window.SystemBackdrop(Microsoft::UI::Xaml::Media::MicaBackdrop{});
        using namespace Microsoft::UI::Windowing;
        if (auto titleBar = m_window.AppWindow().TitleBar().try_as<IAppWindowTitleBar3>())
            titleBar.PreferredTheme(TitleBarTheme::UseDefaultAppMode);
        m_window.Activate();
    }
}
