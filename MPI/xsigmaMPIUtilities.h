#ifndef xsigmaMPIUtilities_h
#define xsigmaMPIUtilities_h

#include "ParallelMPIModule.h"  // For export macro

namespace xsigma
{
// Forward declarations
class xsigmaMPIController;

namespace xsigmaMPIUtilities
{
// Description:
// Rank 0 prints the user-supplied formatted message to stdout.
// This method works just like printf, but, requires an additional
// argument to specify the MPI controller for the application.
// NOTE: This is a collective operation, all ranks in the given parallel_communicator
// must call this method.
PARALLELMPI_EXPORT void Printf(xsigmaMPIController* comm, const char* format, ...);

// Description:
// Each rank, r_0 to r_{N-1}, prints the formatted message to stdout in
// rank order. That is, r_i prints the supplied message right after r_{i-1}.
// NOTE: This is a collective operation, all ranks in the given parallel_communicator
// must call this method.
PARALLELMPI_EXPORT void SynchronizedPrintf(xsigmaMPIController* comm, const char* format, ...);

}  // END namespace xsigmaMPIUtilities
}  // namespace xsigma
#endif  // xsigmaMPIUtilities_h
// XSIGMA-HeaderTest-Exclude: xsigmaMPIUtilities.h
