# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Shared compile and link settings for ParallelCommunicator Bazel targets."""

def _platform_defines():
    return select({
        "@platforms//os:windows": [
            "_CRT_SECURE_NO_DEPRECATE",
            "_CRT_NONSTDC_NO_DEPRECATE",
            "_CRT_SECURE_NO_WARNINGS",
            "_SCL_SECURE_NO_DEPRECATE",
            "_SCL_SECURE_NO_WARNINGS",
        ],
        "//conditions:default": [],
    })

def parallel_communicator_copts():
    """Returns compiler options matching PARALLEL_COMMUNICATOR_CXX_STANDARD."""
    return select({
        "//bazel:cxx23_windows": ["/std:c++latest"],
        "//bazel:cxx23": ["-std=c++23"],
        "@platforms//os:windows": ["/std:c++20"],
        "//conditions:default": ["-std=c++20"],
    }) + select({
        "@platforms//os:windows": [
            "/Zc:__cplusplus",
            "/EHsc",
            "/bigobj",
            "/utf-8",
            "/external:anglebrackets",
            "/external:W0",
            "/WX",
        ],
        "//conditions:default": [
            "-Wall",
            "-Wextra",
            "-Wpedantic",
        ],
    })

def parallel_communicator_linkopts():
    """Returns linker options for sockets and threads."""
    return select({
        "@platforms//os:windows": ["ws2_32.lib", "wsock32.lib"],
        "@platforms//os:macos": [],
        "//conditions:default": ["-lpthread"],
    })

def parallel_communicator_defines():
    """Returns platform defines. The export define is set on each cc_library."""
    return _platform_defines()
