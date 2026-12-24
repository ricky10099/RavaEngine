#include "ravapch.h"

#include "Rava/Resources/AnimationList.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Resources/ModelLoader.h"

namespace Rava {
Unique<AnimationList> AnimationList::LoadAnimationsFromFile(std::string_view filePath) {
	ModelLoader loader{filePath.data()};
	if (!loader.LoadAnimations()) {
		ENGINE_ERROR("Failed to load Model file {0}", filePath.data());
		return nullptr;
	}

	return std::move(loader.animations);
}

bool AnimationList::AddAnimationFromFile(std::string_view filePath) {
	ModelLoader loader{filePath.data()};
	return loader.LoadAnimations();
	// ENGINE_ERROR("Failed to load Model file {0}", filePath.data());
	//	return nullptr;
	//}

	// return std::move(loader.animations);
}

AnimationClip& AnimationList::operator[](std::string_view animation) {
	return *m_animations[animation];
}

AnimationClip& AnimationList::operator[](u32 index) {
	return *m_animationsVector[index];
}

void AnimationList::Push(const Shared<AnimationClip>& animation) {
	if (animation) {
		m_animations[animation->GetName()] = animation;
		m_animationsVector.push_back(animation);
		m_animationNames.push_back(animation->GetName().data());
		m_nameToIndex[animation->GetName()] = static_cast<int>(m_animationsVector.size() - 1);
	} else {
		ENGINE_ERROR("AnimationList::Push: Animation is empty!");
	}
}

void AnimationList::Start(std::string_view animation) {
	auto it = m_animations.find(animation);
	if (it == m_animations.end()) {
		ENGINE_ERROR("AnimationList::Start: animation '{0}' not found!", animation);
		return;
	}

	m_currentAnimation = it->second.get();
	m_currentAnimation->Start();
}

void AnimationList::Start(size_t index) {
	if (!(index < m_animationsVector.size())) {
		ENGINE_ERROR("AnimationList::Start(u32 index) out of bounds!");
		return;
	}

	AnimationClip* currentAnimation = m_animationsVector[index].get();
	if (currentAnimation) {
		m_currentAnimation = currentAnimation;
		m_currentAnimation->Start();
	}
}

void AnimationList::Stop() {
	if (m_currentAnimation) {
		m_currentAnimation->Stop();
	}
}

void AnimationList::Update(Skeleton& skeleton, u32 frameCounter) {
	if (m_frameCounter != frameCounter) {
		m_frameCounter = frameCounter;

		if (m_currentAnimation) {
			m_currentAnimation->Update(skeleton);
		}
	}
}

void AnimationList::SetRepeat(bool repeat) {
	if (m_currentAnimation) {
		m_currentAnimation->SetRepeat(repeat);
	}
}

void AnimationList::SetRepeatAll(bool repeat) {
	for (auto& animation : m_animationsVector) {
		animation->SetRepeat(repeat);
	}
}

bool AnimationList::IsRunning() const {
	if (m_currentAnimation) {
		return m_currentAnimation->IsRunning();
	} else {
		return false;
	}
}

bool AnimationList::WillExpire() const {
	if (m_currentAnimation) {
		return m_currentAnimation->WillExpire();
	} else {
		return false;
	}
}

float AnimationList::GetCurrentFrameTime() {
	if (m_currentAnimation) {
		return m_currentAnimation->GetCurrentFrameTime();
	} else {
		return 0.0f;
	}
}

std::string_view AnimationList::GetName() {
	if (m_currentAnimation) {
		return m_currentAnimation->GetName();
	} else {
		return "";
	}
}

int AnimationList::GetIndex(std::string_view animation) {
	bool found = false;
	for (auto& element : m_animationsVector) {
		if (element->GetName() == animation) {
			found = true;
			break;
		}
	}

	if (found) {
		return m_nameToIndex[animation];
	} else {
		return -1;
	}
}

AnimationList::Iterator& AnimationList::Iterator::operator++() {
	++m_pointer;
	return *this;
}
}  // namespace Rava