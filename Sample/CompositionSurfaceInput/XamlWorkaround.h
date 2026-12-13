#pragma once

// XAML-generated translation units do not understand C++/WinRT named modules yet.
// This preamble is injected with /FI into generated sources and is also included
// before *.g.h from authored XAML translation units.
//
// Important: parse Win32/COM and ordinary C++ headers BEFORE importing WinRT
// modules. Do not fake Windows/RPC include guards: doing so can suppress required
// declarations from rpcndr.h/unknwn.h while making downstream headers believe
// those declarations already exist.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <unknwn.h>
#include <shobjidl.h>
#include <microsoft.ui.xaml.window.h>
#include <d3d11.h>
#include <dxgi.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <windows.graphics.capture.interop.h>

// MSVC supports include-then-import for the standard library, but importing a
// module first and then textually including a header that declares the same STL
// entities produces redefinition errors. Keep this list aligned with the public
// standard-library surface consumed by C++/WinRT's winrt/base.h, plus headers the
// authored/XAML-generated demo uses directly.
#include <intrin.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <exception>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <ostream>
#include <ratio>
#include <regex>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
#include <version>
#include <format>
#include <source_location>
#include <coroutine>

// Once the projection modules are imported, generated #include <winrt/...>
// directives must become inert so the same WinRT declarations are not parsed
// textually a second time.
#ifndef WINRT_IMPORT_MODULE
#define WINRT_IMPORT_MODULE
#endif

import winrt.Windows.Foundation;
import winrt.Windows.Foundation.Collections;
import winrt.Windows.Foundation.Numerics;
import winrt.Windows.Graphics.Effects;
import winrt.Windows.Graphics.Capture;
import winrt.Windows.Graphics.DirectX;
import winrt.Windows.Graphics.DirectX.Direct3D11;
import winrt.Windows.Graphics;
import winrt.Windows.UI;
import winrt.Windows.UI.Xaml.Interop;
import winrt.Windows.ApplicationModel.Activation;
import winrt.Windows.ApplicationModel.DataTransfer;
import winrt.Windows.Storage;
import winrt.Windows.Storage.Pickers;
import winrt.Windows.Storage.Streams;

import winrt.Microsoft.Graphics.DirectX;
import winrt.Microsoft.UI.Content;
import winrt.Microsoft.UI.Input;
import winrt.Microsoft.UI.Composition;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Controls.Primitives;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Hosting;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Interop;
import winrt.Microsoft.UI.Xaml.Markup;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Microsoft.UI.Xaml.Navigation;
import winrt.Microsoft.UI.Xaml.Shapes;
import winrt.Microsoft.UI.Xaml.XamlTypeInfo;

// Named custom controls become typed fields/accessors in *.xaml.g.h. Import
// their projections before generated headers are parsed, just like WinUI types.
import winrt.WinUI.Composition.Hlsl;

