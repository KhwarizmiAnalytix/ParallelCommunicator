
#include "system_socket_collection.h"

#include "system_socket.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(system_socket_collection);

//-----------------------------------------------------------------------------
system_socket_collection::system_socket_collection()
{
    this->SelectedSocket = nullptr;
}

//-----------------------------------------------------------------------------
system_socket_collection::~system_socket_collection() = default;

//-----------------------------------------------------------------------------
void system_socket_collection::AddItem(system_socket* soc)
{
    // this->Superclass::AddItem(soc);
}

//-----------------------------------------------------------------------------
int system_socket_collection::SelectSockets(unsigned long msec /*=0*/)
{
    // clear last selected socket.
    // this->SelectedSocket = nullptr;

    // int max = this->GetNumberOfItems();
    // if (max <= 0)
    //{
    //  MACRO_LOG_WARNING("No sockets to select.");
    //  return -1;
    //}

    // int* socket_indices = new int[max];
    // int* sockets_to_select = new int[max];
    // int no_of_sockets = 0;

    // collection_iterator* iter = this->NewIterator();

    // int index = 0;
    // for (iter->InitTraversal(); !iter->IsDoneWithTraversal();
    //  iter->GoToNextItem(), index++)
    //{
    //  system_socket* soc = system_socket::SafeDownCast(iter->GetCurrentObject());
    //  if (!soc->GetConnected())
    //  {
    //    // skip not-connected sockets.
    //    continue;
    //  }
    //  int sockfd = soc->GetSocketDescriptor();
    //  sockets_to_select[no_of_sockets] = sockfd;
    //  socket_indices[no_of_sockets] = index;
    //  no_of_sockets++;
    //}

    // if (no_of_sockets == 0)
    //{
    //  MACRO_LOG_WARNING("No alive sockets!");
    //  delete []sockets_to_select;
    //  delete []socket_indices;
    //  return -1;
    //}
    // int res = system_socket::SelectSockets(sockets_to_select, no_of_sockets,
    //  msec, &index);
    // int actual_index = -1;
    // if (index != -1)
    //{
    //  actual_index = socket_indices[index];
    //}

    // iter->Delete();
    // delete []sockets_to_select;
    // delete []socket_indices;

    // if (res <= 0 || index == -1)
    //{
    //  return res;
    //}

    // this->SelectedSocket = system_socket::SafeDownCast(
    //  this->GetItemAsObject(actual_index));
    return 1;
}

//-----------------------------------------------------------------------------
void system_socket_collection::RemoveItem(system_socket* a)
{
    if (this->SelectedSocket && this->SelectedSocket == a)
    {
        this->SelectedSocket = nullptr;
    }
    // this->Superclass::RemoveItem(a);*/
}

//-----------------------------------------------------------------------------
void system_socket_collection::RemoveItem(int i)
{
    /*  if (this->SelectedSocket && this->GetItemAsObject(i) == this->SelectedSocket)
      {
          this->SelectedSocket = nullptr;
      }
      this->Superclass::RemoveItem(i);*/
}

//-----------------------------------------------------------------------------
void system_socket_collection::ReplaceItem(int i, system_socket* a)
{
    /*if (this->SelectedSocket && this->GetItemAsObject(i) == this->SelectedSocket)
    {
        this->SelectedSocket = nullptr;
    }
    this->Superclass::ReplaceItem(i, a);*/
}

//-----------------------------------------------------------------------------
void system_socket_collection::RemoveAllItems()
{
    /* this->SelectedSocket = nullptr;
     this->Superclass::RemoveAllItems();*/
}
}  // namespace parallel_communicator