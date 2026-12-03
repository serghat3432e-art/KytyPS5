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

void SetAmmTraceAddress(const char* value) {
#if defined(_WIN32)
	Check(_putenv_s("KYTY_AMM_TRACE_ADDRESS", value == nullptr ? "" : value) == 0,
	      "AMM trace filter environment can be set");
#else
	if (value != nullptr) {
		Check(setenv("KYTY_AMM_TRACE_ADDRESS", value, 1) == 0,
		      "AMM trace filter environment can be set");
	} else {
		Check(unsetenv("KYTY_AMM_TRACE_ADDRESS") == 0,
		      "AMM trace filter environment can be cleared");
	}
#endif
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
	const std::string ammTrace1 =
	    "AMM trace: map thread='worker' cb=0x1 seq=1 va=0xf0000398a0 size=0x100 extra=0x0 result=0x00000000";
	const std::string ammTrace2 =
	    "AMM trace: unmap thread='worker' cb=0x1 seq=2 va=0xf0000398a0 size=0x100 extra=0x0 result=0x00000000";
	SetAmmTraceAddress(nullptr);
	Check(Log::Compactor::NormalizeKey(ammTrace1) == "AMM map/read trace",
	      "unfiltered AMM traces remain compacted");
	Check(!Log::Compactor::ShouldPreserve(ammTrace1),
	      "unfiltered AMM traces pass through the compactor");
	SetAmmTraceAddress("0xf0000398a0");
	Check(Log::Compactor::NormalizeKey(ammTrace1) == ammTrace1,
	      "address-filtered AMM trace details are retained");
	Check(Log::Compactor::ShouldPreserve(ammTrace1),
	      "address-filtered AMM traces bypass repeat suppression");
	Log::Compactor::LineCompactor ammTraceCompactor;
	Check(ammTraceCompactor.Accept(ammTrace1).value() == ammTrace1 &&
	          ammTraceCompactor.Accept(ammTrace1).value() == ammTrace1,
	      "repeated address-filtered AMM trace records are retained");
	SetAmmTraceAddress(nullptr);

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
