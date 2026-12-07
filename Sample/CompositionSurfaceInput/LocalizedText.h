#pragma once
#include "SampleResources.h"

namespace sample
{
    inline winrt::hstring Text(UINT id)
    {
        wchar_t const* text{};
        auto const length = ::LoadStringW(::GetModuleHandleW(nullptr), id,
            reinterpret_cast<LPWSTR>(&text), 0);
        return length ? winrt::hstring{ std::wstring_view{ text, static_cast<size_t>(length) } } : winrt::hstring{};
    }
}
