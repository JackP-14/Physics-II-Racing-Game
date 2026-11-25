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
	TraceLog(LOG_INFO, "GEAR: %d", currentGear);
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
	float m = b->GetMass();
	float L = distFront + distRear;
	float W = m * GRAVITY_Z;

	// carga por eje (transferencia de peso)
	float Nf = fmaxf(W * distRear / L - m * longAccel * cgHeight / L, 0.0f);
	float Nr = fmaxf(W * distFront / L + m * longAccel * cgHeight / L, 0.0f);

	// velocidad de cada eje en ejes del coche (x delante, y derecha)
	b2Vec2 vF = b->GetLocalVector(b->GetLinearVelocityFromLocalPoint(b2Vec2(distFront, 0)));
	b2Vec2 vR = b->GetLocalVector(b->GetLinearVelocityFromLocalPoint(b2Vec2(-distRear, 0)));
	float cs = cosf(steerAngle), sn = sinf(steerAngle);
	float vfLong = vF.x * cs + vF.y * sn;   // en ejes de la rueda delantera
	float vfLat = -vF.x * sn + vF.y * cs;

	// longitudinal: motor atrás, freno repartido, limitado por agarre
	float vLong = vR.x;
	float sgn = (fabsf(vLong) < 0.1f) ? 0.0f : (vLong > 0.0f ? 1.0f : -1.0f);
	float brake = braking ? fminf(brakeForce, m * fabsf(vLong) / PHYSICS_DT) : 0.0f;
	float FxF = -sgn * brake * brakeBias;
	float FxR = CalculateTorque() / (wheelDiameter * 0.5f) - sgn * brake * (1.0f - brakeBias);
	float limF = tireMu * Nf, limR = tireMu * Nr;
	FxF = fmaxf(-limF, fminf(FxF, limF));
	FxR = fmaxf(-limR, fminf(FxR, limR));

	// lateral: ángulo de deslizamiento + círculo de fricción
	float alphaF = atan2f(vfLat, fmaxf(fabsf(vfLong), 1.0f));
	float alphaR = atan2f(vR.y, fmaxf(fabsf(vR.x), 1.0f));
	float FyF = TireLateral(alphaF, vfLat, m * distRear / L, sqrtf(fmaxf(limF * limF - FxF * FxF, 0.0f)));
	float FyR = TireLateral(alphaR, vR.y, m * distFront / L, sqrtf(fmaxf(limR * limR - FxR * FxR, 0.0f)));
	drifting = fabsf(alphaR) > 0.17f;

	// aplicar en cada eje (esto genera el giro)
	b2Vec2 fFront(FxF * cs - FyF * sn, FxF * sn + FyF * cs);
	b2Vec2 fRear(FxR, FyR);
	b->ApplyForce(b->GetWorldVector(fFront), b->GetWorldPoint(b2Vec2(distFront, 0)), true);
	b->ApplyForce(b->GetWorldVector(fRear), b->GetWorldPoint(b2Vec2(-distRear, 0)), true);

	// drag aerodinámico
	b2Vec2 v = b->GetLinearVelocity();
	b->ApplyForceToCenter(-dragCoeff * v.Length() * v, true);

	// para ApplyFriction (ModuleGame) y la transferencia de peso
	resultantForce = FxF + FxR;
	float ax = (fFront.x + fRear.x - dragCoeff * v.Length() * vLong) / m;
	longAccel = Lerp(longAccel, ax, GetFrameTime() * 8.0f);
}

void Car::ApplySteering(int direction)
{
	float v = fabsf(b2Dot(body->body->GetLinearVelocity(), forwardDirection));
	float L = distFront + distRear;
	float limit = fminf(maxSteerAngle, 1.2f * L * tireMu * GRAVITY_Z / fmaxf(v * v, 1.0f));
	steerInput = Lerp(steerInput, (float)direction, GetFrameTime() * 6.0f);
	steerAngle = steerInput * limit;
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

float Car::TireLateral(float alpha, float vLat, float axleMass, float maxF)
{
	float f = maxF * sinf(1.5f * atanf(10.0f * alpha));          // pico a ~10°, cae al ~70% al deslizar
	float stable = 0.5f * axleMass * fabsf(vLat) / PHYSICS_DT;   // evita oscilar a baja velocidad
	return -fmaxf(-stable, fminf(f, stable));
}

