#include "ravapch.h"

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>
#include <imgui/backends/imgui_impl_vulkan.h>
#include <stb/stb_image.h>

#include "AssetsPanel.h"
#include "Rava/Core/FileUtils.h"
#include "Rava/Vulkan/VKUtils.h"

namespace Rava {

namespace {
constexpr auto ROOT_FOLDER        = "Assets";
constexpr double REFRESH_INTERVAL  = 1.0;  // in seconds
constexpr int ICON_SIZE           = 64;   // in pixels, as the ones below
constexpr float TILE_WIDTH        = 88.0f;
constexpr float FOLDER_TREE_WIDTH  = 180.0f;
constexpr size_t MAX_THUMBNAILS   = 500;  // of one folder, the descriptor pool of the Editor has room for 1000

struct AssetTypeInfo {
	AssetType type;
	ImU32 color;
	const char* hint;
	std::vector<std::string> extensions;
};

const std::array ASSET_TYPES{
	AssetTypeInfo{
		AssetType::Model, IM_COL32(70, 130, 200, 255), "Drag it into the scene, or onto Properties", {".obj", ".fbx"}
	},
	AssetTypeInfo{
		AssetType::Sound, IM_COL32(70, 160, 110, 255), "Drag it into the scene, or onto Properties", {".wav", ".mp3", ".flac"}
	},
	AssetTypeInfo{
		AssetType::Picture,
		IM_COL32(150, 100, 180, 255),
		"Drag it onto the Material in Properties",
		{".png", ".jpg", ".jpeg", ".bmp", ".tga"}
	},
	AssetTypeInfo{AssetType::Scene, IM_COL32(210, 130, 60, 255), "Double-click to load the scene", {".json"}},
	AssetTypeInfo{AssetType::Other, IM_COL32(90, 95, 100, 255), "", {}},
};

// Such as ".obj", in lower case
std::string GetExtension(const std::string& filePath) {
	std::string extension = PathToUtf8(Utf8ToPath(filePath).extension());
	std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return extension;
}

const AssetTypeInfo& GetTypeInfo(AssetType type) {
	return *std::ranges::find(ASSET_TYPES, type, &AssetTypeInfo::type);
}

// Calls use(name, path, isFolder) for everything that is directly in the folder.
template <typename UseFunction>
void ForEachEntry(const std::string& folderPath, const UseFunction& use) {
	std::error_code error;
	std::filesystem::directory_iterator entry(Utf8ToPath(folderPath), error);
	for (; !error && entry != std::filesystem::directory_iterator(); entry.increment(error)) {
		std::error_code typeError;
		const std::string name = PathToUtf8(entry->path().filename());
		use(name, folderPath + "/" + name, entry->is_directory(typeError));
	}
}

template <typename T>
void SortByName(std::vector<T>& entries) {
	std::ranges::sort(entries, [](const T& a, const T& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
}
}  // namespace

AssetType GetAssetType(const std::string& filePath) {
	const std::string extension = GetExtension(filePath);
	for (const AssetTypeInfo& info : ASSET_TYPES) {
		if (std::ranges::contains(info.extensions, extension)) {
			return info.type;
		}
	}
	return AssetType::Other;
}

std::string AssetsPanel::Draw(VkSampler sampler) {
	if (m_nextFolderPath != m_folderPath) {
		m_folderPath  = m_nextFolderPath;
		m_refreshTime = 0.0;
		m_showFolder  = true;
		ClearThumbnails();
	}
	if (ImGui::GetTime() >= m_refreshTime) {
		Refresh();
	}
	FinishThumbnail(sampler);

	ImGui::BeginChild("Folders", {FOLDER_TREE_WIDTH, 0.0f}, ImGuiChildFlags_ResizeX);
	DrawFolderNode(m_root);
	m_showFolder = false;
	ImGui::EndChild();

	ImGui::SameLine();
	std::string openedFile;
	ImGui::BeginChild("Files");
	const float spacing  = ImGui::GetStyle().ItemSpacing.x;
	const int columns    = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + spacing) / (TILE_WIDTH + spacing)));
	int count            = 0;
	const auto startTile = [&] {
		if (count++ % columns != 0) {
			ImGui::SameLine();
		}
		const ImVec2 position = ImGui::GetCursorScreenPos();
		return glm::vec2(position.x + (TILE_WIDTH - ICON_SIZE) / 2.0f, position.y);
	};

	if (const Folder* folder = FindFolder(m_root, m_folderPath)) {
		for (const Folder& child : folder->folders) {
			const glm::vec2 iconPosition = startTile();
			if (DrawTile(child.name, child.path)) {
				m_nextFolderPath = child.path;
			}
			DrawFolderIcon(iconPosition);
		}
	}
	for (const File& file : m_files) {
		const glm::vec2 iconPosition = startTile();
		if (DrawTile(file.name, file.path)) {
			openedFile = file.path;
		}
		const bool canDrag = file.type != AssetType::Scene && file.type != AssetType::Other;
		if (canDrag && ImGui::BeginDragDropSource()) {
			ImGui::SetDragDropPayload(PAYLOAD, file.path.c_str(), file.path.size() + 1);
			ImGui::TextUnformatted(file.name.c_str());
			ImGui::EndDragDropSource();
		}
		if (ImGui::IsItemVisible()) {
			DrawFileIcon(file, iconPosition);
		}
	}
	if (count == 0) {
		ImGui::TextDisabled("This folder is empty");
	}
	ImGui::EndChild();
	return openedFile;
}

