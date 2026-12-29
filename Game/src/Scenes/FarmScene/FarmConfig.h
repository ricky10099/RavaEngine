#pragma once

// The numbers of the game. Change them here to make it easier or harder.
namespace FarmConfig {
constexpr float PLAY_TIME = 60.0f;  // seconds

constexpr float RABBIT_SPEED = 5.0f;  // m/s
constexpr int RABBIT_HP      = 3;
constexpr float HURT_TIME    = 2.0f;  // seconds after a bite, in which it blinks and cannot be bitten again

constexpr float WOLF_SPEED         = 3.8f;  // m/s, slower than the rabbit so that it can get away
constexpr float WOLF_BITE_DISTANCE = 1.7f;  // meters between the middle of both, when its nose touches the rabbit
constexpr float WOLF_REST_TIME     = 1.2f;  // seconds after a bite

constexpr int CARROT_COUNT         = 8;     // on the farm at the same time
constexpr float CARROT_MIN_SPACE   = 3.0f;  // meters from a new one to the rabbit and the other carrots
constexpr float CARROT_TURN_SPEED  = 1.5f;  // radians per second
constexpr float CARROT_LIGHT_POWER = 4.0f;
constexpr float CARROT_LIGHT_COLOR[]{1.0f, 0.22f, 0.04f};  // redder than orange, because the green grass takes red away

constexpr float CAMERA_LIMIT = 5.0f;  // meters from the middle of the farm, up to where the camera follows the rabbit

// files in Assets/Audio, empty for no sound
constexpr const char* BGM       = "";
constexpr const char* CARROT_SE = "";
constexpr const char* HURT_SE   = "";
constexpr const char* FINISH_SE = "Assets/Audio/alphix-game-over-417465.mp3";
}  // namespace FarmConfig
