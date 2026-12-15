#pragma once
#include "Globals.h"
#include "Module.h"
#include "entity.h"

#include <math.h>

class PhysBody;
class ModulePhysics;
class ModuleRender;
class Car;

constexpr float CAR_LENGTH_M = 4.0f;
constexpr float CAR_WIDTH_M  = 1.8f;
constexpr float CAR_MASS_KG  = 1500.0f;

class Car : public PhysicEntity
{
public:
	Car(ModulePhysics* physics, float x_m, float y_m);


	void Update() override;
	// Puts the car back at (x_m, y_m) facing angle (radians), stopped, engine and gearbox like a fresh start
	void Reset(float x_m, float y_m, float angle_rad);
	b2Vec2 GetForwardDirection();
	float GetResultantForce();
	float CalculateTorque();
	void ResolveForces();
	void ApplySteering(float dir);
	void ShiftGear();
	void UpdateAutomatic(float dt, float gasPedal, float brakePedal);

	float EvaluateCurve(float rpm);

	float TireLateral(float alpha, float vLat, float axleMass, float maxF);

	// Read-only state for the car sounds (ModuleGame)
	float GetRpm() const { return rpm; }
	int GetCurrentGear() const { return currentGear; }
	float GetSpeedKmh() const;
	float GetIdleRpm() const { return idleRpm; }
	float GetRedLine() const { return redLine; }
	float GetGas() const { return gasInput; }
	float GetBrake() const { return brakeInput; }
	int GetGear() const { return currentGear; } // 0 reverse, 1 neutral, 2.. forward gears
	bool IsHandbrake() const { return handbrake; }
	float GetSlip() const { return fmaxf(fabsf(slipFront), fabsf(slipRear)); } // biggest tyre slip angle (rad)

private:
	//float mass = 1500.0f;
	float motorPower = 250;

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

	float linearVelocity;

	float wheelDiameter = 0.67f; // os juro que no me lo he inventado

	float distFront = 1.3f, distRear = 1.4f, cgHeight = 0.4f;
	float tireMu = 1.6f, dragCoeff = 0.4f, maxSteerAngle = 0.6f, longGripShare = 0.6f;
	float steerAngle = 0, steerInput = 0, longAccel = 0;
	float gasInput = 0, wheelRpm = 0, angle = 0;
	float brakeInput = 0;

	bool autoGearbox = false;
	float shiftTimer = 0, shiftCooldown = 0, pedalHold = 0;
	float autoShiftTime = 0.2f;
	float autoShiftCooldown = 0.6f;

	bool drifting = false;
	float slipFront = 0, slipRear = 0;
	bool handbrake = false;
};