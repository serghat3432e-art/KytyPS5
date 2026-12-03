#include "common/logging/logCompactor.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

void Check(bool value, const char* message) {
	if (!value) {
		std::fprintf(stderr, "LogCompactorTests: failed: %s\n", message);
		std::abort();
	}
}

} // namespace

int main() {
	Check(Log::Compactor::NormalizeKey(
	          "APR resolve missing path: /app0/data/one.rpf -> /missing/one.rpf") ==
	          "APR resolve missing path",
	      "APR missing paths share a category");
	Check(Log::Compactor::NormalizeKey("Equeue wait timedout: GPU Flip Event") ==
	          "Equeue wait timedout",
	      "flip waits share a timeout category");
	Check(Log::Compactor::NormalizeKey("decode-split instance = 0x00060010, result = 8") ==
	          "decode-split instance",
	      "decode split messages share a category");
	Check(Log::Compactor::NormalizeKey("Accessed non-GPU cached memory at 0x1234") ==
	          "Accessed non-GPU cached memory",
	      "cached-memory faults share a category");

	Log::Compactor::LineCompactor compactor;
	Check(compactor.Accept("same diagnostic").value() == "same diagnostic",
	      "the first repeated line is retained");
	for (int i = 0; i < 98; i++) {
		Check(!compactor.Accept("same diagnostic").has_value(),
		      "ordinary repeats are suppressed");
	}
	auto summary = compactor.Accept("same diagnostic");
	Check(summary && summary->find("count=100") != std::string::npos,
	      "a count summary is emitted at 100 repeats");

	compactor.Reset();
	compactor.Accept("APR resolve missing path: /app0/one.rpf");
	compactor.Accept("APR resolve missing path: /app0/two.rpf");
	auto finished = compactor.Finish();
	Check(finished.size() == 1 && finished.front().find("count=2") != std::string::npos,
	      "different missing paths finish with one category summary");

	std::printf("LogCompactorTests: all passed\n");
	return 0;
}
