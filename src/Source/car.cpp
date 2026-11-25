#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "car.h"

#include <algorithm>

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
	: PhysicEntity(physics->CreateRectangle(_x, _y, METERS_TO_PIXELS(2), METERS_TO_PIXELS(1)))
{
}

void Car::Update()
{
	angle = body->body->GetAngle();
	forwardDirection = b2Vec2(cosf(angle), sinf(angle));

	if (IsKeyDown(KEY_SPACE)) clutch = Lerp(clutch, 0, GetFrameTime() * 4);
	else clutch = Lerp(clutch, 1, GetFrameTime() * 4);
	ShiftGear();

	ResolveLateralForce();

	int steer = 0;
	if (IsKeyDown(KEY_A)) steer -= 1;
	if (IsKeyDown(KEY_D)) steer += 1;
	ApplySteering(steer);

	float throttleTarget = IsKeyDown(KEY_W) ? 1.0f : 0.0f;
	throttle = Lerp(throttle, throttleTarget, GetFrameTime() * 5.0f);
	UpdateRpm();
	ResolveForces();

	if (IsKeyDown(KEY_S))
	{
		Brake();
	}

	TraceLog(LOG_INFO, "FORCE: %f", CalculateForce());
	TraceLog(LOG_INFO, "RPM: %f", rpm);
	TraceLog(LOG_INFO, "GEAR: %d", currentGear);
	TraceLog(LOG_INFO, "Clutch: %f", clutch);

}

b2Vec2 Car::GetForwardDirection()
{
	return forwardDirection;
}

float Car::GetResultantForce()
{
	return resultantForce;
}

float Car::CalculateForce()
{
	if (clutch < 0.1f) return 0.0f;

	float wheelRadius = wheelDiameter / 2.0f;
	float ratio = gears[currentGear].first * gears[currentGear].second;

	float torque = (EvaluateCurve(rpm) / 1000.0f * motorPower * 5252.0f / rpm) * ratio * clutch * 1.3558f;
	return torque / wheelRadius;
}

void Car::ResolveForces()
{
	b2Body* b = body->body;

	resultantForce = CalculateForce() * 2; // calculate force es de cada rueda

	// CHANGE FORCE WITH THE CALCULATIONS
	b->ApplyForce(b2Vec2(forwardDirection.x * resultantForce, forwardDirection.y * resultantForce), b->GetWorldCenter(), true);

	TraceLog(LOG_INFO, "VEL: %f", b->GetLinearVelocityFromLocalPoint(ogOfCoor));
}

void Car::ApplySteering(int direction)
{
	b2Body* b = body->body;
	b2Vec2 vel = b->GetLinearVelocity();
	float speed = Module(vel);

	if (speed >= 0.13f) // if the car doesnt go faster than this, it wont turn
	{
		float speedFactor = fminf(speed / maxSteerSpeed, 1.0f);
		float target = direction * turnSpeed * speedFactor;
		float diff = target - b->GetAngularVelocity();
		diff *= fminf(1.0f, 10.0f * GetFrameTime());
		b->ApplyAngularImpulse(b->GetInertia() * diff, true);
	}
}

void Car::ResolveLateralForce()
{
	b2Body* b = body->body;

	b2Vec2 right = b->GetWorldVector(b2Vec2(0, 1));
	float lateralSpeed = b2Dot(right, b->GetLinearVelocity());

	float N = b->GetMass() * GRAVITY_Z;
	float muS = carStaticFriction;
	float muK = carDynamicFriction;

	float needed = b->GetMass() * fabsf(lateralSpeed);
	float maxGrip = muS * N * PHYSICS_DT;

	float impulse;
	if (needed <= maxGrip)
	{
		impulse = needed;
		drifting = false;
	}
	else
	{
		impulse = fminf(needed, muK * N * PHYSICS_DT);
		drifting = true;
	}

	float sign = (lateralSpeed > 0.0f) ? -1.0f : 1.0f;
	b->ApplyLinearImpulseToCenter(b2Vec2(sign * impulse * right.x, sign * impulse * right.y), true);
}

void Car::Brake()
{
	b2Body* b = body->body;
	float forwardSpeed = b2Dot(b->GetLinearVelocity(), forwardDirection);

	if (fabsf(forwardSpeed) > 0.1f)
	{
		b->ApplyForce(b2Vec2(-forwardDirection.x * brakeForce, -forwardDirection.y * brakeForce), b->GetWorldCenter(), true);
	}
}

void Car::ShiftGear()
{
	if (clutch < 0.1f)
	{
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) currentGear++;
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) currentGear--;
		if (currentGear < 0) currentGear = 0;
		if (currentGear > 6) currentGear = 6;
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

void Car::UpdateRpm()
{
	float wheelRadius = wheelDiameter / 2.0f;
	float dt = GetFrameTime();

	float speed = fabsf(b2Dot(body->body->GetLinearVelocity(), forwardDirection));
	wheelRpm = speed / wheelRadius * 60.0f / (2.0f * PI);

	if (clutch < 0.1f)
	{
		float jitter = (throttle < 0.05f) ? GetRandomValue(-50, 50) : 0.0f;
		float target = idleRpm + jitter + throttle * (redLine - idleRpm);
		rpm = Lerp(rpm, target, dt * 2.0f);
	}
	else
	{
		float engineRpm = idleRpm + throttle * (redLine - idleRpm);
		rpm = Lerp(rpm, engineRpm, dt * 3.0f);
	}
}