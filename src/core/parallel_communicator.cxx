
#include "parallel_communicator.h"

#include "bounding_box.h"
#include "common/xsigma_type_traits.h"
#include "parallel_multi_process_controller.h"
#include "parallel_multi_process_stream.h"

//#define XSIGMA_CREATE(type, name) xsigma::smart_ptr<type> name = xsigma::smart_ptr<type>()

#include <algorithm>
#include <vector>

#define EXTENT_HEADER_SIZE 128
namespace xsigma
{
//=============================================================================
// Functions and classes that perform the default reduction operations.
#define STANDARD_OPERATION_DEFINITION(name, op)                                        \
    template <class T>                                                                 \
    void parallel_communicator##name##Func(const T* A, T* B, int64_t length)           \
    {                                                                                  \
        for (int64_t i = 0; i < length; i++)                                           \
            B[i] = (op);                                                               \
    }                                                                                  \
    class parallel_communicator##name##Class : public parallel_communicator::Operation \
    {                                                                                  \
    public:                                                                            \
        void Function(const void* A, void* B, int64_t length, int datatype) override   \
        {                                                                              \
            switch (datatype)                                                          \
            {                                                                          \
                MACRO_PARALLEL_TEMPLATE(parallel_communicator##name##Func(             \
                    reinterpret_cast<const XSIGMA_TT*>(A),                             \
                    reinterpret_cast<XSIGMA_TT*>(B),                                   \
                    length));                                                          \
            }                                                                          \
        }                                                                              \
        int Commutative() override                                                     \
        {                                                                              \
            return 1;                                                                  \
        }                                                                              \
    };

