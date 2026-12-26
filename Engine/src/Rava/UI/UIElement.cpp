#include "ravapch.h"

#include "Rava/UI/UIElement.h"
#include "Rava/UI/UITexture.h"

namespace Rava {
void UIImage::SetFile(const std::string& path) {
	filePath = path;
	texture  = path.empty() ? nullptr : UITexture::Load(path);
}
}  // namespace Rava
