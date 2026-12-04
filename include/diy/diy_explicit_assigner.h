/**
 * @class diy_explicit_assigner
 * @brief assigner for use with DIY
 *
 * diy_explicit_assigner is a diy::StaticAssigner specialization that be used
 * where the block assignment is not strictly round-robin or contiguous which
 * assumes blocks equally split among ranks. This supports the case where each
 * rank has arbitrary number of blocks per rank. The constructor is provided the
 * mpi parallel_communicator and the number of local blocks. It performs parallel
 * communication to exchange information about blocks with all participating
 * ranks.
 *
 * diy_explicit_assigner also supports ability to pad each rank such that the
 * total number of blocks across all ranks is a power of two.
 */

#ifndef diy_explicit_assigner_h
#define diy_explicit_assigner_h

#include "Core/common/macros.h"
// clang-format off
#include "xsigma_diy2.h"
#include XSIGMA_DIY2(diy/mpi.hpp)
#include XSIGMA_DIY2(diy/assigner.hpp)
// clang-format on

#ifdef _WIN32
#pragma warning( \
    disable : 4275) /* non dll-interface class `diy::StaticAssigner` used as base for \
                                   \ dll-interface class */
#endif

#define PARALLEL_COMMUNICATOR_LIBRARY_DIY
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_DIY

class PARALLEL_COMMUNICATOR_API diy_explicit_assigner : public diy::StaticAssigner
{
public:
    diy_explicit_assigner(
        diy::mpi::communicator comm, int local_blocks, bool force_power_of_two = false);

    int  rank(int gid) const override;
    void local_gids(int rank, std::vector<int>& gids) const override;

private:
    diy_explicit_assigner(const diy_explicit_assigner&) = delete;
    void operator=(const diy_explicit_assigner&)        = delete;

    std::vector<int> scan_block_counts_;
};

#endif
// XSIGMA-HeaderTest-Exclude: diy_explicit_assigner.h
