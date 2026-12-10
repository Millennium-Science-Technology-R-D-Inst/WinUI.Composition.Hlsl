#pragma once
#include <cstdint>
#include "MainWindow.g.h"

namespace winrt::SurfaceInputSample::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow() = default;
        void OnLoaded(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnPickClick(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnLiveBackgroundClick(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnStopClick(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnPatternClick(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnEffectClick(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        void InitializeGraphics();
        void ShowPattern();
        void Upload(ID3D11Texture2D* texture, Windows::Graphics::SizeInt32 size, std::uint32_t sourceX = 0, std::uint32_t sourceY = 0);
        void ApplyEffect(std::uint32_t mode);
        std::optional<RECT> GetBackgroundCrop(Windows::Graphics::SizeInt32 size);
        void StartCapture(Windows::Graphics::Capture::GraphicsCaptureItem const& item);
        void StopCapture();
        void PollFrame();
        winrt::fire_and_forget PickAsync();
        void ShowError(winrt::hresult_error const& error);

        winrt::com_ptr<ID3D11Device> m_device;
        winrt::com_ptr<ID3D11DeviceContext> m_context;
        Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice m_captureDevice{ nullptr };
        Microsoft::UI::Composition::CompositionGraphicsDevice m_graphicsDevice{ nullptr };
        Microsoft::UI::Composition::CompositionDrawingSurface m_surface{ nullptr };
        Microsoft::UI::Composition::CompositionSurfaceBrush m_sourceBrush{ nullptr };
        Microsoft::UI::Composition::SpriteVisual m_rawVisual{ nullptr };
        Microsoft::UI::Composition::SpriteVisual m_effectVisual{ nullptr };
        WinUI::Composition::Hlsl::HlslEffectBrush m_invert{ nullptr };
        WinUI::Composition::Hlsl::HlslEffectBrush m_refraction{ nullptr };
        WinUI::Composition::Hlsl::LiquidGlassMaterial m_glass{ nullptr };
        Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{ nullptr };
        Windows::Graphics::Capture::GraphicsCaptureItem m_item{ nullptr };
        Windows::Graphics::Capture::Direct3D11CaptureFramePool m_pool{ nullptr };
        Windows::Graphics::Capture::GraphicsCaptureSession m_session{ nullptr };
        Windows::Graphics::Capture::Direct3D11CaptureFrame m_latestScreenFrame{ nullptr };
        HWND m_captureHwnd{};
        HMONITOR m_backgroundMonitor{};
        DWORD m_previousAffinity{};
        std::optional<RECT> m_lastCrop;
        winrt::event_token m_itemClosed{};
        std::shared_ptr<std::atomic_bool> m_targetClosed;
        Windows::Graphics::SizeInt32 m_surfaceSize{};
        Windows::Graphics::SizeInt32 m_poolSize{};
        bool m_initialized{};
        bool m_closed{};
        bool m_picking{};
        std::uint32_t m_effectMode{};
    };
}

namespace winrt::SurfaceInputSample::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
}
