
/**
 * @class   system_socket_collection
 * @brief    a collection for sockets.
 *
 * Apart from being xsigmaCollection subclass for sockets, this class
 * provides means to wait for activity on all the sockets in the
 * collection simultaneously.
 */

#ifndef system_socket_collection_h
#define system_socket_collection_h

#include "Core/common/macros.h"
#include "Core/memory/base_object.h"

namespace xsigma
{
class system_socket;

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API system_socket_collection : public base_object
{
public:
    xsigmaBaseTypeMacro(system_socket_collection, base_object);
    static system_socket_collection* New();

    // Add Socket to the collection.
    void AddItem(system_socket* soc);

    /**
     * Select all Connected sockets in the collection. If msec is specified,
     * it timesout after msec milliseconds on inactivity.
     * Returns 0 on timeout, -1 on error; 1 is a socket was selected.
     * The selected socket can be retrieved by GetLastSelectedSocket().
     */
    int SelectSockets(unsigned long msec = 0);

    /**
     * Returns the socket selected during the last SelectSockets(), if any.
     * nullptr otherwise.
     */
    system_socket* GetLastSelectedSocket() { return this->SelectedSocket; }

    //@{
    /**
     * Overridden to unset SelectedSocket.
     */
    void ReplaceItem(int i, system_socket*);
    void RemoveItem(int i);
    void RemoveItem(system_socket*);
    void RemoveAllItems();
    //@}

protected:
    system_socket_collection();
    ~system_socket_collection();

    system_socket* SelectedSocket;

private:
    // Hide the standard AddItem.
    // void AddItem(base_object* o) { this->Superclass::AddItem(o); }

private:
    system_socket_collection(const system_socket_collection&) = delete;
    void operator=(const system_socket_collection&)           = delete;
};
}  // namespace xsigma
#endif
