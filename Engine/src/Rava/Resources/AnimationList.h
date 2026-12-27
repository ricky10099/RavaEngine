#pragma once

#include "Rava/Resources/AnimationClip.h"

namespace Rava {
class AnimationClip;
struct Skeleton;
// Plays the animations of a file for one entity. Entities with the same file share the clips.
class AnimationList {
   public:
	using Clips = std::vector<AnimationClip>;

	AnimationList(const Shared<const Clips>& clips)
		: m_clips(clips)
		, m_isRepeating(clips->size(), false) {}

	Clips::const_iterator begin() const { return m_clips->begin(); }
	Clips::const_iterator end() const { return m_clips->end(); }
	const AnimationClip& operator[](u32 index) const { return (*m_clips)[index]; }
	size_t Size() const { return m_clips->size(); }

   public:
	static Unique<AnimationList> LoadAnimationsFromFile(const std::string& filePath);  // nullptr when it failed

	void Start(std::string_view animation);  // by name
	void Start(size_t index);                // by index
	void Start() { Start(0); };              // start animation 0
	void Stop();

	void Update(Skeleton& skeleton, u32 frameCounter);

	void SetRepeat(bool repeat);
	void SetRepeatAll(bool repeat);

	bool IsRunning() const;
	bool WillExpire() const;
	float GetDuration(std::string_view animation) const;  // 0 when there is no animation with this name
	float GetCurrentFrameTime() const { return m_currentTime; }
	std::string_view GetName() const { return m_currentIndex < 0 ? "" : m_clips->at(m_currentIndex).GetName(); }
	std::string GetName(u32 index) const { return std::string(m_clips->at(index).GetName()); }
	int GetIndex(std::string_view animation) const;  // -1 when there is no animation with this name

   private:
	Shared<const Clips> m_clips;
	std::vector<bool> m_isRepeating;  // for each clip
	int m_currentIndex  = -1;         // -1 before the first start
	float m_currentTime = 0.0f;       // since the start of the current one
	u32 m_frameCounter  = 1;
};
}  // namespace Rava