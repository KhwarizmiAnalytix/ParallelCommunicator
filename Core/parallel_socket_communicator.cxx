#include "parallel_socket_communicator.h"

#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <vector>

#include "common/xsigma_type_traits.h"
#include "parallel_socket_controller.h"
#include "system_client_socket.h"
#include "system_server_socket.h"

// Uncomment the following line to help with debugging. When
// ENABLE_SYNCHRONIZED_COMMUNICATION is defined, every Send() blocks until the
// receive is successful.
//#define ENABLE_SYNCHRONIZED_COMMUNICATION
namespace xsigma
{
class xsigmaMessageBuffer
{
public:
    typedef std::vector<char>        MessageType;
    typedef std::list<MessageType>   QueueType;
    typedef std::map<int, QueueType> BufferType;
    BufferType                       Buffer;  // key --> tag, value-->queue of messages.

    bool HasBufferredMessages() { return !this->Buffer.empty(); }

    bool HasMessage(int tag)
    {
        BufferType::iterator iter = this->Buffer.find(tag);
        if (iter == this->Buffer.end())
        {
            return false;
        }
        return (!iter->second.empty());
    }

    void Push(int tag, int numchars, char* data)
    {
        this->Buffer[tag].push_back(MessageType());
        MessageType& msg = this->Buffer[tag].back();
        msg.insert(msg.end(), data, (data + numchars));
    }

    void Pop(int tag)
    {
        this->Buffer[tag].pop_front();
        if (this->Buffer[tag].empty())
        {
            this->Buffer.erase(tag);
        }
    }

    MessageType& Head(int tag) { return this->Buffer[tag].front(); }
};
}  // namespace xsigma

#define parallel_socket_communicatorErrorMacro(msg) \
    if (this->ReportErrors)                         \
    {                                               \
        XSIGMA_THROW(msg)                           \
    }

// The handshake checks that the client and server are using the same
// version of this source file.  It first compares a fixed integer
// hash identifier to make sure the hash algorithms match.  Then it
// compares hash strings.  Note that the integer id exchange used to
// represent the CVS revision number of this file, so the value must
// be larger than the last revision which used that strategy.
#define parallel_socket_communicatorHashId 100 /* MD5 */
#include "parallel_macros.h"
#include "parallel_socket_communicatorHash.h"

