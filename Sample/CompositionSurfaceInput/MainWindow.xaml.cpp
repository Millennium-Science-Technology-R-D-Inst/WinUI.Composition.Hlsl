#include "XamlWorkaround.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif
#include "Invert.g.h"
#include "Refraction.g.h"
#include <cstdint>

import winrtplus.Microsoft.UI.Composition.Interop;
import winrt.Microsoft.Windows.ApplicationModel.Resources;

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Composition;
using namespace winrt::Microsoft::UI::Xaml::Hosting;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Graphics;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::DirectX::Direct3D11;
using namespace winrt::WinUI::Composition::Hlsl;

namespace winrt::SurfaceInputSample::implementation
{
    namespace
    {
        winrt::hstring Text(winrt::hstring const& key)
        {
            using winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader;
            static const ResourceLoader loader{ ResourceLoader::GetDefaultResourceFilePath() };
            return loader.GetString(key);
        }
    }

    void MainWindow::OnLoaded(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_initialized || m_closed) return;
        m_initialized = true;
        Closed([weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get())
            {
                self->m_closed = true;
                self->StopCapture();
            }
        });
        try
        {
            InitializeGraphics();
            ShowPattern();
            PickButton().IsEnabled(GraphicsCaptureSession::IsSupported());
            LiveBackgroundButton().IsEnabled(GraphicsCaptureSession::IsSupported());
            PatternButton().IsEnabled(true);
            EffectButton().IsEnabled(true);
        }
        catch (hresult_error const& e) { ShowError(e); }
    }

    void MainWindow::InitializeGraphics()
    {
        // Both capture and CompositionDrawingSurface use the same D3D11 device.
        check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            m_device.put(), nullptr, m_context.put()));
        auto dxgiDevice = m_device.as<IDXGIDevice>();
        check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgiDevice.get(),
            reinterpret_cast<::IInspectable**>(put_abi(m_captureDevice))));

        auto compositor = ElementCompositionPreview::GetElementVisual(RawHost()).Compositor();
        auto compositorInterop = compositor.as<ICompositorInterop>();
        ICompositionGraphicsDevice graphics{ nullptr };
        check_hresult(compositorInterop->CreateGraphicsDevice(m_device.get(), &graphics));
        m_graphicsDevice = graphics.as<CompositionGraphicsDevice>();

        // Keep the source brush stable when the captured texture changes size.
        m_sourceBrush = compositor.CreateSurfaceBrush();
        m_sourceBrush.Stretch(CompositionStretch::Fill);
        m_rawVisual = compositor.CreateSpriteVisual();
        m_rawVisual.RelativeSizeAdjustment({ 1.0f, 1.0f });
        m_rawVisual.Brush(m_sourceBrush);
        ElementCompositionPreview::SetElementChildVisual(RawHost(), m_rawVisual);

        auto sources = single_threaded_vector<CompositionBrush>();
        sources.Append(m_sourceBrush);
        auto invert = HlslEffect::CreateCompiledFromGeneratedByteArray({}, g_Invert_Shader);
        auto refraction = HlslEffect::CreateCompiledFromGeneratedByteArray({}, g_Refraction_Shader);
        m_invert = HlslComposition::CreateBrushWithSources(compositor, invert, sources.GetView());
        m_refraction = HlslComposition::CreateBrushWithSources(compositor, refraction, sources.GetView());

        m_effectVisual = compositor.CreateSpriteVisual();
        m_effectVisual.RelativeSizeAdjustment({ 1.0f, 1.0f });
        m_effectVisual.Brush(m_invert.Brush());
        ElementCompositionPreview::SetElementChildVisual(EffectHost(), m_effectVisual);

        // Poll on the UI thread: no concurrent Composition updates or D3D immediate-context calls.
        m_timer = Root().DispatcherQueue().CreateTimer();
        m_timer.Interval(std::chrono::milliseconds{ 16 });
        m_timer.Tick([weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get())
            {
                try { self->PollFrame(); }
                catch (hresult_error const& e)
                {
                    self->StopCapture();
                    self->ShowError(e);
                }
            }
        });
    }

    void MainWindow::Upload(ID3D11Texture2D* texture, SizeInt32 size, std::uint32_t sourceX, std::uint32_t sourceY)
    {
        if (size.Width <= 0 || size.Height <= 0) return;
        D3D11_TEXTURE2D_DESC sourceDesc{};
        texture->GetDesc(&sourceDesc);
        auto width = static_cast<std::uint32_t>(size.Width);
        auto height = static_cast<std::uint32_t>(size.Height);
        if (sourceX > sourceDesc.Width || sourceY > sourceDesc.Height ||
            width > sourceDesc.Width - sourceX || height > sourceDesc.Height - sourceY ||
            sourceDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM)
        {
            throw hresult_invalid_argument(Text(L"UnsupportedTexture"));
        }

        bool resized = !m_surface || m_surfaceSize.Width != size.Width || m_surfaceSize.Height != size.Height;
        auto surface = resized ? m_graphicsDevice.CreateDrawingSurface(
            { static_cast<float>(width), static_cast<float>(height) },
            winrt::Microsoft::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            winrt::Microsoft::Graphics::DirectX::DirectXAlphaMode::Ignore) : m_surface;

        auto interop = surface.as<ICompositionDrawingSurfaceInterop>();
        com_ptr<ID3D11Texture2D> destination;
        POINT offset{};
        check_hresult(interop->BeginDraw(nullptr, __uuidof(ID3D11Texture2D), destination.put_void(), &offset));
        // The destination can be an atlas texture: the returned offset is essential.
        // Copy only ContentSize, not the potentially larger capture-frame allocation.
        D3D11_BOX box{ sourceX, sourceY, 0, sourceX + width, sourceY + height, 1 };
        m_context->CopySubresourceRegion(destination.get(), 0,
            static_cast<std::uint32_t>(offset.x), static_cast<std::uint32_t>(offset.y), 0, texture, 0, &box);
        destination = nullptr;
        check_hresult(interop->EndDraw());
        check_hresult(m_device->GetDeviceRemovedReason());

        if (resized)
        {
            m_sourceBrush.Surface(surface);
            m_surface = surface;
            m_surfaceSize = size;
        }
    }

    void MainWindow::ShowPattern()
    {
        constexpr std::uint32_t width = 640;
        constexpr std::uint32_t height = 360;
        // Deterministic BGRA texture; no capture permissions needed to test the input path.
        std::vector<std::uint32_t> pixels(width * height);
        for (std::uint32_t y = 0; y < height; ++y)
        {
            for (std::uint32_t x = 0; x < width; ++x)
            {
                std::uint32_t r = x * 255 / (width - 1);
                std::uint32_t g = y * 255 / (height - 1);
                std::uint32_t b = ((x / 32 + y / 32) % 2) ? 240 : 32;
                pixels[y * width + x] = 0xff000000u | (r << 16) | (g << 8) | b;
            }
        }
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA initial{ pixels.data(), width * 4, 0 };
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(m_device->CreateTexture2D(&desc, &initial, texture.put()));
        Upload(texture.get(), { static_cast<std::int32_t>(width), static_cast<std::int32_t>(height) });
        Status().Text(Text(L"PatternStatus"));
    }

    void MainWindow::OnPickClick(IInspectable const&, RoutedEventArgs const&) { PickAsync(); }

    void MainWindow::OnLiveBackgroundClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_closed || m_picking) return;
        try
        {
            StopCapture();
            HWND hwnd{};
            check_hresult(m_inner.as<::IWindowNative>()->get_WindowHandle(&hwnd));
            auto const monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL);
            if (!monitor) throw hresult_error(E_FAIL, Text(L"NoDisplay"));
            // This sample owns the HWND; its default affinity is WDA_NONE.
            // Non-layered windows can reject the query but still accept the setter.
            DWORD previousAffinity = WDA_NONE;
            if (!GetWindowDisplayAffinity(hwnd, &previousAffinity))
                previousAffinity = WDA_NONE;
            // Exclude only this demo HWND. Keep Windows' indicator for the captured display.
            check_bool(SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE));
            m_captureHwnd = hwnd;
            m_backgroundMonitor = monitor;
            m_previousAffinity = previousAffinity;

            auto factory = get_activation_factory<GraphicsCaptureItem, ::IGraphicsCaptureItemInterop>();
            GraphicsCaptureItem item{ nullptr };
            check_hresult(factory->CreateForMonitor(monitor, guid_of<GraphicsCaptureItem>(), put_abi(item)));
            ApplyEffect(2);
            StartCapture(item);
            EffectButton().IsEnabled(false);
            Status().Text(Text(L"LiveStart"));
        }
        catch (hresult_error const& e)
        {
            StopCapture();
            ShowError(e);
        }
    }

    std::optional<RECT> MainWindow::GetBackgroundCrop(SizeInt32 size)
    {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!m_captureHwnd || IsIconic(m_captureHwnd) ||
            MonitorFromWindow(m_captureHwnd, MONITOR_DEFAULTTONULL) != m_backgroundMonitor ||
            !GetMonitorInfoW(m_backgroundMonitor, &info))
            return std::nullopt;

        auto const& monitor = info.rcMonitor;
        if (size.Width != monitor.right - monitor.left || size.Height != monitor.bottom - monitor.top)
            return std::nullopt;

        auto const host = EffectHost();
        if (host.ActualWidth() <= 0 || host.ActualHeight() <= 0) return std::nullopt;
        auto const point = host.TransformToVisual(Root()).TransformPoint({ 0, 0 });
        auto const scale = Root().XamlRoot().RasterizationScale();
        POINT origin{};
        if (!ClientToScreen(m_captureHwnd, &origin)) return std::nullopt;
        auto const x = origin.x - monitor.left;
        auto const y = origin.y - monitor.top;
        RECT crop{
            x + static_cast<std::int32_t>(std::lround(point.X * scale)),
            y + static_cast<std::int32_t>(std::lround(point.Y * scale)),
            x + static_cast<std::int32_t>(std::lround((point.X + host.ActualWidth()) * scale)),
            y + static_cast<std::int32_t>(std::lround((point.Y + host.ActualHeight()) * scale))
        };
        if (crop.left < 0 || crop.top < 0 || crop.right > size.Width || crop.bottom > size.Height ||
            crop.left >= crop.right || crop.top >= crop.bottom)
            return std::nullopt;
        return crop;
    }

    fire_and_forget MainWindow::PickAsync()
    {
        if (m_picking || m_closed) co_return;
        auto lifetime = get_strong();
        m_picking = true;
        PickButton().IsEnabled(false);
        LiveBackgroundButton().IsEnabled(false);
        try
        {
            HWND hwnd{};
            check_hresult(m_inner.as<::IWindowNative>()->get_WindowHandle(&hwnd));
            GraphicsCapturePicker picker;
            check_hresult(picker.as<IInitializeWithWindow>()->Initialize(hwnd));
            auto item = co_await picker.PickSingleItemAsync();
            if (!m_closed && item)
            {
                StopCapture();
                StartCapture(item);
            }
        }
        catch (hresult_error const& e)
        {
            if (!m_closed)
            {
                StopCapture();
                ShowError(e);
            }
        }
        m_picking = false;
        if (!m_closed)
        {
            PickButton().IsEnabled(true);
            LiveBackgroundButton().IsEnabled(true);
        }
    }

    void MainWindow::StartCapture(GraphicsCaptureItem const& item)
    {
        m_item = item;
        m_poolSize = item.Size();
        m_targetClosed = std::make_shared<std::atomic_bool>(false);
        m_itemClosed = m_item.Closed([flag = m_targetClosed](auto const&, auto const&) { flag->store(true); });
        auto const buffers = m_backgroundMonitor ? 3 : 2;
        m_pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
            m_captureDevice, DirectXPixelFormat::B8G8R8A8UIntNormalized, buffers, m_poolSize);
        m_session = m_pool.CreateCaptureSession(item);
        m_session.StartCapture();
        m_timer.Start();
        StopButton().IsEnabled(true);
        Status().Text(Text(L"CaptureSelected"));
    }

    void MainWindow::PollFrame()
    {
        if (!m_pool) return;
        if (m_targetClosed && m_targetClosed->load())
        {
            StopCapture();
            Status().Text(Text(L"TargetClosed"));
            return;
        }
        auto frame = m_pool.TryGetNextFrame();
        if (m_backgroundMonitor)
        {
            for (int i = 0; i < 2; ++i)
            {
                auto next = m_pool.TryGetNextFrame();
                if (!next) break;
                frame = std::move(next);
            }
        }
        if (!frame && !m_latestScreenFrame) return;
        // Keep only the latest desktop frame so moving the glass can recrop even
        // when the display itself has not produced a new frame.
        bool const arrived = static_cast<bool>(frame);
        auto size = arrived ? frame.ContentSize() : m_latestScreenFrame.ContentSize();
        if (size.Width <= 0 || size.Height <= 0) return;
        if (arrived && (size.Width != m_poolSize.Width || size.Height != m_poolSize.Height))
        {
            // Discard old-size frame and release it before reallocating capture buffers.
            frame.Close();
            frame = nullptr;
            m_latestScreenFrame = nullptr;
            m_lastCrop.reset();
            m_pool.Recreate(m_captureDevice, DirectXPixelFormat::B8G8R8A8UIntNormalized,
                m_backgroundMonitor ? 3 : 2, size);
            m_poolSize = size;
            return;
        }
        std::optional<RECT> crop;
        if (m_backgroundMonitor)
        {
            if (arrived) m_latestScreenFrame = frame;
            else frame = m_latestScreenFrame;
            crop = GetBackgroundCrop(size);
            if (!crop)
            {
                if (m_lastCrop || arrived)
                    Status().Text(Text(L"KeepOnDisplay"));
                m_lastCrop.reset();
                return;
            }
            if (!arrived && m_lastCrop && EqualRect(&*m_lastCrop, &*crop)) return;
            if (!m_lastCrop)
                Status().Text(Text(L"LiveActive"));
        }

        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), texture.put_void()));
        if (crop)
        {
            Upload(texture.get(), { crop->right - crop->left, crop->bottom - crop->top },
                static_cast<std::uint32_t>(crop->left), static_cast<std::uint32_t>(crop->top));
            m_lastCrop = crop;
        }
        else
        {
            Upload(texture.get(), size);
            texture = nullptr;
            access = nullptr;
            frame.Close();
        }
    }

    void MainWindow::StopCapture()
    {
        if (m_timer) m_timer.Stop();
        if (m_item && m_itemClosed.value) m_item.Closed(m_itemClosed);
        m_itemClosed = {};
        m_latestScreenFrame = nullptr;
        m_lastCrop.reset();
        if (m_session) m_session.Close();
        if (m_pool) m_pool.Close();
        m_session = nullptr;
        m_pool = nullptr;
        m_item = nullptr;
        m_targetClosed.reset();
        if (m_captureHwnd && IsWindow(m_captureHwnd))
            SetWindowDisplayAffinity(m_captureHwnd, m_previousAffinity);
        m_captureHwnd = nullptr;
        m_backgroundMonitor = nullptr;
        if (!m_closed)
        {
            StopButton().IsEnabled(false);
            EffectButton().IsEnabled(true);
        }
    }

    void MainWindow::OnStopClick(IInspectable const&, RoutedEventArgs const&)
    {
        StopCapture();
        Status().Text(Text(L"CaptureStopped"));
    }

    void MainWindow::OnPatternClick(IInspectable const&, RoutedEventArgs const&)
    {
        try
        {
            StopCapture();
            ShowPattern();
        }
        catch (hresult_error const& e) { ShowError(e); }
    }

    void MainWindow::OnEffectClick(IInspectable const&, RoutedEventArgs const&)
    {
        try { ApplyEffect((m_effectMode + 1) % 4); }
        catch (hresult_error const& e) { ShowError(e); }
    }

    void MainWindow::ApplyEffect(std::uint32_t next)
    {
        if (next >= 2)
        {
            if (!m_glass)
                m_glass = LiquidGlassMaterial(m_effectVisual.Compositor());
            m_glass.RasterizationScale(static_cast<float>(Root().XamlRoot().RasterizationScale()));
            m_glass.SourceBrush(next == 2 ? m_sourceBrush.as<CompositionBrush>() : nullptr);
            m_effectVisual.Brush(m_glass.EffectBrush().Brush());
        }
        else
        {
            m_effectVisual.Brush(next == 0 ? m_invert.Brush() : m_refraction.Brush());
        }
        m_effectMode = next;
        static constexpr wchar_t const* labels[]{ L"EffectInvert", L"EffectRefraction", L"EffectGlassExternal", L"EffectGlassLocal" };
        EffectLabel().Text(Text(labels[next]));
    }

    void MainWindow::ShowError(hresult_error const& error)
    {
        Status().Text(hstring{ std::format(L"0x{:08X}: {}\n{}",
            static_cast<std::uint32_t>(error.code().value), std::wstring_view{ error.message() },
            std::wstring_view{ Text(L"RestartOnDeviceLoss") }) });
    }
}
