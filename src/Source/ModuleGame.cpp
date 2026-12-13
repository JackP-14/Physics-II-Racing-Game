#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "Background.h"



using namespace std;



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

	background = new Background(App->renderer, App->physics);
	if (!background->Start()) LOG("Could not load background");

	//bonus_fx = App->audio->LoadFx("Assets/bonus.wav");

	car = new Car(App->physics, CAR_SPAWN_X_M, CAR_SPAWN_Y_M);

	// Finish line (METERS). Provisional position: a thin vertical strip 6 m ahead of the spawn.
	// half_width 0.25 m (thickness), half_height 4 m (width of the line across the track)
	finishLine = App->physics->CreateRectangleSensorMeters(10.0f, 5.0f, 0.25f, 4.0f);
	finishLine->listener = this;

	cars.push_back(car);

	StartRace();

	return ret;
}

// Race timer ------------------------------------------

// (Re)starts the race: car back to the spawn, stopped, and the timer from 0
void ModuleGame::StartRace()
{
	if (car != NULL)
	{
		b2Body* b = car->body->body;
		b->SetTransform(b2Vec2(CAR_SPAWN_X_M, CAR_SPAWN_Y_M), 0.0f);
		b->SetLinearVelocity(b2Vec2_zero);
		b->SetAngularVelocity(0.0f);
	}

	raceState = RaceState::RACING;
	finishTime = 0.0f;
	raceTimer.Start();
}

// Ends the race with the given time: win if it is within the limit
void ModuleGame::FinishRace(float time)
{
	finishTime = time;
	raceState = (time <= RACE_TIME_LIMIT) ? RaceState::WON : RaceState::LOST;
	TraceLog(LOG_INFO, "RACE OVER: %s in %.2f s (limit %.2f s)",
		raceState == RaceState::WON ? "WIN" : "LOSE", finishTime, RACE_TIME_LIMIT);
}

// Timer while racing, result when the race is over. Screen space (not affected by the camera)
void ModuleGame::DrawRaceHUD() const
{
	const char* timeText = (raceState == RaceState::RACING)
		? TextFormat("TIME %.2f / %.2f", (float)raceTimer.ReadSec(), RACE_TIME_LIMIT)
		: TextFormat("TIME %.2f / %.2f", finishTime, RACE_TIME_LIMIT);
	int fontSize = 30;
	DrawText(timeText, SCREEN_WIDTH / 2 - MeasureText(timeText, fontSize) / 2, 10, fontSize, BLACK);

	if (raceState == RaceState::RACING) return;

	const char* resultText = (raceState == RaceState::WON) ? "YOU WIN!" : "TIME OUT";
	Color resultColor = (raceState == RaceState::WON) ? GREEN : RED;
	int bigSize = 80;
	DrawText(resultText, SCREEN_WIDTH / 2 - MeasureText(resultText, bigSize) / 2, SCREEN_HEIGHT / 2 - bigSize, bigSize, resultColor);

	const char* restartText = "Press R to restart";
	DrawText(restartText, SCREEN_WIDTH / 2 - MeasureText(restartText, fontSize) / 2, SCREEN_HEIGHT / 2 + 10, fontSize, BLACK);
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

	if (finishLine != nullptr)
	{
		App->physics->DestroyBody(finishLine);
		finishLine = nullptr;
	}

	background->CleanUp();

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

	if (car != NULL)
		car->Update();

	// Race timer: out of time before reaching the finish line -> lose
	if (raceState == RaceState::RACING && raceTimer.ReadSec() > RACE_TIME_LIMIT)
		FinishRace((float)raceTimer.ReadSec());

	if (IsKeyPressed(KEY_R))
		StartRace();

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

	//MAP EDITOR UPDATE

	background->UpdateScale();
	background->UpdateEditor();



	// Prepare for raycast ------------------------------------------------------

	vec2i mouse;
	mouse.x = GetMouseX();
	mouse.y = GetMouseY();
	int ray_hit = ray.DistanceTo(mouse);

	vec2f normal(0.0f, 0.0f);

	// All draw functions ------------------------------------------------------
	
	if (background != NULL) background->Draw();
	
	background->DrawEditor();
	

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

// PostUpdate: runs after the physics debug draw, so the HUD stays on top
update_status ModuleGame::PostUpdate()
{
	DrawRaceHUD();
	return UPDATE_CONTINUE;
}

// Called by ModulePhysics::BeginContact for bodies whose listener is this module.
// bodyA is always the body that has this module as listener, bodyB is the other one.
// Never destroy or create bodies here: the world is locked during the callback.
void ModuleGame::OnCollision(PhysBody* bodyA, PhysBody* bodyB)
{
	if (car == NULL || bodyA == NULL || bodyB == NULL)
		return;

	// Only contacts between the car and something else matter
	PhysBody* other = NULL;
	if (bodyA == car->body) other = bodyB;
	else if (bodyB == car->body) other = bodyA;
	else return;

	if (other == finishLine && raceState == RaceState::RACING)
	{
		float time = (float)raceTimer.ReadSec();

		// Touching the line right after the start does not count
		if (time < RACE_MIN_FINISH_TIME)
		{
			TraceLog(LOG_INFO, "FINISH LINE touched too early (%.2f s), ignored", time);
			return;
		}

		FinishRace(time);
	}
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




