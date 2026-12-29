#include "ravapch.h"

#include <map>
#include <regex>

#include <spdlog/fmt/chrono.h>

namespace Rava {
namespace {
constexpr auto LOGS_DIR        = "Logs";
constexpr size_t MAX_STARTS    = 10;               // that have a file
constexpr size_t MAX_FILE_SIZE = 5 * 1024 * 1024;  // in bytes, and there are up to two files for each start

std::deque<LogMessage> s_messages;
std::mutex s_messagesMutex;  // PhysX and the audio have their own threads
}  // namespace

std::shared_ptr<spdlog::logger> Log::s_engineLogger;
std::shared_ptr<spdlog::logger> Log::s_logger;
std::string Log::s_filePath;

void Log::Init() {
	const std::tm time = spdlog::details::os::localtime();
	s_filePath         = fmt::format("{}/{:%Y-%m-%d_%H-%M-%S}_Rava.log", LOGS_DIR, time);

	// When the file is full, it goes on in a new one and keeps the last full one as _Rava.1.log.
	auto fileSink    = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(s_filePath, MAX_FILE_SIZE, 1);
	auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
	auto outputSink  = std::make_shared<spdlog::sinks::msvc_sink_mt>();  // the Output window of Visual Studio
	auto messageSink = std::make_shared<spdlog::sinks::callback_sink_mt>(KeepMessage);

	fileSink->set_pattern("[%Y-%m-%d %T] [%l] %n: %v");
	consoleSink->set_pattern("[%T] [%^%l%$] %n: %v");
	outputSink->set_pattern("[%T] [%l] %n: %v");

	// the file has everything
	fileSink->set_level(spdlog::level::trace);
	consoleSink->set_level(spdlog::level::info);
	outputSink->set_level(spdlog::level::info);
	messageSink->set_level(spdlog::level::info);

	std::vector<spdlog::sink_ptr> logSinks{fileSink, consoleSink, outputSink, messageSink};

	s_engineLogger = std::make_shared<spdlog::logger>("ENGINE", begin(logSinks), end(logSinks));
	spdlog::register_logger(s_engineLogger);
	s_engineLogger->set_level(spdlog::level::trace);
	s_engineLogger->flush_on(spdlog::level::trace);

	// here and not where the exception is caught, because the program can already crash on the way to it
	auto boxSink = std::make_shared<spdlog::sinks::callback_sink_mt>([fileSink](const spdlog::details::log_msg& message) {
		fileSink->flush();
		ShowMessageBox(message);
	});
	boxSink->set_level(spdlog::level::critical);
	s_engineLogger->sinks().push_back(boxSink);

	s_logger = std::make_shared<spdlog::logger>("LOG", begin(logSinks), end(logSinks));
	spdlog::register_logger(s_logger);
	s_logger->set_level(spdlog::level::trace);
	s_logger->flush_on(spdlog::level::trace);

	DeleteOldFiles();
}

// Only the files that Init makes, and not anything else in the folder.
void Log::DeleteOldFiles() {
	static const std::regex s_pattern(R"((\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2})_Rava(\.1)?\.log)");

	std::error_code error;
	std::map<std::string, std::vector<std::filesystem::path>, std::greater<>> starts;  // the newest is the first
	for (const auto& file : std::filesystem::directory_iterator(LOGS_DIR, error)) {
		const std::u8string fileName = file.path().filename().u8string();
		const std::string name(fileName.begin(), fileName.end());
		std::smatch match;
		if (file.is_regular_file(error) && std::regex_match(name, match, s_pattern)) {
			starts[match[1]].push_back(file.path());
		}
	}

	size_t count = 0;
	for (const auto& [start, files] : starts) {
		if (++count <= MAX_STARTS) {
			continue;
		}
		for (const auto& file : files) {
			std::filesystem::remove(file, error);  // fails when another program still uses it, then the next start deletes it
		}
	}
}

void Log::KeepMessage(const spdlog::details::log_msg& message) {
	const std::tm time = spdlog::details::os::localtime(spdlog::log_clock::to_time_t(message.time));

	std::lock_guard lock(s_messagesMutex);
	if (s_messages.size() == MAX_MESSAGES) {
		s_messages.pop_front();
	}
	s_messages.push_back(
		{message.level,
		 fmt::format("{:02}:{:02}:{:02}", time.tm_hour, time.tm_min, time.tm_sec),
		 fmt::format("{}: {}", message.logger_name, message.payload)}
	);
}

void Log::ShowMessageBox(const spdlog::details::log_msg& message) {
	static bool s_isShown = false;
	if (std::exchange(s_isShown, true)) {
		return;  // the first one is the cause
	}
	const std::string text = fmt::format("{}\n\nThe details are in {}.", message.payload, s_filePath);
	MessageBoxA(nullptr, text.c_str(), "Rava Engine", MB_ICONERROR);
}

std::deque<LogMessage> Log::TakeMessages() {
	std::lock_guard lock(s_messagesMutex);
	return std::exchange(s_messages, {});
}
}  // namespace Rava