#include "XamlWorkaround.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif
#include "Invert.g.h"
#include "Refraction.g.h"

import winrtplus.Microsoft.UI.Composition.Interop;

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

    void MainWindow::Upload(ID3D11Texture2D* texture, SizeInt32 size)
    {
        if (size.Width <= 0 || size.Height <= 0) return;
        D3D11_TEXTURE2D_DESC sourceDesc{};
        texture->GetDesc(&sourceDesc);
        auto width = static_cast<UINT>(size.Width);
        auto height = static_cast<UINT>(size.Height);
        if (width > sourceDesc.Width || height > sourceDesc.Height ||
            sourceDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM)
        {
            throw hresult_invalid_argument(L"Unsupported source texture dimensions or format.");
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
        D3D11_BOX box{ 0, 0, 0, width, height, 1 };
        m_context->CopySubresourceRegion(destination.get(), 0,
            static_cast<UINT>(offset.x), static_cast<UINT>(offset.y), 0, texture, 0, &box);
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
        constexpr UINT width = 640;
        constexpr UINT height = 360;
        // Deterministic BGRA texture; no capture permissions needed to test the input path.
        std::vector<uint32_t> pixels(width * height);
        for (UINT y = 0; y < height; ++y)
        {
            for (UINT x = 0; x < width; ++x)
            {
                UINT r = x * 255 / (width - 1);
                UINT g = y * 255 / (height - 1);
                UINT b = ((x / 32 + y / 32) % 2) ? 240 : 32;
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
        Upload(texture.get(), { static_cast<int32_t>(width), static_cast<int32_t>(height) });
        Status().Text(L"640 x 360 D3D11 test texture. Switch effects or choose a live capture target.");
    }

    void MainWindow::OnPickClick(IInspectable const&, RoutedEventArgs const&) { PickAsync(); }

    fire_and_forget MainWindow::PickAsync()
    {
        if (m_picking || m_closed) co_return;
        auto lifetime = get_strong();
        m_picking = true;
        PickButton().IsEnabled(false);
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
        if (!m_closed) PickButton().IsEnabled(true);
    }

    void MainWindow::StartCapture(GraphicsCaptureItem const& item)
    {
        m_item = item;
        m_poolSize = item.Size();
        m_targetClosed = std::make_shared<std::atomic_bool>(false);
        m_itemClosed = m_item.Closed([flag = m_targetClosed](auto const&, auto const&) { flag->store(true); });
        m_pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
            m_captureDevice, DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, m_poolSize);
        m_session = m_pool.CreateCaptureSession(item);
        m_session.StartCapture();
        m_timer.Start();
        StopButton().IsEnabled(true);
        Status().Text(L"Capturing selected target. Resize it or change its contents to test live updates.");
    }

    void MainWindow::PollFrame()
    {
        if (!m_pool) return;
        if (m_targetClosed && m_targetClosed->load())
        {
            StopCapture();
            Status().Text(L"Capture target closed. Last texture retained.");
            return;
        }
        auto frame = m_pool.TryGetNextFrame();
        if (!frame) return;
        auto size = frame.ContentSize();
        if (size.Width <= 0 || size.Height <= 0) return;
        if (size.Width != m_poolSize.Width || size.Height != m_poolSize.Height)
        {
            // Discard old-size frame and release it before reallocating capture buffers.
            frame.Close();
            frame = nullptr;
            m_pool.Recreate(m_captureDevice, DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, size);
            m_poolSize = size;
            return;
        }
        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), texture.put_void()));
        Upload(texture.get(), size);
        texture = nullptr;
        access = nullptr;
        frame.Close();
    }

    void MainWindow::StopCapture()
    {
        if (m_timer) m_timer.Stop();
        if (m_item && m_itemClosed.value) m_item.Closed(m_itemClosed);
        m_itemClosed = {};
        if (m_session) m_session.Close();
        if (m_pool) m_pool.Close();
        m_session = nullptr;
        m_pool = nullptr;
        m_item = nullptr;
        m_targetClosed.reset();
        if (!m_closed) StopButton().IsEnabled(false);
    }

    void MainWindow::OnStopClick(IInspectable const&, RoutedEventArgs const&)
    {
        StopCapture();
        Status().Text(L"Capture stopped. Last texture retained.");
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
        m_refract = !m_refract;
        m_effectVisual.Brush(m_refract ? m_refraction.Brush() : m_invert.Brush());
        EffectLabel().Text(m_refract ? L"HLSL refraction" : L"HLSL inversion");
        EffectButton().Content(box_value(m_refract ? L"Switch to inversion" : L"Switch to refraction"));
    }

    void MainWindow::ShowError(hresult_error const& error)
    {
        Status().Text(hstring{ std::format(L"0x{:08X}: {}. Restart the sample if the graphics device was lost.",
            static_cast<uint32_t>(error.code().value), std::wstring_view{ error.message() }) });
    }
}