#define STANDARD_OPERATION_FLOAT_OVERRIDE(name)                                    \
    static void parallel_communicator##name##Func(const double*, double*, int64_t) \
    {                                                                              \
        XSIGMA_LOG_WARNING(#name << " not supported for floating point numbers");  \
    }                                                                              \
    static void parallel_communicator##name##Func(const float*, float*, int64_t)   \
    {                                                                              \
        XSIGMA_LOG_WARNING(#name << " not supported for floating point numbers");  \
    }

STANDARD_OPERATION_DEFINITION(Max, (A[i] < B[i] ? B[i] : A[i]));
STANDARD_OPERATION_DEFINITION(Min, (A[i] < B[i] ? A[i] : B[i]));
STANDARD_OPERATION_DEFINITION(Sum, A[i] + B[i]);
STANDARD_OPERATION_DEFINITION(Product, A[i] * B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalAnd);
STANDARD_OPERATION_DEFINITION(LogicalAnd, A[i] && B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseAnd);
STANDARD_OPERATION_DEFINITION(BitwiseAnd, A[i] & B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalOr);
STANDARD_OPERATION_DEFINITION(LogicalOr, A[i] || B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseOr);
STANDARD_OPERATION_DEFINITION(BitwiseOr, A[i] | B[i]);
STANDARD_OPERATION_FLOAT_OVERRIDE(LogicalXor);
STANDARD_OPERATION_DEFINITION(LogicalXor, (!A[i] && B[i]) || (A[i] && !B[i]));
STANDARD_OPERATION_FLOAT_OVERRIDE(BitwiseXor);
STANDARD_OPERATION_DEFINITION(BitwiseXor, A[i] ^ B[i]);

//=============================================================================
parallel_communicator::parallel_communicator()
{
    local_process_id_        = 0;
    number_of_processes_     = 1;
    max_number_of_processes_ = std::numeric_limits<int>::max();
    count_                   = 0;
}

//----------------------------------------------------------------------------
int  parallel_communicator::use_copy_ = 0;
void parallel_communicator::SetUseCopy(int useCopy)
{
    parallel_communicator::use_copy_ = useCopy;
}

//----------------------------------------------------------------------------
void parallel_communicator::SetNumberOfProcesses(int num)
{
    if (num == this->number_of_processes_)
    {
        return;
    }

    if (num < 1 || num > this->max_number_of_processes_)
    {
        XSIGMA_THROW(
            num << " is an invalid number of processes try a number from 1 to "
                << this->number_of_processes_);
        return;
    }

    this->number_of_processes_ = num;
    this->Modified();
}

//----------------------------------------------------------------------------
// Need to add better error checking
/*
int parallel_communicator::Send(xsigmaDataObject* data, int remoteHandle, int tag)
{
    // If the receiving end is using with ANY_SOURCE, we have a problem because
    // some versions of MPI might deliver the multiple data objects require out of
    // order.  To get around this, on the first message we send the actual source
    // and a mangled tag.  The remote process then receives the rest of the
    // messages with the specific source and mangled tag, which are guaranteed to
    // be received in the correct order.
    static int tagMangler = 1000;
    int        mangledTag = tag + tagMangler++;
    int        header[2];
    header[0] = this->local_process_id_;
    header[1] = mangledTag;
    this->Send(header, 2, remoteHandle, tag);
    tag = mangledTag;

    // int data_type = data ? data->GetDataObjectType() : -1;
    // this->Send(&data_type, 1, remoteHandle, tag);

    // switch (data_type)
    //{
    // case -1:
    //    // nullptr data.
    //    return 1;

    //// error on types we can't send
    // case XSIGMA_DATA_OBJECT:
    // case XSIGMA_DATA_SET:
    // case XSIGMA_PIECEWISE_FUNCTION:
    // case XSIGMA_POINT_SET:
    // case XSIGMA_UNIFORM_GRID:
    // case XSIGMA_GENERIC_DATA_SET:
    // case XSIGMA_HYPER_OCTREE:
    // case XSIGMA_COMPOSITE_DATA_SET:
    // case XSIGMA_HIERARCHICAL_BOX_DATA_SET:  // since we cannot send xsigmaUniformGrid anyways.
    // case XSIGMA_MULTIGROUP_DATA_SET:        // obsolete
    // case XSIGMA_HIERARCHICAL_DATA_SET:      // obsolete
    // default:
    //    XSIGMA_LOG_WARNING( "Cannot send " ;
    //    return 0;

    //// send elemental data objects
    // case XSIGMA_DIRECTED_GRAPH:
    // case XSIGMA_UNDIRECTED_GRAPH:
    // case XSIGMA_IMAGE_DATA:
    // case XSIGMA_POLY_DATA:
    // case XSIGMA_RECTILINEAR_GRID:
    // case XSIGMA_STRUCTURED_GRID:
    // case XSIGMA_STRUCTURED_POINTS:
    // case XSIGMA_TABLE:
    // case XSIGMA_TREE:
    // case XSIGMA_UNSTRUCTURED_GRID:
    // case XSIGMA_MULTIBLOCK_DATA_SET:
    // case XSIGMA_UNIFORM_GRID_AMR:
    // case XSIGMA_OVERLAPPING_AMR:
    //    return this->SendElementalDataObject(data, remoteHandle, tag);
    //}
}

//----------------------------------------------------------------------------
int parallel_communicator::SendElementalDataObject(xsigmaDataObject* data, int remoteHandle, int tag)
{
    XSIGMA_CREATE(xsigmaCharArray, buffer);
    if (parallel_communicator::MarshalDataObject(data, buffer))
    {
        return this->Send(buffer, remoteHandle, tag);
    }

    // could not marshal data
    return 0;
}

//----------------------------------------------------------------------------
int parallel_communicator::Send(xsigmaDataArray* data, int remoteHandle, int tag)
{
    // If the receiving end is using with ANY_SOURCE, we have a problem because
    // some versions of MPI might deliver the multiple data objects require out of
    // order.  To get around this, on the first message we send the actual source
    // and a mangled tag.  The remote process then receives the rest of the
    // messages with the specific source and mangled tag, which are guaranteed to
    // be received in the correct order.
    static int tagMangler = 1000;
    int        mangledTag = tag + tagMangler++;
    int        header[2];
    header[0] = this->local_process_id_;
    header[1] = mangledTag;
    this->Send(header, 2, remoteHandle, tag);
    tag = mangledTag;

    int type = -1;
    if (data == nullptr)
    {
        this->Send(&type, 1, remoteHandle, tag);
        return 1;
    }

    // send array type
    type = data->GetDataType();
    this->Send(&type, 1, remoteHandle, tag);

    // send array tuples
    int64_t numTuples = data->GetNumberOfTuples();
    this->Send(&numTuples, 1, remoteHandle, tag);

    // send number of components in array
    int numComponents = data->GetNumberOfComponents();
    this->Send(&numComponents, 1, remoteHandle, tag);

    int64_t size = numTuples * numComponents;

    const char* name = data->GetName();
    int         len  = 0;
    if (name)
    {
        len = static_cast<int>(strlen(name)) + 1;
    }

    // send length of name
    this->Send(&len, 1, remoteHandle, tag);

    if (len > 0)
    {
        // send name
        this->Send(const_cast<char*>(name), len, remoteHandle, tag);
    }

    // do nothing if size is zero.
    if (size == 0)
    {
        return 1;
    }

    // now send the raw array
    this->SendVoidArray(data->GetVoidPointer(0), size, type, remoteHandle, tag);
    return 1;
}

//----------------------------------------------------------------------------
int parallel_communicator::Receive(xsigmaDataObject* data, int remoteHandle, int tag)
{
    // fill in the data object we are given
    return this->ReceiveDataObject(data, remoteHandle, tag, -1);
}

//----------------------------------------------------------------------------
xsigmaDataObject* parallel_communicator::ReceiveDataObject(int remoteHandle, int tag)
{
    // If we are receiving with ANY_SOURCE, we have a problem because some
    // versions of MPI might deliver the multiple data objects require out of
    // order.  To get around this, on the first message we receive the actual
    // source and a mangled tag.  We then receive the rest of the messages with
    // the specific source and mangled tag, which we are guaranteed to receive in
    // the correct order.
    int header[2];
    this->Receive(header, 2, remoteHandle, tag);
    // Use the specific source and tag.
    // if (remoteHandle == parallel_multi_process_controller::ANY_SOURCE)
    //{
    //    remoteHandle = header[0];
    //}
    // tag = header[1];

    // int data_type = 0;
    // this->Receive(&data_type, 1, remoteHandle, tag);
    // if (data_type < 0)
    //{
    //    // nullptr data object.
    //    return nullptr;
    //}
    //// manufacture a data object of the proper type to fill
    // xsigmaDataObject* dObj = xsigmaDataObjectTypes::NewDataObject(data_type);
    // if (dObj != nullptr)
    //{
    //    if (this->ReceiveDataObject(dObj, remoteHandle, tag, data_type) == 1)
    //    {
    //        return dObj;
    //    }
    //}
    // if (dObj)
    //{
    //    dObj->Delete();
    //}
    return nullptr;
}

//----------------------------------------------------------------------------
int parallel_communicator::ReceiveDataObject(
    xsigmaDataObject* data, int remoteHandle, int tag, int dataType)
{
    // If we have not yet received the data type, get the header and data type.
    int data_type = dataType;
    if (data_type == -1)
    {
        // If we are receiving with ANY_SOURCE, we have a problem because some
        // versions of MPI might deliver the multiple data objects require out of
        // order.  To get around this, on the first message we receive the actual
        // source and a mangled tag.  We then receive the rest of the messages with
        // the specific source and mangled tag, which we are guaranteed to receive
        // in the correct order.
        int header[2];
        this->Receive(header, 2, remoteHandle, tag);
        // Use the specific source and tag.
        if (remoteHandle == parallel_multi_process_controller::ANY_SOURCE)
        {
            remoteHandle = header[0];
        }
        tag = header[1];

        this->Receive(&data_type, 1, remoteHandle, tag);
        if (data->GetDataObjectType() != data_type)
        {
            XSIGMA_THROW("Cannot receive object, type sent is different from destination.");
            return 0;
        }
    }

    switch (data_type)
    {
    // error on types we can't receive
    case XSIGMA_DATA_OBJECT:
    case XSIGMA_DATA_SET:
    case XSIGMA_PIECEWISE_FUNCTION:
    case XSIGMA_POINT_SET:
    case XSIGMA_UNIFORM_GRID:
    case XSIGMA_GENERIC_DATA_SET:
    case XSIGMA_HYPER_OCTREE:
    case XSIGMA_COMPOSITE_DATA_SET:
    case XSIGMA_HIERARCHICAL_BOX_DATA_SET:  // since we cannot send xsigmaUniformGrid anyways.
    case XSIGMA_MULTIGROUP_DATA_SET:        // obsolete.
    case XSIGMA_HIERARCHICAL_DATA_SET:      // obsolete.
    default:
        XSIGMA_LOG_WARNING(
            << "Cannot receive " << xsigmaDataObjectTypes::GetClassNameFromTypeId(data_type));
        return 0;

    // receive elemental data objects
    case XSIGMA_DIRECTED_GRAPH:
    case XSIGMA_UNDIRECTED_GRAPH:
    case XSIGMA_IMAGE_DATA:
    case XSIGMA_POLY_DATA:
    case XSIGMA_RECTILINEAR_GRID:
    case XSIGMA_STRUCTURED_GRID:
    case XSIGMA_STRUCTURED_POINTS:
    case XSIGMA_TABLE:
    case XSIGMA_TREE:
    case XSIGMA_UNSTRUCTURED_GRID:
    case XSIGMA_MULTIBLOCK_DATA_SET:
    case XSIGMA_UNIFORM_GRID_AMR:
    case XSIGMA_OVERLAPPING_AMR:
        return this->ReceiveElementalDataObject(data, remoteHandle, tag);
    }
}

//----------------------------------------------------------------------------
int parallel_communicator::ReceiveElementalDataObject(xsigmaDataObject* data, int remoteHandle, int
tag)
{
     XSIGMA_CREATE(xsigmaCharArray, buffer);
     if (!this->Receive(buffer, remoteHandle, tag))
     {
         return 0;
     }

     return parallel_communicator::UnMarshalDataObject(buffer, data);
}

int parallel_communicator::Receive(xsigmaDataArray* data, int remoteHandle, int tag)
{
    // If we are receiving with ANY_SOURCE, we have a problem because some
    // versions of MPI might deliver the multiple data objects require out of
    // order.  To get around this, on the first message we receive the actual
    // source and a mangled tag.  We then receive the rest of the messages with
    // the specific source and mangled tag, which we are guaranteed to receive in
    // the correct order.
    int header[2];
    this->Receive(header, 2, remoteHandle, tag);
    // Use the specific source and tag.
    if (remoteHandle == parallel_multi_process_controller::ANY_SOURCE)
    {
        remoteHandle = header[0];
    }
    tag = header[1];

    // First receive the data type.
    int type;
    if (!this->Receive(&type, 1, remoteHandle, tag))
    {
        //XSIGMA_THROW("Could not receive data!");
        return 0;
    }

    if (type == -1)
    {  // This indicates a nullptr object was sent. Do nothing.
        return 1;
    }

    if (type != data->GetDataType())
    {
        //XSIGMA_THROW("Send/receive data types do not match!");
        return 0;
    }

    // Next receive the number of tuples.
    int64_t numTuples;
    if (!this->Receive(&numTuples, 1, remoteHandle, tag))
    {
        //XSIGMA_THROW("Could not receive data!");
        return 0;
    }

    // Next receive the number of components.
    int numComponents;
    this->Receive(&numComponents, 1, remoteHandle, tag);

    int64_t size = numTuples * numComponents;
    data->SetNumberOfComponents(numComponents);
    data->SetNumberOfTuples(numTuples);

    // Next receive the length of the name.
    int nameLength;
    this->Receive(&nameLength, 1, remoteHandle, tag);

    if (nameLength > 0)
    {
        char* str = new char[nameLength];

        // Receive the name
        this->Receive(str, nameLength, remoteHandle, tag);
        data->SetName(str);
    }
    else
    {
        data->SetName(nullptr);
    }

    if (size < 0)
    {
        XSIGMA_THROW("Bad data length");
        return 0;
    }

    // Do nothing if size is zero.
    if (size == 0)
    {
        return 1;
    }

    // now receive the raw array.
    this->ReceiveVoidArray(data->GetVoidPointer(0), size, type, remoteHandle, tag);

    return 1;
}

//-----------------------------------------------------------------------------
int parallel_communicator::MarshalDataObject(xsigmaDataObject* object, xsigmaCharArray* buffer)
{
    buffer->Initialize();
    buffer->SetNumberOfComponents(1);

    if (object == nullptr)
    {
        buffer->SetNumberOfTuples(0);
        return 1;
    }

    XSIGMA_CREATE(xsigmaGenericDataObjectWriter, writer);

    xsigma::smart_ptr<xsigmaDataObject> copy;
    copy.TakeReference(object->NewInstance());
    copy->ShallowCopy(object);

    writer->SetFileTypeToBinary();
    // There is a problem with binary files with no data.
    if (xsigmaDataSet::SafeDownCast(copy) != nullptr)
    {
        xsigmaDataSet* ds = xsigmaDataSet::SafeDownCast(copy);
        if (ds->GetNumberOfCells() + ds->GetNumberOfPoints() == 0)
        {
            writer->SetFileTypeToASCII();
        }
    }
    writer->WriteToOutputStringOn();
    writer->SetInputData(copy);

    if (!writer->Write())
    {
        XSIGMA_LOG_WARNING("Error detected while marshaling data object.");
        return 0;
    }
    const int64_t size = writer->GetOutputStringLength();
    if (object->GetExtentType() == XSIGMA_3D_EXTENT)
    {
        // You would think that the extent information would be properly saved, but
        // no, it is not.
        int                   extent[6] = {0, 0, 0, 0, 0, 0};
        xsigmaRectilinearGrid* rg        = xsigmaRectilinearGrid::SafeDownCast(object);
        xsigmaStructuredGrid*  sg        = xsigmaStructuredGrid::SafeDownCast(object);
        xsigmaImageData*       id        = xsigmaImageData::SafeDownCast(object);
        if (rg)
        {
            rg->GetExtent(extent);
        }
        else if (sg)
        {
            sg->GetExtent(extent);
        }
        else if (id)
        {
            id->GetExtent(extent);
        }
        char extentHeader[EXTENT_HEADER_SIZE];
        snprintf(
            extentHeader,
            sizeof(extentHeader),
            "EXTENT %d %d %d %d %d %d",
            extent[0],
            extent[1],
            extent[2],
            extent[3],
            extent[4],
            extent[5]);

        buffer->SetNumberOfTuples(size + EXTENT_HEADER_SIZE);
        memcpy(buffer->GetPointer(0), extentHeader, EXTENT_HEADER_SIZE);
        memcpy(buffer->GetPointer(EXTENT_HEADER_SIZE), writer->GetOutputString(), size);
    }
    else
    {
        buffer->SetArray(
            writer->RegisterAndGetOutputString(), size, 0, xsigmaCharArray::XSIGMA_DATA_ARRAY_DELETE);
        buffer->SetNumberOfTuples(size);
    }
    return 1;
}

//-----------------------------------------------------------------------------
int parallel_communicator::UnMarshalDataObject(xsigmaCharArray* buffer, xsigmaDataObject* object)
{
    if (!object)
    {
        XSIGMA_LOG_WARNING("Invalid 'object'!");
        return 0;
    }
    auto dobj = parallel_communicator::UnMarshalDataObject(buffer);
    if (dobj)
    {
        if (!dobj->IsA(object->GetClassName()))
        {
            XSIGMA_LOG_WARNING("Type mismatch while unmarshalling data.");
        }
        object->ShallowCopy(dobj);
    }
    else
    {
        object->Initialize();
    }
    return 1;
}

//-----------------------------------------------------------------------------
xsigma::smart_ptr<xsigmaDataObject> parallel_communicator::UnMarshalDataObject(xsigmaCharArray* buffer)
{
    int64_t bufferSize = buffer ? buffer->GetNumberOfTuples() : 0;
    if (bufferSize <= 0)
    {
        return nullptr;
    }

    // You would think that the extent information would be properly saved, but
    // no, it is not.
    int   extent[6]   = {0, 0, 0, 0, 0, 0};
    char* bufferArray = buffer->GetPointer(0);
    if (strncmp(bufferArray, "EXTENT", 6) == 0)
    {
        sscanf(
            bufferArray,
            "EXTENT %d %d %d %d %d %d",
            &extent[0],
            &extent[1],
            &extent[2],
            &extent[3],
            &extent[4],
            &extent[5]);
        bufferArray += EXTENT_HEADER_SIZE;
        bufferSize -= EXTENT_HEADER_SIZE;
    }

    // Make a temporary array object holding the part of the buffer that can be
    // parsed by the reader.
    memory_new<xsigmaCharArray> objectBuffer;
    objectBuffer->SetNumberOfComponents(1);
    objectBuffer->SetArray(bufferArray, bufferSize, 1);

    memory_new<xsigmaGenericDataObjectReader> reader;
    reader->ReadFromInputStringOn();
    reader->SetInputArray(objectBuffer);
    reader->Update();

    xsigma::smart_ptr<xsigmaDataObject> dobj = reader->GetOutputDataObject(0);
    if (dobj->GetExtentType() == XSIGMA_3D_EXTENT)
    {
        if (xsigmaRectilinearGrid* rg = xsigmaRectilinearGrid::SafeDownCast(dobj))
        {
            rg->SetExtent(extent);
        }
        else if (xsigmaStructuredGrid* sg = xsigmaStructuredGrid::SafeDownCast(dobj))
        {
            sg->SetExtent(extent);
        }
        else if (xsigmaImageData* id = xsigmaImageData::SafeDownCast(dobj))
        {
            // If we fix the extent, we need to fix the origin too.
            double origin[3];
            id->GetOrigin(origin);
            double spacing[3];
            id->GetSpacing(spacing);
            int readerExt[6];
            id->GetExtent(readerExt);
            for (int i = 0; i < 3; i++)
            {
                if (readerExt[2 * i] != extent[2 * i])
                {
                    origin[i] = origin[i] - (extent[2 * i] - readerExt[2 * i]) * spacing[i];
                }
            }
            id->SetExtent(extent);
            id->SetOrigin(origin);
        }
    }
    return dobj;

    return nullptr;
}
*/
// The processors are views as a heap tree. The root is the processor of
// id 0.
//-----------------------------------------------------------------------------
int parallel_communicator::GetParentProcessor(int proc)
{
    int result;
    if (proc % 2 == 1)
    {
        result = proc >> 1;  // /2
    }
    else
    {
        result = (proc - 1) >> 1;  // /2
    }
    return result;
}

int parallel_communicator::GetLeftChildProcessor(int proc)
{
    return (proc << 1) + 1;  // *2+1
}

int parallel_communicator::ComputeGlobalBounds(
    int           processNumber,
    int           numProcessors,
    bounding_box* bounds,
    int*          rhb,
    int*          lhb,
    int           hasBoundsTag,
    int           localBoundsTag,
    int           globalBoundsTag)
{
    int parent        = 0;
    int leftHasBounds = 0, rightHasBounds = 0;
    int left  = this->GetLeftChildProcessor(processNumber);
    int right = left + 1;
    if (processNumber > 0)  // not root (nothing to do if root)
    {
        parent = this->GetParentProcessor(processNumber);
    }

    double otherBounds[6];
    if (left < numProcessors)
    {
        this->Receive(&leftHasBounds, 1, left, hasBoundsTag);
        if (lhb)
        {
            *lhb = leftHasBounds;
        }

        if (leftHasBounds)
        {
            this->Receive(otherBounds, 6, left, localBoundsTag);
            bounds->AddBounds(otherBounds);
        }
    }
    if (right < numProcessors)
    {
        // Grab the bounds from right child
        this->Receive(&rightHasBounds, 1, right, hasBoundsTag);

        if (rhb)
        {
            *rhb = rightHasBounds;
        }

        if (rightHasBounds)
        {
            this->Receive(otherBounds, 6, right, localBoundsTag);
            bounds->AddBounds(otherBounds);
        }
    }

    // If there are bounds to send do so
    int    boundsHaveBeenSet = bounds->IsValid();
    double b[6];
    // Send local to parent, Receive global from the parent.
    if (processNumber > 0)  // not root (nothing to do if root)
    {
        this->Send(&boundsHaveBeenSet, 1, parent, hasBoundsTag);
        if (boundsHaveBeenSet)
        {
            // Copy the bounds to an array so we can send them

            bounds->GetBounds(b);
            this->Send(b, 6, parent, localBoundsTag);

            this->Receive(b, 6, parent, globalBoundsTag);
            bounds->AddBounds(b);
        }
    }

    if (!boundsHaveBeenSet)  // empty, no bounds, nothing to do
    {
        return 1;
    }

    // Send it to children.
    bounds->GetBounds(b);
    if (left < numProcessors)
    {
        if (leftHasBounds)
        {
            this->Send(b, 6, left, globalBoundsTag);
        }
        if (right < numProcessors)
        {
            if (rightHasBounds)
            {
                this->Send(b, 6, right, globalBoundsTag);
            }
        }
    }
    return 1;
}

//=============================================================================
// Collective operations.
//
// The implementations of these are very simple and probably inefficient.
// Most of the time we expect to be using an MPI controller, which has its
// own special implementations in the underlying API, so there is no good
// reason to work on creating a really good implementation here.

//-----------------------------------------------------------------------------
void parallel_communicator::Barrier()
{
    int junk = 0;
    if (this->local_process_id_ == 0)
    {
        for (int i = 1; i < this->number_of_processes_; i++)
        {
            this->Receive(&junk, 1, i, BARRIER_TAG);
        }
    }
    else
    {
        this->Send(&junk, 1, 0, BARRIER_TAG);
    }
    this->Broadcast(&junk, 1, 0);
}

//-----------------------------------------------------------------------------
int parallel_communicator::BroadcastVoidArray(
    void* data, int64_t length, int type, int srcProcessId)
{
    if (srcProcessId == this->local_process_id_)
    {
        int result = 1;
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (i != this->local_process_id_)
            {
                result &= this->SendVoidArray(data, length, type, i, BROADCAST_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(data, length, type, srcProcessId, BROADCAST_TAG);
    }
}
/*
//-----------------------------------------------------------------------------
int parallel_communicator::Broadcast(xsigmaDataObject* data, int srcProcessId)
{
    XSIGMA_CREATE(xsigmaCharArray, buffer);
    if (this->local_process_id_ == srcProcessId)
    {
        if (parallel_communicator::MarshalDataObject(data, buffer))
        {
            return this->Broadcast(buffer, srcProcessId);
        }
        else
        {
            // Could not marshal data.
            return 0;
        }
    }
    else
    {
        if (!this->Broadcast(buffer, srcProcessId))
        {
            return 0;
        }
        return parallel_communicator::UnMarshalDataObject(buffer, data);
    }
}

//-----------------------------------------------------------------------------
// We are more careful about duplicating all the metadata in the broadcast than
// the other collective operations, because it is more like a send/recv.
int parallel_communicator::Broadcast(xsigmaDataArray* data, int srcProcessId)
{
    int     type;
    int64_t numTuples;
    int     numComponents;
    int     nameLength = 0;
    char*   name       = nullptr;

    // On the source process, extract the metadata.
    if (this->local_process_id_ == srcProcessId)
    {
        type          = data->GetDataType();
        numTuples     = data->GetNumberOfTuples();
        numComponents = data->GetNumberOfComponents();
        nameLength    = 0;
        name          = data->GetName();
        if (name)
        {
            nameLength = static_cast<int>(strlen(name)) + 1;
        }
    }

    // Broadcast the metadata
    if (!this->Broadcast(&type, 1, srcProcessId))
        return 0;
    if (!this->Broadcast(&numTuples, 1, srcProcessId))
        return 0;
    if (!this->Broadcast(&numComponents, 1, srcProcessId))
        return 0;
    if (!this->Broadcast(&nameLength, 1, srcProcessId))
        return 0;

    // On the destinations, allocate buffers.
    if (this->local_process_id_ != srcProcessId)
    {
        if (data->GetDataType() != type)
        {
            XSIGMA_THROW("Broadcast data types do not match!");
            return 0;
        }
        name = (nameLength > 0) ? new char[nameLength] : nullptr;
        data->SetNumberOfComponents(numComponents);
        data->SetNumberOfTuples(numTuples);
    }

    // Send the actual data.
    if (nameLength > 0)
    {
        if (!this->Broadcast(name, nameLength, srcProcessId))
            return 0;
    }
    if (!this->BroadcastVoidArray(
            data->GetVoidPointer(0), numTuples * numComponents, data->GetDataType(), srcProcessId))
        return 0;

    // Cleanup
    if (this->local_process_id_ != srcProcessId)
    {
        if (nameLength > 0)
        {
            data->SetName(name);
            delete[] name;
        }
    }

    return 1;
}
*/
//-----------------------------------------------------------------------------
int parallel_communicator::GatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int destProcessId)
{
    if (this->local_process_id_ == destProcessId)
    {
        int   result   = 1;
        char* dest     = reinterpret_cast<char*>(recvBuffer);
        int   typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT));
        }
        // Copy local data first in case buffers are the same.
        memmove(dest + this->local_process_id_ * length * typeSize, sendBuffer, length * typeSize);
        // Receive everything else.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->ReceiveVoidArray(
                    dest + i * length * typeSize, length, type, i, GATHER_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->SendVoidArray(sendBuffer, length, type, destProcessId, GATHER_TAG);
    }
}