namespace xsigma
{
MACRO_CORE_STANDARD_NEW(parallel_socket_communicator);
MACRO_PARALLEL_CXX_SET_OBJECT(parallel_socket_communicator, Socket, Socket, system_client_socket);
//----------------------------------------------------------------------------
parallel_socket_communicator::parallel_socket_communicator()
{
    this->Socket                  = nullptr;
    this->number_of_processes_    = 2;
    this->SwapBytesInReceivedData = parallel_socket_communicator::SwapNotSet;
    this->RemoteHas64BitIds       = -1;  // Invalid until handshake.
    this->PerformHandshake        = 1;
    this->IsServer                = 0;
    this->LogStream               = nullptr;
    this->LogFile                 = nullptr;
    this->TagMessageLength        = 0;
    this->BufferMessage           = false;

    this->ReportErrors          = 1;
    this->ReceivedMessageBuffer = new xsigmaMessageBuffer();
}

//----------------------------------------------------------------------------
parallel_socket_communicator::~parallel_socket_communicator()
{
    SetSocket(nullptr);
    SetLogStream(nullptr);
    delete this->ReceivedMessageBuffer;
    this->ReceivedMessageBuffer = nullptr;
}

//----------------------------------------------------------------------------
void parallel_socket_communicator::SetLogStream(std::ostream* stream)
{
    if (this->LogStream != stream)
    {
        // If the log stream is our own log file, close the file.
        if (this->LogFile && this->LogFile == this->LogStream)
        {
            delete this->LogFile;
            this->LogFile = nullptr;
        }

        // Use the given log stream.
        this->LogStream = stream;
    }
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::GetIsConnected()
{
    if (this->Socket)
    {
        return this->Socket->GetConnected();
    }
    return 0;
}

//----------------------------------------------------------------------------
void parallel_socket_communicator::SetNumberOfProcesses(int XSIGMA_UNUSED(num))
{
    XSIGMA_THROW("Can not change the number of processes.");
}

//----------------------------------------------------------------------------
std::ostream* parallel_socket_communicator::GetLogStream()
{
    return this->LogStream;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::LogToFile(const char* name)
{
    return this->LogToFile(name, 0);
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::LogToFile(const char* name, int append)
{
    // Close old logging file.
    delete this->LogFile;
    this->LogFile   = nullptr;
    this->LogStream = nullptr;

    // Log to given file, if any.
    if (name && name[0])
    {
        this->LogFile =
            new std::ofstream(name, (std::ios::out | (append ? std::ios::ate : std::ios::trunc)));
        if (!this->LogFile)
        {
            return 0;
        }
        if (!*this->LogFile)
        {
            delete this->LogFile;
            this->LogFile = nullptr;
            return 0;
        }
        this->LogStream = this->LogFile;
    }
    return 1;
}

//-----------------------------------------------------------------------------
int parallel_socket_communicator::SendVoidArray(
    const void* data, int64_t length, int type, int remoteProcessId, int tag)
{
    if (this->CheckForErrorInternal(remoteProcessId))
    {
        return 0;
    }

#ifdef __XSIGMA_USE_64BIT_IDS__
    // Special case for type ids.  If the remote does not have 64 bit ids, we
    // need to convert them before sending them.
    if ((type == XSIGMA_ID_TYPE) && !this->RemoteHas64BitIds)
    {
        std::vector<int> newData;
        newData.resize(length);
        std::copy(
            reinterpret_cast<const int64_t*>(data),
            reinterpret_cast<const int64_t*>(data) + length,
            newData.begin());
        return this->SendVoidArray(&newData[0], length, XSIGMA_INT, remoteProcessId, tag);
    }
#endif

    int         typeSize;
    std::string typeName;
    switch (type)
    {
        MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT);
                                typeName = xsigma::type_traits<XSIGMA_TT>().sized_name());
    default:
        XSIGMA_LOG_WARNING("Invalid data type " << type);
        typeSize = 1;
        typeName = "???";
        break;
    }
    // Special case for logging.
    if (type == XSIGMA_CHAR)
    {
        typeName = "char";
    }

    const char* byteData = reinterpret_cast<const char*>(data);
    int         maxSend  = std::numeric_limits<int>::max() / typeSize;
    // If sending an array longer than the maximum number that can be held
    // in an integer, break up the array into pieces.
    while (length >= maxSend)
    {
        if (!this->SendTagged(byteData, typeSize, maxSend, tag, typeName.c_str()))
        {
            return 0;
        }
        byteData += maxSend * typeSize;
        length -= maxSend;
    }
    if (!this->SendTagged(byteData, typeSize, length, tag, typeName.c_str()))
    {
        return 0;
    }
#ifdef ENABLE_SYNCHRONIZED_COMMUNICATION
    int status[3] = {0, 0, 0};
    this->ReceiveTagged(status, sizeof(int), 3, 9876543, "ENABLE_SYNCHRONIZED_COMMUNICATION#1");
    assert(status[0] == 9876543 && status[2] == 9876544 && (status[1] == 1 || status[1] == 2));
    this->SendTagged(status, sizeof(int), 3, 9876544, "ENABLE_SYNCHRONIZED_COMMUNICATION#2");
#endif
    return 1;
}

//-----------------------------------------------------------------------------
inline int64_t parallel_socket_communicatorMin(int64_t a, int64_t b)
{
    return (a < b) ? a : b;
}

//-----------------------------------------------------------------------------
int parallel_socket_communicator::ReceiveVoidArray(
    void* data, int64_t length, int type, int remoteProcessId, int tag)
{
    this->count_ = 0;
    if (this->CheckForErrorInternal(remoteProcessId))
    {
        return 0;
    }

#ifdef __XSIGMA_USE_64BIT_IDS__
    // Special case for type ids.  If the remote does not have 64 bit ids, we
    // need to convert them before sending them.
    if ((type == XSIGMA_ID_TYPE) && !this->RemoteHas64BitIds)
    {
        std::vector<int> newData;
        newData.resize(length);
        int retval = this->ReceiveVoidArray(&newData[0], length, XSIGMA_INT, remoteProcessId, tag);
        std::copy(newData.begin(), newData.end(), reinterpret_cast<int64_t*>(data));
        return retval;
    }
#endif

    int         typeSize;
    std::string typeName;
    switch (type)
    {
        MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT);
                                typeName = xsigma::type_traits<XSIGMA_TT>().sized_name());
    default:
        XSIGMA_LOG_WARNING("Invalid data type " << type);
        typeSize = 1;
        typeName = "???";
        break;
    }
    // Special case for logging.
    if (type == XSIGMA_CHAR)
    {
        typeName = "char";
    }

