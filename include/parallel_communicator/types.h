// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   types.h
 * @brief  Core enumerations of the typed communication API.
 *
 * These types are independent of the legacy SCALAR_* macros. scalar_type
 * keeps the same numeric values as those macros so a backend can bridge to
 * the legacy void-array entry points; the static_assert table in
 * mpi_facade_communicator.cxx pins that mapping.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TYPES_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TYPES_H

#include <cstddef>
#include <cstdint>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Communication backend powering a communicator.
 */
enum class backend : std::uint8_t
{
    LOCAL,
    MPI,
    GLOO,
    NCCL,
    RCCL
};

/**
 * Built-in reduction operations. The enumerator order matches the legacy
 * parallel_communicator::StandardOperations enum so backends can bridge
 * with a static_cast.
 */
enum class reduction : std::uint8_t
{
    MAX,
    MIN,
    SUM,
    PRODUCT,
    LOGICAL_AND,
    BITWISE_AND,
    LOGICAL_OR,
    BITWISE_OR,
    LOGICAL_XOR,
    BITWISE_XOR
};

/**
 * Memory space a buffer_view points into. Only HOST buffers are accepted by
 * the current backends; the accelerator spaces are reserved.
 */
enum class memory_space : std::uint8_t
{
    HOST,
    PINNED_HOST,
    CUDA,
    HIP
};

/**
 * Scalar element type of a communicated buffer. The numeric values are the
 * legacy SCALAR_* constants from include/common/macros.h.
 */
enum class scalar_type : std::uint8_t
{
    VOID               = 0,
    BIT                = 1,
    CHAR               = 2,
    UNSIGNED_CHAR      = 3,
    SHORT              = 4,
    UNSIGNED_SHORT     = 5,
    INT                = 6,
    UNSIGNED_INT       = 7,
    LONG               = 8,
    UNSIGNED_LONG      = 9,
    FLOAT              = 10,
    DOUBLE             = 11,
    ID_TYPE            = 12,
    STRING             = 13,
    SIGNED_CHAR        = 15,
    LONG_LONG          = 16,
    UNSIGNED_LONG_LONG = 17
};

/**
 * Maps a C++ element type to its scalar_type tag. Instantiating this with
 * an unmapped type fails at compile time, which is how the typed API
 * rejects unsupported element types.
 */
template <typename T> struct scalar_type_of;

template <> struct scalar_type_of<char>
{
    static constexpr scalar_type value = scalar_type::CHAR;
};
template <> struct scalar_type_of<signed char>
{
    static constexpr scalar_type value = scalar_type::SIGNED_CHAR;
};
template <> struct scalar_type_of<unsigned char>
{
    static constexpr scalar_type value = scalar_type::UNSIGNED_CHAR;
};
template <> struct scalar_type_of<short>
{
    static constexpr scalar_type value = scalar_type::SHORT;
};
template <> struct scalar_type_of<unsigned short>
{
    static constexpr scalar_type value = scalar_type::UNSIGNED_SHORT;
};
template <> struct scalar_type_of<int>
{
    static constexpr scalar_type value = scalar_type::INT;
};
template <> struct scalar_type_of<unsigned int>
{
    static constexpr scalar_type value = scalar_type::UNSIGNED_INT;
};
template <> struct scalar_type_of<long>
{
    static constexpr scalar_type value = scalar_type::LONG;
};
template <> struct scalar_type_of<unsigned long>
{
    static constexpr scalar_type value = scalar_type::UNSIGNED_LONG;
};
template <> struct scalar_type_of<float>
{
    static constexpr scalar_type value = scalar_type::FLOAT;
};
template <> struct scalar_type_of<double>
{
    static constexpr scalar_type value = scalar_type::DOUBLE;
};
template <> struct scalar_type_of<long long>
{
    static constexpr scalar_type value = scalar_type::LONG_LONG;
};
template <> struct scalar_type_of<unsigned long long>
{
    static constexpr scalar_type value = scalar_type::UNSIGNED_LONG_LONG;
};

/**
 * Size in bytes of one element of the given scalar type. Returns 0 for
 * types without a fixed element size (VOID, BIT, STRING).
 */
PARALLEL_COMMUNICATOR_API std::size_t scalar_size_of(scalar_type type);

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TYPES_H
