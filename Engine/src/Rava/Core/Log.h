#pragma once

namespace Rava {
struct LogMessage {
	spdlog::level::level_enum level;
	std::string time;
	std::string text;
	int count = 1;  // of the same message in a row
};

// Trace: details for looking into a problem, only in the file
// Info:  what was done, such as a saved scene
// Warn:  it goes on, but not as expected
// Error: it could not be done
// Critical: the program stops, ENGINE_CRITICAL also shows a message box
//
// The file is a new one in the Logs folder at each start, such as Logs/2026-12-29_22-55-07_Rava.log.
class Log {
   public:
	Log() { Init(); }
	~Log() { Shutdown(); }

	static void Init();
	static void Shutdown() { spdlog::shutdown(); }

	static std::shared_ptr<spdlog::logger>& GetEngineLogger() { return s_engineLogger; }

	static std::shared_ptr<spdlog::logger>& GetLogger() { return s_logger; }

	// The messages since the last call, without Trace. Only the newest MAX_MESSAGES are kept.
	static std::deque<LogMessage> TakeMessages();
	static constexpr size_t MAX_MESSAGES = 1000;

   private:
	static void DeleteOldFiles();
	static void KeepMessage(const spdlog::details::log_msg& message);
	static void ShowMessageBox(const spdlog::details::log_msg& message);

	static std::shared_ptr<spdlog::logger> s_engineLogger;
	static std::shared_ptr<spdlog::logger> s_logger;
	static std::string s_filePath;
};
}  // namespace Rava

template <typename OStream, glm::length_t L, typename T, glm::qualifier Q>
inline OStream& operator<<(OStream& os, const glm::vec<L, T, Q>& vector) {
	return os << glm::to_string(vector);
}

template <typename OStream, glm::length_t C, glm::length_t R, typename T, glm::qualifier Q>
inline OStream& operator<<(OStream& os, const glm::mat<C, R, T, Q>& matrix) {
	return os << glm::to_string(matrix);
}

template <typename OStream, typename T, glm::qualifier Q>
inline OStream& operator<<(OStream& os, glm::qua<T, Q> quaternion) {
	return os << glm::to_string(quaternion);
}

#define ENGINE_TRACE(...)    Rava::Log::GetEngineLogger()->trace(__VA_ARGS__)
#define ENGINE_INFO(...)     Rava::Log::GetEngineLogger()->info(__VA_ARGS__)
#define ENGINE_WARN(...)     Rava::Log::GetEngineLogger()->warn(__VA_ARGS__)
#define ENGINE_ERROR(...)    Rava::Log::GetEngineLogger()->error(__VA_ARGS__)
#define ENGINE_CRITICAL(...) Rava::Log::GetEngineLogger()->critical(__VA_ARGS__); \
							throw std::runtime_error("Critical Error");

#define LOG_TRACE(...)    Rava::Log::GetLogger()->trace(__VA_ARGS__)
#define LOG_INFO(...)     Rava::Log::GetLogger()->info(__VA_ARGS__)
#define LOG_WARN(...)     Rava::Log::GetLogger()->warn(__VA_ARGS__)
#define LOG_ERROR(...)    Rava::Log::GetLogger()->error(__VA_ARGS__)
#define LOG_CRITICAL(...) Rava::Log::GetLogger()->critical(__VA_ARGS__)
