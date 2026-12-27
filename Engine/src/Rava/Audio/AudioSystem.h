#pragma once

// of miniaudio, which is only used in AudioSystem.cpp
struct ma_engine;
struct ma_sound;

namespace Rava {
class Camera;
class Sound;

// Plays the BGM and the SE of the game. Component::AudioSource is for the sounds of an entity.
class AudioSystem {
	friend class Sound;

   public:
	enum class Group {
		Master,  // all of them
		BGM,
		SE  // also has the sounds of the entities
	};

   public:
	AudioSystem();
	~AudioSystem();

	NO_COPY(AudioSystem)

	// They can be used at any time, also in Init. The editor calls Init while it does not play, so the sound waits for it.
	// The same BGM as the current one goes on. fadeTime is in seconds, for the change from the last one.
	static void PlayBGM(const std::string& filePath, float fadeTime = 0.0f);
	static void StopBGM(float fadeTime = 0.0f);
	static void PlaySE(const std::string& filePath, float volume = 1.0f);

	// 0 is silent and 1 is as loud as the file
	static void SetVolume(Group group, float volume);
	static float GetVolume(Group group);

	// The sounds are heard from the camera.
	void Update(entt::registry& registry, const Camera& camera, bool isPlaying);
	void Reset();  // to how it is at the start of the game
	void FreeFinishedSE();

   private:
	static constexpr size_t MAX_SAME_SE = 16;  // at the same time, then the oldest one starts again

	struct RequestedBGM {
		std::string filePath;  // empty to stop it
		float fadeTime;
	};
	struct RequestedSE {
		std::string filePath;
		float volume;
	};

	void UpdateAudioSources(entt::registry& registry, bool isPlaying);
	void ChangeBGM(const RequestedBGM& request);
	void StartSE(const RequestedSE& request);

	static AudioSystem* s_instance;

	Unique<ma_engine> m_engine;           // nullptr when it failed, then there is no sound
	Unique<ma_sound> m_bgmGroup;
	Unique<ma_sound> m_seGroup;
	std::array<float, 3> m_volumes{1.0f, 1.0f, 1.0f};

	std::optional<RequestedBGM> m_requestedBGM;
	std::vector<RequestedSE> m_requestedSE;

	Unique<Sound> m_bgm;
	std::string m_bgmFilePath;
	std::vector<Unique<Sound>> m_fadingBGMs;  // the last ones, until they are silent
	// They stay loaded to be played again, from the oldest to the newest start.
	std::unordered_map<std::string, std::vector<Unique<Sound>>> m_se;
};

// A sound that is loaded and can be played, once at a time.
class Sound {
   public:
	// nullptr when the file could not be loaded. BGM is read while it plays, because it is long, and it repeats.
	// SE are in the memory, and the ones with the same file share it.
	static Unique<Sound> Load(const std::string& filePath, AudioSystem::Group group);

	~Sound();

	NO_COPY(Sound)

	void Play();  // from the beginning
	void Stop();
	bool IsPlaying() const;
	void FadeIn(float seconds);
	void FadeOut(float seconds);  // and then stop

	void SetVolume(float volume);
	void SetLoop(bool isLooping);
	// As loud as it is up to minDistance from the camera, and silent from maxDistance.
	void Set3D(const glm::vec3& position, float minDistance, float maxDistance);
	void Set2D();

   private:
	Sound() = default;

	Unique<ma_sound> m_sound;
};
}  // namespace Rava