    char* byteData   = reinterpret_cast<char*>(data);
    int   maxReceive = std::numeric_limits<int>::max() / typeSize;
    // If receiving an array longer than the maximum number that can be held
    // in an integer, break up the array into pieces.
    int ret = 0;
    while (this->ReceiveTagged(
        byteData,
        typeSize,
        parallel_socket_communicatorMin(maxReceive, length),
        tag,
        typeName.c_str()))
    {
        this->count_ += this->TagMessageLength;
        byteData += this->TagMessageLength * typeSize;
        length -= this->TagMessageLength;
        if (this->TagMessageLength < maxReceive)
        {
            // words_received in this packet is exactly equal to maxReceive, then it
            // means that the sender is sending at least one more packet for this
            // message. Otherwise, we have received all the packets for this message
            // and we no longer need to iterate.
            ret = 1;
            break;
        }
    }

    // Some crazy special crud for RMIs that may one day screw someone up in
    // a weird way.  No, I did not write this, but I'm sure there is code that
    // relies on it.
    // (This is setting the process id for the sender in the message).
    if (ret && (tag == parallel_multi_process_controller::RMI_TAG))
    {
        int* idata = reinterpret_cast<int*>(data);
        idata[2]   = 1;
        byte_swap::SwapLE(&idata[2]);
    }

#ifdef ENABLE_SYNCHRONIZED_COMMUNICATION
    int status[3]       = {9876543, 1, 9876544};
    int other_status[3] = {-1, -1, -1};
    assert(
        this->SendTagged(status, sizeof(int), 3, 9876543, "ENABLE_SYNCHRONIZED_COMMUNICATION#1"));
    assert(this->ReceiveTagged(
        other_status, sizeof(int), 3, 9876544, "ENABLE_SYNCHRONIZED_COMMUNICATION#2"));
    assert(
        other_status[0] == status[0] && other_status[1] == status[1] &&
        other_status[2] == status[2]);
#endif

