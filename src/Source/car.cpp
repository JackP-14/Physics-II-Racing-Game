#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "car.h"

#include <algorithm>
#include <cassert>

float Lerp(float a, float b, float t)
{
	return a + t * (b - a);
}

static const int PAD = 0;

// Triggers rest at -1 and go to +1 when fully pressed: returns 0..1
static float Trigger(int axis)
{
	if (!IsGamepadAvailable(PAD)) return 0.0f;
	float v = (GetGamepadAxisMovement(PAD, axis) + 1.0f) * 0.5f;
	return (v < 0.05f) ? 0.0f : fminf(v, 1.0f);
}

inline float ModuleN(b2Vec2 vector)
{
	float x = vector.x * vector.x;
	float y = vector.y * vector.y;
	float z = x + y;
	return sqrt(z);
}


Car::Car(ModulePhysics* physics, float x_m, float y_m)
	: PhysicEntity(physics->CreateRectangleMeters(x_m, y_m, CAR_LENGTH_M * 0.5f, CAR_WIDTH_M * 0.5f))
{
	assert(distFront <= CAR_LENGTH_M * 0.5f && distRear <= CAR_LENGTH_M * 0.5f);
	b2MassData md;
	md.mass = CAR_MASS_KG;
	md.center.SetZero();
	// Yaw inertia of a uniform rectangle: m * (L^2 + W^2) / 12 (~2400 kg*m^2, like a real car)
	md.I = CAR_MASS_KG * (CAR_LENGTH_M * CAR_LENGTH_M + CAR_WIDTH_M * CAR_WIDTH_M) / 12.0f;
	body->body->SetMassData(&md);
}

