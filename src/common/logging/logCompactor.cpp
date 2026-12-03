#include "common/logging/logCompactor.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace Log::Compactor {

namespace {

std::string Summary(std::string_view key, uint64_t count) {
	std::string result = "[LOG_COMPACT] repeated_key=\"";
	result.append(key);
	result.append("\" count=");
	result.append(std::to_string(count));
	result.push_back('\n');
	return result;
}

std::string_view Trim(std::string_view text) {
	while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
		text.remove_prefix(1);
	}
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
		text.remove_suffix(1);
	}
	return text;
}

bool HasAmmTraceAddressFilter() {
	const char* address = std::getenv("KYTY_AMM_TRACE_ADDRESS");
	return address != nullptr && address[0] != '\0';
}

bool StartsWith(std::string_view text, std::string_view prefix) {
	return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

} // namespace

bool ShouldPreserve(std::string_view line) {
	line = Trim(line);
	return StartsWith(line, "AMM trace:") && HasAmmTraceAddressFilter();
}

std::string NormalizeKey(std::string_view line) {
	line = Trim(line);
	if (StartsWith(line, "APR resolve missing path:")) {
		return "APR resolve missing path";
	}
	if (StartsWith(line, "Equeue wait timedout:")) {
		return "Equeue wait timedout";
	}
	if (StartsWith(line, "Equeue wait:")) {
		return "Equeue wait";
	}
	if (StartsWith(line, "Accessed non-GPU cached memory")) {
		return "Accessed non-GPU cached memory";
	}
	if (StartsWith(line, "decode-split instance")) {
		return "decode-split instance";
	}
	if (StartsWith(line, "AMM trace:")) {
		if (ShouldPreserve(line)) {
			return std::string(line);
		}
		return "AMM map/read trace";
	}
	if (StartsWith(line, "AMM map") || StartsWith(line, "AMM read")) {
		return "AMM map/read trace";
	}
	if (StartsWith(line, "in_addr=") || StartsWith(line, "out_addr=") ||
	    StartsWith(line, "dmem ")) {
		return "AMM address trace";
	}
	if (StartsWith(line, "Patch tls/fs") || StartsWith(line, "PthreadGetname") ||
	    StartsWith(line, "Relocate")) {
		return std::string(line.substr(0, std::min<size_t>(line.find_first_of(" \t:=;"), line.size())));
	}
	return std::string(line);
}

void LineCompactor::Reset() {
	std::scoped_lock lock(m_mutex);
	m_states.clear();
}

std::optional<std::string> LineCompactor::Accept(std::string_view line) {
	if (ShouldPreserve(line)) {
		return std::string(line);
	}

	const std::string key = NormalizeKey(line);
	std::scoped_lock lock(m_mutex);
	auto entry = m_states.find(key);
	if (entry == m_states.end()) {
		if (m_states.size() >= MaxKeys) {
			return std::string(line);
		}
		entry = m_states.emplace(key, State {}).first;
	}
	auto& state = entry->second;
	if (state.count == 0 && m_states.size() > MaxKeys) {
		m_states.erase(entry);
		return std::string(line);
	}
	state.count++;
	if (state.count == 1) {
		return std::string(line);
	}

	uint64_t threshold = 100;
	while (threshold <= state.count) {
		if (state.reported < threshold) {
			state.reported = threshold;
			return Summary(key, threshold);
		}
		if (threshold > UINT64_MAX / 10) {
			break;
		}
		threshold *= 10;
	}
	return std::nullopt;
}

std::vector<std::string> LineCompactor::Finish() {
	std::vector<std::string> summaries;
	std::scoped_lock lock(m_mutex);
	summaries.reserve(m_states.size());
	for (auto& [key, state]: m_states) {
		if (state.count > 1 && state.reported < state.count) {
			summaries.push_back(Summary(key, state.count));
			state.reported = state.count;
		}
	}
	return summaries;
}

} // namespace Log::Compactor
