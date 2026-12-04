#include "diy_utilities.h"

#include "../Core/bounding_box.h"
#include "Core/util/exception.h"
#include "parallel_multi_process_controller.h"
//#include "xsigmaXMLDataObjectWriter.h"
//#include "xsigmaXMLUnstructuredGridReader.h"
#include "Core/memory/aligned_allocator.h"

#if XSIGMA_MODULE_ENABLE_XSIGMA_ParallelMPI
#include "xsigmaMPI.h"
#include "xsigmaMPICommunicator.h"
#include "xsigmaMPIController.h"
#endif

#include <cassert>

static unsigned int diy_utilitiesCleanupCounter = 0;
#if XSIGMA_MODULE_ENABLE_XSIGMA_ParallelMPI
static xsigma::xsigmaMPIController* diy_utilitiesCleanupMPIController = nullptr;
#endif

namespace xsigma
{
diy_utilitiesCleanup::diy_utilitiesCleanup()
{
    ++diy_utilitiesCleanupCounter;
}

diy_utilitiesCleanup::~diy_utilitiesCleanup()
{
    if (--diy_utilitiesCleanupCounter == 0)
    {
#if XSIGMA_MODULE_ENABLE_XSIGMA_ParallelMPI
        if (diy_utilitiesCleanupMPIController)
        {
            XSIGMA_LOGF(TRACE, "Cleaning up MPI controller created for DIY filters.");
            diy_utilitiesCleanupMPIController->Finalize();
            diy_utilitiesCleanupMPIController->Delete();
            diy_utilitiesCleanupMPIController = nullptr;
        }
#endif
    }
}

//----------------------------------------------------------------------------
void diy_utilities::InitializeEnvironmentForDIY()
{
#if XSIGMA_MODULE_ENABLE_XSIGMA_ParallelMPI
    int mpiOk;
    MPI_Initialized(&mpiOk);
    if (!mpiOk)
    {
        XSIGMA_LOGF(
            TRACE,
            "Initializing MPI for DIY filters since process did not do so in an MPI enabled "
            "build.");
        assert(diy_utilitiesCleanupMPIController == nullptr);
        diy_utilitiesCleanupMPIController = xsigmaMPIController::New();

        static int    argc = 0;
        static char** argv = {nullptr};
        diy_utilitiesCleanupMPIController->Initialize(&argc, &argv);
    }
#endif
}

//----------------------------------------------------------------------------
diy::mpi::communicator diy_utilities::GetCommunicator(parallel_multi_process_controller* controller)
{
    diy_utilities::InitializeEnvironmentForDIY();

#if XSIGMA_MODULE_ENABLE_XSIGMA_ParallelMPI
    xsigmaMPICommunicator* xsigmacomm =
        xsigmaMPICommunicator::SafeDownCast(controller ? controller->GetCommunicator() : nullptr);
    return xsigmacomm ? diy::mpi::communicator(*xsigmacomm->GetMPIComm()->GetHandle())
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
/*
//----------------------------------------------------------------------------
void diy_utilities::Save(diy::BinaryBuffer& bb, xsigmaDataSet* p)
{
    if (p)
    {
        diy::save(bb, p->GetDataObjectType());
        auto writer = xsigmaXMLDataObjectWriter::NewWriter(p->GetDataObjectType());
        if (writer)
        {
            writer->WriteToOutputStringOn();
            writer->SetCompressorTypeToLZ4();
            writer->SetEncodeAppendedData(false);
            writer->SetInputDataObject(p);
            writer->Write();
            diy::save(bb, writer->GetOutputString());
            writer->Delete();
        }
        else
        {
            XSIGMA_LOGF(
                ERROR,
                "Cannot serialize `%s` yet. Aborting for debugging purposes.",
                p->GetClassName());
            abort();
        }
    }
    else
    {
        diy::save(
            bb, static_cast<int>(-1));  // can't be XSIGMA_VOID since XSIGMA_VOID == XSIGMA_POLY_DATA.
    }
}

//----------------------------------------------------------------------------
void diy_utilities::Load(diy::BinaryBuffer& bb, xsigmaDataSet*& p)
{
    p = nullptr;
    int type;
    diy::load(bb, type);
    if (type == -1)
    {
        p = nullptr;
    }
    else
    {
        std::string data;
        diy::load(bb, data);

        assert(type == XSIGMA_UNSTRUCTURED_GRID);
        memory_new<xsigmaXMLUnstructuredGridReader> reader;
        reader->ReadFromInputStringOn();
        reader->SetInputString(data);
        reader->Update();

        p = xsigmaUnstructuredGrid::New();
        p->ShallowCopy(reader->GetOutputDataObject(0));
    }
}
*/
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
/*
//----------------------------------------------------------------------------
std::vector<xsigmaDataSet*> diy_utilities::GetDataSets(xsigmaDataObject* input)
{
    std::vector<xsigmaDataSet*> datasets;
    if (auto cd = xsigmaCompositeDataSet::SafeDownCast(input))
    {
        auto iter = cd->NewIterator();
        for (iter->InitTraversal(); !iter->IsDoneWithTraversal(); iter->GoToNextItem())
        {
            if (auto ds = xsigmaDataSet::SafeDownCast(iter->GetCurrentDataObject()))
            {
                datasets.push_back(ds);
            }
        }
        iter->Delete();
    }
    else if (auto ds = xsigmaDataSet::SafeDownCast(input))
    {
        datasets.push_back(ds);
    }

    return datasets;
}
*/
}  // namespace xsigma