/*
//-----------------------------------------------------------------------------
int parallel_communicator::Gather(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int destProcessId)
{
    int         type          = sendBuffer->GetDataType();
    const void* sb            = sendBuffer->GetVoidPointer(0);
    void*       rb            = nullptr;
    int         numComponents = sendBuffer->GetNumberOfComponents();
    int64_t     numTuples     = sendBuffer->GetNumberOfTuples();
    if (this->local_process_id_ == destProcessId)
    {
        if (type != recvBuffer->GetDataType())
        {
            XSIGMA_THROW( "Data type mismatch.");
            return 0;
        }
        recvBuffer->SetNumberOfComponents(numComponents);
        recvBuffer->SetNumberOfTuples(numTuples * this->number_of_processes_);
        rb = recvBuffer->GetVoidPointer(0);
    }
    return this->GatherVoidArray(sb, rb, numComponents * numTuples, type, destProcessId);
}

//-----------------------------------------------------------------------------
int parallel_communicator::Gather(
    xsigmaDataObject*                                sendBuffer,
    std::vector<xsigma::smart_ptr<xsigmaDataObject> >& recvBuffer,
    int                                             destProcessId)
{
    memory_new<xsigmaCharArray> sendArray;
    if (parallel_communicator::MarshalDataObject(sendBuffer, sendArray) == 0)
    {
        XSIGMA_THROW("Marshalling failed! Cannot 'Gather' successfully!");
        sendArray->Initialize();
    }

    memory_new<xsigmaCharArray>                        fullRecvArray;
    std::vector<xsigma::smart_ptr<xsigmaDataArray> > recvArrays(this->number_of_processes_);
    if (this->local_process_id_ == destProcessId)
    {
        recvBuffer.resize(this->number_of_processes_);
        for (int cc = 0; cc < this->number_of_processes_; ++cc)
        {
            recvArrays[cc] = xsigma::smart_ptr<xsigmaCharArray>::New();
        }
    }

    if (this->GatherV(sendArray, fullRecvArray, &recvArrays[0], destProcessId))
    {
        if (this->local_process_id_ == destProcessId)
        {
            for (int cc = 0; cc < this->number_of_processes_; ++cc)
            {
                xsigma::smart_ptr<xsigmaDataObject> dobj = parallel_communicator::UnMarshalDataObject(
                    xsigmaArrayDownCast<xsigmaCharArray>(recvArrays[cc]));
                recvBuffer[cc] = dobj;
            }
        }
        return 1;
    }
}

//-----------------------------------------------------------------------------
int parallel_communicator::GatherV(
    xsigmaDataArray*                  sendBuffer,
    xsigmaDataArray*                  recvBuffer,
    xsigma::smart_ptr<xsigmaDataArray>* recvBuffers,
    int                              destProcessId)
{
    memory_new<xsigmaIdTypeArray> recvLengths;
    memory_new<xsigmaIdTypeArray> offsets;
    int retValue = this->GatherV(sendBuffer, recvBuffer, recvLengths, offsets, destProcessId);
    if (destProcessId == this->local_process_id_)
    {
        int numComponents = sendBuffer->GetNumberOfComponents();
        for (int i = 0; i < this->number_of_processes_; ++i)
        {
            recvBuffers[i]->SetNumberOfComponents(numComponents);
            recvBuffers[i]->SetVoidArray(
                static_cast<unsigned char*>(recvBuffer->GetVoidPointer(0)) +
                    offsets->GetValue(i) * recvBuffer->GetElementComponentSize(),
                recvLengths->GetValue(i) * recvBuffer->GetElementComponentSize(),
                1);
        }
    }
}

//-----------------------------------------------------------------------------
int parallel_communicator::GatherVElementalDataObject(
    xsigmaDataObject* sendData, xsigma::smart_ptr<xsigmaDataObject>* receiveData, int destProcessId)
{
    memory_new<xsigmaCharArray>                        sendBuffer;
    memory_new<xsigmaCharArray>                        recvBuffer;
    std::vector<xsigma::smart_ptr<xsigmaDataArray> > recvBuffers(this->number_of_processes_);

    parallel_communicator::MarshalDataObject(sendData, sendBuffer);
    if (this->local_process_id_ == destProcessId)
    {
        for (int i = 0; i < this->number_of_processes_; ++i)
        {
            recvBuffers[i] = xsigma::smart_ptr<xsigmaCharArray>::New();
        }
    }
    if (this->GatherV(sendBuffer, recvBuffer, &recvBuffers[0], destProcessId))
    {
        if (this->local_process_id_ == destProcessId)
        {
            for (int i = 0; i < this->number_of_processes_; ++i)
            {
                if (!parallel_communicator::UnMarshalDataObject(
                        xsigmaArrayDownCast<xsigmaCharArray>(recvBuffers[i]), receiveData[i]))
                {
                    return 0;
                }
            }
        }
    }
    else
    {
        return 0;
    }
}

//----------------------------------------------------------------------------
int parallel_communicator::GatherV(
    xsigmaDataObject* sendData, xsigma::smart_ptr<xsigmaDataObject>* receiveData, int destProcessId)
{

    int sendType = sendData ? sendData->GetDataObjectType() : -1;
    switch (sendType)
    {
    // error on types we can't send
    case XSIGMA_DATA_OBJECT:
    case XSIGMA_DATA_SET:
    case XSIGMA_PIECEWISE_FUNCTION:
    case XSIGMA_POINT_SET:
    case XSIGMA_UNIFORM_GRID:
    case XSIGMA_GENERIC_DATA_SET:
    case XSIGMA_HYPER_OCTREE:
    case XSIGMA_COMPOSITE_DATA_SET:
    case XSIGMA_HIERARCHICAL_BOX_DATA_SET:  // since we cannot send xsigmaUniformGrid anyways.
    case XSIGMA_MULTIGROUP_DATA_SET:        // obsolete
    case XSIGMA_HIERARCHICAL_DATA_SET:      // obsolete
    default:
        XSIGMA_THROW("Cannot gather " << sendData->GetClassName());
        return 0;

    // send elemental data objects
    case XSIGMA_DIRECTED_GRAPH:
    case XSIGMA_UNDIRECTED_GRAPH:
    case XSIGMA_IMAGE_DATA:
    case XSIGMA_POLY_DATA:
    case XSIGMA_RECTILINEAR_GRID:
    case XSIGMA_STRUCTURED_GRID:
    case XSIGMA_STRUCTURED_POINTS:
    case XSIGMA_TABLE:
    case XSIGMA_TREE:
    case XSIGMA_UNSTRUCTURED_GRID:
    case XSIGMA_MULTIBLOCK_DATA_SET:
    case XSIGMA_UNIFORM_GRID_AMR:
    case XSIGMA_OVERLAPPING_AMR:

    case -1:
        return this->GatherVElementalDataObject(sendData, receiveData, destProcessId);
    }
    return 0;
}
*/

