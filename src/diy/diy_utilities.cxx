#include "diy_utilities.h"

#include "bounding_box.h"
#include "exception.h"
#include "parallel_multi_process_controller.h"

#if PARALLEL_COMMUNICATOR_ENABLE_MPI
#include "mpi_handles.h"
#include "mpi_communicator.h"
#include "mpi_controller.h"
#endif

#include <cassert>

static unsigned int diy_utilities_cleanup_counter = 0;
#if PARALLEL_COMMUNICATOR_ENABLE_MPI
static parallel_communicator::mpi_controller* diy_utilities_cleanup_mpi_controller = nullptr;
#endif

namespace parallel_communicator
{
diy_utilities_cleanup::diy_utilities_cleanup()
{
    ++diy_utilities_cleanup_counter;
}

diy_utilities_cleanup::~diy_utilities_cleanup()
{
    if (--diy_utilities_cleanup_counter == 0)
    {
#if PARALLEL_COMMUNICATOR_ENABLE_MPI
        if (diy_utilities_cleanup_mpi_controller)
        {
            MACRO_LOGF(TRACE, "Cleaning up MPI controller created for DIY filters.");
            diy_utilities_cleanup_mpi_controller->Finalize();
            diy_utilities_cleanup_mpi_controller->Delete();
            diy_utilities_cleanup_mpi_controller = nullptr;
        }
#endif
    }
}

//----------------------------------------------------------------------------
void diy_utilities::InitializeEnvironmentForDIY()
{
#if PARALLEL_COMMUNICATOR_ENABLE_MPI
    int mpiOk;
    MPI_Initialized(&mpiOk);
    if (!mpiOk)
    {
        MACRO_LOGF(
            TRACE,
            "Initializing MPI for DIY filters since process did not do so in an MPI enabled "
            "build.");
        assert(diy_utilities_cleanup_mpi_controller == nullptr);
        diy_utilities_cleanup_mpi_controller = mpi_controller::New();

        static int    argc = 0;
        static char** argv = {nullptr};
        diy_utilities_cleanup_mpi_controller->Initialize(&argc, &argv);
    }
#endif
}

//----------------------------------------------------------------------------
diy::mpi::communicator diy_utilities::GetCommunicator(parallel_multi_process_controller* controller)
{
    diy_utilities::InitializeEnvironmentForDIY();

#if PARALLEL_COMMUNICATOR_ENABLE_MPI
    mpi_communicator* mpi_comm =
        mpi_communicator::SafeDownCast(controller ? controller->GetCommunicator() : nullptr);
    return mpi_comm ? diy::mpi::communicator(*mpi_comm->GetMPIComm()->GetHandle())
                      : diy::mpi::communicator(MPI_COMM_SELF);
#else
    (void)controller;
    return diy::mpi::communicator();
#endif
}

//----------------------------------------------------------------------------
void diy_utilities::AllReduce(diy::mpi::communicator& comm, bounding_box& bbox)
{
    if (comm.size() > 1)
    {
        std::vector<double> local_minpoint(3), local_maxpoint(3);
        bbox.GetMinPoint(&local_minpoint[0]);
        bbox.GetMaxPoint(&local_maxpoint[0]);

        std::vector<double> global_minpoint(3), global_maxpoint(3);
        diy::mpi::all_reduce(comm, local_minpoint, global_minpoint, diy::mpi::minimum<float>());
        diy::mpi::all_reduce(comm, local_maxpoint, global_maxpoint, diy::mpi::maximum<float>());

        bbox.SetMinPoint(&global_minpoint[0]);
        bbox.SetMaxPoint(&global_maxpoint[0]);
    }
}
//----------------------------------------------------------------------------
diy::ContinuousBounds diy_utilities::Convert(const bounding_box& bbox)
{
    if (bbox.IsValid())
    {
        diy::ContinuousBounds bds(3);
        bds.min[0] = static_cast<float>(bbox.GetMinPoint()[0]);
        bds.min[1] = static_cast<float>(bbox.GetMinPoint()[1]);
        bds.min[2] = static_cast<float>(bbox.GetMinPoint()[2]);
        bds.max[0] = static_cast<float>(bbox.GetMaxPoint()[0]);
        bds.max[1] = static_cast<float>(bbox.GetMaxPoint()[1]);
        bds.max[2] = static_cast<float>(bbox.GetMaxPoint()[2]);
        return bds;
    }
    return diy::ContinuousBounds(3);
}

//----------------------------------------------------------------------------
bounding_box diy_utilities::Convert(const diy::ContinuousBounds& bds)
{
    double bounds[6];
    bounds[0] = bds.min[0];
    bounds[1] = bds.max[0];
    bounds[2] = bds.min[1];
    bounds[3] = bds.max[1];
    bounds[4] = bds.min[2];
    bounds[5] = bds.max[2];
    bounding_box bbox;
    bbox.SetBounds(bounds);
    return bbox;
}

//----------------------------------------------------------------------------
void diy_utilities::Broadcast(
    diy::mpi::communicator& comm, std::vector<bounding_box>& boxes, int source)
{
    // FIXME: can't this be made more elegant?
    std::vector<double> raw_bounds;
    if (comm.rank() == source)
    {
        raw_bounds.resize(6 * boxes.size());
        for (size_t cc = 0; cc < boxes.size(); ++cc)
        {
            boxes[cc].GetBounds(&raw_bounds[6 * cc]);
        }
    }
    diy::mpi::broadcast(comm, raw_bounds, source);
    if (comm.rank() != source)
    {
        boxes.resize(raw_bounds.size() / 6);
        for (size_t cc = 0; cc < boxes.size(); ++cc)
        {
            boxes[cc].SetBounds(&raw_bounds[6 * cc]);
        }
    }
}
}  // namespace parallel_communicator
