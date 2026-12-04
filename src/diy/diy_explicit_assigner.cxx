#include "diy_explicit_assigner.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iterator>
#include <numeric>

namespace
{
inline int NearestPowerOfTwo(int x)
{
    unsigned int z = ((x > 0) ? x - 1 : 0);
    z |= z >> 1;
    z |= z >> 2;
    z |= z >> 4;
    z |= z >> 8;
    z |= z >> 16;
    return static_cast<int>(z + 1);
}
}  // namespace
//----------------------------------------------------------------------------
diy_explicit_assigner::diy_explicit_assigner(
    diy::mpi::communicator comm, int local_blocks, bool force_power_of_two /*=false*/)
    : diy::StaticAssigner(comm.size(), local_blocks)
{
    std::vector<int> block_counts;
    if (comm.size() > 1)
    {
        block_counts.resize(comm.size());
        diy::mpi::all_gather(comm, local_blocks, block_counts);
    }
    else
    {
        block_counts.push_back(local_blocks);
    }
    assert(block_counts.size() >= 1);

    if (force_power_of_two)
    {
        const int global_num_blocks = std::accumulate(block_counts.begin(), block_counts.end(), 0);
        const int global_block_counts_pow_2 = NearestPowerOfTwo(global_num_blocks);

        // we pad each rank with extra blocks
        auto       extra_blocks = global_block_counts_pow_2 - global_num_blocks;
        const auto extra_blocks_per_rank =
            static_cast<int>(std::ceil(extra_blocks / static_cast<double>(block_counts.size())));
        for (auto& count : block_counts)
        {
            if (extra_blocks > 0)
            {
                const auto padding = std::min(extra_blocks_per_rank, extra_blocks);
                count += padding;
                extra_blocks -= padding;
            }
        }
        assert(
            std::accumulate(block_counts.begin(), block_counts.end(), 0) ==
            global_block_counts_pow_2);
    }

    // convert to inclusive-scan
    this->scan_block_counts_ = std::move(block_counts);
    for (size_t cc = 1; cc < this->scan_block_counts_.size(); ++cc)
    {
        this->scan_block_counts_[cc] += this->scan_block_counts_[cc - 1];
    }
    this->set_nblocks(this->scan_block_counts_.back());

    assert(force_power_of_two == false || NearestPowerOfTwo(this->nblocks()) == this->nblocks());
}

//----------------------------------------------------------------------------
int diy_explicit_assigner::rank(int gid) const
{
    auto iter =
        std::lower_bound(this->scan_block_counts_.begin(), this->scan_block_counts_.end(), gid + 1);
    assert(iter != this->scan_block_counts_.end());
    return static_cast<int>(std::distance(this->scan_block_counts_.begin(), iter));
}

//----------------------------------------------------------------------------
void diy_explicit_assigner::local_gids(int rank, std::vector<int>& gids) const
{
    const auto min = rank == 0 ? 0 : this->scan_block_counts_[rank - 1];
    const auto max = this->scan_block_counts_[rank];
    gids.resize(max - min);
    std::iota(gids.begin(), gids.end(), min);
}
