#include <chrono>
#include <thread>

#include "Core/util/exception.h"
#include "parallel_threaded_task_queue.h"

int TestThreadedTaskQueue(int, char*[])
{
    parallel_threaded_task_queue<double, int, double> queue(
        [](int i, double v)
        {
            XSIGMA_LOGF(INFO, "hey: %d, %f", i, v);
            return i * v;
        },
        false,
        2,
        1);
    queue.Push(1, 1.0);
    queue.Push(2, 2.0);
    queue.Push(3, 3.0);

    while (!queue.IsEmpty())
    {
        double r;
        if (queue.Pop(r))
        {
            XSIGMA_LOGF(INFO, "result: %f", r);
        }
        else
        {
            XSIGMA_LOGF(ERROR, "failed to pop!");
        }
    }

    parallel_threaded_task_queue<void, int> queue2(
        [](int id) -> void { XSIGMA_LOGF(INFO, "hi: %d", id); });
    queue2.Push(0);
    queue2.Push(1);
    queue2.Push(2);
    queue2.Flush();
    return EXIT_SUCCESS;
}
