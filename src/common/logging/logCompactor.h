#ifndef KYTY_COMMON_LOGGING_LOG_COMPACTOR_H_
#define KYTY_COMMON_LOGGING_LOG_COMPACTOR_H_

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Log::Compactor {

inline constexpr size_t MaxKeys = 4096;

std::string NormalizeKey(std::string_view line);
bool ShouldPreserve(std::string_view line);

class LineCompactor {
public:
	struct State {
		uint64_t count = 0;
		uint64_t reported = 0;
	};

	void Reset();
	std::optional<std::string> Accept(std::string_view line);
	std::vector<std::string> Finish();

private:
	std::mutex m_mutex;
	std::unordered_map<std::string, State> m_states;
};

} // namespace Log::Compactor

#endif /* KYTY_COMMON_LOGGING_LOG_COMPACTOR_H_ */
