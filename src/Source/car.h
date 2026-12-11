#pragma once
#include "Globals.h"
#include "Module.h"
#include "entity.h"

class PhysBody;
class ModulePhysics;
class ModuleRender;
class Car;

class Car : public PhysicEntity
{
public:
	Car(ModulePhysics* physics, int _x, int _y);


	void Update() override;
	b2Vec2 GetForwardDirection();
	float GetResultantForce();
	float CalculateTorque();
	void ResolveForces();
	void ApplySteering(int dir);
	void ShiftGear();

	float EvaluateCurve(float rpm);

	float TireLateral(float alpha, float vLat, float axleMass, float maxF);

private:
	float mass = 150.0f;
	float motorPower = 100;

	b2Vec2 ogOfCoor = { 0.0f, 0.0f };

	b2Vec2 forwardDirection;

	float resultantForce = 0;
	float brakeForce = 14000.0f, brakeBias = 0.6f;

	float clutch = 1;
	
	float gearRatios[8] = {-3.6f, 0.0f, 3.6f, 2.6f, 1.9f, 1.4f, 1.0f, 0.75f };
	float differentialRatio = 3.9f;
	
	int currentGear = 1;
	float rpm = 1000;
	float idleRpm = 1000;
	float redLine = 7000;

	float wheelDiameter = 0.67f; // os juro que no me lo he inventado

	float distFront = 1.4f, distRear = 1.3f, cgHeight = 0.5f;
	float tireMu = 1.3f, dragCoeff = 1.0f, maxSteerAngle = 0.5f;
	float steerAngle = 0, steerInput = 0, longAccel = 0;
	float gasInput = 0, wheelRpm = 0, angle = 0;
	bool braking = false, drifting = false;

	float tractionLimit = 0.5f; //Maximum % of rear grip used on accelerating, reserved for turning
};