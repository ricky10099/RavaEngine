#include "ravapch.h"

#include "Rava/Resources/AnimationList.h"
#include "Rava/Resources/FileCache.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Resources/ModelLoader.h"

namespace Rava {
Unique<AnimationList> AnimationList::LoadAnimationsFromFile(const std::string& filePath) {
	static FileCache<const Clips> s_loadedClips;

	const Shared<const Clips> clips = s_loadedClips.Get(filePath, [&]() -> Shared<const Clips> {
		ModelLoader loader{filePath};
		if (!loader.LoadAnimations()) {
			ENGINE_ERROR("Failed to load Model file {0}", filePath);
			return nullptr;
		}
		return std::make_shared<const Clips>(std::move(loader.animations));
	});
	return clips ? std::make_unique<AnimationList>(clips) : nullptr;
}

void AnimationList::Start(std::string_view animation) {
	const int index = GetIndex(animation);
	if (index < 0) {
		ENGINE_ERROR("AnimationList::Start: animation '{0}' not found!", animation);
		return;
	}
	Start(static_cast<size_t>(index));
}

void AnimationList::Start(size_t index) {
	if (index >= m_clips->size()) {
		ENGINE_ERROR("AnimationList::Start(u32 index) out of bounds!");
		return;
	}
	m_currentIndex = static_cast<int>(index);
	m_currentTime  = 0.0f;
}

void AnimationList::Stop() {
	if (m_currentIndex >= 0) {
		m_currentTime = m_clips->at(m_currentIndex).GetDuration() + 1.0f;
	}
}

void AnimationList::Update(Skeleton& skeleton, u32 frameCounter) {
	if (m_frameCounter == frameCounter) {
		return;
	}
	m_frameCounter = frameCounter;
	if (!IsRunning()) {
		return;
	}

	const AnimationClip& clip = m_clips->at(m_currentIndex);
	m_currentTime += Timestep::DeltaTime();
	if (m_isRepeating[m_currentIndex] && m_currentTime > clip.GetDuration()) {
		m_currentTime = 0.0f;
	}
	clip.Apply(skeleton, m_currentTime);
}

void AnimationList::SetRepeat(bool repeat) {
	if (m_currentIndex >= 0) {
		m_isRepeating[m_currentIndex] = repeat;
	}
}

void AnimationList::SetRepeatAll(bool repeat) {
	m_isRepeating.assign(m_isRepeating.size(), repeat);
}

bool AnimationList::IsRunning() const {
	return m_currentIndex >= 0
		&& (m_isRepeating[m_currentIndex] || m_currentTime <= m_clips->at(m_currentIndex).GetDuration());
}

bool AnimationList::WillExpire() const {
	return m_currentIndex >= 0 && !m_isRepeating[m_currentIndex]
		&& m_currentTime + Timestep::DeltaTime() > m_clips->at(m_currentIndex).GetDuration();
}

float AnimationList::GetDuration(std::string_view animation) const {
	const int index = GetIndex(animation);
	return index < 0 ? 0.0f : m_clips->at(index).GetDuration();
}

int AnimationList::GetIndex(std::string_view animation) const {
	const auto found = std::ranges::find(*m_clips, animation, &AnimationClip::GetName);
	return found == m_clips->end() ? -1 : static_cast<int>(found - m_clips->begin());
}
}  // namespace Rava