void AssetsPanel::DrawFolderNode(const Folder& folder) {
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
	flags |= folder.folders.empty() ? ImGuiTreeNodeFlags_Leaf : ImGuiTreeNodeFlags_None;
	flags |= folder.path == m_folderPath ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None;
	if (m_showFolder && (m_folderPath + "/").starts_with(folder.path + "/")) {
		ImGui::SetNextItemOpen(true);
	}
	const bool isOpen = ImGui::TreeNodeEx(folder.path.c_str(), flags, "%s", folder.name.c_str());
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
		m_nextFolderPath = folder.path;
	}
	if (isOpen) {
		for (const Folder& child : folder.folders) {
			DrawFolderNode(child);
		}
		ImGui::TreePop();
	}
}

bool AssetsPanel::DrawTile(const std::string& name, const std::string& path) {
	const ImVec2 position = ImGui::GetCursorScreenPos();
	const ImVec2 size{TILE_WIDTH, ICON_SIZE + ImGui::GetTextLineHeightWithSpacing()};
	ImGui::PushID(path.c_str());
	if (ImGui::Selectable("##Tile", path == m_selectedPath, ImGuiSelectableFlags_AllowDoubleClick, size)) {
		m_selectedPath = path;
	}
	ImGui::PopID();

	// in the middle, and with ... at the end when it is too long
	const ImVec2 textSize = ImGui::CalcTextSize(name.c_str());
	const ImVec2 textMin{position.x + std::max(0.0f, (size.x - textSize.x) / 2.0f), position.y + size.y - textSize.y};
	const ImVec2 textMax{position.x + size.x, position.y + size.y};
	ImGui::RenderTextEllipsis(
		ImGui::GetWindowDrawList(), textMin, textMax, textMax.x, textMax.x, name.c_str(), nullptr, &textSize
	);
	return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

void AssetsPanel::DrawFolderIcon(const glm::vec2& position) {
	const ImU32 color    = IM_COL32(200, 165, 90, 255);
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddRectFilled({position.x + 6.0f, position.y + 12.0f}, {position.x + 30.0f, position.y + 24.0f}, color, 3.0f);
	drawList->AddRectFilled({position.x + 6.0f, position.y + 18.0f}, {position.x + 58.0f, position.y + 54.0f}, color, 3.0f);
}

void AssetsPanel::DrawFileIcon(const File& file, const glm::vec2& position) {
	const AssetTypeInfo& info  = GetTypeInfo(file.type);
	const Thumbnail* thumbnail = file.type == AssetType::Picture ? GetThumbnail(file.path) : nullptr;
	const bool hasTexture      = thumbnail && thumbnail->texture;
	const bool isHovered       = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);
	ImDrawList* drawList       = ImGui::GetWindowDrawList();
	const glm::vec2 center     = position + ICON_SIZE / 2.0f;

	if (hasTexture) {
		// at least a few pixels, for pictures such as a palette of 256 x 1
		const glm::vec2 textureSize{thumbnail->texture->GetWidth(), thumbnail->texture->GetHeight()};
		const glm::vec2 half = glm::max(textureSize, 8.0f) / 2.0f;
		const ImVec2 min{center.x - half.x, center.y - half.y};
		const ImVec2 max{center.x + half.x, center.y + half.y};
		drawList->AddImage((ImTextureID)thumbnail->descriptorSet, min, max);
	} else {
		std::string text = GetExtension(file.path);
		text             = text.empty() ? "" : text.substr(1);
		std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
		const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
		drawList->AddRectFilled({position.x + 10.0f, position.y + 6.0f}, {position.x + 54.0f, position.y + 58.0f}, info.color, 5.0f);
		if (textSize.x <= 44.0f) {
			drawList->AddText({center.x - textSize.x / 2.0f, center.y - textSize.y / 2.0f}, IM_COL32_WHITE, text.c_str());
		}
	}

	if (isHovered && ImGui::BeginTooltip()) {
		ImGui::TextUnformatted(file.path.c_str());
		if (hasTexture) {
			ImGui::TextDisabled("%d x %d", thumbnail->fileSize.x, thumbnail->fileSize.y);
		} else if (*info.hint) {
			ImGui::TextDisabled("%s", info.hint);
		}
		ImGui::EndTooltip();
	}
}

void AssetsPanel::Refresh() {
	m_refreshTime = ImGui::GetTime() + REFRESH_INTERVAL;
	m_root        = ReadFolder(ROOT_FOLDER, ROOT_FOLDER);
	if (!FindFolder(m_root, m_folderPath)) {
		m_nextFolderPath = ROOT_FOLDER;  // it was deleted or renamed
	}
	m_files = ReadFiles(m_folderPath);
}

