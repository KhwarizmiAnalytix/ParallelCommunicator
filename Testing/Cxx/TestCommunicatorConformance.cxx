#include "CommunicatorConformance.h"
#include "local_runtime.h"

// Runs the conformance sequence on the single-process backend.
int TestCommunicatorConformance(int, char*[])
{
    parallel_communicator::local_runtime runtime;
    return ExerciseCommunicatorConformance(runtime.world());
}
