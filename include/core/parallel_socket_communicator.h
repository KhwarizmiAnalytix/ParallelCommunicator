
/**
 * @class   parallel_socket_communicator
 * @brief   Process communication using Sockets
 *
 * This is a concrete implementation of parallel_communicator which supports
 * interprocess communication using BSD style sockets.
 * It supports byte swapping for the communication of machines
 * with different endianness.
 *
 * @warning
 * Communication between 32 bit and 64 bit systems is not fully
 * supported. If a type does not have the same length on both
 * systems, this parallel_communicator can not be used to transfer data
 * of that type.
 *
 * @sa
 * parallel_communicator parallel_socket_controller
 */

#ifndef parallel_socket_communicator_h
#define parallel_socket_communicator_h

#include "Core/util/byte_swap.h"  // Needed for xsigmaSwap macros
#include "parallel_communicator.h"

namespace xsigma
{
#ifdef XSIGMA_WORDS_BIGENDIAN
#define xsigmaSwap4 byte_swap::Swap4LE
#define xsigmaSwap4Range byte_swap::Swap4LERange
#define xsigmaSwap8 byte_swap::Swap8LE
#define xsigmaSwap8Range byte_swap::Swap8LERange
#else
#define xsigmaSwap4 byte_swap::Swap4BE
#define xsigmaSwap4Range byte_swap::Swap4BERange
#define xsigmaSwap8 byte_swap::Swap8BE
#define xsigmaSwap8Range byte_swap::Swap8BERange
#endif

class system_client_socket;
class system_server_socket;
class message_buffer;

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_socket_communicator : public parallel_communicator
{
public:
    MACRO_CORE_TYPE(parallel_socket_communicator, parallel_communicator);
    static parallel_socket_communicator* New();
    //@{
    /**
     * Wait for connection on a given port.
     * These methods return 1 on success, 0 on error.
     */
    virtual int WaitForConnection(int port);
    virtual int WaitForConnection(system_server_socket* socket, unsigned long msec = 0);
    //@}

    /**
     * Close a connection.
     */
    virtual void CloseConnection();

    /**
     * Open a connection to host.
     */
    virtual int ConnectTo(const char* hostName, int port);

    //@{
    /**
     * Returns 1 if bytes must be swapped in received ints, floats, etc
     */
    MACRO_CORE_GET(SwapBytesInReceivedData, int);
    //@}

    /**
     * Is the parallel_communicator connected?.
     */
    int GetIsConnected();

    /**
     * Set the number of processes you will be using.
     */
    void SetNumberOfProcesses(int num) override;

    //------------------ Communication --------------------

    //@{
    /**
     * Performs the actual communication.  You will usually use the convenience
     * Send functions defined in the superclass.
     */
    int SendVoidArray(
        const void* data, int64_t length, int type, int remoteHandle, int tag) override;
    int ReceiveVoidArray(void* data, int64_t length, int type, int remoteHandle, int tag) override;
    //@}

    /**
     * This class foolishly breaks the conventions of the superclass, so this
     * overload fixes the method.
     */
    void Barrier() override;

    //@{
    /**
     * This class foolishly breaks the conventions of the superclass, so the
     * default implementations of these methods do not work.  These just give
     * errors instead.
     */
    int BroadcastVoidArray(void* data, int64_t length, int type, int srcProcessId) override;
    int GatherVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     length,
        int         type,
        int         destProcessId) override;
    int GatherVVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     sendLength,
        int64_t*    recvLengths,
        int64_t*    offsets,
        int         type,
        int         destProcessId) override;
    int ScatterVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     length,
        int         type,
        int         srcProcessId) override;
    int ScatterVVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t*    sendLengths,
        int64_t*    offsets,
        int64_t     recvLength,
        int         type,
        int         srcProcessId) override;
    int AllGatherVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type) override;
    int AllGatherVVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     sendLength,
        int64_t*    recvLengths,
        int64_t*    offsets,
        int         type) override;
    int ReduceVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     length,
        int         type,
        int         operation,
        int         destProcessId) override;
    int ReduceVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     length,
        int         type,
        Operation*  operation,
        int         destProcessId) override;
    int AllReduceVoidArray(
        const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation) override;
    int AllReduceVoidArray(
        const void* sendBuffer,
        void*       recvBuffer,
        int64_t     length,
        int         type,
        Operation*  operation) override;
    //@}

    //@{
    /**
     * Set or get the PerformHandshake ivar. If it is on, the parallel_communicator
     * will try to perform a handshake when connected.
     * It is on by default.
     */
    MACRO_CORE_SET_CLAMP(PerformHandshake, bool_type, 0, 1);
    MACRO_PARALLEL_SET_BOOLEAN(PerformHandshake, bool_type);
    MACRO_CORE_GET(PerformHandshake, bool_type);
    //@}

    //@{
    /**
     * Get/Set the output stream to which communications should be
     * logged.  This is intended as a debugging feature.
     */
    virtual void            SetLogStream(::std::ostream* stream);
    virtual ::std::ostream* GetLogStream();
    //@}

    //@{
    /**
     * Log messages to the given file.  The file is truncated unless the
     * second argument is non-zero (default is to truncate).  If the
     * file name is empty or nullptr, logging is disabled.  Returns 0 if
     * the file failed to open, and 1 otherwise.
     */
    virtual int LogToFile(const char* name);
    virtual int LogToFile(const char* name, int append);
    //@}

    //@{
    /**
     * If ReportErrors if false, all xsigmaErrorMacros are suppressed.
     */
    MACRO_CORE_SET(ReportErrors, int);
    MACRO_CORE_GET(ReportErrors, int);
    //@}

    //@{
    /**
     * Get/Set the actual socket used for communication.
     */
    MACRO_PARALLEL_GET_OBJECT(Socket, system_client_socket);
    void SetSocket(system_client_socket*);
    //@}

    /**
     * Performs handshake. This uses system_client_socket::ConnectingSide to decide
     * whether to perform ServerSideHandshake or ClientSideHandshake.
     */
    int Handshake();

    /**
     * Performs ServerSide handshake.
     * One should preferably use Handshake() which calls ServerSideHandshake or
     * ClientSideHandshake as required.
     */
    int ServerSideHandshake();

    /**
     * Performs ClientSide handshake.
     * One should preferably use Handshake() which calls ServerSideHandshake or
     * ClientSideHandshake as required.
     */
    int ClientSideHandshake();

    //@{
    /**
     * Returns true if this side of the socket is the server.  The result
     * is invalid if the socket is not connected.
     */
    MACRO_CORE_GET(IsServer, int);
    //@}

    /**
     * Uniquely identifies the version of this class.  If the versions match,
     * then the socket parallel_communicators should be compatible.
     */
    static int GetVersion();

    /**
     * This flag is cleared before xsigma::command::WrongTagEvent is fired when ever a
     * message with mismatched tag is received. If the handler wants the message
     * to be buffered for later use, it should set this flag to true. In which
     * case the parallel_socket_communicator will buffer the message and it will be
     * automatically processed the next time one does a ReceiveTagged() with a
     * matching tag.
     */
    void BufferCurrentMessage() { this->BufferMessage = true; }

    /**
     * Returns true if there are any messages in the receive buffer.
     */
    bool HasBufferredMessages();

