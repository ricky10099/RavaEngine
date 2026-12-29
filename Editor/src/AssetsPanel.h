#pragma once

#include <future>

#include "Rava/Resources/Texture.h"

namespace Rava {
enum class AssetType {
	Model,
	Sound,
	Picture,
	Scene,
	Other,
};

AssetType GetAssetType(const std::string& filePath);  // from its extension

// Shows the folders and files of Assets. Models, sounds and pictures can be dragged out of it.
class AssetsPanel {
   public:
	static constexpr auto PAYLOAD = "Asset";  // of a dragged file, its path that ends with 0

	AssetsPanel() = default;

	NO_COPY(AssetsPanel)

	// In the current window. Returns the file that was double-clicked, otherwise an empty string.
	std::string Draw(VkSampler sampler);

   private:
	struct Folder {
		std::string name;
		std::string path;
		std::vector<Folder> folders;
	};

	struct File {
		std::string name;
		std::string path;
		AssetType type;
	};

	// Of a picture, already small
	struct Pixels {
		int width  = 0;  // 0 when the file could not be loaded
		int height = 0;
		glm::ivec2 fileSize{0};
		std::vector<u32> colors;
	};

	struct Thumbnail {
		Unique<Texture> texture;  // nullptr when the file could not be loaded
		VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
		glm::ivec2 fileSize{0};
	};

	static Folder ReadFolder(const std::string& name, const std::string& path);
	static std::vector<File> ReadFiles(const std::string& folderPath);
	static const Folder* FindFolder(const Folder& folder, const std::string& path);
	static Pixels LoadPixels(const std::string& filePath);

	void Refresh();
	void ClearThumbnails();
	void FinishThumbnail(VkSampler sampler);
	const Thumbnail* GetThumbnail(const std::string& filePath);  // nullptr until it is loaded
	void DrawFolderNode(const Folder& folder);
	bool DrawTile(const std::string& name, const std::string& path);  // returns if it was double-clicked
	void DrawFolderIcon(const glm::vec2& position);
	void DrawFileIcon(const File& file, const glm::vec2& position);

	Folder m_root;
	std::vector<File> m_files;  // of the shown folder
	double m_refreshTime = 0.0;

	std::string m_folderPath     = "Assets";      // the shown one
	std::string m_nextFolderPath = m_folderPath;  // shown from the next frame
	bool m_showFolder            = true;          // in the tree, which can be closed there
	std::string m_selectedPath;

	std::unordered_map<std::string, Thumbnail> m_thumbnails;  // the key is the path
	std::future<Pixels> m_loadingPixels;                      // one at a time
	std::string m_loadingPath;
};
}  // namespace Rava
