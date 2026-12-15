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
constexpr float RACE_TIME_LIMIT = 80.0f;

// 3-2-1-GO before the race timer starts (the car cannot move), and the clock ticks in the last seconds
constexpr float COUNTDOWN_TIME = 3.0f;
constexpr float LAST_SECONDS_WARNING = 10.0f;

// Best lap time: kept between runs in this file (next to the exe's working directory, not in git)
constexpr const char* BEST_TIME_FILEPATH = "best_time.txt";

// All positions in METERS, measured on Assets/track_walls.txt (meters_per_texel 0.016528925,
// map "new map + colliders v1"). If the map or its scale changes (keys / and ]) these do NOT
// follow it: measure them again.

// The top straight is tilted: it goes up to the right ~10 degrees (y grows downwards)
constexpr float TOP_STRAIGHT_ANGLE_RAD = -0.174f;

// Where the car starts (and goes back to on restart): top straight, facing right along it
constexpr float CAR_SPAWN_X_M = 42.0f;
constexpr float CAR_SPAWN_Y_M = 29.9f;
constexpr float CAR_SPAWN_ANGLE_RAD = TOP_STRAIGHT_ANGLE_RAD;

// Finish line: on top of the yellow line painted in background.png (texels 3128,1350 -> 3240,2015),
// across the top straight, a few meters ahead of the spawn
constexpr float FINISH_X_M = 52.63f;
constexpr float FINISH_Y_M = 27.81f;
constexpr float FINISH_HALF_W_M = 0.25f; // thickness / 2
constexpr float FINISH_HALF_H_M = 6.0f;  // covers the whole track width (the painted line is 11.2 m)
constexpr float FINISH_ANGLE_RAD = -0.167f; // same tilt as the painted line

// Checkpoints: strips across the track, to be crossed IN THIS ORDER before the finish line counts.
// half_w / half_h are the box half sizes before rotating it (one of them is the thickness).
struct CheckpointDef { float x, y, half_w, half_h, angle; };
constexpr CheckpointDef CHECKPOINT_DEFS[] =
{
	{ 159.2f, 50.0f,  5.2f,  0.25f, 0.0f },                   // 1: right side, going down
	{  95.0f, 70.0f,  4.8f,  0.25f, 0.0f },                   // 2: central diagonal, going down
	{  50.0f, 41.85f, 0.25f, 4.9f,  TOP_STRAIGHT_ANGLE_RAD }, // 3: corridor under the top straight, going left
	{   5.4f, 45.0f,  5.6f,  0.25f, 0.0f },                   // 4: outer left side, going up
};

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

	// Best lap time (saved in BEST_TIME_FILEPATH)
	void LoadBestTime();
	void SaveBestTime() const;
	void RegisterLapTime(float time); // a full lap was completed: keeps it if it is the new best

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

	// Best lap ever (seconds), < 0 = no lap completed yet
	float bestTime = -1.0f;
	bool newBestTime = false; // the last lap beat the best one (shown until the next race)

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