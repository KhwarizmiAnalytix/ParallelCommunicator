
#include "system_thread_messager.h"

#ifdef USE_WIN32_THREADS
#include "core_windows.h"
#endif

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(system_thread_messager);

system_thread_messager::system_thread_messager()
{
#ifdef USE_WIN32_THREADS
    this->WSignal = CreateEvent(0, FALSE, FALSE, 0);
#elif defined(USE_PTHREADS)
    pthread_cond_init(&this->PSignal, nullptr);
    pthread_mutex_init(&this->Mutex, nullptr);
    pthread_mutex_lock(&this->Mutex);
#endif
}

system_thread_messager::~system_thread_messager()
{
#ifdef USE_WIN32_THREADS
    CloseHandle(this->WSignal);
#elif defined(USE_PTHREADS)
    pthread_mutex_unlock(&this->Mutex);
    pthread_mutex_destroy(&this->Mutex);
    pthread_cond_destroy(&this->PSignal);
#endif
}

void system_thread_messager::WaitForMessage()
{
#ifdef USE_WIN32_THREADS
    WaitForSingleObject(this->WSignal, INFINITE);
#elif defined(USE_PTHREADS)
    pthread_cond_wait(&this->PSignal, &this->Mutex);
#endif
}

//----------------------------------------------------------------------------
void system_thread_messager::SendWakeMessage()
{
#ifdef USE_WIN32_THREADS
    SetEvent(this->WSignal);
#elif defined(USE_PTHREADS)
    pthread_cond_broadcast(&this->PSignal);
#endif
}

void system_thread_messager::EnableWaitForReceiver()
{
#if defined(USE_PTHREADS)
    pthread_mutex_lock(&this->Mutex);
#endif
}

void system_thread_messager::WaitForReceiver()
{
#if defined(USE_PTHREADS)
    pthread_mutex_lock(&this->Mutex);
#endif
}

void system_thread_messager::DisableWaitForReceiver()
{
#if defined(USE_PTHREADS)
    pthread_mutex_unlock(&this->Mutex);
#endif
}
}  // namespace parallel_communicator