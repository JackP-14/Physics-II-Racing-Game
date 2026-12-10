#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "car.h"

#include <algorithm>

#define CAR_SCALE 0.15f
float Lerp(float a, float b, float t)
{
	return a + t * (b - a);
}


inline float Module(b2Vec2 vector)
{
	float x = vector.x * vector.x;
	float y = vector.y * vector.y;
	float z = x + y;
	return sqrt(z);
}


Car::Car(ModulePhysics* physics, int _x, int _y)
	: PhysicEntity(physics->CreateRectangle(_x, _y, METERS_TO_PIXELS(2* CAR_SCALE), METERS_TO_PIXELS(1* CAR_SCALE)))
{
	b2MassData md;
	md.mass = mass;                         
	md.center = b2Vec2(0.0f, 0.0f);
	md.I = mass * distFront * distRear;
	body->body->SetMassData(&md);
}

void Car::Update()
{
	angle = body->body->GetAngle();
	forwardDirection = b2Vec2(cosf(angle), sinf(angle));

	if (IsKeyDown(KEY_SPACE)) clutch = 0;
	else clutch = Lerp(clutch, 1, GetFrameTime() * 4);
	ShiftGear();

	int steer = 0;
	if (IsKeyDown(KEY_A)) steer -= 1;
	if (IsKeyDown(KEY_D)) steer += 1;
	ApplySteering(steer);

	float throttleTarget = IsKeyDown(KEY_W) ? 1.0f : 0.0f;
	gasInput = Lerp(gasInput, throttleTarget, GetFrameTime() * 5.0f);
	braking = IsKeyDown(KEY_S);
	ResolveForces();

	

	TraceLog(LOG_INFO, "FORCE: %f", resultantForce);
	TraceLog(LOG_INFO, "KM/H: %f", body->body->GetLinearVelocity().Length() * 3.6f);
	TraceLog(LOG_INFO, "RPM: %f", rpm);
	TraceLog(LOG_INFO, "GEAR: %d", currentGear - 1);
	TraceLog(LOG_INFO, "Clutch: %f", clutch);
	TraceLog(LOG_INFO, "Throttle: %f", gasInput);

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
	float dt = GetFrameTime();

	if (clutch < 0.1f)
	{
		rpm = Lerp(rpm, fmaxf(idleRpm, redLine * gasInput) + GetRandomValue(-50, 50), dt);
	}
	else
	{
		float vLong = b2Dot(body->body->GetLinearVelocity(), forwardDirection);
		wheelRpm = fabsf(vLong) / (wheelDiameter * 0.5f) * 60.0f / (2.0f * PI);
		float engineFromWheels = wheelRpm * gearRatios[currentGear] * differentialRatio;
		rpm = Lerp(rpm, fmaxf(idleRpm - 100, engineFromWheels), dt * 3);

		float engineTorque = EvaluateCurve(rpm) / 1000.0f * motorPower * 5252.0f / rpm * 1.3558f; 
		float engineBrake = 0.01f * rpm * fmaxf(-1.0f, fminf(vLong, 1.0f));                 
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
	float brake = braking ? fminf(brakeForce, mass * fabsf(velLongitudinal) / PHYSICS_DT) : 0.0f;
	
	float maxGripForce = tireMu * Nf, maxGripForceRearAxle = tireMu * 1.03f * Nr;
	float forceForwardFront = -signDirection * brake * brakeBias;
	float driveForce = CalculateTorque() / (wheelDiameter * 0.5f);
	float driveCap = tractionLimit * maxGripForceRearAxle;
	driveForce = fmaxf(-driveCap, fminf(driveForce, driveCap));

	float forceForwardRear = driveForce - signDirection * brake * (1.0f - brakeBias);
	forceForwardFront = fmaxf(-maxGripForce, fminf(forceForwardFront, maxGripForce));
	forceForwardRear = fmaxf(-maxGripForceRearAxle, fminf(forceForwardRear, maxGripForceRearAxle));

	// lateral: slip angle + friction circle
	float alphaF = atan2f(vfLat, fmaxf(fabsf(vfLong), 1.0f));
	float alphaR = atan2f(velRearAxle.y, fmaxf(fabsf(velRearAxle.x), 1.0f));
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
	longAccel = Lerp(longAccel, forwardAcceleration, GetFrameTime() * 8.0f);

	TraceLog(LOG_INFO, "rear drive/grip: %f", fabsf(forceForwardRear) / maxGripForceRearAxle); //shows how much of the grip force is spent on forward acceleration
}

void Car::ApplySteering(int direction)
{
	float v = fabsf(b2Dot(body->body->GetLinearVelocity(), forwardDirection));
	float L = distFront + distRear;
	float limit = fminf(maxSteerAngle, 2.5f * L * tireMu * GRAVITY_Z / fmaxf(v * v, 1.0f));
	steerInput = Lerp(steerInput, (float)direction, GetFrameTime() * 10.0f);
	steerAngle = steerInput * limit;
}

void Car::ShiftGear()
{
	if (clutch < 0.1f)
	{
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) currentGear++;
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) currentGear--;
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

float Car::TireLateral(float alpha, float vLat, float axleMass, float maxF)
{
	float f = maxF * sinf(1.2f * atanf(10.0f * alpha));          // pico a ~10°, cae al ~70% al deslizar
	float stable = 0.5f * axleMass * fabsf(vLat) / PHYSICS_DT;   // evita oscilar a baja velocidad
	return -fmaxf(-stable, fminf(f, stable));
}

