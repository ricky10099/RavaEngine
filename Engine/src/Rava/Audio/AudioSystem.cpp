#include "ravapch.h"

// The default would make the file dialogs of Windows fail in this thread, see ShowFileDialog.
#define MA_COINIT_VALUE COINIT_APARTMENTTHREADED
#define MA_NO_ENCODING
#pragma warning(push, 0)
#include <miniaudio/miniaudio.c>
#pragma warning(pop)

#include "Rava/Audio/AudioSystem.h"
#include "Rava/Core/FileUtils.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Scene/Components.h"

namespace Rava {
AudioSystem* AudioSystem::s_instance = nullptr;

AudioSystem::AudioSystem() {
	s_instance = this;

	m_engine                = std::make_unique<ma_engine>();
	ma_engine_config config = ma_engine_config_init();
	const ma_result result  = ma_engine_init(&config, m_engine.get());
	if (result != MA_SUCCESS) {
		ENGINE_ERROR("Failed to start the audio, there will be no sound: {0}", ma_result_description(result));
		m_engine.reset();
		return;
	}
	if (ma_engine_get_device(m_engine.get())->pContext->backend == ma_backend_null) {
		ENGINE_WARN("There is no audio device, so nothing can be heard");
	}

	m_bgmGroup = std::make_unique<ma_sound>();
	m_seGroup  = std::make_unique<ma_sound>();
	ma_sound_group_init(m_engine.get(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, m_bgmGroup.get());
	ma_sound_group_init(m_engine.get(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, m_seGroup.get());
}

AudioSystem::~AudioSystem() {
	if (m_engine) {
		Reset();
		ma_sound_group_uninit(m_bgmGroup.get());
		ma_sound_group_uninit(m_seGroup.get());
		ma_engine_uninit(m_engine.get());
	}
	s_instance = nullptr;
}

void AudioSystem::PlayBGM(const std::string& filePath, float fadeTime) {
	s_instance->m_requestedBGM = {filePath, fadeTime};
}

void AudioSystem::StopBGM(float fadeTime) {
	s_instance->m_requestedBGM = {"", fadeTime};
}

void AudioSystem::PlaySE(const std::string& filePath, float volume) {
	s_instance->m_requestedSE.push_back({filePath, volume});
}

void AudioSystem::SetVolume(Group group, float volume) {
	volume = glm::max(volume, 0.0f);

	s_instance->m_volumes[static_cast<size_t>(group)] = volume;
	if (!s_instance->m_engine) {
		return;
	}
	switch (group) {
		case Group::Master: ma_engine_set_volume(s_instance->m_engine.get(), volume); break;
		case Group::BGM: ma_sound_group_set_volume(s_instance->m_bgmGroup.get(), volume); break;
		case Group::SE: ma_sound_group_set_volume(s_instance->m_seGroup.get(), volume); break;
	}
}

float AudioSystem::GetVolume(Group group) {
	return s_instance->m_volumes[static_cast<size_t>(group)];
}

void AudioSystem::Update(entt::registry& registry, const Camera& camera, bool isPlaying) {
	if (!m_engine) {
		m_requestedBGM.reset();
		m_requestedSE.clear();
		return;
	}

	const glm::mat4& view    = camera.GetInverseView();
	const glm::vec3 position = view[3];
	const glm::vec3 forward  = -view[2];
	const glm::vec3 up       = view[1];
	ma_engine_listener_set_position(m_engine.get(), 0, position.x, position.y, position.z);
	ma_engine_listener_set_direction(m_engine.get(), 0, forward.x, forward.y, forward.z);
	ma_engine_listener_set_world_up(m_engine.get(), 0, up.x, up.y, up.z);

	UpdateAudioSources(registry, isPlaying);

	std::erase_if(m_fadingBGMs, [](const Unique<Sound>& bgm) { return !bgm->IsPlaying(); });
	if (!isPlaying) {
		return;
	}
	if (m_requestedBGM) {
		ChangeBGM(*m_requestedBGM);
		m_requestedBGM.reset();
	}
	for (const RequestedSE& request : m_requestedSE) {
		StartSE(request);
	}
	m_requestedSE.clear();
}

void AudioSystem::UpdateAudioSources(entt::registry& registry, bool isPlaying) {
	for (auto [entity, source] : registry.view<Component::AudioSource>().each()) {
		if (isPlaying && !source.hasStarted) {
			source.hasStarted = true;
			if (source.playOnStart) {
				source.Play();
			}
		}
		if (!source.sound) {
			continue;
		}

		source.sound->SetVolume(source.volume);
		source.sound->SetLoop(source.loop);
		if (source.is3D) {
			const glm::vec3 position = Component::GetWorldMatrix(registry, entity)[3];
			source.sound->Set3D(position, source.minDistance, source.maxDistance);
		} else {
			source.sound->Set2D();
		}

		if (isPlaying && source.isWaiting) {
			source.isWaiting = false;
			source.sound->Play();
		}
	}
}

void AudioSystem::ChangeBGM(const RequestedBGM& request) {
	if (m_bgm && m_bgmFilePath == request.filePath) {
		return;
	}

	if (m_bgm && request.fadeTime > 0.0f) {
		m_bgm->FadeOut(request.fadeTime);
		m_fadingBGMs.push_back(std::move(m_bgm));
	}
	m_bgm         = request.filePath.empty() ? nullptr : Sound::Load(request.filePath, Group::BGM);
	m_bgmFilePath = request.filePath;
	if (m_bgm) {
		m_bgm->FadeIn(request.fadeTime);
		m_bgm->Play();
	}
}

void AudioSystem::StartSE(const RequestedSE& request) {
	auto& sounds = m_se[request.filePath];
	auto found   = std::ranges::find_if(sounds, [](const Unique<Sound>& sound) { return !sound->IsPlaying(); });
	if (found == sounds.end() && sounds.size() < MAX_SAME_SE) {
		Unique<Sound> sound = Sound::Load(request.filePath, Group::SE);
		if (!sound) {
			return;
		}
		sounds.push_back(std::move(sound));
		found = sounds.end() - 1;
	} else if (found == sounds.end()) {
		found = sounds.begin();
	}

	(*found)->SetVolume(request.volume);
	(*found)->Play();
	std::rotate(found, found + 1, sounds.end());  // it is the newest one now
}

void AudioSystem::Reset() {
	m_requestedBGM.reset();
	m_requestedSE.clear();
	m_bgm.reset();
	m_bgmFilePath.clear();
	m_fadingBGMs.clear();
	m_se.clear();
	for (Group group : {Group::Master, Group::BGM, Group::SE}) {
		SetVolume(group, 1.0f);
	}
}

void AudioSystem::FreeFinishedSE() {
	for (auto& [filePath, sounds] : m_se) {
		std::erase_if(sounds, [](const Unique<Sound>& sound) { return !sound->IsPlaying(); });
	}
	std::erase_if(m_se, [](const auto& pair) { return pair.second.empty(); });
}

// ---------------------------------------- Sound ----------------------------------------
Unique<Sound> Sound::Load(const std::string& filePath, AudioSystem::Group group) {
	AudioSystem* system = AudioSystem::s_instance;
	const bool isBGM    = group == AudioSystem::Group::BGM;
	if (!system->m_engine) {
		return nullptr;
	}

	Unique<ma_sound> maSound = std::make_unique<ma_sound>();
	const ma_result result   = ma_sound_init_from_file_w(
		system->m_engine.get(),
		Utf8ToPath(filePath).c_str(),
		// it also reads the beginning before it reaches the end, but only when it knows from the start that it repeats
		isBGM ? MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_LOOPING : MA_SOUND_FLAG_DECODE,
		(isBGM ? system->m_bgmGroup : system->m_seGroup).get(),
		nullptr,
		maSound.get()
	);
	if (result != MA_SUCCESS) {
		ENGINE_ERROR("Failed to load the sound {0}: {1}", filePath, ma_result_description(result));
		return nullptr;
	}

	Unique<Sound> sound(new Sound());
	sound->m_sound = std::move(maSound);
	sound->Set2D();
	ma_sound_set_attenuation_model(sound->m_sound.get(), ma_attenuation_model_linear);
	return sound;
}

Sound::~Sound() {
	if (m_sound) {
		ma_sound_uninit(m_sound.get());
	}
}

void Sound::Play() {
	ma_sound_stop(m_sound.get());
	ma_sound_seek_to_pcm_frame(m_sound.get(), 0);
	ma_sound_start(m_sound.get());
}

void Sound::Stop() {
	ma_sound_stop(m_sound.get());
}

bool Sound::IsPlaying() const {
	return ma_sound_is_playing(m_sound.get());
}

void Sound::FadeIn(float seconds) {
	ma_sound_set_fade_in_milliseconds(m_sound.get(), 0.0f, 1.0f, static_cast<ma_uint64>(seconds * 1000.0f));
}

void Sound::FadeOut(float seconds) {
	ma_sound_stop_with_fade_in_milliseconds(m_sound.get(), static_cast<ma_uint64>(seconds * 1000.0f));
}

void Sound::SetVolume(float volume) {
	ma_sound_set_volume(m_sound.get(), volume);
}

void Sound::SetLoop(bool isLooping) {
	ma_sound_set_looping(m_sound.get(), isLooping);
}

void Sound::Set3D(const glm::vec3& position, float minDistance, float maxDistance) {
	ma_sound_set_spatialization_enabled(m_sound.get(), true);
	ma_sound_set_position(m_sound.get(), position.x, position.y, position.z);
	ma_sound_set_min_distance(m_sound.get(), minDistance);
	// miniaudio does not make it quieter at all when they are the same
	ma_sound_set_max_distance(m_sound.get(), glm::max(maxDistance, minDistance + 0.01f));
}

void Sound::Set2D() {
	ma_sound_set_spatialization_enabled(m_sound.get(), false);
}
}  // namespace Rava
