// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "CommunicatorConformance.h"
#include "local_runtime.h"

// Runs the conformance sequence on the single-process backend.
int TestCommunicatorConformance(int, char*[])
{
    parallel_communicator::local_runtime runtime;
    return ExerciseCommunicatorConformance(runtime.world());
}