protected:
    parallel_socket_communicator();
    ~parallel_socket_communicator() override;

    system_client_socket* Socket;
    int                   SwapBytesInReceivedData;
    int                   RemoteHas64BitIds;
    bool_type             PerformHandshake;
    int                   IsServer;

    int ReportErrors;

    ::std::ofstream* LogFile;
    ::std::ostream*  LogStream;

    // Wrappers around send/recv calls to implement loops.  Return 1 for
    // success, and 0 for failure.
    int SendTagged(const void* data, int wordSize, int numWords, int tag, const char* logName);
    int ReceiveTagged(void* data, int wordSize, int numWords, int tag, const char* logName);
    int ReceivePartialTagged(void* data, int wordSize, int numWords, int tag, const char* logName);

    int ReceivedTaggedFromBuffer(
        void* data, int wordSize, int numWords, int tag, const char* logName);

    /**
     * Fix byte order for received data.
     */
    void FixByteOrder(void* data, int wordSize, int numWords);

    // Internal utility methods.
    void LogTagged(
        const char* name,
        const void* data,
        int         wordSize,
        int         numWords,
        int         tag,
        const char* logName);
    int  CheckForErrorInternal(int id);
    bool BufferMessage;

private:
    parallel_socket_communicator(const parallel_socket_communicator&) = delete;
    void operator=(const parallel_socket_communicator&)               = delete;

    int SelectSocket(int socket, unsigned long msec);

    // SwapBytesInReceiveData needs an invalid / not set.
    // This avoids checking length of endian handshake.
    enum ErrorIds
    {
        SwapOff = 0,
        SwapOn,
        SwapNotSet
    };

    // One may be tempted to change this to a int64_t, but really an int is
    // enough since we split messages > std::numeric_limits<int>::max().
    int TagMessageLength;

    //  Buffer to save messages received with different tag than requested.
    message_buffer* ReceivedMessageBuffer;
};
}  // namespace xsigma
#endif
