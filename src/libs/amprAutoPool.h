#ifndef EMULATOR_SRC_LIBS_AMPRAUTOPOOL_H_
#define EMULATOR_SRC_LIBS_AMPRAUTOPOOL_H_

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>

namespace Libs::LibAmpr::AmmAutoPool {

inline void RemoveFreeRange(std::map<uint64_t, uint64_t>& ranges, uint64_t start, uint64_t size) {
	if (size == 0) {
		return;
	}
	const auto end = start + size;
	auto       it  = ranges.lower_bound(start);
	if (it != ranges.begin()) {
		auto previous = std::prev(it);
		if (previous->first + previous->second > start) {
			it = previous;
		}
	}
	while (it != ranges.end() && it->first < end) {
		const auto range_start = it->first;
		const auto range_end   = range_start + it->second;
		it                     = ranges.erase(it);
		if (range_start < start) {
			ranges.emplace(range_start, start - range_start);
		}
		if (range_end > end) {
			ranges.emplace(end, range_end - end);
		}
	}
}

template <typename RunMap>
void ForgetReleasedBacking(RunMap& runs, uint64_t start, uint64_t size) {
	if (size == 0) {
		return;
	}
	const auto end = start + size;
	for (auto it = runs.begin(); it != runs.end();) {
		const auto va         = it->first;
		const auto dmem       = it->second.dmem;
		const auto run_size   = it->second.size;
		const auto dmem_end   = dmem + run_size;
		if (dmem >= end || dmem_end <= start) {
			++it;
			continue;
		}

		it = runs.erase(it);
		const auto overlap_start = std::max(dmem, start);
		const auto overlap_end   = std::min(dmem_end, end);
		if (dmem < overlap_start) {
			runs.emplace(va, typename RunMap::mapped_type {dmem, overlap_start - dmem});
		}
		if (overlap_end < dmem_end) {
			runs.emplace(va + (overlap_end - dmem), typename RunMap::mapped_type {
			                                         overlap_end, dmem_end - overlap_end});
		}
	}
}

template <typename RunMap>
void ForgetReleasedBacking(std::map<uint64_t, uint64_t>& free_ranges, RunMap& runs,
                           uint64_t start, uint64_t size) {
	RemoveFreeRange(free_ranges, start, size);
	ForgetReleasedBacking(runs, start, size);
}

} // namespace Libs::LibAmpr::AmmAutoPool

#endif // EMULATOR_SRC_LIBS_AMPRAUTOPOOL_H_
