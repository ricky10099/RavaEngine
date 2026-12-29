#include "ravapch.h"

#include "FarmScene.h"
#include "FarmConfig.h"
#include "Entities/Carrot.h"
#include "Entities/Rabbit.h"
#include "Entities/Wolf.h"
#include "Rava/Audio/AudioSystem.h"
#include "Rava/Core/Input.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Scene/Components.h"

namespace {
void PlaySE(const std::string& filePath) {
	if (!filePath.empty()) {
		Rava::AudioSystem::PlaySE(filePath);
	}
}

Rava::Component::Canvas* GetCanvas(const Shared<Rava::Entity>& entity) {
	return entity ? entity->GetComponent<Rava::Component::Canvas>() : nullptr;
}

void SetEnable(const Shared<Rava::Entity>& entity, bool enable) {
	if (auto* canvas = GetCanvas(entity)) {
		canvas->enable = enable;
	}
}

void SetEnable(const Shared<Rava::Entity>& entity, std::string_view text, bool enable) {
	if (auto* canvas = GetCanvas(entity)) {
		if (auto* found = canvas->FindText(text)) {
			found->enable = enable;
		}
	}
}

void SetNumber(const Shared<Rava::Entity>& entity, std::string_view text, int number) {
	if (auto* canvas = GetCanvas(entity)) {
		if (auto* found = canvas->FindText(text)) {
			found->text = std::to_string(number);
		}
	}
}
}  // namespace

// The farm, the animals and the screens are in Assets/Scenes/FarmScene.json, and the carrots are created in StartGame.
void FarmScene::Init() {
	m_rabbit       = FindEntity<Rabbit>("Rabbit");
	m_wolf         = FindEntity<Wolf>("Wolf");
	m_camera       = FindEntity<Rava::Entity>("Camera");
	m_titleCanvas  = FindEntity<Rava::Entity>("Title Canvas");
	m_playCanvas   = FindEntity<Rava::Entity>("Play Canvas");
	m_resultCanvas = FindEntity<Rava::Entity>("Result Canvas");

	if (m_rabbit && m_camera) {
		m_cameraOffset = m_camera->GetPosition() - m_rabbit->GetPosition();
	}
	if (m_rabbit) {
		m_walkMap.Build(*this, m_rabbit->GetPosition());
	}
	if (m_wolf) {
		m_wolf->SetTarget(m_rabbit, &m_walkMap);
		m_wolf->onBite = [] { PlaySE(FarmConfig::HURT_SE); };
	}
	for (const auto& entity : {m_titleCanvas, m_resultCanvas}) {
		auto* canvas = GetCanvas(entity);
		if (auto* button = canvas ? canvas->FindButton("Start Button") : nullptr) {
			button->onClick = [this] { StartGame(); };
		}
	}
	if (*FarmConfig::BGM) {
		Rava::AudioSystem::PlayBGM(FarmConfig::BGM);
	}
}

void FarmScene::Update() {
	if (m_state == State::Playing) {
		m_time -= Rava::Timestep::DeltaTime();
		if (m_time <= 0.0f || m_rabbit->GetHP() <= 0) {
			FinishGame();
		}
		UpdatePlayCanvas();
	} else if (Input::IsKeyPressed(Key::Enter)) {
		StartGame();
	}

	if (m_rabbit && m_camera) {
		// not further than the fence, or half of the screen would be empty
		constexpr float LIMIT = FarmConfig::CAMERA_LIMIT;
		glm::vec3 position    = m_rabbit->GetPosition();
		position.x            = glm::clamp(position.x, -LIMIT, LIMIT);
		position.z            = glm::clamp(position.z, -LIMIT, LIMIT);
		m_camera->SetPosition(position + m_cameraOffset);
	}
}

void FarmScene::StartGame() {
	if (!m_rabbit || !m_wolf || m_state == State::Playing) {
		return;
	}
	m_score = 0;
	m_time  = FarmConfig::PLAY_TIME;
	m_rabbit->Reset();
	m_wolf->Reset();

	for (auto& carrot : m_carrots) {
		carrot->Destroy();
	}
	m_carrots.clear();
	for (int i = 0; i < FarmConfig::CARROT_COUNT; ++i) {
		CreateCarrot();
	}

	SetState(State::Playing);
	UpdatePlayCanvas();
}

void FarmScene::FinishGame() {
	const bool isCaught = m_rabbit->GetHP() <= 0;
	SetEnable(m_resultCanvas, "Time Up Text", !isCaught);
	SetEnable(m_resultCanvas, "Caught Text", isCaught);
	SetNumber(m_resultCanvas, "Score Text", m_score);
	SetState(State::Result);
	PlaySE(FarmConfig::FINISH_SE);
}

void FarmScene::SetState(State state) {
	m_state = state;
	SetEnable(m_titleCanvas, state == State::Title);
	SetEnable(m_playCanvas, state == State::Playing);
	SetEnable(m_resultCanvas, state == State::Result);
	m_rabbit->SetPlaying(state == State::Playing);
	m_wolf->SetPlaying(state == State::Playing);
}

void FarmScene::CreateCarrot() {
	const auto hasSpace = [this](const glm::vec3& position) {
		return glm::distance(position, m_rabbit->GetPosition()) >= FarmConfig::CARROT_MIN_SPACE
			&& std::ranges::all_of(m_carrots, [&](const Shared<Carrot>& carrot) {
				   return glm::distance(position, carrot->GetPosition()) >= FarmConfig::CARROT_MIN_SPACE;
			   });
	};

	// on the ground, which is half an animal below its middle
	std::vector<glm::vec3> positions;
	for (glm::vec3 position : m_walkMap.GetFreePositions()) {
		position.y = 0.0f;
		if (hasSpace(position)) {
			positions.push_back(position);
		}
	}
	if (positions.empty()) {
		return;  // the farm is full, CARROT_MIN_SPACE is too large for so many
	}

	std::uniform_int_distribution<size_t> index(0, positions.size() - 1);
	auto carrot = CreateEntity<Carrot>("Carrot");
	carrot->SetPosition(positions[index(m_random)]);
	carrot->onCollect = [this](Carrot& collected) { CollectCarrot(collected); };
	m_carrots.push_back(carrot);
}

void FarmScene::CollectCarrot(Carrot& carrot) {
	if (m_state != State::Playing) {
		return;
	}
	++m_score;
	PlaySE(FarmConfig::CARROT_SE);
	std::erase_if(m_carrots, [&](const Shared<Carrot>& other) { return other.get() == &carrot; });
	carrot.Destroy();
	CreateCarrot();
}

void FarmScene::UpdatePlayCanvas() {
	SetNumber(m_playCanvas, "Score Text", m_score);
	SetNumber(m_playCanvas, "Time Text", static_cast<int>(glm::ceil(glm::max(m_time, 0.0f))));
	if (auto* canvas = GetCanvas(m_playCanvas)) {
		if (auto* bar = canvas->FindImage("HP Bar")) {
			bar->fillAmount = static_cast<float>(m_rabbit->GetHP()) / FarmConfig::RABBIT_HP;
		}
	}
}
