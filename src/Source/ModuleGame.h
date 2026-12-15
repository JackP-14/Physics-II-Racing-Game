#pragma once

#include "Globals.h"
#include "Module.h"
#include "Background.h"
#include "car.h"
#include "box2d/box2d.h" 
#include "entity.h"

#include "Timer.h"

#include "raylib.h"
#include <vector>
using namespace std;

class PhysBody;
class ModulePhysics;
class ModuleRender;
class Car;
class PhysicEntity;


// Race / win condition ------------------------------------
// Cross the finish line in RACE_TIME_LIMIT seconds or less to win.
// The finish line only counts after passing every checkpoint, in order.
constexpr float RACE_TIME_LIMIT = 40.0f;

// 3-2-1-GO before the race timer starts (the car cannot move), and the clock ticks in the last seconds
constexpr float COUNTDOWN_TIME = 3.0f;
constexpr float LAST_SECONDS_WARNING = 10.0f;

// All positions in METERS, measured on Assets/track_walls.txt (meters_per_texel 0.0759).
// If the map scale changes (keys / and ]) these do NOT follow it: measure them again.

// Where the car starts (and goes back to on restart): top straight, facing +x (right)
constexpr float CAR_SPAWN_X_M = 45.0f;
constexpr float CAR_SPAWN_Y_M = 11.0f;

// Finish line: vertical strip across the top straight, a few meters ahead of the spawn
constexpr float FINISH_X_M = 50.0f;
constexpr float FINISH_Y_M = 11.7f;
constexpr float FINISH_HALF_W_M = 0.25f; // thickness / 2
constexpr float FINISH_HALF_H_M = 5.5f;  // covers the whole track width

// Checkpoint: vertical strip across the bottom straight (opposite side of the lap)
constexpr float CHECKPOINT_X_M = 60.0f;
constexpr float CHECKPOINT_Y_M = 81.9f;
constexpr float CHECKPOINT_HALF_W_M = 0.25f;
constexpr float CHECKPOINT_HALF_H_M = 5.5f;

// Scenes ----------------------------------------------------
enum class SceneID
{
	MAIN_MENU,
	CONTROL_MENU,
	LEVEL1
};

enum class RaceState
{
	COUNTDOWN,// 3-2-1-GO, the car waits
	RACING,   // timer running
	WON,      // crossed the line in time
	LOST      // time ran out (or crossed too late)
};

class ModuleGame : public Module
{
public:
	ModuleGame(Application* app, bool start_enabled = true);
	~ModuleGame();

	bool Start();
	void ChangeScene(SceneID next); // CleanUp() of the current scene + Start() of the next one
	void UpdateCamera();
	update_status Update();
	update_status PostUpdate() override;
	bool CleanUp();

	// Race timer
	void StartRace();
	void FinishRace(float time);
	void DrawRaceHUD() const;

	void OnCollision(PhysBody* bodyA, PhysBody* bodyB) override;

	// Sound
	void LoadSounds();
	void UpdateCarAudio();       // engine, gears, reverse, tyres, brakes
	void UpdateCollisionAudio(); // hits and scraping against the walls
	void UpdateRaceAudio();      // last seconds clock

	// Scenes
	void LoadMainMenuCanvas();
	void DrawMainMenuCanvas();

	void DrawControlMenuCanvas();

public:

	SceneID currentScene = SceneID::MAIN_MENU; // the game starts in the main menu

	bool player_centered_camera;

	// Finish line: static sensor (does not collide), the car is detected when it overlaps it
	PhysBody* finishLine = nullptr;

	// Checkpoints (sensors) that must be crossed in this order before the finish line counts
	std::vector<PhysBody*> checkpoints;
	int checkpointsPassed = 0; // also the index of the next checkpoint to cross

	// Race state
	Timer raceTimer;
	Timer countdownTimer;
	RaceState raceState = RaceState::COUNTDOWN;
	float finishTime = 0.0f; // seconds, valid when the race is over

	// Sound effects (ids from ModuleAudio::LoadFx, 0 = not loaded)
	std::vector<unsigned int*> audios;
	unsigned int checkpoint_fx = 0;
	unsigned int finish_fx = 0;
	unsigned int gear_shift_fx = 0;
	unsigned int brake_fx = 0;
	unsigned int handbrake_fx = 0;
	unsigned int crash_hard_fx = 0;
	unsigned int crash_light_fx = 0;
	unsigned int countdown_fx = 0;
	unsigned int win_fx = 0;
	unsigned int lose_fx = 0;
	unsigned int restart_fx = 0;

	// Looping sounds (ids from ModuleAudio::LoadLoop, 0 = not loaded)
	std::vector<unsigned int*> loops;
	unsigned int engine_loop = 0;
	unsigned int reverse_loop = 0;
	unsigned int screech_loop = 0;
	unsigned int scrape_loop = 0;
	unsigned int clock_loop = 0;

	// What the sounds remember from the last frame
	int last_gear = 1;
	bool was_braking = false;
	bool was_handbrake = false;
	b2Vec2 last_velocity = { 0.0f, 0.0f };
	float impact_cooldown = 0.0f;

	Car* car;
	Texture2D carTexture = { 0 };
	Texture2D speedOMeter = { 0 };
	std::vector<Car*> cars;
private:
	Background* background = nullptr;

	Texture2D slopSquadLambo;

	bool southernText = false;

	SceneID pendingScene;
	bool changeSceneRequested = false;
};