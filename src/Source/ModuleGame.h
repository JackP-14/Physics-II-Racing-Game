#pragma once

#include "Globals.h"
#include "Module.h"
#include "box2d/box2d.h" 

#include "p2Point.h"

#include "raylib.h"
#include <vector>

class PhysBody;
class ModulePhysics;
class Car;

// Base class for everything in the scene that has a physics body
class PhysicEntity
{
protected:
	PhysicEntity(PhysBody* _body);

public:
	virtual ~PhysicEntity() = default;

	// Draw the entity at the position of its body
	virtual void Update() = 0;

public:
	PhysBody* body;
};

class ModuleGame : public Module
{
public:
	ModuleGame(Application* app, bool start_enabled = true);
	~ModuleGame();

	bool Start();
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

	// Sensor at the bottom of the screen
	/*PhysBody* sensor;*/
	std::vector<PhysBody*> bodies_to_destroy;

	Car* car;
	std::vector<Car*> cars;
};

class Car : public PhysicEntity
{
public:
	Car(ModulePhysics* physics, int _x, int _y);

	void Update() override;
	void ResolveForces();
	void ApplySteering(int dir);	
	void ResolveLateralForce();					
	void Brake();

private:
	int mass;

	float angle;
	b2Vec2 forwardDirection;

	float resultantForce = 10;
	float driftFactor = 1;

	float turnSpeed = 1; // general steering velocity
	float maxSteerSpeed = 3; // the fastest steering velocity the car can take. cuanto más bajo, mejor tomará la curva


};