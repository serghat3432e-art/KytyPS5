#include "common/guestLoad.h"

#include <cstdio>
#include <cstdlib>

namespace {

void Check(bool value, const char* message) {
	if (!value) {
		std::fprintf(stderr, "GuestLoadPolicyTests: failed: %s\n", message);
		std::abort();
	}
}

} // namespace

int main() {
	Check(!GuestLoad::UnmappedReadZeroEnabled(nullptr), "unset mode is disabled");
	Check(!GuestLoad::UnmappedReadZeroEnabled(""), "empty mode is disabled");
	Check(!GuestLoad::UnmappedReadZeroEnabled("0"), "zero disables the mode");
	Check(!GuestLoad::UnmappedReadZeroEnabled("false"), "false disables the mode");
	Check(GuestLoad::UnmappedReadZeroEnabled("1"), "one enables the mode");
	std::printf("GuestLoadPolicyTests: all passed\n");
	return 0;
}
