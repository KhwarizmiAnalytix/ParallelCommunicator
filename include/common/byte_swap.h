// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef byte_swap_h
#define byte_swap_h

#include <cstddef>

namespace parallel_communicator
{
namespace byte_swap
{

inline bool host_is_big_endian()
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return true;
#else
    return false;
#endif
}

inline void swap_bytes(char* data, int size)
{
    for (int index = 0; index < size / 2; ++index)
    {
        char temporary         = data[index];
        data[index]            = data[size - 1 - index];
        data[size - 1 - index] = temporary;
    }
}

template <typename T> inline void Swap4LE(T* data)
{
    if (host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), 4);
    }
}

template <typename T> inline void Swap4BE(T* data)
{
    if (!host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), 4);
    }
}

template <typename T> inline void Swap8LE(T* data)
{
    if (host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), 8);
    }
}

template <typename T> inline void Swap8BE(T* data)
{
    if (!host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), 8);
    }
}

template <typename T> inline void Swap4LERange(T* data, std::size_t count)
{
    auto* bytes = reinterpret_cast<char*>(data);
    for (std::size_t index = 0; index < count; ++index)
    {
        Swap4LE(bytes + index * 4);
    }
}

template <typename T> inline void Swap4BERange(T* data, std::size_t count)
{
    auto* bytes = reinterpret_cast<char*>(data);
    for (std::size_t index = 0; index < count; ++index)
    {
        Swap4BE(bytes + index * 4);
    }
}

template <typename T> inline void Swap8LERange(T* data, std::size_t count)
{
    auto* bytes = reinterpret_cast<char*>(data);
    for (std::size_t index = 0; index < count; ++index)
    {
        Swap8LE(bytes + index * 8);
    }
}

template <typename T> inline void Swap8BERange(T* data, std::size_t count)
{
    auto* bytes = reinterpret_cast<char*>(data);
    for (std::size_t index = 0; index < count; ++index)
    {
        Swap8BE(bytes + index * 8);
    }
}

template <typename T> inline void SwapLE(T* data)
{
    if (host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), static_cast<int>(sizeof(T)));
    }
}

template <typename T> inline void SwapBE(T* data)
{
    if (!host_is_big_endian())
    {
        swap_bytes(reinterpret_cast<char*>(data), static_cast<int>(sizeof(T)));
    }
}

template <typename T> inline void SwapLERange(T* data, std::size_t count)
{
    if (!host_is_big_endian())
    {
        return;
    }
    for (std::size_t index = 0; index < count; ++index)
    {
        swap_bytes(reinterpret_cast<char*>(data + index), static_cast<int>(sizeof(T)));
    }
}

template <typename T> inline void SwapBERange(T* data, std::size_t count)
{
    if (host_is_big_endian())
    {
        return;
    }
    for (std::size_t index = 0; index < count; ++index)
    {
        swap_bytes(reinterpret_cast<char*>(data + index), static_cast<int>(sizeof(T)));
    }
}

}  // namespace byte_swap
}  // namespace parallel_communicator

#endif