//-----------------------------------------------------------------------------
int parallel_communicator::GatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type,
    int         destProcessId)
{
    if (this->local_process_id_ == destProcessId)
    {
        int   result   = 1;
        char* dest     = reinterpret_cast<char*>(recvBuffer);
        int   typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT));
        }
        // Copy local data first in case buffers are the same.
        memmove(
            dest + offsets[this->local_process_id_] * typeSize, sendBuffer, sendLength * typeSize);
        // Receive everything else.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->ReceiveVoidArray(
                    dest + offsets[i] * typeSize, recvLengths[i], type, i, GATHERV_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->SendVoidArray(sendBuffer, sendLength, type, destProcessId, GATHERV_TAG);
    }
}
/*
//-----------------------------------------------------------------------------
int parallel_communicator::GatherV(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int destProcessId)
{
    memory_new<xsigmaIdTypeArray> recvLengths;
    memory_new<xsigmaIdTypeArray> offsets;
    return this->GatherV(sendBuffer, recvBuffer, recvLengths, offsets, destProcessId);
}

//-----------------------------------------------------------------------------
int parallel_communicator::GatherV(
    xsigmaDataArray* sendBuffer,
    xsigmaDataArray* recvBuffer,
    int64_t*        recvLengths,
    int64_t*        offsets,
    int             destProcessId)
{
    int type = sendBuffer->GetDataType();
    if (recvBuffer && (type != recvBuffer->GetDataType()))
    {
        XSIGMA_THROW("Send/receive buffers do not match!");
        return 0;
    }
    return this->GatherVVoidArray(
        sendBuffer->GetVoidPointer(0),
        (recvBuffer ? recvBuffer->GetVoidPointer(0) : nullptr),
        (sendBuffer->GetNumberOfComponents() * sendBuffer->GetNumberOfTuples()),
        recvLengths,
        offsets,
        type,
        destProcessId);
}

//-----------------------------------------------------------------------------
int parallel_communicator::GatherV(
    xsigmaDataArray*   sendBuffer,
    xsigmaDataArray*   recvBuffer,
    xsigmaIdTypeArray* recvLengthsArray,
    xsigmaIdTypeArray* offsetsArray,
    int               destProcessId)
{
    int64_t* recvLengths   = recvLengthsArray->WritePointer(0, this->GetNumberOfProcesses());
    int64_t* offsets       = offsetsArray->WritePointer(0, this->GetNumberOfProcesses() + 1);
    int      numComponents = sendBuffer->GetNumberOfComponents();
    int64_t  numTuples     = sendBuffer->GetNumberOfTuples();
    int64_t  sendLength    = numComponents * numTuples;
    if (!this->Gather(&sendLength, recvLengths, 1, destProcessId))
    {
        return 0;
    }
    if (destProcessId == this->local_process_id_)
    {
        offsets[0] = 0;
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if ((recvLengths[i] % numComponents) != 0)
            {
                XSIGMA_LOG_WARNING( "Not all send buffers have same tuple size.");
            }
            offsets[i + 1] = offsets[i] + recvLengths[i];
        }
        recvBuffer->SetNumberOfComponents(numComponents);
        recvBuffer->SetNumberOfTuples(offsets[this->number_of_processes_] / numComponents);
    }
    return this->GatherV(sendBuffer, recvBuffer, recvLengths, offsets, destProcessId);
}
*/
//-----------------------------------------------------------------------------
int parallel_communicator::ScatterVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int srcProcessId)
{
    if (this->local_process_id_ == srcProcessId)
    {
        int         result   = 1;
        const char* src      = reinterpret_cast<const char*>(sendBuffer);
        int         typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT));
        }
        // Send to everywhere.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ == i)
            {
                memmove(
                    recvBuffer,
                    src + this->local_process_id_ * length * typeSize,
                    length * typeSize);
            }
            else
            {
                result &=
                    this->SendVoidArray(src + i * length * typeSize, length, type, i, SCATTER_TAG);
            }
        }
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(recvBuffer, length, type, srcProcessId, SCATTER_TAG);
    }
}
/*
//-----------------------------------------------------------------------------
int parallel_communicator::Scatter(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int srcProcessId)
{
    int         type          = recvBuffer->GetDataType();
    const void* sb            = nullptr;
    void*       rb            = recvBuffer->GetVoidPointer(0);
    int         numComponents = recvBuffer->GetNumberOfComponents();
    int64_t     numTuples     = recvBuffer->GetNumberOfTuples();
    if (this->local_process_id_ == srcProcessId)
    {
        if (type != sendBuffer->GetDataType())
        {
            XSIGMA_THROW( "Data type mismatch.");
            return 0;
        }
        if (sendBuffer->GetNumberOfComponents() * sendBuffer->GetNumberOfTuples() <
            numComponents * numTuples)
        {
            XSIGMA_THROW( "Send buffer not large enough for requested data.");
            return 0;
        }
        sb = sendBuffer->GetVoidPointer(0);
    }
    return this->ScatterVoidArray(sb, rb, numComponents * numTuples, type, srcProcessId);
}
*/

