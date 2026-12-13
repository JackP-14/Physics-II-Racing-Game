#pragma once

#include "Globals.h"
#include "Module.h"
#include "Background.h"
#include "car.h"
#include "box2d/box2d.h" 
#include "entity.h"

#include "p2Point.h"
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
constexpr float RACE_TIME_LIMIT = 60.0f;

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

enum class RaceState
{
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
	void UpdateCamera();
	update_status Update();
	update_status PostUpdate() override;
	bool CleanUp();

	// Race timer
	void StartRace();
	void FinishRace(float time);
	void DrawRaceHUD() const;

	void OnCollision(PhysBody* bodyA, PhysBody* bodyB) override;

	void DestroyEntity(PhysicEntity* entity);
	void DestroyAllEntities();

public:

	std::vector<PhysicEntity*> entities;

	Texture2D circle;
	Texture2D box;

	uint32 bonus_fx;

	vec2<int> ray;
	bool ray_on;
	bool player_centered_camera;

	// Finish line: static sensor (does not collide), the car is detected when it overlaps it
	PhysBody* finishLine = nullptr;

	// Checkpoints (sensors) that must be crossed in this order before the finish line counts
	std::vector<PhysBody*> checkpoints;
	int checkpointsPassed = 0; // also the index of the next checkpoint to cross

	// Race state
	Timer raceTimer;
	RaceState raceState = RaceState::RACING;
	float finishTime = 0.0f; // seconds, valid when the race is over

	std::vector<PhysBody*> bodies_to_destroy;

	Car* car;
	std::vector<Car*> cars;
private:
	Background* background = nullptr;
};



