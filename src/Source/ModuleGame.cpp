#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"

#include <algorithm>

inline float Lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

inline float Module(b2Vec2 vector)
{
	float x = vector.x * vector.x;
	float y = vector.y * vector.y;
	float z = x + y;
	return sqrt(z);
}

// PhysicEntity ----------------------------------------
PhysicEntity::PhysicEntity(PhysBody* _body)
	: body(_body)
{
}

// ModuleGame ------------------------------------------
ModuleGame::ModuleGame(Application* app, bool start_enabled) : Module(app, start_enabled)
{
	ray_on = false;
	ray.x = ray.y = 0;
	car = NULL;
}

ModuleGame::~ModuleGame()
{}

// Load assets
bool ModuleGame::Start()
{
	LOG("Loading Intro assets");
	bool ret = true;
	player_centered_camera = true;
	App->renderer->camera.x = App->renderer->camera.y = 0;

	background = new Background(App->renderer);
	if (!background->Start()) LOG("Could not load background");
	//bonus_fx = App->audio->LoadFx("Assets/bonus.wav");

	//// Sensor at the bottom of the screen
	//sensor = App->physics->CreateRectangleSensor(SCREEN_WIDTH / 2, SCREEN_HEIGHT, SCREEN_WIDTH / 2, 25);
	//sensor->listener = this;

	car = new Car(App->physics, METERS_TO_PIXELS(4), METERS_TO_PIXELS(5));
	car->body->body->GetFixtureList()->SetDensity(750.0f); // masa del coche
	car->body->body->ResetMassData();
	
	car->carStaticFriction = App->physics->static_friction;
	car->carDynamicFriction = App->physics->dynamic_friction;

	cars.push_back(car);

	return ret;
}

// Unload assets
bool ModuleGame::CleanUp()
{
	LOG("Unloading Intro scene");

	DestroyAllEntities();

	if (car != NULL)
	{
		App->physics->DestroyBody(car->body);
		delete car;
		car = NULL;
	}
	cars.clear();

	return true;
}

void ModuleGame::UpdateCamera() {
	int x, y;
	car->body->GetPosition(x, y);
	App->renderer->camera.x = SCREEN_WIDTH/2 - x;
	App->renderer->camera.y = SCREEN_HEIGHT/2 - y;
}

// Update: draw background
update_status ModuleGame::Update()
{
	// Destroy the bodies that touched the sensor
	for (PhysBody* body : bodies_to_destroy)
	{
		for (PhysicEntity* entity : entities)
		{
			if (entity->body == body)
			{
				DestroyEntity(entity);
				break;
			}
		}
	}
	bodies_to_destroy.clear();

	// Top view balls ------------------------------------------------------

	// TODO 1: Every second, create a ball at the left of the screen, at a random height
	// Destroy it after 10 seconds

	for (Car* c : cars)
	{
		b2Vec2 drive(c->GetForwardDirection().x * c->GetResultantForce(),
			c->GetForwardDirection().y * c->GetResultantForce());
		App->physics->ApplyFriction(c->body, drive);
	}


	// TODO 3: Random mass for each ball, from 1 kg to 100 kg. Heavier balls are bigger


	// TODO 4: Friction against the floor: static and dynamic
	// Implement it in ModulePhysics::ApplyFriction()

	// TODO 5: S increases the static friction coefficient. Past 1.0, back to 0


	// TODO 6: D increases the dynamic friction coefficient. Past 1.0, back to 0


	if (IsKeyPressed(KEY_SPACE))
	{
		ray_on = !ray_on;
		ray.x = GetMouseX();
		ray.y = GetMouseY();
	}

	if (IsKeyPressed(KEY_BACKSPACE))
	{
		DestroyAllEntities();
	}

	if (IsKeyPressed(KEY_P))
	{
		player_centered_camera = !player_centered_camera;
	}
	if (player_centered_camera) {
		UpdateCamera();
	}
	// Prepare for raycast ------------------------------------------------------

	vec2i mouse;
	mouse.x = GetMouseX();
	mouse.y = GetMouseY();
	int ray_hit = ray.DistanceTo(mouse);

	vec2f normal(0.0f, 0.0f);

	// All draw functions ------------------------------------------------------
	
	if (background != NULL) background->Draw();
	
	if (car != NULL)
		car->Update();

	for (PhysicEntity* entity : entities)
	{
		entity->Update();

		// Keep the closest hit
		if (ray_on)
		{
			vec2f hit_normal(0.0f, 0.0f);
			int hit = entity->body->RayCast(ray.x, ray.y, mouse.x, mouse.y, hit_normal.x, hit_normal.y);
			if (hit >= 0 && hit < ray_hit)
			{
				ray_hit = hit;
				normal = hit_normal;
			}
		}
	}

	// TODO 5 and 6: Show both coefficients at the bottom of the screen


	// ray -----------------
	if (ray_on == true)
	{
		vec2f destination((float)(mouse.x - ray.x), (float)(mouse.y - ray.y));
		destination.Normalize();
		destination *= (float)ray_hit;

		DrawLine(ray.x, ray.y, (int)(ray.x + destination.x), (int)(ray.y + destination.y), RED);

		if (normal.x != 0.0f || normal.y != 0.0f)
		{
			DrawLine((int)(ray.x + destination.x), (int)(ray.y + destination.y), (int)(ray.x + destination.x + normal.x * 25.0f), (int)(ray.y + destination.y + normal.y * 25.0f), Color{ 100, 255, 100, 255 });
		}
	}

	return UPDATE_CONTINUE;
}

// Circles play bonus_fx when they collide
void ModuleGame::OnCollision(PhysBody* bodyA, PhysBody* bodyB)
{
	// Bodies that touch the sensor are destroyed
	if (car != NULL && bodyA == car->body)
	{
		// Never destroy bodies inside a collision callback: the world is locked
		// Keep them in a list and destroy them in Update()
		if (bodyB != NULL && std::find(bodies_to_destroy.begin(), bodies_to_destroy.end(), bodyB) == bodies_to_destroy.end())
			bodies_to_destroy.push_back(bodyB);
		return;
	}

	if (car != NULL && bodyB == car->body)
		return;

	App->audio->PlayFx(bonus_fx);
}

void ModuleGame::DestroyEntity(PhysicEntity* entity)
{
	entities.erase(std::find(entities.begin(), entities.end(), entity));
	App->physics->DestroyBody(entity->body);
	delete entity;
}

void ModuleGame::DestroyAllEntities()
{
	for (PhysicEntity* entity : entities)
	{
		App->physics->DestroyBody(entity->body);
		delete entity;
	}
	entities.clear();

	bodies_to_destroy.clear();
}


bool Background::Start() {
	texture = LoadTexture("Assets/background.png");
	position = { 0.0f,0.0f };
	return true;
}
bool Background::Draw() {
	renderer->Draw(texture, (int)position.x, (int)position.y, NULL, 0, 0, 0, 5.0f);
	return true;
}
bool Background::CleanUp() {
	UnloadTexture(texture);
	return true;
}
	//Texture2D texture;
	//Vector2 position;


Car::Car(ModulePhysics* physics, int _x, int _y)
	: PhysicEntity(physics->CreateRectangle(_x, _y, METERS_TO_PIXELS(2), METERS_TO_PIXELS(1)))
{
}

void Car::Update()
{
	angle = body->body->GetAngle();
	forwardDirection = b2Vec2(cosf(angle), sinf(angle));

	if (IsKeyDown(KEY_SPACE)) clutch = 0;
	else clutch = Lerp(clutch, 1, GetFrameTime());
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






	


