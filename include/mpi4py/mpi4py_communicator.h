// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   mpi4py_communicator
 * @brief   Class for bridging MPI4Py with mpi_communicator.
 *
 *
 * This class can be used to convert between this package and MPI4Py parallel_communicators.
 *
 * @sa
 * mpi_communicator
 */

#ifndef mpi4py_communicator_h
#define mpi4py_communicator_h
#if !defined(__PARALLEL_COMMUNICATOR_WRAP__) || defined(__PARALLEL_COMMUNICATOR_WRAP_PYTHON__)

#include "macros.h"
#include <Python.h>  // For PyObject*; must be first

namespace parallel_communicator
{
class mpi_communicator;

#define PARALLEL_COMMUNICATOR_LIBRARY_MPI4PY
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_MPI4PY

class PARALLEL_COMMUNICATOR_API mpi4py_communicator
{
public:
    MACRO_OBJECT_LIFETIME(mpi4py_communicator);

    static mpi4py_communicator* New();
    mpi4py_communicator();
    virtual ~mpi4py_communicator() = default;

    /**
     * Convert a parallel_communicator into an mpi4py parallel_communicator.
     */
    static PyObject* convert_to_python(mpi_communicator* comm);

    /**
     * Convert an mpi4py parallel_communicator into a parallel_communicator.
     */
    static mpi_communicator* convert_from_python(PyObject* comm);

private:
    mpi4py_communicator(const mpi4py_communicator&) = delete;
    void operator=(const mpi4py_communicator&)      = delete;
};
}  // namespace parallel_communicator
#endif
#endif
