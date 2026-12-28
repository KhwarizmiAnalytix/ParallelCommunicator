// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef PARALLEL_COMMUNICATOR_COMMON_PARALLEL_COMMUNICATOR_EXPORT_H
#define PARALLEL_COMMUNICATOR_COMMON_PARALLEL_COMMUNICATOR_EXPORT_H

/*
 * ParallelCommunicator library — DLL export/import (same pattern as Logging).
 *
 * Static builds define PARALLEL_COMMUNICATOR_STATIC_DEFINE and the macros
 * expand to nothing. Shared builds define PARALLEL_COMMUNICATOR_SHARED_DEFINE
 * for every consumer. Each library additionally defines one private
 * PARALLEL_COMMUNICATOR_BUILDING_<module> macro while it is compiled.
 *
 * PARALLEL_COMMUNICATOR_API is the only annotation on declarations. A header
 * sets PARALLEL_COMMUNICATOR_LIBRARY_<module> around the include below so
 * that, on Windows, one translation unit can export its own DLL and import
 * the others. The block under the include guard is not repeated; the API
 * macro is redefined on every include.
 */

#define PARALLEL_COMMUNICATOR_VISIBILITY_ENUM

#if defined(PARALLEL_COMMUNICATOR_STATIC_DEFINE)
#define PARALLEL_COMMUNICATOR_VISIBILITY
#define PARALLEL_COMMUNICATOR_IMPORT
#define PARALLEL_COMMUNICATOR_HIDDEN
#elif defined(PARALLEL_COMMUNICATOR_SHARED_DEFINE)
#if defined(_WIN32) || defined(__CYGWIN__)
#define PARALLEL_COMMUNICATOR_VISIBILITY
#define PARALLEL_COMMUNICATOR_IMPORT __declspec(dllimport)
#define PARALLEL_COMMUNICATOR_HIDDEN
#elif defined(__GNUC__) && __GNUC__ >= 4
#define PARALLEL_COMMUNICATOR_VISIBILITY __attribute__((visibility("default")))
#define PARALLEL_COMMUNICATOR_IMPORT __attribute__((visibility("default")))
#define PARALLEL_COMMUNICATOR_HIDDEN __attribute__((visibility("hidden")))
#else
#define PARALLEL_COMMUNICATOR_VISIBILITY
#define PARALLEL_COMMUNICATOR_IMPORT
#define PARALLEL_COMMUNICATOR_HIDDEN
#endif
#else
#define PARALLEL_COMMUNICATOR_VISIBILITY
#define PARALLEL_COMMUNICATOR_IMPORT
#define PARALLEL_COMMUNICATOR_HIDDEN
#endif

#endif  // PARALLEL_COMMUNICATOR_COMMON_PARALLEL_COMMUNICATOR_EXPORT_H

#undef PARALLEL_COMMUNICATOR_API

#if defined(PARALLEL_COMMUNICATOR_STATIC_DEFINE) || !defined(PARALLEL_COMMUNICATOR_SHARED_DEFINE)
#define PARALLEL_COMMUNICATOR_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM) && defined(PARALLEL_COMMUNICATOR_BUILDING_SYSTEM)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_CORE) && defined(PARALLEL_COMMUNICATOR_BUILDING_CORE)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_MPI) && defined(PARALLEL_COMMUNICATOR_BUILDING_MPI)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_MPI4PY) &&                                             \
    defined(PARALLEL_COMMUNICATOR_BUILDING_MPI4PY)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_API) && defined(PARALLEL_COMMUNICATOR_BUILDING_API)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_API_MPI) &&                                            \
    defined(PARALLEL_COMMUNICATOR_BUILDING_API_MPI)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_API_GLOO) &&                                           \
    defined(PARALLEL_COMMUNICATOR_BUILDING_API_GLOO)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_API_NCCL) &&                                           \
    defined(PARALLEL_COMMUNICATOR_BUILDING_API_NCCL)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#elif defined(PARALLEL_COMMUNICATOR_LIBRARY_API_RCCL) &&                                           \
    defined(PARALLEL_COMMUNICATOR_BUILDING_API_RCCL)
#define PARALLEL_COMMUNICATOR_API __declspec(dllexport)
#else
#define PARALLEL_COMMUNICATOR_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) && __GNUC__ >= 4
#define PARALLEL_COMMUNICATOR_API __attribute__((visibility("default")))
#else
#define PARALLEL_COMMUNICATOR_API
#endif
