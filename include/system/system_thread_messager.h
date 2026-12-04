/**
 * @class   system_thread_messager
 * @brief   A class for performing inter-thread messaging
 *
 * system_thread_messager is a class that provides support for messaging between
 * threads multithreaded using pthreads or Windows messaging.
 */

#ifndef system_thread_messager_h
#define system_thread_messager_h

#include "Core/common/macros.h"
#include "Core/memory/base_object.h"

#if defined(XSIGMA_USE_PTHREADS)
#include <pthread.h>  // Needed for pthread types
#endif

namespace xsigma
{

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API system_thread_messager : public base_object
{
public:
    MACRO_CORE_TYPE_BASE(system_thread_messager, base_object);
    static system_thread_messager* New();

    /**
     * Wait (block, non-busy) until another thread sends a
     * message.
     */
    void WaitForMessage();

    /**
     * Send a message to all threads who are waiting via
     * WaitForMessage().
     */
    void SendWakeMessage();

    /**
     * pthreads only. If the wait is enabled, the thread who
     * is to call WaitForMessage() will block until a receiver
     * thread is ready to receive.
     */
    void EnableWaitForReceiver();

    /**
     * pthreads only. If the wait is enabled, the thread who
     * is to call WaitForMessage() will block until a receiver
     * thread is ready to receive.
     */
    void DisableWaitForReceiver();

    /**
     * pthreads only.
     * If wait is enable, this will block until one thread is ready
     * to receive a message.
     */
    void WaitForReceiver();

protected:
    system_thread_messager();
    ~system_thread_messager();

#ifdef XSIGMA_USE_PTHREADS
    pthread_mutex_t Mutex;
    pthread_cond_t  PSignal;
#endif

#ifdef XSIGMA_USE_WIN32_THREADS
    xsigmaWindowsHANDLE WSignal;
#endif

private:
    system_thread_messager(const system_thread_messager&) = delete;
    void operator=(const system_thread_messager&)         = delete;
};
}  // namespace xsigma
#endif
