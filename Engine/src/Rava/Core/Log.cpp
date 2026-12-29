#include "ravapch.h"

namespace Rava {
namespace {
std::deque<LogMessage> s_messages;
std::mutex s_messagesMutex;  // PhysX and the audio have their own threads
}  // namespace

std::shared_ptr<spdlog::logger> Log::s_engineLogger;
std::shared_ptr<spdlog::logger> Log::s_logger;

void Log::Init() {
	auto fileSink    = std::make_shared<spdlog::sinks::basic_file_sink_mt>("Rava.log", true);
	auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
	auto outputSink  = std::make_shared<spdlog::sinks::msvc_sink_mt>();  // the Output window of Visual Studio
	auto messageSink = std::make_shared<spdlog::sinks::callback_sink_mt>(KeepMessage);

	fileSink->set_pattern("[%T] [%l] %n: %v");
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
	const std::string text = fmt::format("{}\n\nThe details are in Rava.log.", message.payload);
	MessageBoxA(nullptr, text.c_str(), "Rava Engine", MB_ICONERROR);
}

std::deque<LogMessage> Log::TakeMessages() {
	std::lock_guard lock(s_messagesMutex);
	return std::exchange(s_messages, {});
}
}  // namespace Rava