AssetsPanel::Folder AssetsPanel::ReadFolder(const std::string& name, const std::string& path) {
	Folder folder{name, path};
	ForEachEntry(path, [&](const std::string& childName, const std::string& childPath, bool isFolder) {
		if (isFolder) {
			folder.folders.push_back(ReadFolder(childName, childPath));
		}
	});
	SortByName(folder.folders);
	return folder;
}

std::vector<AssetsPanel::File> AssetsPanel::ReadFiles(const std::string& folderPath) {
	std::vector<File> files;
	ForEachEntry(folderPath, [&](const std::string& name, const std::string& path, bool isFolder) {
		if (!isFolder) {
			files.push_back({name, path, GetAssetType(path)});
		}
	});
	SortByName(files);
	return files;
}

const AssetsPanel::Folder* AssetsPanel::FindFolder(const Folder& folder, const std::string& path) {
	if (folder.path == path) {
		return &folder;
	}
	for (const Folder& child : folder.folders) {
		if (const Folder* found = FindFolder(child, path)) {
			return found;
		}
	}
	return nullptr;
}

void AssetsPanel::ClearThumbnails() {
	if (m_thumbnails.empty()) {
		return;
	}
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());  // the last frame can still use them
	for (const auto& [path, thumbnail] : m_thumbnails) {
		if (thumbnail.descriptorSet != VK_NULL_HANDLE) {
			ImGui_ImplVulkan_RemoveTexture(thumbnail.descriptorSet);
		}
	}
	m_thumbnails.clear();
}

const AssetsPanel::Thumbnail* AssetsPanel::GetThumbnail(const std::string& filePath) {
	const auto found = m_thumbnails.find(filePath);
	if (found != m_thumbnails.end()) {
		return &found->second;
	}
	// large pictures take a while, so they are loaded by another thread
	if (!m_loadingPixels.valid() && m_thumbnails.size() < MAX_THUMBNAILS) {
		m_loadingPath   = filePath;
		m_loadingPixels = std::async(std::launch::async, LoadPixels, filePath);
	}
	return nullptr;
}

void AssetsPanel::FinishThumbnail(VkSampler sampler) {
	if (!m_loadingPixels.valid() || m_loadingPixels.wait_for(0s) != std::future_status::ready) {
		return;
	}
	const Pixels pixels = m_loadingPixels.get();
	if (!m_loadingPath.starts_with(m_folderPath + "/")) {
		return;  // another folder is shown now
	}

	Thumbnail& thumbnail = m_thumbnails[m_loadingPath];
	thumbnail.fileSize   = pixels.fileSize;
	if (pixels.width > 0) {
		thumbnail.texture = std::make_unique<Texture>(false, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
		constexpr int LINEAR = 9729;  // GL_LINEAR
		thumbnail.texture->Init(
			pixels.width, pixels.height, Texture::USE_UNORM, pixels.colors.data(), LINEAR, LINEAR
		);
		thumbnail.descriptorSet = ImGui_ImplVulkan_AddTexture(
			sampler, thumbnail.texture->GetImageView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		);
	}
}

// Runs in another thread.
AssetsPanel::Pixels AssetsPanel::LoadPixels(const std::string& filePath) {
	stbi_set_flip_vertically_on_load_thread(false);
	Pixels pixels;
	glm::ivec2 size{0};
	int channels        = 0;
	stbi_uc* fileColors = stbi_load(filePath.c_str(), &size.x, &size.y, &channels, 4);
	if (!fileColors) {
		return pixels;
	}

	// every pixel is the average of the ones that it covers in the file
	const float scale = std::max(1.0f, static_cast<float>(std::max(size.x, size.y)) / ICON_SIZE);
	pixels.fileSize   = size;
	pixels.width      = std::max(1, static_cast<int>(size.x / scale));
	pixels.height     = std::max(1, static_cast<int>(size.y / scale));
	pixels.colors.reserve(static_cast<size_t>(pixels.width) * pixels.height);
	for (int y = 0; y < pixels.height; ++y) {
		const int top    = static_cast<int>(static_cast<i64>(y) * size.y / pixels.height);
		const int bottom = static_cast<int>(static_cast<i64>(y + 1) * size.y / pixels.height);
		for (int x = 0; x < pixels.width; ++x) {
			const int left  = static_cast<int>(static_cast<i64>(x) * size.x / pixels.width);
			const int right = static_cast<int>(static_cast<i64>(x + 1) * size.x / pixels.width);
			u64 sum[4]{};
			for (int row = top; row < bottom; ++row) {
				const stbi_uc* color = fileColors + (static_cast<size_t>(row) * size.x + left) * 4;
				for (int column = left; column < right; ++column, color += 4) {
					sum[0] += color[0];
					sum[1] += color[1];
					sum[2] += color[2];
					sum[3] += color[3];
				}
			}
			const u64 count = static_cast<u64>(bottom - top) * (right - left);
			pixels.colors.push_back(IM_COL32(sum[0] / count, sum[1] / count, sum[2] / count, sum[3] / count));
		}
	}
	stbi_image_free(fileColors);
	return pixels;
}
}  // namespace Rava
