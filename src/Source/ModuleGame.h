#pragma once

#include "Globals.h"
#include "Module.h"
#include "Background.h"
#include "car.h"
#include "box2d/box2d.h" 
#include "entity.h"

#include "p2Point.h"

#include "raylib.h"
#include <vector>
using namespace std;

class PhysBody;
class ModulePhysics;
class ModuleRender;
class Car;
class PhysicEntity;


// Base class for everything in the scene that has a physics body

class ModuleGame : public Module
{
public:
	ModuleGame(Application* app, bool start_enabled = true);
	~ModuleGame();

	bool Start();
	void UpdateCamera();
	update_status Update();
	bool CleanUp();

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

	// Sensor at the bottom of the screen
	/*PhysBody* sensor;*/
	std::vector<PhysBody*> bodies_to_destroy;

	Car* car;
	std::vector<Car*> cars;
private:
	Background* background = nullptr;
};