//-----------------------------------------------------------------------------
int parallel_communicator::ScatterVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t*    sendLengths,
    int64_t*    offsets,
    int64_t     recvLength,
    int         type,
    int         srcProcessId)
{
    if (this->local_process_id_ == srcProcessId)
    {
        int         result   = 1;
        const char* src      = reinterpret_cast<const char*>(sendBuffer);
        int         typeSize = 1;
        switch (type)
        {
            MACRO_PARALLEL_TEMPLATE(typeSize = sizeof(XSIGMA_TT));
        }
        // Send to everywhere except myself.
        for (int i = 0; i < this->number_of_processes_; i++)
        {
            if (this->local_process_id_ != i)
            {
                result &= this->SendVoidArray(
                    src + offsets[i] * typeSize, sendLengths[i], type, i, SCATTERV_TAG);
            }
        }
        // Send to myself last in case send and receive buffers are the same.
        memmove(
            recvBuffer, src + offsets[this->local_process_id_] * typeSize, recvLength * typeSize);
        return result;
    }
    else
    {
        return this->ReceiveVoidArray(recvBuffer, recvLength, type, srcProcessId, SCATTERV_TAG);
    }
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type)
{
    int result = 1;
    result &= this->GatherVoidArray(sendBuffer, recvBuffer, length, type, 0);
    result &= this->BroadcastVoidArray(recvBuffer, length * this->number_of_processes_, type, 0);
    return result;
}
/*
//-----------------------------------------------------------------------------
int parallel_communicator::AllGather(xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer)
{
    int type = sendBuffer->GetDataType();
    if (type != recvBuffer->GetDataType())
    {
        XSIGMA_THROW( "Send and receive types do not match.");
        return 0;
    }
    int     numComponents = sendBuffer->GetNumberOfComponents();
    int64_t numTuples     = sendBuffer->GetNumberOfTuples();
    recvBuffer->SetNumberOfComponents(numComponents);
    recvBuffer->SetNumberOfTuples(numTuples * this->number_of_processes_);
    return this->AllGatherVoidArray(
        sendBuffer->GetVoidPointer(0),
        recvBuffer->GetVoidPointer(0),
        numComponents * numTuples,
        type);
}
*/
//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherVVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     sendLength,
    int64_t*    recvLengths,
    int64_t*    offsets,
    int         type)
{
    int result = 1;
    result &=
        this->GatherVVoidArray(sendBuffer, recvBuffer, sendLength, recvLengths, offsets, type, 0);
    // Find the maximum place in the array that contains data.
    int64_t maxIndex = 0;
    for (int i = 0; i < this->number_of_processes_; i++)
    {
        int64_t index = recvLengths[i] + offsets[i];
        maxIndex      = (maxIndex < index) ? index : maxIndex;
    }
    result &= this->BroadcastVoidArray(recvBuffer, maxIndex, type, 0);
    return result;
}
/*
//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherV(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int64_t* recvLengths, int64_t*
offsets)
{
     int type = sendBuffer->GetDataType();
     if (type != recvBuffer->GetDataType())
     {
         XSIGMA_THROW("Send/receive buffers do not match!");
         return 0;
     }
     return this->AllGatherVVoidArray(
         sendBuffer->GetVoidPointer(0),
         recvBuffer->GetVoidPointer(0),
         (sendBuffer->GetNumberOfComponents() * sendBuffer->GetNumberOfTuples()),
         recvLengths,
         offsets,
         type);
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllGatherV(xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer)
{
    std::vector<int64_t> recvLengths(this->number_of_processes_);
    std::vector<int64_t> offsets(this->number_of_processes_ + 1);
    int                  numComponents = sendBuffer->GetNumberOfComponents();
    int64_t              numTuples     = sendBuffer->GetNumberOfTuples();
    int64_t              sendLength    = numComponents * numTuples;
    if (!this->AllGather(&sendLength, &recvLengths.at(0), 1))
    {
        return 0;
    }
    offsets[0] = 0;
    for (int i = 0; i < this->number_of_processes_; i++)
    {
        if ((recvLengths[i] % numComponents) != 0)
        {
            XSIGMA_LOG_WARNING( "Not all send buffers have same tuple size.");
        }
        offsets[i + 1] = offsets[i] + recvLengths[i];
    }
    recvBuffer->SetNumberOfComponents(numComponents);
    recvBuffer->SetNumberOfTuples(offsets[this->number_of_processes_] / numComponents);
    return this->AllGatherV(sendBuffer, recvBuffer, &recvLengths.at(0), &offsets.at(0));
}
*/

