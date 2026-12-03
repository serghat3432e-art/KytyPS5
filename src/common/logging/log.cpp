#include "common/logging/log.h"

#include "common/diagnostics.h"
#include "common/emulatorConfig.h"
#include "common/logging/logCompactor.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <memory>
#include <spdlog/logger.h>
#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>

namespace Log {

static bool g_initialized = false;
static bool g_console     = false;
// Null when silent. Only Initialize sets it, before other threads start. Never destroyed, since
// threads keep logging while exit runs static destructors.
static spdlog::logger* g_logger = nullptr;
static Compactor::LineCompactor g_compactor;
static bool g_compact = true;

bool CompactEnabled() {
	const char* value = std::getenv("KYTY_LOG_COMPACT");
	return value == nullptr || value[0] == '\0' || (value[0] != '0' && value[0] != 'f' &&
	                                                value[0] != 'F' && value[0] != 'n' &&
	                                                value[0] != 'N');
}

static void WriteStdout(std::string_view text, fmt::text_style style) {
	if (style == fmt::text_style {}) {
		std::fwrite(text.data(), 1, text.size(), stdout);
	} else {
		fmt::print(stdout, style, "{}", text);
	}
	std::fflush(stdout);
}

void Initialize() {
	g_initialized        = true;
	g_compact            = CompactEnabled();
	g_compactor.Reset();
	const auto direction = Config::GetPrintfDirection();
	const auto path      = Config::GetPrintfOutputFile();
	g_console            = direction == Config::LogDirection::Console;
	delete g_logger;
	g_logger = nullptr;

	spdlog::sink_ptr sink;
	if (g_console) {
		sink = std::make_shared<spdlog::sinks::stdout_sink_mt>();
	} else if (direction == Config::LogDirection::File && !path.empty()) {
		if (path.has_parent_path()) {
			std::filesystem::create_directories(path.parent_path());
		}
		const bool truncate = std::getenv(RelaunchedVariable) == nullptr;
		sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.native(), truncate);
	}
	if (sink != nullptr) {
		sink->set_formatter(std::make_unique<spdlog::pattern_formatter>(
		    "%v", spdlog::pattern_time_type::local, ""));
		g_logger = new spdlog::logger("kyty", std::move(sink));
	}
}

void Flush() {
	if (g_logger != nullptr) {
		for (const auto& summary: g_compactor.Finish()) {
			g_logger->log(spdlog::level::info,
			              spdlog::string_view_t(summary.data(), summary.size()));
		}
	}
	if (g_logger != nullptr) {
		g_logger->flush();
	}
}

bool IsSilent() {
	// Before Initialize the text goes to stdout.
	return g_initialized && g_logger == nullptr;
}

void Write(fmt::text_style style, std::string_view text) {
	Common::Diagnostics::CaptureLog(text);
	if (!g_initialized) {
		WriteStdout(text, style);
		return;
	}
	if (g_logger == nullptr) {
		return;
	}
	if (g_compact) {
		std::string compacted;
		compacted.reserve(text.size());
		size_t start = 0;
		for (;;) {
			if (start == text.size()) {
				break;
			}
			const size_t end = text.find('\n', start);
			const size_t size = end == std::string_view::npos ? text.size() - start : end - start;
			const auto line = text.substr(start, size);
			const auto accepted = g_compactor.Accept(line);
			if (accepted) {
				compacted.append(*accepted);
				if (end != std::string_view::npos) {
					compacted.push_back('\n');
				}
			}
			if (end == std::string_view::npos) {
				break;
			}
			start = end + 1;
		}
		if (compacted.empty()) {
			return;
		}
		text = compacted;
	}
	if (g_console && style != fmt::text_style {}) {
		fmt::memory_buffer styled;
		fmt::format_to(std::back_inserter(styled), style, "{}", text);
		g_logger->log(spdlog::level::info, spdlog::string_view_t(styled.data(), styled.size()));
	} else {
		g_logger->log(spdlog::level::info, spdlog::string_view_t(text.data(), text.size()));
	}
}

void WriteToConsoleAndLog(std::string_view text) {
	if (g_initialized && !g_console) {
		WriteStdout(text, {});
	}
	Write({}, text);
	Flush();
}

} // namespace Log
