#pragma once
#include "App.xaml.g.h"

namespace winrt::SurfaceInputSample::implementation
{
    struct App : AppT<App>
    {
        App() = default;
        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);
    private:
        Microsoft::UI::Xaml::Window m_window{ nullptr };
    };
}
