// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

namespace parallel_communicator
{
class communicator;

// Runs a typed-API communicator through the operations every backend must
// support and checks the results against the values each rank can compute
// analytically. Returns 0 on success so that it may be passed back from
// the main application.
int ExerciseCommunicatorConformance(communicator& comm);
}  // namespace parallel_communicator
