#pragma once

#include "Rava/Core/FileUtils.h"

namespace Rava {
// Loads a file only once while something uses it. A file that was changed since then is loaded again.
template <typename T>
class FileCache {
   public:
	// load returns a Shared<T>, or nullptr when the file could not be loaded.
	template <typename LoadFunction>
	Shared<T> Get(const std::string& filePath, const LoadFunction& load) {
		std::error_code error;
		const auto writeTime = std::filesystem::last_write_time(Utf8ToPath(filePath), error);

		const auto found = m_entries.find(filePath);
		if (found != m_entries.end() && found->second.writeTime == writeTime) {
			if (Shared<T> resource = found->second.resource.lock()) {
				return resource;
			}
		}

		Shared<T> resource  = load();
		m_entries[filePath] = {resource, writeTime};
		return resource;
	}

   private:
	struct Entry {
		Weak<T> resource;
		std::filesystem::file_time_type writeTime;
	};

	std::unordered_map<std::string, Entry> m_entries;
};
}  // namespace Rava
