# Composition surface input

A standalone, unpackaged C++/WinRT WinUI 3 sample for issue #20. It references the core project in this checkout rather than a released NuGet. It does not change the library.

## Build and run

Use the same Visual Studio/MSVC v145, C++/WinRT, Windows SDK and Windows App SDK prerequisites as the repository. Open `CompositionSurfaceInput.vcxproj` or run from a Developer PowerShell at the repository root:

```powershell
msbuild Sample\CompositionSurfaceInput\CompositionSurfaceInput.vcxproj /restore /m /p:Configuration=Debug /p:Platform=x64
.\Sample\CompositionSurfaceInput\Output\x64\Debug\CompositionSurfaceInput.exe
```

Install the matching Windows App Runtime if not already present. ARM64 is also configured. The sample uses an application manifest for local WinRT activation.

## Test

1. The initial 640 x 360 D3D11 test texture contains a gradient and a checkerboard. The left panel shows it unchanged; the right panel should show inverted colors. This establishes the transfer path without capture.
2. Switch to refraction: the right panel should show a localized lens distortion and RGB separation. The shader is a diagnostic sampler, not the built-in LiquidGlassMaterial.
3. Choose **Capture a window or display** and select a target using the OS picker. Prefer another window; selecting a display that contains the sample can produce recursive feedback. Move content inside the target, resize the target, then stop capture. Both panels should update from the same surface; stopping retains the last frame. Test pattern switches back to the deterministic input.
4. Check that errors are displayed in the status line; a lost graphics device requires restarting this small sample.

## Data flow

```text
GraphicsCaptureItem -> Direct3D11CaptureFramePool -> ID3D11Texture2D
  -> ICompositionDrawingSurfaceInterop::BeginDraw / CopySubresourceRegion / EndDraw
  -> CompositionDrawingSurface -> CompositionSurfaceBrush
     -> raw SpriteVisual
     -> HlslComposition::CreateBrushWithSources -> HLSL SpriteVisual
```

The D3D11 device is shared between the capture and drawing paths; the captured frame remains alive until the copy is submitted. The drawing surface's backing texture is used only between BeginDraw and EndDraw, with the returned destination offset. The capture source is updated on the UI thread and replaced on size changes without rebuilding the effect brushes. HLSL is compiled into embedded headers at build time by the repository's existing shader targets. There is one GPU texture copy, no CPU readback for capture, and no XAML ImageBrush or CreateBackdropBrush.

This is not a DWM host-backdrop implementation: it displays a user-selected captured window/display, not the exact scene behind the current HWND. It does not reconstruct Z-order or protected content. Both panels fill their host independently, so the image may be stretched. The capture source stays in physical pixels; the visuals follow the XAML layout via RelativeSizeAdjustment.

## C#

The same projected APIs are callable from C#: a CompositionSurfaceBrush is a CompositionBrush, so it can be passed to HlslComposition.CreateBrushWithSources. Windows.Graphics.Capture is also projected. D3D11 texture extraction and the Composition native interop calls require COM interop (for example CsWin32 or a native helper) rather than a cast between managed WinRT objects. This sample intentionally implements the native path only.
