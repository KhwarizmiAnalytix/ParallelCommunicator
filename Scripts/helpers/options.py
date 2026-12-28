# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Supported, documented setup options. Arbitrary build-tool flags are rejected."""

from typing import TypedDict


class _SetupOptionRequired(TypedDict):
    name: str
    cache: str
    kind: str


# typing.NotRequired needs Python 3.11; Ubuntu 22.04 CI images ship 3.10, so
# the optional key lives in a total=False subclass instead.
class SetupOption(_SetupOptionRequired, total=False):
    choices: list[str]


OPTIONS: list[SetupOption] = [
    {"name": "shared", "cache": "BUILD_SHARED_LIBS", "kind": "bool"},
    {
        "name": "compile-commands",
        "cache": "CMAKE_EXPORT_COMPILE_COMMANDS",
        "kind": "bool",
    },
    {
        "name": "install-includedir",
        "cache": "CMAKE_INSTALL_INCLUDEDIR",
        "kind": "string",
    },
    {"name": "install-libdir", "cache": "CMAKE_INSTALL_LIBDIR", "kind": "string"},
    {"name": "prefix-path", "cache": "CMAKE_PREFIX_PATH", "kind": "string"},
    {"name": "mpi", "cache": "PARALLEL_COMMUNICATOR_ENABLE_MPI", "kind": "bool"},
    {
        "name": "mpi4py",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_MPI4PY",
        "kind": "bool",
    },
    {"name": "gloo", "cache": "PARALLEL_COMMUNICATOR_ENABLE_GLOO", "kind": "bool"},
    {"name": "grpc", "cache": "PARALLEL_COMMUNICATOR_ENABLE_GRPC", "kind": "bool"},
    {"name": "nccl", "cache": "PARALLEL_COMMUNICATOR_ENABLE_NCCL", "kind": "bool"},
    {"name": "rccl", "cache": "PARALLEL_COMMUNICATOR_ENABLE_RCCL", "kind": "bool"},
    {
        "name": "cache-backend",
        "cache": "PARALLEL_COMMUNICATOR_CACHE_BACKEND",
        "kind": "enum",
        "choices": ["none", "ccache", "sccache", "buildcache"],
    },
    {
        "name": "cxx-standard",
        "cache": "PARALLEL_COMMUNICATOR_CXX_STANDARD",
        "kind": "string",
    },
    {
        "name": "benchmark",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_BENCHMARK",
        "kind": "bool",
    },
    {"name": "cache", "cache": "PARALLEL_COMMUNICATOR_ENABLE_CACHE", "kind": "bool"},
    {
        "name": "clangtidy",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_CLANGTIDY",
        "kind": "bool",
    },
    {
        "name": "coverage",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_COVERAGE",
        "kind": "bool",
    },
    {
        "name": "examples",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_EXAMPLES",
        "kind": "bool",
    },
    {"name": "fix", "cache": "PARALLEL_COMMUNICATOR_ENABLE_FIX", "kind": "bool"},
    {"name": "gtest", "cache": "PARALLEL_COMMUNICATOR_ENABLE_GTEST", "kind": "bool"},
    {"name": "icecc", "cache": "PARALLEL_COMMUNICATOR_ENABLE_ICECC", "kind": "bool"},
    {"name": "iwyu", "cache": "PARALLEL_COMMUNICATOR_ENABLE_IWYU", "kind": "bool"},
    {
        "name": "sanitizer",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_SANITIZER",
        "kind": "bool",
    },
    {"name": "spell", "cache": "PARALLEL_COMMUNICATOR_ENABLE_SPELL", "kind": "bool"},
    {
        "name": "testing",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_TESTING",
        "kind": "bool",
    },
    {
        "name": "valgrind",
        "cache": "PARALLEL_COMMUNICATOR_ENABLE_VALGRIND",
        "kind": "bool",
    },
    {
        "name": "linker-choice",
        "cache": "PARALLEL_COMMUNICATOR_LINKER_CHOICE",
        "kind": "string",
    },
    {
        "name": "lto-mode",
        "cache": "PARALLEL_COMMUNICATOR_LTO_MODE",
        "kind": "enum",
        "choices": ["off", "thin", "full", "ipo", "auto"],
    },
    {
        "name": "sanitizer-types",
        "cache": "PARALLEL_COMMUNICATOR_SANITIZER_TYPE",
        "kind": "string",
    },
]