//-----------------------------------------------------------------------------
int parallel_communicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    int         operation,
    int         destProcessId)
{
#define OP_CASE(id, opclass)                                 \
    case id:                                                 \
        opClass = new parallel_communicator##opclass##Class; \
        break;

    parallel_communicator::Operation* opClass = nullptr;

    switch (operation)
    {
        OP_CASE(MAX_OP, Max);
        OP_CASE(MIN_OP, Min);
        OP_CASE(SUM_OP, Sum);
        OP_CASE(PRODUCT_OP, Product);
        OP_CASE(LOGICAL_AND_OP, LogicalAnd);
        OP_CASE(BITWISE_AND_OP, BitwiseAnd);
        OP_CASE(LOGICAL_OR_OP, LogicalOr);
        OP_CASE(BITWISE_OR_OP, BitwiseOr);
        OP_CASE(LOGICAL_XOR_OP, LogicalXor);
        OP_CASE(BITWISE_XOR_OP, BitwiseXor);
    default:
        // XSIGMA_LOG_WARNING( "Operation number " << operation << " not supported.");
        return 0;
    }

    int retVal =
        this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, opClass, destProcessId);
    delete opClass;

    return retVal;

#undef OP_CASE
}

//-----------------------------------------------------------------------------
int parallel_communicator::ReduceVoidArray(
    const void* sendBuffer,
    void*       recvBuffer,
    int64_t     length,
    int         type,
    Operation*  operation,
    int         destProcessId)
{
    if (this->local_process_id_ < this->number_of_processes_ - 1)
    {
        this->ReceiveVoidArray(recvBuffer, length, type, this->local_process_id_ + 1, REDUCE_TAG);
        operation->Function(sendBuffer, recvBuffer, length, type);
        sendBuffer = recvBuffer;
    }

    if (this->local_process_id_ > 0)
    {
        this->SendVoidArray(sendBuffer, length, type, this->local_process_id_ - 1, REDUCE_TAG);
        if (this->local_process_id_ == destProcessId)
        {
            this->ReceiveVoidArray(recvBuffer, length, type, 0, REDUCE_TAG);
        }
    }
    else  // this->local_process_id_ == 0
    {
        if (destProcessId != 0)
        {
            this->SendVoidArray(sendBuffer, length, type, destProcessId, REDUCE_TAG);
        }
        else if (this->number_of_processes_ == 1)
        {
            // Special case: just one process.  Copy src to destination.
            switch (type)
            {
                MACRO_PARALLEL_TEMPLATE(std::copy(
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer),
                    reinterpret_cast<const XSIGMA_TT*>(sendBuffer) + length,
                    reinterpret_cast<XSIGMA_TT*>(recvBuffer)));
            }
        }
    }
    return 1;
}

