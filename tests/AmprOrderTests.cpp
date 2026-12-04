// AMM submission order (libs/amprOrder.h): an unmap leaves out the parts a later submission mapped.
#include "libs/amprOrder.h"
#include "libs/amprAutoPool.h"

#include <cstdio>
#include <cstdlib>

namespace {
namespace Order = Libs::LibAmpr::AmmOrder;

void Check(bool condition, const char* message) {
	if (!condition) {
		std::fprintf(stderr, "AmprOrderTests: %s\n", message);
		std::abort();
	}
}

void Reset() {
	std::scoped_lock lock(Order::g_mutex);
	Order::g_ranges.clear();
}

// An unmap from an older submission keeps what a later one mapped in its range.
void TestOlderUnmapKeepsNewerMap() {
	Reset();
	const auto older = Order::NextSeq();
	const auto newer = Order::NextSeq();
	Order::Mapped(0x10000, 0x8000, older);
	Order::Mapped(0x12000, 0x2000, newer); // remapped inside by a later submission
	uint64_t   kept   = 0;
	const auto pieces = Order::UnmapPieces(0x10000, 0x8000, older, &kept);
	Check(kept == 0x2000, "the newer map's bytes are kept");
	Check(pieces.size() == 2 && pieces[0].first == 0x10000 && pieces[0].second == 0x2000 &&
	          pieces[1].first == 0x14000 && pieces[1].second == 0x4000,
	      "the unmap removes the older parts around it");
	// The kept part still belongs to the newer submission: an unmap from it removes it.
	const auto again = Order::UnmapPieces(0x12000, 0x2000, newer, &kept);
	Check(kept == 0 && again.size() == 1 && again[0].first == 0x12000 && again[0].second == 0x2000,
	      "the newer submission's own unmap removes it");
}

// An unmap from the newest submission (or of untracked memory) removes all of its range.
void TestNewestUnmapRemovesAll() {
	Reset();
	const auto first = Order::NextSeq();
	Order::Mapped(0x20000, 0x4000, first);
	const auto later  = Order::NextSeq();
	uint64_t   kept   = 0;
	const auto pieces = Order::UnmapPieces(0x1f000, 0x6000, later, &kept);
	Check(kept == 0 && pieces.size() == 1 && pieces[0].first == 0x1f000 && pieces[0].second == 0x6000,
	      "a later unmap removes everything, untracked bytes included");
	const auto none = Order::UnmapPieces(0x20000, 0x4000, first, &kept);
	Check(kept == 0 && none.size() == 1, "nothing stays tracked after the unmap");
}

// A remap by a later submission replaces the older record (splitting it).
void TestRemapSplits() {
	Reset();
	const auto a = Order::NextSeq();
	Order::Mapped(0x30000, 0x3000, a);
	const auto b = Order::NextSeq();
	Order::Mapped(0x31000, 0x1000, b);
	uint64_t   kept   = 0;
	const auto pieces = Order::UnmapPieces(0x30000, 0x3000, a, &kept);
	Check(kept == 0x1000 && pieces.size() == 2, "the middle page mapped later is kept");
}

struct AutoRun {
	uint64_t dmem;
	uint64_t size;
};

void TestAutomaticBackingTake() {
	std::map<uint64_t, uint64_t> free_ranges {{0x10000, 0x2000}, {0x40000, 0x1000}};
	std::vector<std::pair<uint64_t, uint64_t>> pieces;

	Check(Libs::LibAmpr::AmmAutoPool::Take(free_ranges, 0x3000, &pieces),
	      "PRT backing can be taken from fragmented donated ranges");
	Check(pieces == std::vector<std::pair<uint64_t, uint64_t>> {{0x10000, 0x2000},
	                                                           {0x40000, 0x1000}},
	      "the donated ranges are taken in address order");
	Check(free_ranges.empty(), "taken backing is removed from the free pool");

	free_ranges = {{0x80000, 0x1000}};
	Check(!Libs::LibAmpr::AmmAutoPool::Take(free_ranges, 0x2000, &pieces),
	      "insufficient donated backing is rejected");
	Check(pieces.empty() && free_ranges == std::map<uint64_t, uint64_t> {{0x80000, 0x1000}},
	      "failed backing take leaves the pool unchanged");
}

void TestReleasedBackingIsForgotten() {
	std::map<uint64_t, uint64_t> free_ranges {{0x10000, 0x10000}};
	std::map<uint64_t, AutoRun> runs {{0xf000, {0x30000, 0x8000}}};

	Libs::LibAmpr::AmmAutoPool::ForgetReleasedBacking(free_ranges, runs, 0x14000, 0x4000);
	Libs::LibAmpr::AmmAutoPool::ForgetReleasedBacking(free_ranges, runs, 0x32000, 0x2000);

	Check(free_ranges.size() == 2 && free_ranges.at(0x10000) == 0x4000 &&
	          free_ranges.at(0x18000) == 0x8000,
	      "released direct memory is removed from the free pool");
	Check(runs.size() == 2 && runs.at(0xf000).dmem == 0x30000 &&
	          runs.at(0xf000).size == 0x2000 && runs.at(0x13000).dmem == 0x34000 &&
	          runs.at(0x13000).size == 0x4000,
	      "released direct memory is removed from tracked mappings");
}

} // namespace

int main() {
	TestOlderUnmapKeepsNewerMap();
	TestNewestUnmapRemovesAll();
	TestRemapSplits();
	TestAutomaticBackingTake();
	TestReleasedBackingIsForgotten();
	std::printf("AmprOrderTests: all passed\n");
	return 0;
}
