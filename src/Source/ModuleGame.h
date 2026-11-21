#pragma once

#include "Globals.h"
#include "Module.h"
#include "box2d/box2d.h" 

#include "p2Point.h"

#include "raylib.h"
#include <vector>

class PhysBody;
class ModulePhysics;
class ModuleRender;
class Car;

class Background
{
public:
	Background(ModuleRender* _renderer) { renderer = _renderer; }
	bool Start();
	bool Draw();
	bool CleanUp();
	Vector2 getPosition() {
		return position;
	}
private:
	ModuleRender* renderer;
	Texture2D texture;
	Vector2 position;
};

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



class Car : public PhysicEntity
{
public:
	Car(ModulePhysics* physics, int _x, int _y);

	
	void Update() override;
	b2Vec2 GetForwardDirection();
	float GetResultantForce();
	float CalculateForce();
	void ResolveForces();
	void ApplySteering(int dir);	
	void ResolveLateralForce();					
	void Brake();
	void ShiftGear();

	float EvaluateCurve(float rpm);

	void UpdateRpm();

	float carStaticFriction;
	float carDynamicFriction;
	
private:
	//float mass = 1500.0f;
	float motorPower = 1000;

	b2Vec2 ogOfCoor = { 0.0f, 0.0f };

	float angle = 0.0f;
	b2Vec2 forwardDirection;

	float resultantForce = 0;
	float brakeForce = 15000.0f;

	//float driftFactor = 0.8;
	bool drifting = false;

	float turnSpeed = 1; // general steering velocity
	float maxSteerSpeed = 3; // the fastest steering velocity the car can take. cuanto más bajo, mejor tomará la curva

	float clutch = 1;
	float throttle = 0.0f;
	std::pair<float, float> gears[7] = {
		{0.0f, 0.0f},   // punto muerto
		{3.6f, 3.5f},   // primera
		{2.1f, 3.5f},   // segunda
		{1.4f, 3.5f},   // tercera
		{1.0f, 3.5f},   // cuarta
		{0.8f, 3.5f},   // quinta
		{0.65f, 3.5f}   // sexta
	};
	int currentGear = 0;
	float rpm = 1000;
	float idleRpm = 1000;
	float redLine = 7000;

	float wheelDiameter = 0.67f; // os juro que no me lo he inventado

	float wheelRpm = 0.0f;
};