/*
//-----------------------------------------------------------------------------
int parallel_communicator::Reduce(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int operation, int destProcessId)
{
    int     type       = sendBuffer->GetDataType();
    int     components = sendBuffer->GetNumberOfComponents();
    int64_t tuples     = sendBuffer->GetNumberOfTuples();

    if (type != recvBuffer->GetDataType())
    {
        XSIGMA_THROW( "Send and receive types do not match.");
        return 0;
    }
    recvBuffer->SetNumberOfComponents(components);
    recvBuffer->SetNumberOfTuples(tuples);

    return this->ReduceVoidArray(
        sendBuffer->GetVoidPointer(0),
        recvBuffer->GetVoidPointer(0),
        components * tuples,
        type,
        operation,
        destProcessId);
}

//-----------------------------------------------------------------------------
int parallel_communicator::Reduce(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, Operation* operation, int destProcessId)
{
    int     type       = sendBuffer->GetDataType();
     int     components = sendBuffer->GetNumberOfComponents();
     int64_t tuples     = sendBuffer->GetNumberOfTuples();

     if (type != recvBuffer->GetDataType())
     {
         XSIGMA_THROW( "Send and receive types do not match.");
         return 0;
     }
     recvBuffer->SetNumberOfComponents(components);
     recvBuffer->SetNumberOfTuples(tuples);

     return this->ReduceVoidArray(
         sendBuffer->GetVoidPointer(0),
         recvBuffer->GetVoidPointer(0),
         components * tuples,
         type,
         operation,
         destProcessId);
}
*/

