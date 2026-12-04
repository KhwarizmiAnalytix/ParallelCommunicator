/**
 * @class   xsigmaMPIController
 * @brief   Process communication using MPI
 *
 * xsigmaMPIController is a concrete class which implements the
 * abstract multi-process control methods defined in parallel_multi_process_controller
 * using MPI (Message Passing Interface)
 * cf. Using MPI / Portable Parallel Programming with the Message-Passing
 * Interface, Gropp et al, MIT Press.
 * It also provide functionality specific to MPI and not present in
 * parallel_multi_process_controller.
 * Before any MPI communication can occur Initialize() must be called
 * by all processes. It is required to be called once, controllers
 * created after this need not call Initialize().
 * At the end of the program Finalize() must be called by all
 * processes.
 *
 * The use of user-defined parallel_communicators are supported with the
 * CreateSubController method.  Note that a duplicate of the user defined
 * parallel_communicator is used for internal communications (RMIs).  This parallel_communicator
 * has the same properties as the user one except that it has a new context
 * which prevents the two parallel_communicators from interfering with each other.
 *
 * @sa
 * xsigmaOutputPort xsigmaInputPort  parallel_multi_process_controller
 * xsigmaMPICommunicator parallel_process_group
 */

#ifndef xsigmaMPIController_h
#define xsigmaMPIController_h

#include "ParallelMPIModule.h"  // For export macro
#include "parallel_multi_process_controller.h"
// Do not remove this header file. This class contains methods
// which take arguments defined in  xsigmaMPICommunicator.h by
// reference.
#include "xsigmaMPICommunicator.h"  // Needed for direct access to parallel_communicator

namespace xsigma
{
class PARALLELMPI_EXPORT xsigmaMPIController : public parallel_multi_process_controller
{
public:
    static xsigmaMPIController* New();
    MACRO_CORE_TYPE(xsigmaMPIController, parallel_multi_process_controller);

    /**
     * This method is for setting up the processes.
     * It needs to be called only once during program execution.
     * Calling it more than once will have no effect. Controllers
     * created after this call will be initialized automatically
     * (i.e. they will have the proper LocalProcessId and NumberOfProcesses).
     * The addresses of argc and argv should be passed to this method
     * otherwise command line arguments will not be correct (because
     * usually MPI implementations add their own arguments during
     * startup).
     */
    virtual void Initialize(int* argc, char*** argv) override { this->Initialize(argc, argv, 0); }

    virtual void Initialize(
        int* XSIGMA_UNUSED(argc), char*** XSIGMA_UNUSED(argv), int initializedExternally) override;

    /**
     * Same as Initialize(0, 0, 1). Mainly for calling from wrapped languages.
     */
    virtual void Initialize();

    /**
     * This method is for cleaning up and has to be called before
     * the end of the program if MPI was initialized with
     * Initialize()
     */
    virtual void Finalize() override { this->Finalize(0); }

    virtual void Finalize(int finalizedExternally) override;

    /**
     * Execute the SingleMethod (as define by SetSingleMethod) using
     * this->NumberOfProcesses processes.
     */
    virtual void SingleMethodExecute() override;

    /**
     * Execute the MultipleMethods (as define by calling SetMultipleMethod
     * for each of the required this->NumberOfProcesses methods) using
     * this->NumberOfProcesses processes.
     */
    virtual void MultipleMethodExecute() override;

    /**
     * Given an MPI error code, return a string which contains
     * an error message. This string has to be freed by the user.
     */
    static char* ErrorString(int err);

    /**
     * MPIController uses this parallel_communicator in all sends and
     * receives. By default, MPI_COMM_WORLD is used.
     * THIS SHOULD ONLY BE CALLED ON THE PROCESSES INCLUDED
     * IN THE COMMUNICATOR. FOR EXAMPLE, IF THE COMMUNICATOR
     * CONTAINS PROCESSES 0 AND 1, INVOKING THIS METHOD ON
     * ANY OTHER PROCESS WILL CAUSE AN MPI ERROR AND POSSIBLY
     * LEAD TO A CRASH.
     */
    void SetCommunicator(xsigmaMPICommunicator* comm);

    virtual xsigmaMPIController* CreateSubController(parallel_process_group* group) override;

    virtual xsigmaMPIController* PartitionController(int localColor, int localKey) override;

