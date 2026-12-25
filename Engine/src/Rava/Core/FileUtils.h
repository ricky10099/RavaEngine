#pragma once

#include "ravapch.h"

// namespace Rava {
// Paths are stored as UTF-8 strings.
static std::filesystem::path Utf8ToPath(const std::string& path) {
	return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

static std::string PathToUtf8(const std::filesystem::path& path) {
	std::u8string utf8Path = path.u8string();
	return std::string(utf8Path.begin(), utf8Path.end());
}

static std::string GetPathWithoutFileName(const std::string& path) {
	std::string pathWithoutFilename = PathToUtf8(Utf8ToPath(path).parent_path());
	if (!pathWithoutFilename.empty()) {
		if (pathWithoutFilename.back() != '/') {
			pathWithoutFilename += '/';
		}
	}
	return pathWithoutFilename;
}

static bool FileExists(const std::string& filename) {
	std::ifstream infile(Utf8ToPath(filename));
	return infile.good();
}

static bool IsDirectory(const std::string& filename) {
	bool isDirectory = false;

	try {
		isDirectory = std::filesystem::is_directory(Utf8ToPath(filename));
	} catch (...) {
		isDirectory = false;
	}
	return isDirectory;
}

// Paths such as "Assets/Models" start from the working directory. When the program is started
// by double-click, use the nearest folder above the exe that contains Assets.
static void FindAssetsDirectory() {
	if (IsDirectory("Assets")) {
		return;
	}

	wchar_t exePath[MAX_PATH];
	GetModuleFileNameW(NULL, exePath, MAX_PATH);
	std::filesystem::path directory = std::filesystem::path(exePath).parent_path();
	while (directory != directory.parent_path()) {
		if (std::filesystem::is_directory(directory / "Assets")) {
			std::filesystem::current_path(directory);
			return;
		}
		directory = directory.parent_path();
	}
}

// The path from the working directory when the file is below it, so that it also works on another computer.
static std::string ToRelativePath(const std::string& path) {
	std::error_code error;
	std::filesystem::path relativePath = std::filesystem::relative(Utf8ToPath(path), error);
	if (error || relativePath.empty() || *relativePath.begin() == "..") {
		return path;
	}
	std::u8string utf8Path = relativePath.generic_u8string();
	return std::string(utf8Path.begin(), utf8Path.end());
}

// Shows the open or save dialog of Windows. Returns false when it is cancelled.
// extension such as L"json" only shows files of that type and is added to the name when saving.
static bool ShowFileDialog(std::string& filePath, bool save, const std::string& folder, const wchar_t* extension) {
	if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
		return false;
	}

	bool result         = false;
	IFileDialog* dialog = nullptr;
	if (SUCCEEDED(CoCreateInstance(
			save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, NULL, CLSCTX_ALL, IID_PPV_ARGS(&dialog)
		))) {
		// without FOS_NOCHANGEDIR the dialog can change the working directory, which breaks the paths of the assets
		FILEOPENDIALOGOPTIONS options = 0;
		dialog->GetOptions(&options);
		dialog->SetOptions(options | FOS_NOCHANGEDIR | FOS_FORCEFILESYSTEM);

		std::wstring pattern;
		if (extension) {
			pattern                  = std::wstring(L"*.") + extension;
			COMDLG_FILTERSPEC filter = {pattern.c_str(), pattern.c_str()};
			dialog->SetFileTypes(1, &filter);
			dialog->SetDefaultExtension(extension);
		}
		if (save && !filePath.empty()) {
			dialog->SetFileName(Utf8ToPath(filePath).filename().c_str());
		}

		std::error_code error;
		std::filesystem::path folderPath = std::filesystem::absolute(Utf8ToPath(folder), error).make_preferred();
		IShellItem* folderItem           = nullptr;
		if (SUCCEEDED(SHCreateItemFromParsingName(folderPath.c_str(), NULL, IID_PPV_ARGS(&folderItem)))) {
			dialog->SetDefaultFolder(folderItem);
			folderItem->Release();
		}

		IShellItem* file = nullptr;
		if (SUCCEEDED(dialog->Show(NULL)) && SUCCEEDED(dialog->GetResult(&file))) {
			PWSTR path = nullptr;
			if (SUCCEEDED(file->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
				filePath = PathToUtf8(path);
				result   = true;
				CoTaskMemFree(path);
			}
			file->Release();
		}
		dialog->Release();
	}
	CoUninitialize();
	return result;
}

static bool OpenFileDialog(std::string& filePath, const std::string& folder = "Assets", const wchar_t* extension = nullptr) {
	return ShowFileDialog(filePath, false, folder, extension);
}

static bool SaveFileDialog(std::string& filePath, const std::string& folder, const wchar_t* extension) {
	return ShowFileDialog(filePath, true, folder, extension);
}
//}  // namespace Rava