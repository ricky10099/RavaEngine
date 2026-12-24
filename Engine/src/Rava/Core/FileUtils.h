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

static bool OpenFileDialog(std::string& filePath) {
	//  CREATE FILE OBJECT INSTANCE
	HRESULT f_SysHr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(f_SysHr)) {
		return FALSE;
	}

	// CREATE FileOpenDialog OBJECT
	IFileOpenDialog* f_FileSystem;
	f_SysHr =
		CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_ALL, IID_IFileOpenDialog, reinterpret_cast<void**>(&f_FileSystem));
	if (FAILED(f_SysHr)) {
		CoUninitialize();
		return FALSE;
	}

	std::wstring wdefaultPath = (std::filesystem::current_path() / "Assets").wstring();

	IShellItem* pCurFolder = NULL;
	LPCWSTR deafultPath    = wdefaultPath.c_str();
	f_SysHr                = SHCreateItemFromParsingName(deafultPath, NULL, IID_PPV_ARGS(&pCurFolder));
	if (SUCCEEDED(f_SysHr)) {
		f_FileSystem->SetDefaultFolder(pCurFolder);
		pCurFolder->Release();
	}

	//  SHOW OPEN FILE DIALOG WINDOW
	f_SysHr = f_FileSystem->Show(NULL);
	if (FAILED(f_SysHr)) {
		f_FileSystem->Release();
		CoUninitialize();
		return FALSE;
	}

	//  RETRIEVE FILE NAME FROM THE SELECTED ITEM
	IShellItem* f_Files;
	f_SysHr = f_FileSystem->GetResult(&f_Files);
	if (FAILED(f_SysHr)) {
		f_FileSystem->Release();
		CoUninitialize();
		return FALSE;
	}

	//  STORE AND CONVERT THE FILE NAME
	PWSTR f_Path;
	f_SysHr = f_Files->GetDisplayName(SIGDN_FILESYSPATH, &f_Path);
	if (FAILED(f_SysHr)) {
		f_Files->Release();
		f_FileSystem->Release();
		CoUninitialize();
		return FALSE;
	}

	//  FORMAT AND STORE THE FILE PATH
	filePath = PathToUtf8(f_Path);

	////  FORMAT STRING FOR EXECUTABLE NAME
	// const size_t slash = sFilePath.find_last_of("/\\");
	// sSelectedFile      = sFilePath.substr(slash + 1);

	//  SUCCESS, CLEAN UP
	CoTaskMemFree(f_Path);
	f_Files->Release();
	f_FileSystem->Release();
	CoUninitialize();
	return TRUE;
}
//}  // namespace Rava