namespace parallel_communicator
{
class parallel_multi_process_controller;

// Runs the given multi process controller through the ropes.  Returns
// value is 0 on success (so that it may be passed back from the main
// application.
int ExerciseMultiProcessController(parallel_multi_process_controller* controller);
}  // namespace parallel_communicator
