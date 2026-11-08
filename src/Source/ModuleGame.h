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
	float CalculateForce();
	void ResolveForces();
	void ApplySteering(int dir);	
	void ResolveLateralForce();					
	void Brake();

	float EvaluateCurve(float rpm);
	

private:
	float mass = 1500.0f;
	float motorPower = 1000;

	float angle;
	b2Vec2 forwardDirection;

	float resultantForce = 10;

	float driftFactor = 1;

	float turnSpeed = 1; // general steering velocity
	float maxSteerSpeed = 3; // the fastest steering velocity the car can take. cuanto más bajo, mejor tomará la curva

	float clutch = 1;
	std::pair<int, int> gears[7] = { {0, 0}, {1, 3}, {2, 2.5f}, {3, 2}, {4, 1.5f}, {5, 1}, {6, 0.8f} };
	int currentGear = 1;
	float rpm = 1000;
	float idleRpm = 1000;
	float redLine = 7000;

	float wheelDiameter = 0.67f; // os juro que no me lo he inventado

	float wheelRpm;
};