    return ret;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::Handshake()
{
    if (!this->Socket)
    {
        XSIGMA_THROW("No socket set. Cannot perform handshake.");
        return 0;
    }

    if (this->Socket->GetConnectingSide())
    {
        return this->ClientSideHandshake();
    }
    else
    {
        return this->ServerSideHandshake();
    }
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ServerSideHandshake()
{
    this->IsServer = 1;
    if (this->PerformHandshake)
    {
        // Handshake to determine if the client machine has the same endianness
        char clientIsBE;
        if (!this->ReceiveTagged(
                &clientIsBE,
                static_cast<int>(sizeof(char)),
                1,
                parallel_socket_controller::ENDIAN_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro("Endian handshake failed.");
            return 0;
        }
        XSIGMA_CHECK_DEBUG("Client is " << (clientIsBE ? "big" : "little") << "-endian");

#ifdef XSIGMA_WORDS_BIGENDIAN
        char IAmBE = 1;
#else
        char IAmBE = 0;
#endif
        XSIGMA_CHECK_DEBUG("I am " << (IAmBE ? "big" : "little") << "-endian");
        if (!this->SendTagged(
                &IAmBE,
                static_cast<int>(sizeof(char)),
                1,
                parallel_socket_controller::ENDIAN_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro("Endian handshake failed.");
            return 0;
        }

        if (clientIsBE != IAmBE)
        {
            this->SwapBytesInReceivedData = parallel_socket_communicator::SwapOn;
        }
        else
        {
            this->SwapBytesInReceivedData = parallel_socket_communicator::SwapOff;
        }

        // Check to make sure the client and server have the same version of the
        // socket parallel_communicator.
        int myVersion = parallel_socket_communicator::GetVersion();
        int clientVersion;
        if (!this->ReceiveTagged(
                &clientVersion,
                static_cast<int>(sizeof(int)),
                1,
                parallel_socket_controller::VERSION_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro(
                "Version handshake failed.  "
                "Perhaps there is a client/server version mismatch.");
            return 0;
        }
        if (!this->SendTagged(
                &myVersion,
                static_cast<int>(sizeof(int)),
                1,
                parallel_socket_controller::VERSION_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro(
                "Version handshake failed.  "
                "Perhaps there is a client/server version mismatch.");
            return 0;
        }
        if (myVersion != clientVersion)
        {
            parallel_socket_communicatorErrorMacro("Client/server version mismatch.");
            return 0;
        }

        // Compare hashes of this source file from each side.
        const char myHash[] = parallel_socket_communicatorHash;
        char       clientHash[sizeof(myHash)];
        if (!this->ReceiveTagged(
                &clientHash,
                1,
                static_cast<int>(sizeof(clientHash)),
                parallel_socket_controller::HASH_TAG,
                nullptr) ||
            !this->SendTagged(
                &myHash,
                1,
                static_cast<int>(sizeof(myHash)),
                parallel_socket_controller::HASH_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro(
                "Version hash handshake failed.  "
                "Perhaps there is a client/server version mismatch.");
            return 0;
        }
        if (strncmp(myHash, clientHash, sizeof(myHash) - 1) != 0)
        {
            parallel_socket_communicatorErrorMacro("Client/server version hash mismatch.");
            return 0;
        }

        // Handshake to determine if remote has 64 bit ids.
#ifdef __XSIGMA_USE_64BIT_IDS__
        int IHave64BitIds = 1;
#else
        int IHave64BitIds = 0;
#endif
        if (!this->ReceiveTagged(
                &(this->RemoteHas64BitIds),
                static_cast<int>(sizeof(int)),
                1,
                parallel_socket_controller::IDTYPESIZE_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro("Id Type Size handshake failed.");
            return 0;
        }
        XSIGMA_CHECK_DEBUG("Remote has 64 bit ids: " << this->RemoteHas64BitIds);
        if (!this->SendTagged(
                &IHave64BitIds,
                static_cast<int>(sizeof(int)),
                1,
                parallel_socket_controller::IDTYPESIZE_TAG,
                nullptr))
        {
            parallel_socket_communicatorErrorMacro("Id Type Size handshake failed.");
            return 0;
        }
    }
    return 1;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ClientSideHandshake()
{
    this->IsServer = 0;
    if (!this->PerformHandshake)
    {
        return 1;
    }

    // Handshake to determine if the server machine has the same endianness
#ifdef XSIGMA_WORDS_BIGENDIAN
    char IAmBE = 1;
#else
    char IAmBE = 0;
#endif
    XSIGMA_CHECK_DEBUG("I am " << (IAmBE ? "big" : "little") << "-endian");
    if (!this->SendTagged(
            &IAmBE,
            static_cast<int>(sizeof(char)),
            1,
            parallel_socket_controller::ENDIAN_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro("Endian handshake failed.");
        return 0;
    }

    char serverIsBE;
    if (!this->ReceiveTagged(
            &serverIsBE,
            static_cast<int>(sizeof(char)),
            1,
            parallel_socket_controller::ENDIAN_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro("Endian handshake failed.");
        return 0;
    }
    XSIGMA_CHECK_DEBUG("Server is " << (serverIsBE ? "big" : "little") << "-endian");

    if (serverIsBE != IAmBE)
    {
        this->SwapBytesInReceivedData = parallel_socket_communicator::SwapOn;
    }
    else
    {
        this->SwapBytesInReceivedData = parallel_socket_communicator::SwapOff;
    }

    // Check to make sure the client and server have the same version of the
    // socket parallel_communicator.
    int myVersion = parallel_socket_communicator::GetVersion();
    int serverVersion;
    if (!this->SendTagged(
            &myVersion,
            static_cast<int>(sizeof(int)),
            1,
            parallel_socket_controller::VERSION_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro(
            "Version handshake failed.  "
            "Perhaps there is a client/server version mismatch.");
        return 0;
    }
    if (!this->ReceiveTagged(
            &serverVersion,
            static_cast<int>(sizeof(int)),
            1,
            parallel_socket_controller::VERSION_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro(
            "Version handshake failed.  "
            "Perhaps there is a client/server version mismatch.");
        return 0;
    }
    if (myVersion != serverVersion)
    {
        parallel_socket_communicatorErrorMacro("Client/server version mismatch.");
        return 0;
    }

    // Compare hashes of this source file from each side.
    const char myHash[] = parallel_socket_communicatorHash;
    char       serverHash[sizeof(myHash)];
    if (!this->SendTagged(
            &myHash,
            1,
            static_cast<int>(sizeof(myHash)),
            parallel_socket_controller::HASH_TAG,
            nullptr) ||
        !this->ReceiveTagged(
            &serverHash,
            1,
            static_cast<int>(sizeof(serverHash)),
            parallel_socket_controller::HASH_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro(
            "Version hash handshake failed.  "
            "Perhaps there is a client/server version mismatch.");
        return 0;
    }
    if (strncmp(myHash, serverHash, sizeof(myHash) - 1) != 0)
    {
        parallel_socket_communicatorErrorMacro("Client/server version hash mismatch.");
        return 0;
    }

    // Handshake to determine if remote has 64 bit ids.
#ifdef __XSIGMA_USE_64BIT_IDS__
    int IHave64BitIds = 1;
#else
    int IHave64BitIds = 0;
#endif
    if (!this->SendTagged(
            &IHave64BitIds,
            static_cast<int>(sizeof(int)),
            1,
            parallel_socket_controller::IDTYPESIZE_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro("Id Type Size handshake failed.");
        return 0;
    }
    if (!this->ReceiveTagged(
            &(this->RemoteHas64BitIds),
            static_cast<int>(sizeof(int)),
            1,
            parallel_socket_controller::IDTYPESIZE_TAG,
            nullptr))
    {
        parallel_socket_communicatorErrorMacro("Id Type Size handshake failed.");
        return 0;
    }
    XSIGMA_CHECK_DEBUG("Remote has 64 bit ids: " << this->RemoteHas64BitIds);

    return 1;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::WaitForConnection(int port)
{
    if (this->GetIsConnected())
    {
        parallel_socket_communicatorErrorMacro("Communicator port " << 1 << " is occupied.");
        return 0;
    }
    system_server_socket* soc = system_server_socket::New();
    if (soc->CreateServer(port) != 0)
    {
        soc->Delete();
        return 0;
    }
    int ret = this->WaitForConnection(soc);
    soc->Delete();

    return ret;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::WaitForConnection(
    system_server_socket* socket, unsigned long msec /*=0*/)
{
    if (this->GetIsConnected())
    {
        parallel_socket_communicatorErrorMacro("Communicator port " << 1 << " is occupied.");
        return 0;
    }

    if (!socket)
    {
        return 0;
    }

    system_client_socket* cs = socket->WaitForConnection(msec);
    if (cs)
    {
        this->SetSocket(cs);
        cs->Delete();
    }

    if (!this->Socket)
    {
        return 0;
    }
    return this->ServerSideHandshake();
}

//----------------------------------------------------------------------------
void parallel_socket_communicator::CloseConnection()
{
    if (this->Socket)
    {
        this->Socket->CloseSocket();
        this->Socket->Delete();
        this->Socket = nullptr;
    }
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ConnectTo(const char* hostName, int port)
{
    if (this->GetIsConnected())
    {
        parallel_socket_communicatorErrorMacro("Communicator port " << 1 << " is occupied.");
        return 0;
    }

    system_client_socket* tmp = system_client_socket::New();

    if (tmp->ConnectToServer(hostName, port))
    {
        parallel_socket_communicatorErrorMacro(
            "Can not connect to " << hostName << " on port " << port);
        tmp->Delete();
        return 0;
    }
    this->SetSocket(tmp);
    tmp->Delete();

    XSIGMA_CHECK_DEBUG("Connected to " << hostName << " on port " << port);
    return this->ClientSideHandshake();
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::SendTagged(
    const void* data, int wordSize, int numWords, int tag, const char* logName)
{
    if (!this->Socket->Send(&tag, static_cast<int>(sizeof(int))))
    {
        parallel_socket_communicatorErrorMacro("Could not send tag.");
        return 0;
    }
    int length = wordSize * numWords;
    if (!this->Socket->Send(&length, static_cast<int>(sizeof(int))))
    {
        parallel_socket_communicatorErrorMacro("Could not send length.");
        return 0;
    }
    // Only do the actual send if there is some data in the message.
    if (length > 0)
    {
        if (!this->Socket->Send(data, length))
        {
            parallel_socket_communicatorErrorMacro("Could not send message.");
            return 0;
        }
    }

    // Log this event.
    this->LogTagged("Sent", data, wordSize, numWords, tag, logName);

    return 1;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ReceivedTaggedFromBuffer(
    void* data, int wordSize, int numWords, int tag, const char* logName)
{
    this->TagMessageLength                    = 0;
    xsigmaMessageBuffer::MessageType& message = this->ReceivedMessageBuffer->Head(tag);
    if (static_cast<unsigned int>(numWords * wordSize) < message.size())
    {
        parallel_socket_communicatorErrorMacro(
            "Message truncated."
            "Receive buffer size ("
            << (wordSize * numWords)
            << ") is less than "
               "message length ("
            << message.size() << ")");
        return 0;
    }

    // The static_cast is OK since we split messages > std::numeric_limits<int>::max().
    this->TagMessageLength = static_cast<int>(message.size()) / wordSize;
    memcpy(data, &message[0], message.size());
    this->ReceivedMessageBuffer->Pop(tag);

    this->FixByteOrder(data, wordSize, numWords);

    // Log this event.
    this->LogTagged("Receive(from Buffer)", data, wordSize, numWords, tag, logName);

    return 1;
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ReceiveTagged(
    void* data, int wordSize, int numWords, int tag, const char* logName)
{
    if (this->ReceivedMessageBuffer->HasMessage(tag))
    {
        // If a message for the given tag was already received, it will be in the
        // queue, so simply return that.
        return this->ReceivedTaggedFromBuffer(data, wordSize, numWords, tag, logName);
    }

    // Since the message queue for the \c tag is empty, try to receive the message
    // over the socket.
    this->TagMessageLength = 0;
    int success            = 0;
    int length             = -1;
    while (!success)
    {
        int recvTag = -1;
        length      = -1;
        if (!this->Socket->Receive(&recvTag, static_cast<int>(sizeof(int))))
        {
            parallel_socket_communicatorErrorMacro("Could not receive tag. " << tag);
            return 0;
        }
        if (this->SwapBytesInReceivedData == parallel_socket_communicator::SwapOn)
        {
            xsigmaSwap4(reinterpret_cast<char*>(&recvTag));
        }
        if (!this->Socket->Receive(&length, static_cast<int>(sizeof(int))))
        {
            parallel_socket_communicatorErrorMacro("Could not receive length.");
            return 0;
        }
        if (this->SwapBytesInReceivedData == parallel_socket_communicator::SwapOn)
        {
            xsigmaSwap4(reinterpret_cast<char*>(&length));
        }
        else if (this->SwapBytesInReceivedData == parallel_socket_communicator::SwapNotSet)
        {
            // Clearly, we still haven't determined our endianness. In that case, the
            // only legal communication should be parallel_socket_controller::ENDIAN_TAG.
            // However, I am not flagging an error since applications may used socket
            // parallel_communicator without the handshake part (where it's assumed that the
            // application takes over the handshaking). So if the message is for
            // endianness check, then we simply adjust the length.
            if (tag == parallel_socket_controller::ENDIAN_TAG)
            {
                // ignore the length the we received, just set it to what we want.
                length = numWords * wordSize;
            }
        }
        if (recvTag != tag)
        {
            // There's a tag mismatch, call the error handler. If the error handler
            // tells us that the mismatch is non-fatal, we keep on receiving,
            // otherwise we quit with an error.
            char* idata = new char[length + sizeof(recvTag) + sizeof(length)];
            char* ptr   = idata;
            memcpy(ptr, (void*)&recvTag, sizeof(recvTag));
            ptr += sizeof(recvTag);
            memcpy(ptr, (void*)&length, sizeof(length));
            ptr += sizeof(length);
            this->BufferMessage = false;
            this->ReceivePartialTagged(ptr, 1, length, tag, "Wrong tag");
            // int res = this->InvokeEvent(xsigma::command::WrongTagEvent, idata);
            // if res == 1, then it implies that the observer has processed the
            // message.
            // if res == 0 and this->BufferMessage is true, it implies that the
            // observer wants us to buffer this message for later use.
            if (this->BufferMessage)
            {
                // TODO: we may want to optimize this to avoid multiple copying of the
                // data.
                if (this->LogStream)
                {
                    *this->LogStream << "Bufferring last message (" << recvTag << ")" << std::endl;
                }
                this->ReceivedMessageBuffer->Push(recvTag, length, ptr);
            }
            delete[] idata;

            if (/*res ||*/ this->BufferMessage)
            {
                continue;
            }

            parallel_socket_communicatorErrorMacro(
                "Tag mismatch: got " << recvTag << ", expecting " << tag << ".");
            return 0;
        }
        else
        {
            success = 1;
        }
    }

    if ((numWords * wordSize) < length)
    {
        parallel_socket_communicatorErrorMacro(
            "Message truncated."
            "Receive buffer size ("
            << (wordSize * numWords)
            << ") is less than "
               "message length ("
            << length << ")");
        return 0;
    }

    this->TagMessageLength = length / wordSize;
    return this->ReceivePartialTagged(data, wordSize, length / wordSize, tag, logName);
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::ReceivePartialTagged(
    void* data, int wordSize, int numWords, int tag, const char* logName)
{
    // Only do the actual receive if there is some data to receive
    if (wordSize * numWords > 0)
    {
        if (!this->Socket->Receive(data, wordSize * numWords))
        {
            parallel_socket_communicatorErrorMacro("Could not receive message.");
            return 0;
        }
    }

    this->FixByteOrder(data, wordSize, numWords);

    // Log this event.
    this->LogTagged("Received", data, wordSize, numWords, tag, logName);
    return 1;
}

//----------------------------------------------------------------------------
void parallel_socket_communicator::FixByteOrder(void* data, int wordSize, int numWords)
{
    // Unless we're dealing with chars, then check byte ordering.
    // This is really bad and should probably use some enum for types
    if (this->SwapBytesInReceivedData == parallel_socket_communicator::SwapOn)
    {
        if (wordSize == 4)
        {
            XSIGMA_CHECK_DEBUG(
                " swapping 4 range, size = " << wordSize << " length = " << numWords);
            xsigmaSwap4Range(reinterpret_cast<char*>(data), numWords);
        }
        else if (wordSize == 8)
        {
            XSIGMA_CHECK_DEBUG(
                " swapping 8 range, size = " << wordSize << " length = " << numWords);
            xsigmaSwap8Range(reinterpret_cast<char*>(data), numWords);
        }
    }
}

//----------------------------------------------------------------------------
bool parallel_socket_communicator::HasBufferredMessages()
{
    return this->ReceivedMessageBuffer->HasBufferredMessages();
}

//----------------------------------------------------------------------------
template <class T, class OutType>
void parallel_socket_communicatorLogArray(std::ostream& os, T* array, int length, int max, OutType*)
{
    if (length > 0)
    {
        int num = (length <= max) ? length : max;
        os << " data={" << static_cast<OutType>(array[0]);
        for (int i = 1; i < num; ++i)
        {
            os << " " << static_cast<OutType>(array[i]);
        }
        if (length > max)
        {
            os << " ...";
        }
        os << "}";
    }
}

//----------------------------------------------------------------------------
void parallel_socket_communicator::LogTagged(
    const char* name, const void* data, int wordSize, int numWords, int tag, const char* logName)
{
    if (this->LogStream)
    {
        // Log the general event information.
        *this->LogStream << name;
        if (logName)
        {
            *this->LogStream << " " << logName;
        }
        *this->LogStream << " data: tag=" << tag << " wordSize=" << wordSize
                         << " numWords=" << numWords;

        // If this is a string, log the first 70 characters.  If this is
        // an array of data values, log the first few.
        if (wordSize == static_cast<int>(sizeof(char)) && logName && (strcmp(logName, "char") == 0))
        {
            const char* chars = reinterpret_cast<const char*>(data);
            if ((chars[numWords - 1]) == 0 && (static_cast<int>(strlen(chars)) == numWords - 1))
            {
                // String data.  Display the first 70 characters.
                *this->LogStream << " data={";
                if (numWords <= 71)
                {
                    *this->LogStream << chars;
                }
                else
                {
                    this->LogStream->write(reinterpret_cast<const char*>(data), 70);
                    *this->LogStream << " ...";
                }
                *this->LogStream << "}";
            }
            else
            {
                // Not string data.  Display the characters as integer values.
                parallel_socket_communicatorLogArray(
                    *this->LogStream,
                    reinterpret_cast<const char*>(data),
                    numWords,
                    6,
                    static_cast<int*>(nullptr));
            }
        }
        else if ((wordSize == 1) && logName && (strcmp(logName, "Int8") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const int8_t*>(data),
                numWords,
                6,
                static_cast<int16_t*>(nullptr));
        }
        else if ((wordSize == 1) && logName && (strcmp(logName, "UInt8") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const uint8_t*>(data),
                numWords,
                6,
                static_cast<uint16_t*>(nullptr));
        }
        else if ((wordSize == 2) && logName && (strcmp(logName, "Int16") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const int16_t*>(data),
                numWords,
                6,
                static_cast<int16_t*>(nullptr));
        }
        else if ((wordSize == 2) && logName && (strcmp(logName, "UInt16") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const uint16_t*>(data),
                numWords,
                6,
                static_cast<uint16_t*>(nullptr));
        }
        else if ((wordSize == 4) && logName && (strcmp(logName, "Int32") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const int32_t*>(data),
                numWords,
                6,
                static_cast<int32_t*>(nullptr));
        }
        else if ((wordSize == 4) && logName && (strcmp(logName, "UInt32") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const uint32_t*>(data),
                numWords,
                6,
                static_cast<uint32_t*>(nullptr));
        }
        else if ((wordSize == 8) && logName && (strcmp(logName, "Int64") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const int64_t*>(data),
                numWords,
                6,
                static_cast<int64_t*>(nullptr));
        }
        else if ((wordSize == 8) && logName && (strcmp(logName, "UInt64") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const uint64_t*>(data),
                numWords,
                6,
                static_cast<uint64_t*>(nullptr));
        }
        else if ((wordSize == 4) && logName && (strcmp(logName, "Float32") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const float*>(data),
                numWords,
                6,
                static_cast<float*>(nullptr));
        }
        else if ((wordSize == 8) && logName && (strcmp(logName, "Float64") == 0))
        {
            parallel_socket_communicatorLogArray(
                *this->LogStream,
                reinterpret_cast<const double*>(data),
                numWords,
                6,
                static_cast<double*>(nullptr));
        }
        *this->LogStream << std::endl;
    }
}

//----------------------------------------------------------------------------
int parallel_socket_communicator::CheckForErrorInternal(int id)
{
    if (id == 0)
    {
        parallel_socket_communicatorErrorMacro("Can not connect to myself!");
        return 1;
    }
    else if (id >= this->number_of_processes_)
    {
        parallel_socket_communicatorErrorMacro("No port for process " << id << " exists.");
        return 1;
    }
    else if (!this->Socket)
    {
        parallel_socket_communicatorErrorMacro("Socket does not exist.");
        return 1;
    }
    return 0;
}

//-----------------------------------------------------------------------------
void parallel_socket_communicator::Barrier()
{
    int junk = 0;
    if (this->IsServer)
    {
        this->Send(&junk, 1, 1, BARRIER_TAG);
        this->Receive(&junk, 1, 1, BARRIER_TAG);
    }
    else
    {
        this->Receive(&junk, 1, 1, BARRIER_TAG);
        this->Send(&junk, 1, 1, BARRIER_TAG);
    }
}

//-----------------------------------------------------------------------------
int parallel_socket_communicator::BroadcastVoidArray(void* data, int64_t length, int type, int root)
{
    return this->Superclass::BroadcastVoidArray(data, length, type, root);
}

//-----------------------------------------------------------------------------
int parallel_socket_communicator::GatherVoidArray(const void*, void*, int64_t, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::GatherVVoidArray(
    const void*, void*, int64_t, int64_t*, int64_t*, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::ScatterVoidArray(const void*, void*, int64_t, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::ScatterVVoidArray(
    const void*, void*, int64_t*, int64_t*, int64_t, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::AllGatherVoidArray(const void*, void*, int64_t, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::AllGatherVVoidArray(
    const void*, void*, int64_t, int64_t*, int64_t*, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::ReduceVoidArray(const void*, void*, int64_t, int, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::ReduceVoidArray(const void*, void*, int64_t, int, Operation*, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::AllReduceVoidArray(const void*, void*, int64_t, int, int)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}
int parallel_socket_communicator::AllReduceVoidArray(const void*, void*, int64_t, int, Operation*)
{
    XSIGMA_THROW("Collective operations not supported on sockets.");
    return 0;
}

//-----------------------------------------------------------------------------
int parallel_socket_communicator::GetVersion()
{
    return parallel_socket_communicatorHashId;
}
}  // namespace xsigma