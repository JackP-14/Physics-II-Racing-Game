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
// Cross the finish line in RACE_TIME_LIMIT seconds or less to win
constexpr float RACE_TIME_LIMIT = 60.0f;
// Crossings before this time are ignored (avoids triggering the line right after the start)
constexpr float RACE_MIN_FINISH_TIME = 3.0f;
// Where the car starts (and goes back to on restart), in meters
constexpr float CAR_SPAWN_X_M = 4.0f;
constexpr float CAR_SPAWN_Y_M = 5.0f;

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



