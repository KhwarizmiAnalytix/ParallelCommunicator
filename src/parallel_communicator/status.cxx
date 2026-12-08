// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "status.h"

namespace parallel_communicator
{

const char* to_string(status value)
{
    switch (value)
    {
    case status::SUCCESS:
        return "success";
    case status::FAILURE:
        return "failure";
    case status::UNSUPPORTED_OPERATION:
        return "unsupported_operation";
    }
    return "unknown";
}

}  // namespace parallel_communicator