//-----------------------------------------------------------------------------
int parallel_communicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, int operation)
{
    if (this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, operation, 0))
    {
        return this->BroadcastVoidArray(recvBuffer, length, type, 0);
    }
    return 0;
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllReduceVoidArray(
    const void* sendBuffer, void* recvBuffer, int64_t length, int type, Operation* operation)
{
    if (this->ReduceVoidArray(sendBuffer, recvBuffer, length, type, operation, 0))
    {
        return this->BroadcastVoidArray(recvBuffer, length, type, 0);
    }
    return 0;
}

/*
//-----------------------------------------------------------------------------
int parallel_communicator::AllReduce(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, int operation)
{
    int     type       = sendBuffer->GetDataType();
    int     components = sendBuffer->GetNumberOfComponents();
    int64_t tuples     = sendBuffer->GetNumberOfTuples();

    if (type != recvBuffer->GetDataType())
    {
        XSIGMA_THROW( "Send and receive types do not match.");
        return 0;
    }
    recvBuffer->SetNumberOfComponents(components);
    recvBuffer->SetNumberOfTuples(tuples);

    return this->AllReduceVoidArray(
        sendBuffer->GetVoidPointer(0),
        recvBuffer->GetVoidPointer(0),
        components * tuples,
        type,
        operation);
}

//-----------------------------------------------------------------------------
int parallel_communicator::AllReduce(
    xsigmaDataArray* sendBuffer, xsigmaDataArray* recvBuffer, Operation* operation)
{
    int     type       = sendBuffer->GetDataType();
    int     components = sendBuffer->GetNumberOfComponents();
    int64_t tuples     = sendBuffer->GetNumberOfTuples();

    if (type != recvBuffer->GetDataType())
    {
        XSIGMA_THROW( "Send and receive types do not match.");
        return 0;
    }
    recvBuffer->SetNumberOfComponents(components);
    recvBuffer->SetNumberOfTuples(tuples);

    return this->AllReduceVoidArray(
        sendBuffer->GetVoidPointer(0),
        recvBuffer->GetVoidPointer(0),
        components * tuples,
        type,
        operation);
}
*/

//-----------------------------------------------------------------------------
int parallel_communicator::Broadcast(parallel_multi_process_stream& stream, int srcProcessId)
{
    if (GetLocalProcessId() == srcProcessId)
    {
        std::vector<unsigned char> data;
        stream.GetRawData(data);
        unsigned int length = static_cast<unsigned int>(data.size());
        if (!this->Broadcast(reinterpret_cast<int*>(&length), 1, srcProcessId))
        {
            return 0;
        }
        if (length > 0)
        {
            return this->Broadcast(&data[0], length, srcProcessId);
        }
        return 1;
    }
    else
    {
        stream.Reset();
        unsigned int length = 0;
        if (!this->Broadcast(reinterpret_cast<int*>(&length), 1, srcProcessId))
        {
            return 0;
        }
        if (length > 0)
        {
            std::vector<unsigned char> data;
            data.resize(length);
            if (!this->Broadcast(&data[0], length, srcProcessId))
            {
                return 0;
            }
            stream.SetRawData(data);
        }
        return 1;
    }
}

//----------------------------------------------------------------------------
int parallel_communicator::Send(const parallel_multi_process_stream& stream, int remoteId, int tag)
{
    std::vector<unsigned char> data;
    stream.GetRawData(data);
    unsigned int length = static_cast<unsigned int>(data.size());
    if (!this->Send(&length, 1, remoteId, tag))
    {
        return 0;
    }
    if (length > 0)
    {
        return this->Send(&data[0], length, remoteId, tag);
    }
    return 1;
}

//----------------------------------------------------------------------------
int parallel_communicator::Receive(parallel_multi_process_stream& stream, int remoteId, int tag)
{
    stream.Reset();

    unsigned int length;
    if (!this->Receive(&length, 1, remoteId, tag))
    {
        return 0;
    }

    if (length > 0)
    {
        std::vector<unsigned char> data;
        data.resize(length);
        if (!this->Receive(&data[0], length, remoteId, tag))
        {
            return 0;
        }
        stream.SetRawData(data);
    }
    return 1;
}
}  // namespace xsigma