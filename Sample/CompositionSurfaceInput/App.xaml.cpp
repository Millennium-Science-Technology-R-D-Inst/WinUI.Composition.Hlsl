#include "XamlWorkaround.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include "SampleResources.h"

import winrt.Microsoft.UI.Windowing;
import winrt.Microsoft.Windows.ApplicationModel.Resources;

namespace winrt::SurfaceInputSample::implementation
{
    void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
    {
        m_window = winrt::make<MainWindow>();
        // The WinUI Window root does not load its Title through x:Uid in this sample.
        using Microsoft::Windows::ApplicationModel::Resources::ResourceLoader;
        ResourceLoader resources{ ResourceLoader::GetDefaultResourceFilePath() };
        m_window.Title(resources.GetString(L"SampleWindowTitle"));
        m_window.SystemBackdrop(Microsoft::UI::Xaml::Media::MicaBackdrop{});
        using namespace Microsoft::UI::Windowing;
        if (auto titleBar = m_window.AppWindow().TitleBar().try_as<IAppWindowTitleBar3>())
            titleBar.PreferredTheme(TitleBarTheme::UseDefaultAppMode);
        HWND hwnd{};
        check_hresult(m_window.as<::IWindowNative>()->get_WindowHandle(&hwnd));
        auto const module = ::GetModuleHandleW(nullptr);
        auto const dpi = ::GetDpiForWindow(hwnd);
        auto setIcon = [&](WPARAM type, int width, int height)
        {
            auto const icon = ::LoadImageW(module, MAKEINTRESOURCEW(IDI_SAMPLE), IMAGE_ICON,
                ::GetSystemMetricsForDpi(width, dpi), ::GetSystemMetricsForDpi(height, dpi), LR_SHARED);
            if (icon) ::SendMessageW(hwnd, WM_SETICON, type, reinterpret_cast<LPARAM>(icon));
        };
        setIcon(ICON_SMALL, SM_CXSMICON, SM_CYSMICON);
        setIcon(ICON_BIG, SM_CXICON, SM_CYICON);
        m_window.Activate();
    }
}