    /**
     * This method sends data to another process (non-blocking).
     * Tag eliminates ambiguity when multiple sends or receives
     * exist in the same process. The last argument,
     * xsigmaMPICommunicator::Request& req can later be used (with
     * req.Test() ) to test the success of the message. Return values
     * are 1 for success and 0 otherwise.
     * Note: These methods delegate to the parallel_communicator
     */
    int NoBlockSend(
        const int*                      data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
    int NoBlockSend(
        const unsigned long*            data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
    int NoBlockSend(
        const char*                     data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
    int NoBlockSend(
        const unsigned char*            data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
    int NoBlockSend(
        const float*                    data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
    int NoBlockSend(
        const double*                   data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
#ifdef __XSIGMA_USE_64BIT_IDS__
    int NoBlockSend(
        const int64_t*                  data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockSend(data, length, remoteProcessId, tag, req);
    }
#endif

    /**
     * This method receives data from a corresponding send (non-blocking).
     * The last argument,
     * xsigmaMPICommunicator::Request& req can later be used (with
     * req.Test() ) to test the success of the message. Return values are
     * 1 for success and 0 otherwise.
     * Note: These methods delegate to the parallel_communicator
     */
    int NoBlockReceive(
        int* data, int length, int remoteProcessId, int tag, xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
    int NoBlockReceive(
        unsigned long*                  data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
    int NoBlockReceive(
        char* data, int length, int remoteProcessId, int tag, xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
    int NoBlockReceive(
        unsigned char*                  data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
    int NoBlockReceive(
        float* data, int length, int remoteProcessId, int tag, xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
    int NoBlockReceive(
        double* data, int length, int remoteProcessId, int tag, xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
#ifdef __XSIGMA_USE_64BIT_IDS__
    int NoBlockReceive(
        int64_t*                        data,
        int                             length,
        int                             remoteProcessId,
        int                             tag,
        xsigmaMPICommunicator::Request& req)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->NoBlockReceive(data, length, remoteProcessId, tag, req);
    }
#endif

    /**
     * Nonblocking test for a message.  Inputs are: source -- the source rank
     * or ANY_SOURCE; tag -- the tag value.  Outputs are:
     * flag -- True if a message matches; actualSource -- the rank
     * sending the message (useful if ANY_SOURCE is used) if flag is True
     * and actualSource isn't nullptr; size -- the length of the message in
     * bytes if flag is true (only set if size isn't nullptr). The return
     * value is 1 for success and 0 otherwise.
     * Note: These methods delegate to the parallel_communicator
     */
    int Iprobe(int source, int tag, int* flag, int* actualSource)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource);
    }
    int Iprobe(int source, int tag, int* flag, int* actualSource, int* type, int* size)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource, type, size);
    }
    int Iprobe(int source, int tag, int* flag, int* actualSource, unsigned long* type, int* size)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource, type, size);
    }
    int Iprobe(int source, int tag, int* flag, int* actualSource, const char* type, int* size)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource, type, size);
    }
    int Iprobe(int source, int tag, int* flag, int* actualSource, float* type, int* size)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource, type, size);
    }
    int Iprobe(int source, int tag, int* flag, int* actualSource, double* type, int* size)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)
            ->Iprobe(source, tag, flag, actualSource, type, size);
    }

    /**
     * Given the request objects of a set of non-blocking operations
     * (send and/or receive) this method blocks until all requests are complete.
     * Note: This method delegates to the parallel_communicator
     */
    int WaitAll(const int count, xsigmaMPICommunicator::Request requests[])
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)->WaitAll(count, requests);
    }

    /**
     * Blocks until *one* of the specified requests in the given request array
     * completes. Upon return, the index in the array of the completed request
     * object is returned through the argument list.
     * Note: this method delegates to the parallel_communicator
     */
    int WaitAny(const int count, xsigmaMPICommunicator::Request requests[], int& idx)
        XSIGMA_SIZEHINT(requests, count)
    {
        return ((xsigmaMPICommunicator*)parallel_communicator_)->WaitAny(count, requests, idx);
    }

    /**
     * Blocks until *one or more* of the specified requests in the given request
     * request array completes. Upon return, the list of handles that have
     * completed is stored in the completed xsigmaIntArray.
     */
    int WaitSome(
        const int count, xsigmaMPICommunicator::Request requests[], std::vector<int>& completed)
        XSIGMA_SIZEHINT(requests, count);

    /**
     * Returns true iff *all* of the communication request objects are complete.
     */
    bool TestAll(const int count, xsigmaMPICommunicator::Request requests[]);

    /**
     * Returns true iff at least *one* of the communication request objects is
     * complete. The index of the completed request, w.r.t. the requests array, is
     * reflected in the out parameter idx. Otherwise, if none of the communication
     * requests are complete false is returned.
     */
    bool TestAny(const int count, xsigmaMPICommunicator::Request requests[], int& idx)
        XSIGMA_SIZEHINT(requests, count);

    /**
     * Return true iff *one or more* of the parallel_communicator request objects is
     * complete. The indices of the completed requests, w.r.t. the requests array,
     * are given in the completed user-supplied xsigmaIntArray.
     */
    bool TestSome(
        const int count, xsigmaMPICommunicator::Request requests[], std::vector<int>& completed)
        XSIGMA_SIZEHINT(requests, count);

    static const char* GetProcessorName();

    /**
     * When set to 1, TriggerRMI uses Ssend() instead of Send() calls.
     * Off (0) by default.
     */
    static void SetUseSsendForRMI(int use_send)
    {
        xsigmaMPIController::UseSsendForRMI = (use_send != 0) ? 1 : 0;
    }
    static int GetUseSsendForRMI() { return xsigmaMPIController::UseSsendForRMI; }

protected:
    xsigmaMPIController();
    ~xsigmaMPIController();

    // Set the parallel_communicator to comm and call InitializeNumberOfProcesses()
    void InitializeCommunicator(xsigmaMPICommunicator* comm);

    // Duplicate the current parallel_communicator, creating RMICommunicator
    void InitializeRMICommunicator();

    /**
     * Implementation for TriggerRMI() provides subclasses an opportunity to
     * modify the behaviour eg. MPIController provides ability to use Ssend
     * instead of Send.
     */
    virtual void TriggerRMIInternal(
        int remoteProcessId, void* arg, int argLength, int rmiTag, bool propagate) override;

    // MPI parallel_communicator created when Initialize() called.
    // This is a copy of MPI_COMM_WORLD but uses a new
    // context, i.e. even if the tags are the same, the
    // RMI messages will not interfere with user level
    // messages.
    static xsigmaMPICommunicator* WorldRMICommunicator;

    friend class xsigmaMPIOutputWindow;

    // Initialize only once.
    static int Initialized;

    static char ProcessorName[];

    /**
     * When set, TriggerRMI uses Ssend instead of Send.
     */
    static int UseSsendForRMI;

private:
    xsigmaMPIController(const xsigmaMPIController&) = delete;
    void operator=(const xsigmaMPIController&)      = delete;
};
}  // namespace xsigma
#endif
