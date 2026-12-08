// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "types.h"

namespace parallel_communicator
{

std::size_t scalar_size_of(scalar_type type)
{
    switch (type)
    {
    case scalar_type::CHAR:
    case scalar_type::SIGNED_CHAR:
    case scalar_type::UNSIGNED_CHAR:
        return 1;
    case scalar_type::SHORT:
    case scalar_type::UNSIGNED_SHORT:
        return sizeof(short);
    case scalar_type::INT:
    case scalar_type::UNSIGNED_INT:
        return sizeof(int);
    case scalar_type::LONG:
    case scalar_type::UNSIGNED_LONG:
        return sizeof(long);
    case scalar_type::FLOAT:
        return sizeof(float);
    case scalar_type::DOUBLE:
        return sizeof(double);
    case scalar_type::LONG_LONG:
    case scalar_type::UNSIGNED_LONG_LONG:
        return sizeof(long long);
    case scalar_type::ID_TYPE:
        return sizeof(std::int64_t);
    case scalar_type::VOID:
    case scalar_type::BIT:
    case scalar_type::STRING:
        return 0;
    }
    return 0;
}

}  // namespace parallel_communicator