void Car::Update()
{
	angle = body->body->GetAngle();
	forwardDirection = b2Vec2(cosf(angle), sinf(angle));

	if (IsKeyPressed(KEY_Y) || (IsGamepadAvailable(PAD) && IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_RIGHT_FACE_UP)))
	{
		autoGearbox = !autoGearbox;
		if (autoGearbox && currentGear == 1) currentGear = 2; // neutral -> 1st
		TraceLog(LOG_INFO, "Automatic transmission: %s", autoGearbox ? "ON" : "OFF");
	}

	if (IsKeyPressed(KEY_T) || (IsGamepadAvailable(PAD) && IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_LEFT_FACE_UP)))
	{
		tractionControl = !tractionControl;
		TraceLog(LOG_INFO, "Traction control: %s", tractionControl ? "ON" : "OFF");
	}

	handbrake = IsKeyDown(KEY_LEFT_SHIFT) || (IsGamepadAvailable(PAD) && IsGamepadButtonDown(PAD, GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
	
	float gasPedal = 0.0f, brakePedal = 0.0f;

	if (handbrake) clutch = 0.0f;

	else {

		gasPedal = fmaxf(IsKeyDown(KEY_W) ? 1.0f : 0.0f, Trigger(GAMEPAD_AXIS_RIGHT_TRIGGER));   // RT
		brakePedal = fmaxf(IsKeyDown(KEY_S) ? 1.0f : 0.0f, Trigger(GAMEPAD_AXIS_LEFT_TRIGGER));  // LT

		if (autoGearbox)
		{
			UpdateAutomatic(PHYSICS_DT, gasPedal, brakePedal);
			if (shiftTimer > 0.0f) clutch = 0;
			else clutch = Lerp(clutch, 1, PHYSICS_DT * 8.0f);
		}
		else
		{
			bool padClutch = IsGamepadAvailable(PAD) && IsGamepadButtonDown(PAD, GAMEPAD_BUTTON_LEFT_TRIGGER_1); // LB
			if (IsKeyDown(KEY_SPACE) || padClutch) clutch = 0;
			else clutch = Lerp(clutch, 1, PHYSICS_DT * 4);
		}
		ShiftGear();
	}

	float steer = 0.0f;
	if (IsKeyDown(KEY_A)) steer -= 1.0f;
	if (IsKeyDown(KEY_D)) steer += 1.0f;
	if (IsGamepadAvailable(PAD))
	{
		if (IsGamepadButtonDown(PAD, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) steer -= 1.0f;
		if (IsGamepadButtonDown(PAD, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) steer += 1.0f;

		float sx = GetGamepadAxisMovement(PAD, GAMEPAD_AXIS_LEFT_X);
		if (fabsf(sx) < 0.1f) sx = 0.0f;
		else sx = (sx - copysignf(0.1f, sx)) / 0.9f;
		steer += sx;
	}
	steer = fmaxf(-1.0f, fminf(steer, 1.0f));
	ApplySteering(steer);

	if (!handbrake && autoGearbox && currentGear == 0) std::swap(gasPedal, brakePedal);
	float throttleTarget = gasPedal;
	gasInput = Lerp(gasInput, throttleTarget, PHYSICS_DT * 5.0f);
	brakeInput = brakePedal;
	ResolveForces();

	

	TraceLog(LOG_INFO, "FORCE: %f", resultantForce);
	TraceLog(LOG_INFO, "KM/H: %f", body->body->GetLinearVelocity().Length() * 3.6f);
	TraceLog(LOG_INFO, "RPM: %f", rpm);
	TraceLog(LOG_INFO, "GEAR: %d", currentGear - 1);
	TraceLog(LOG_INFO, "Clutch: %f", clutch);
	TraceLog(LOG_INFO, "Throttle: %f", gasInput);

}

void Car::Reset(float x_m, float y_m, float angle_rad)
{
	// Physics body: position, rotation and no motion
	b2Body* b = body->body;
	b->SetTransform(b2Vec2(x_m, y_m), angle_rad);
	b->SetLinearVelocity(b2Vec2_zero);
	b->SetAngularVelocity(0.0f);
	b->SetAwake(true);

	angle = angle_rad;
	forwardDirection = b2Vec2(cosf(angle), sinf(angle));

	// Gearbox: neutral in manual, 1st in automatic (automatic never leaves neutral by itself).
	// The transmission mode (autoGearbox) is kept: it is the player's choice
	currentGear = autoGearbox ? 2 : 1;
	clutch = 1.0f;
	shiftTimer = shiftCooldown = pedalHold = 0.0f;

	// Engine and inputs
	rpm = idleRpm;
	wheelRpm = 0.0f;
	gasInput = brakeInput = 0.0f;
	steerInput = steerAngle = 0.0f;
	longAccel = 0.0f;
	resultantForce = 0.0f;
	drifting = false;
}

b2Vec2 Car::GetForwardDirection()
{
	return forwardDirection;
}

float Car::GetResultantForce()
{
	return resultantForce;
}

float Car::CalculateTorque()
{
	float torque = 0;
	float dt = PHYSICS_DT;

	if (clutch < 0.1f)
	{
		rpm = Lerp(rpm, fmaxf(idleRpm, redLine * gasInput) + GetRandomValue(-50, 50), dt);
	}
	else
	{
		float vLong = b2Dot(body->body->GetLinearVelocity(), forwardDirection);
		wheelRpm = fabsf(vLong) / (wheelDiameter * 0.5f) * 60.0f / (2.0f * PI);
		float engineFromWheels = wheelRpm * fabsf(gearRatios[currentGear]) * differentialRatio;
		float launchRpm = idleRpm + (3500.0f - idleRpm) * gasInput;
		rpm = Lerp(rpm, fmaxf(fmaxf(idleRpm - 100, engineFromWheels), launchRpm), dt * 3);

		float engineTorque = EvaluateCurve(rpm) / 1000.0f * motorPower * 5252.0f / rpm * 1.3558f; 
		float gearDir = (gearRatios[currentGear] < 0.0f) ? -1.0f : 1.0f;
		float engineBrake = 0.01f * rpm * fmaxf(-1.0f, fminf(vLong * gearDir, 1.0f));                
		torque = (gasInput * engineTorque - (1.0f - gasInput) * engineBrake) * gearRatios[currentGear] * differentialRatio * clutch;
	}
	return torque;
}

void Car::ResolveForces()
{
	b2Body* b = body->body;
	float mass = b->GetMass();
	float wheelBaseLongitude = distFront + distRear;
	float weight = mass * GRAVITY_Z;

	// load per axle (weight transfer)
	float Nf = fmaxf(weight * distRear / wheelBaseLongitude - mass * longAccel * cgHeight / wheelBaseLongitude, 0.0f);
	float Nr = fmaxf(weight * distFront / wheelBaseLongitude + mass * longAccel * cgHeight / wheelBaseLongitude, 0.0f);

	// velocity of each axle in the car's axes (x forward, y right)
	b2Vec2 velFrontAxle = b->GetLocalVector(b->GetLinearVelocityFromLocalPoint(b2Vec2(distFront, 0)));
	b2Vec2 velRearAxle = b->GetLocalVector(b->GetLinearVelocityFromLocalPoint(b2Vec2(-distRear, 0)));
	float cosSteerAngle = cosf(steerAngle), sinSteerAngle = sinf(steerAngle);
	float vfLong = velFrontAxle.x * cosSteerAngle + velFrontAxle.y * sinSteerAngle;
	float vfLat = -velFrontAxle.x * sinSteerAngle + velFrontAxle.y * cosSteerAngle;

	// longitudinal: engine at the rear, brake force split between axles, limited by grip
	float velLongitudinal = velRearAxle.x;
	float signDirection = (fabsf(velLongitudinal) < 0.1f) ? 0.0f : (velLongitudinal > 0.0f ? 1.0f : -1.0f);
	float brake = brakeInput * fminf(brakeForce, mass * fabsf(velLongitudinal) / PHYSICS_DT);
	float maxGripForce = tireMu * Nf, maxGripForceRearAxle = tireMu * Nr;
	float alphaR = atan2f(velRearAxle.y, fmaxf(fabsf(velRearAxle.x), 1.0f));

	float driveForce = CalculateTorque() / (wheelDiameter * 0.5f);
	if (tractionControl && !handbrake)
		driveForce = LimitTraction(driveForce, alphaR, velRearAxle.y, mass * distFront / wheelBaseLongitude, maxGripForceRearAxle);

	float forceForwardFront = -signDirection * brake * brakeBias;
	float forceForwardRear = driveForce - signDirection * brake * (1.0f - brakeBias);

	if (handbrake) {
		float hb = fminf(brakeForce, mass * fabsf(velLongitudinal) / PHYSICS_DT);
		forceForwardRear -= signDirection * hb;
	}

	float maxLongFront = maxGripForce * longGripShare;
	float maxLongRear = maxGripForceRearAxle * longGripShare;
	forceForwardFront = fmaxf(-maxLongFront, fminf(forceForwardFront, maxLongFront));
	forceForwardRear = fmaxf(-maxLongRear, fminf(forceForwardRear, maxLongRear));

	// lateral: slip angle + friction circle
	float alphaF = atan2f(vfLat, fmaxf(fabsf(vfLong), 1.0f));
	float forceLateralFront = TireLateral(alphaF, vfLat, mass * distRear / wheelBaseLongitude, sqrtf(fmaxf(maxGripForce * maxGripForce - forceForwardFront * forceForwardFront, 0.0f)));
	float forceLateralRear = TireLateral(alphaR, velRearAxle.y, mass * distFront / wheelBaseLongitude, sqrtf(fmaxf(maxGripForceRearAxle * maxGripForceRearAxle - forceForwardRear * forceForwardRear, 0.0f)));
	drifting = fabsf(alphaR) > 0.50f;

	// apply at each axle (this is what makes the car turn)
	b2Vec2 fFront(forceForwardFront * cosSteerAngle - forceLateralFront * sinSteerAngle, forceForwardFront * sinSteerAngle + forceLateralFront * cosSteerAngle);
	b2Vec2 fRear(forceForwardRear, forceLateralRear);
	b->ApplyForce(b->GetWorldVector(fFront), b->GetWorldPoint(b2Vec2(distFront, 0)), true);
	b->ApplyForce(b->GetWorldVector(fRear), b->GetWorldPoint(b2Vec2(-distRear, 0)), true);

	// aerodynamic drag
	b2Vec2 v = b->GetLinearVelocity();
	b->ApplyForceToCenter(-dragCoeff * v.Length() * v, true);

	// for ApplyFriction (ModuleGame) and weight transfer
	resultantForce = forceForwardFront + forceForwardRear;
	float forwardAcceleration = (fFront.x + fRear.x - dragCoeff * v.Length() * velLongitudinal) / mass;
	longAccel = Lerp(longAccel, forwardAcceleration, PHYSICS_DT * 8.0f);
}

void Car::ApplySteering(float direction)
{
	float v = fabsf(b2Dot(body->body->GetLinearVelocity(), forwardDirection));
	float L = distFront + distRear;
	float limit = fminf(maxSteerAngle, 1.2f * L * tireMu * GRAVITY_Z / fmaxf(v * v, 1.0f));
	steerInput = Lerp(steerInput, (float)direction, PHYSICS_DT * 14.0f);
	steerAngle = steerInput * limit;
}

void Car::UpdateAutomatic(float dt, float gasPedal, float brakePedal)
{
	shiftTimer = fmaxf(0.0f, shiftTimer - dt);
	shiftCooldown = fmaxf(0.0f, shiftCooldown - dt);

	float vLong = b2Dot(body->body->GetLinearVelocity(), forwardDirection);
	bool nearlyStopped = fabsf(vLong) < 1.5f;

	if (fabsf(vLong) < 0.5f && shiftTimer <= 0.0f)
	{
		bool wantReverse = currentGear >= 1 && brakePedal > 0.5f && gasPedal < 0.1f;
		bool wantDrive = currentGear == 0 && gasPedal > 0.5f && brakePedal < 0.1f;
		if (wantReverse || wantDrive) pedalHold += dt;
		else pedalHold = 0.0f;

		if (pedalHold > 0.3f)
		{
			currentGear = wantReverse ? 0 : 2;
			shiftTimer = autoShiftTime;
			pedalHold = 0.0f;
			return;
		}
	}
	else pedalHold = 0.0f;

	// Reverse / drive uses the same buttons as manual shifting, only when almost stopped
	bool wantDown = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || (IsGamepadAvailable(PAD) && IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
	bool wantUp = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (IsGamepadAvailable(PAD) && IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
	if (nearlyStopped)
	{
		if (wantDown && currentGear >= 2) { currentGear = 0; shiftTimer = autoShiftTime; return; }
		if (wantUp && currentGear <= 1) { currentGear = 2; shiftTimer = autoShiftTime; return; }
	}

	if (currentGear < 2) return;
	if (shiftTimer > 0.0f || shiftCooldown > 0.0f) return;

	// engine speed the current gear would have, from the wheels
	float wheelRpmNow = fabsf(vLong) / (wheelDiameter * 0.5f) * 60.0f / (2.0f * PI);
	float engineRpm = wheelRpmNow * gearRatios[currentGear] * differentialRatio;

	// more throttle -> shift later up and earlier down (kickdown)
	float upRpm = 5800.0f + 900.0f * gasInput;
	float downRpm = 1800.0f + 2200.0f * gasInput;

	int newGear = currentGear;
	if (currentGear < 7 && engineRpm > upRpm)
	{
		float after = engineRpm * gearRatios[currentGear + 1] / gearRatios[currentGear];
		if (after > downRpm + 400.0f) newGear = currentGear + 1;
	}
	else if (currentGear > 2 && engineRpm < downRpm)
	{
		float after = engineRpm * gearRatios[currentGear - 1] / gearRatios[currentGear];
		if (after < upRpm - 400.0f) newGear = currentGear - 1;
	}

	if (newGear != currentGear)
	{
		currentGear = newGear;
		shiftTimer = autoShiftTime;
		shiftCooldown = autoShiftCooldown;
	}
}

void Car::ShiftGear()
{
	if (autoGearbox) return;
	if (clutch < 0.1f)
	{
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) currentGear++;
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) currentGear--;

		if (IsGamepadAvailable(PAD))
		{
			if (IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) currentGear--;
			if (IsGamepadButtonPressed(PAD, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) currentGear++;
		}

		if (currentGear < 0) currentGear = 0;
		if (currentGear > 7) currentGear = 7;
	}
}

float Car::EvaluateCurve(float rpm)
{
	double a = 0.00003125f; // lo empinada que esta la curva exponencial cuando RPM < 4000
	double h = 3944.93482f; // la assimptota vertical de la curva logaritmica cuando RPM > 4000
	double b = 8.034456f; // la base del logaritmo
	double c = 260.0f; // el compression factor

	if (rpm > redLine) return 0;

	if (rpm <= 4000.0f)
	{
		return rpm * rpm * a;
	}
	else
	{
		float x = rpm - h;
		return logf(x) / logf(b) * c;
	}
}

// Traction control: the rear tyres share their grip between pushing and cornering (friction circle).
// The engine only gets the grip the corner does not need, so the rear does not let go when you accelerate while turning
float Car::LimitTraction(float drive, float alphaR, float vLatRear, float rearAxleMass, float maxRear)
{
	float latNeeded = fabsf(TireLateral(alphaR, vLatRear, rearAxleMass, maxRear));
	float available = sqrtf(fmaxf(maxRear * maxRear - latNeeded * latNeeded, 0.0f));

	// rear already past the tyre peak: cut power harder so it grips again
	float slip = fabsf(alphaR);
	if (slip > tcsSlip) available *= fmaxf(0.0f, 1.0f - (slip - tcsSlip) / tcsSlip);

	available = fmaxf(available, tcsMinShare * maxRear); // always some power to get out of the corner
	return fmaxf(-available, fminf(drive, available));
}

float Car::TireLateral(float alpha, float vLat, float axleMass, float maxF)
{
	float f = maxF * sinf(1.5f * atanf(10.0f * alpha));          // pico a ~10 grados, cae al ~70% al deslizar
	float stable = 0.5f * axleMass * fabsf(vLat) / PHYSICS_DT;   // evita oscilar a baja velocidad
	return -fmaxf(-stable, fminf(f, stable));
}

