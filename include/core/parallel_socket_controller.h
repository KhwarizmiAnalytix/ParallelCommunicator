
/**
 * @class   parallel_socket_controller
 * @brief   Process communication using Sockets
 *
 * This is a concrete implementation of parallel_multi_process_controller.
 * It supports one-to-one communication using sockets. Note that
 * process 0 will always correspond to self and process 1 to the
 * remote process. This class is best used with ports.
 *
 * @bug
 * Note that because process 0 will always correspond to self, this class breaks
 * assumptions usually implied when using ad-hoc polymorphism.  That is, the
 * parallel_socket_controller will behave differently than other subclasses of
 * parallel_multi_process_controller.  If you upcast parallel_socket_controller to
 * parallel_multi_process_controller and send it to a method that does not know that the
 * object is actually a parallel_socket_controller, the object may not behave as
 * intended.  For example, if that oblivious class chose to identify a "root"
 * based on the local process id, then both sides of the controller will think
 * they are the root (and that will probably lead to deadlock).  If you plan to
 * upcast to parallel_multi_process_controller, you should probably use the
 * CreateCompliantController instead.
 *
 * @sa
 * parallel_multi_process_controller parallel_socket_communicator xsigmaInputPort xsigmaOutputPort
 */

#ifndef parallel_socket_controller_h
#define parallel_socket_controller_h

#include "parallel_multi_process_controller.h"

namespace xsigma
{
class parallel_socket_communicator;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_socket_controller : public parallel_multi_process_controller
{
public:
    MACRO_CORE_TYPE(parallel_socket_controller, parallel_multi_process_controller);
    static parallel_socket_controller* New();

    /**
     * This method is for initialiazing sockets.
     * One of these is REQUIRED for Windows.
     */
    void         Initialize(int* argc, char*** argv, int) override { this->Initialize(argc, argv); }
    void         Initialize(int* argc, char*** argv) override;
    virtual void Initialize() { this->Initialize(nullptr, nullptr); }

    /**
     * Does not apply to sockets. Does nothing.
     */
    void Finalize() override {}
    void Finalize(int) override {}

    /**
     * Does not apply to sockets. Does nothing.
     */
    void SingleMethodExecute() override {}

    /**
     * Does not apply to sockets.  Does nothing.
     */
    void MultipleMethodExecute() override {}

    /**
     * Wait for connection on a given port, forwarded
     * to the parallel_communicator
     */
    virtual int WaitForConnection(int port);

    /**
     * Close a connection, forwarded
     * to the parallel_communicator
     */
    virtual void CloseConnection();

    /**
     * Open a connection to a give machine, forwarded
     * to the parallel_communicator
     */
    virtual int ConnectTo(const char* hostName, int port);

    int GetSwapBytesInReceivedData();

    /**
     * Set the parallel_communicator used in normal and rmi communications.
     */
    void SetCommunicator(parallel_socket_communicator* comm);

    /**
     * FOOLISH MORTALS!  Thou hast forsaken the sacred laws of ad-hoc polymorphism
     * when thou broke a critical assumption of the superclass (namely, each
     * process has thine own id).  The time frame to fix thy error has passed.
     * Too much code has come to rely on this abhorrent behavior.  Instead, we
     * offer this gift: a method for creating an equivalent parallel_communicator with
     * correct process id semantics.  The calling code is responsible for
     * deleting this controller.
     */
    parallel_multi_process_controller* CreateCompliantController();

    enum Consts
    {
        ENDIAN_TAG     = 1010580540,  // 0x3c3c3c3c
        IDTYPESIZE_TAG = 1027423549,  // 0x3d3d3d3d
        VERSION_TAG    = 1044266558,  // 0x3e3e3e3e
        HASH_TAG       = 0x3f3f3f3f
    };

protected:
    parallel_socket_controller();
    ~parallel_socket_controller() override;
    // Initialize only once, finialize on destruction.
    static int Initialized;

private:
    parallel_socket_controller(const parallel_socket_controller&) = delete;
    void operator=(const parallel_socket_controller&)             = delete;
};
}  // namespace xsigma
#endif  // parallel_socket_controller_h
