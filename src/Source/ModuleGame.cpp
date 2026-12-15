#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModuleAudio.h"
#include "ModulePhysics.h"
#include "Background.h"

#include <fstream>
#include <iomanip>

using namespace std;



// PhysicEntity ----------------------------------------
PhysicEntity::PhysicEntity(PhysBody* _body)
	: body(_body)
{
}

// ModuleGame ------------------------------------------
ModuleGame::ModuleGame(Application* app, bool start_enabled) : Module(app, start_enabled)
{
	car = NULL;
}

ModuleGame::~ModuleGame()
{
}

void ModuleGame::ChangeScene(SceneID next)
{
	CleanUp();
	currentScene = next;
	Start();
}

// Load assets
bool ModuleGame::Start()
{
	if (currentScene == SceneID::MAIN_MENU)
	{
		LOG("Loading Main Menu");// empty black canvas
		LoadMainMenuCanvas();
		return true;
	}

	if (currentScene == SceneID::LEVEL1)
	{
		LOG("Loading Intro assets");
		bool ret = true;
		player_centered_camera = true;
		App->renderer->camera.x = App->renderer->camera.y = 0;

		background = new Background(App->renderer, App->physics);
		if (!background->Start()) LOG("Could not load background");

		LoadSounds();
		App->audio->PlayMusic("Assets/Audio/Music/race_theme.mp3");

		car = new Car(App->physics, CAR_SPAWN_X_M, CAR_SPAWN_Y_M);
		carTexture = LoadTexture("Assets/slopRedLambo.png");
		speedOMeter = LoadTexture("Assets/speedOMeter.png");

		// Finish line and checkpoints: static sensors (METERS), positions in ModuleGame.h
		finishLine = App->physics->CreateRectangleSensorMeters(FINISH_X_M, FINISH_Y_M, FINISH_HALF_W_M, FINISH_HALF_H_M, FINISH_ANGLE_RAD);
		finishLine->listener = this;

		for (const CheckpointDef& def : CHECKPOINT_DEFS)
		{
			PhysBody* checkpoint = App->physics->CreateRectangleSensorMeters(def.x, def.y, def.half_w, def.half_h, def.angle);
			checkpoint->listener = this;
			checkpoints.push_back(checkpoint);
		}

		cars.push_back(car);

		LoadBestTime();
		StartRace();

		return ret;
	}

	return true;
}

// Race timer ------------------------------------------

// (Re)starts the race: car back to the spawn (stopped, neutral, idle) and the 3-2-1-GO countdown.
// The race timer starts from 0 when the countdown ends
void ModuleGame::StartRace()
{
	if (car != NULL)
	{
		car->Reset(CAR_SPAWN_X_M, CAR_SPAWN_Y_M, CAR_SPAWN_ANGLE_RAD);
		last_gear = car->GetGear();
	}

	raceState = RaceState::COUNTDOWN;
	finishTime = 0.0f;
	newBestTime = false;
	checkpointsPassed = 0;
	countdownTimer.Start();
	raceTimer.Start();

	// sounds start clean: nothing remembered from the last race
	was_braking = was_handbrake = false;
	last_velocity = b2Vec2(0.0f, 0.0f);
	impact_cooldown = 0.0f;
	App->audio->StopLoops();
	App->audio->SetMusicLevel(0.3f);
	App->audio->PlayFx(countdown_fx, 0, 0.8f);
}

// Ends the race with the given time: win if it is within the limit
void ModuleGame::FinishRace(float time)
{
	finishTime = time;
	raceState = (time <= RACE_TIME_LIMIT) ? RaceState::WON : RaceState::LOST;

	App->audio->PlayFx(raceState == RaceState::WON ? win_fx : lose_fx, 0, 0.9f);
	App->audio->SetMusicLevel(0.12f); // music goes down so the result is heard
	TraceLog(LOG_INFO, "RACE OVER: %s in %.2f s (limit %.2f s)",
		raceState == RaceState::WON ? "WIN" : "LOSE", finishTime, RACE_TIME_LIMIT);
}

// Best lap time ----------------------------------------

// Reads the best lap from BEST_TIME_FILEPATH (one number, seconds). No file or bad data = no best time yet
void ModuleGame::LoadBestTime()
{
	bestTime = -1.0f;
	ifstream file(BEST_TIME_FILEPATH);
	float t;
	if (file >> t && t > 0.0f) bestTime = t;
	TraceLog(LOG_INFO, "BEST TIME: %s", bestTime > 0.0f ? TextFormat("%.2f s", bestTime) : "none yet");
}

void ModuleGame::SaveBestTime() const
{
	ofstream file(BEST_TIME_FILEPATH, ios::trunc);
	if (!file.is_open())
	{
		TraceLog(LOG_WARNING, "BEST TIME: could not write %s", BEST_TIME_FILEPATH);
		return;
	}
	file << fixed << setprecision(3) << bestTime << "\n";
}

void ModuleGame::RegisterLapTime(float time)
{
	if (bestTime > 0.0f && time >= bestTime) return;

	bestTime = time;
	newBestTime = true;
	SaveBestTime();
	TraceLog(LOG_INFO, "NEW BEST TIME: %.2f s", bestTime);
}

// Timer while racing, result when the race is over. Screen space (not affected by the camera)
void ModuleGame::DrawRaceHUD() const
{
	float shownTime = 0.0f;
	if (raceState == RaceState::RACING) shownTime = (float)raceTimer.ReadSec();
	else if (raceState != RaceState::COUNTDOWN) shownTime = finishTime;
	const char* timeText = TextFormat("TIME %.2f / %.2f", shownTime, RACE_TIME_LIMIT);
	int fontSize = 30;
	bool lastSeconds = raceState == RaceState::RACING && RACE_TIME_LIMIT - shownTime <= LAST_SECONDS_WARNING;
	DrawText(timeText, SCREEN_WIDTH / 2 - MeasureText(timeText, fontSize) / 2, 10, fontSize, lastSeconds ? RED : WHITE);

	const char* cpText = TextFormat("CHECKPOINTS %d / %d", checkpointsPassed, (int)checkpoints.size());
	int smallSize = 20;
	DrawText(cpText, SCREEN_WIDTH / 2 - MeasureText(cpText, smallSize) / 2, 10 + fontSize + 5, smallSize, WHITE);

	// Best lap: small, top left corner, under the FPS counter (DrawFPS(10, 10) in ModuleRender, 20 px tall).
	// Gold for the race that just set it
	const int bestY = 40;
	const char* bestText = (bestTime > 0.0f) ? TextFormat("BEST %.2f", bestTime) : "BEST --.--";
	DrawText(bestText, 10, bestY, smallSize, newBestTime ? GOLD : WHITE);
	if (newBestTime) DrawText("NEW BEST!", 10, bestY + smallSize + 4, smallSize, GOLD);

	DrawTextureEx(speedOMeter, { GetScreenWidth() / 2.0f - speedOMeter.width * 0.125f, GetScreenHeight() - speedOMeter.height * 0.25f - 20 }, 0, 0.25f, WHITE);

	Color rpmColor;
	float rpm = car->GetRpm();
	if (rpm < 7000) rpmColor = WHITE;
	else rpmColor = RED;

	DrawText(TextFormat("%.0f", rpm), GetScreenWidth() / 2 + 71 - MeasureText(TextFormat("%.0f", car->GetRpm()), 30) / 2 + 3, GetScreenHeight() - 103, 30, rpmColor);
	DrawText(TextFormat("%d", (int)car->GetSpeedKmh()), GetScreenWidth() / 2 - 78 - MeasureText(TextFormat("%d", (int)car->GetSpeedKmh()), 30) / 2 + 3, GetScreenHeight() - 103, 30, WHITE);

	int g = car->GetCurrentGear() - 1;
	const char* gear = (g == 0) ? "N" : (g < 0) ? "R" : TextFormat("%d", g);
	DrawText(gear, GetScreenWidth() / 2 - MeasureText(gear, 30) / 2, GetScreenHeight() - 103, 30, WHITE);

	// 3-2-1 during the countdown, GO! for the first second of the race
	const char* countText = NULL;
	if (raceState == RaceState::COUNTDOWN)
		countText = TextFormat("%d", (int)ceilf(COUNTDOWN_TIME - (float)countdownTimer.ReadSec()));
	else if (raceState == RaceState::RACING && raceTimer.ReadSec() < 1.0)
		countText = "GO!";
	if (countText != NULL)
	{
		int countSize = 120;
		DrawText(countText, SCREEN_WIDTH / 2 - MeasureText(countText, countSize) / 2, SCREEN_HEIGHT / 2 - countSize, countSize, ORANGE);
	}

	if (raceState == RaceState::RACING || raceState == RaceState::COUNTDOWN) return;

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
	if (currentScene == SceneID::MAIN_MENU)
	{
		LOG("Unloading Main Menu");
		App->renderer->SetBackgroundColor(RAYWHITE); // default color the level expects
		UnloadTexture(slopSquadLambo);
		return true;
	}

	if (currentScene == SceneID::CONTROL_MENU)
	{
		LOG("Unloading Main Menu");
		App->renderer->SetBackgroundColor(RAYWHITE); // default color the level expects
		return true;
	}

	if (currentScene == SceneID::LEVEL1)
	{
		LOG("Unloading Level1 scene");

		App->audio->StopMusic();
		App->audio->StopLoops();

		if (car != NULL)
		{
			App->physics->DestroyBody(car->body);
			UnloadTexture(carTexture);
			delete car;
			car = NULL;
		}
		cars.clear();

		if (finishLine != nullptr)
		{
			App->physics->DestroyBody(finishLine);
			finishLine = nullptr;
		}

		for (PhysBody* cp : checkpoints)
			App->physics->DestroyBody(cp);
		checkpoints.clear();

		for (auto* audio : audios)
		{
			App->audio->UnloadFx(*audio);
			*audio = 0;
		}
			
		for (auto* loop : loops)
		{
			App->audio->UnloadLoop(*loop);
			*loop = 0;
		}
			

		background->CleanUp();
	}

	return true;
}

void ModuleGame::UpdateCamera() {
	int x, y;
	car->body->GetPosition(x, y);
	App->renderer->camera.x = SCREEN_WIDTH / 2 - x;
	App->renderer->camera.y = SCREEN_HEIGHT / 2 - y;
}

// Update: main menu or level 1 depending on the current scene
update_status ModuleGame::Update()
{
	if (currentScene == SceneID::MAIN_MENU)
	{
		if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
		{
			pendingScene = SceneID::CONTROL_MENU;
			changeSceneRequested = true;
		}

		if (IsKeyPressed(KEY_ESCAPE))
			return UPDATE_STOP;

		return UPDATE_CONTINUE;
	}

	if (currentScene == SceneID::CONTROL_MENU)
	{
		if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
		{
			pendingScene = SceneID::LEVEL1;
			changeSceneRequested = true;
		}

		if (IsKeyPressed(KEY_ESCAPE))
		{
			pendingScene = SceneID::MAIN_MENU;
			changeSceneRequested = true;
		}

		if (IsKeyPressed(KEY_S))
			southernText = !southernText;

		return UPDATE_CONTINUE;
	}

	if (currentScene == SceneID::LEVEL1)
	{
		if (IsKeyPressed(KEY_ESCAPE))
		{
			pendingScene = SceneID::MAIN_MENU;
			changeSceneRequested = true;
		}
		
		// The car waits for the GO
		if (car != NULL && raceState != RaceState::COUNTDOWN)
			car->Update();

		if (raceState == RaceState::COUNTDOWN && countdownTimer.ReadSec() >= COUNTDOWN_TIME)
		{
			raceState = RaceState::RACING;
			raceTimer.Start();
		}

		// Race timer: out of time before reaching the finish line -> lose
		if (raceState == RaceState::RACING && raceTimer.ReadSec() > RACE_TIME_LIMIT)
			FinishRace((float)raceTimer.ReadSec());

		if (IsKeyPressed(KEY_R))
		{
			App->audio->PlayFx(restart_fx, 0, 0.7f);
			StartRace();
		}

		UpdateCarAudio();
		UpdateCollisionAudio();
		UpdateRaceAudio();

		for (Car* c : cars)
		{
			b2Vec2 drive(c->GetForwardDirection().x * c->GetResultantForce(),
				c->GetForwardDirection().y * c->GetResultantForce());
			App->physics->ApplyFriction(c->body, drive);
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

		// Draw ---------------------------------------------------------------------
		// (the car and the sensors are drawn by the physics debug draw, F1)
		if (background != NULL) background->Draw();
		background->DrawEditor();

		if (car != NULL && carTexture.id != 0)
		{
			int x, y;
			car->body->GetPosition(x, y);

			float scale = (CAR_LENGTH_M * PIXELS_PER_METER) / carTexture.width;

			App->renderer->Draw(carTexture, x, y, NULL, car->body->GetRotation() * RADTODEG, carTexture.width / 2, carTexture.height / 2, scale);
		}
	}

	return UPDATE_CONTINUE;
}

// PostUpdate: runs after the physics debug draw, so the HUD stays on top
update_status ModuleGame::PostUpdate()
{
	if (changeSceneRequested)
	{
		changeSceneRequested = false;
		ChangeScene(pendingScene);
	}

	if (currentScene == SceneID::MAIN_MENU)
	{
		DrawMainMenuCanvas();
	}

	if (currentScene == SceneID::CONTROL_MENU)
	{
		DrawControlMenuCanvas();
	}
		
	if (currentScene == SceneID::LEVEL1)
	{
		DrawRaceHUD();
	}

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

	if (raceState != RaceState::RACING)
		return;

	// Next checkpoint in order: count it. Any other checkpoint (already passed, or out of order) is ignored
	if (checkpointsPassed < (int)checkpoints.size() && other == checkpoints[checkpointsPassed])
	{
		checkpointsPassed++;
		App->audio->PlayFx(checkpoint_fx);
		TraceLog(LOG_INFO, "CHECKPOINT %d/%d at %.2f s", checkpointsPassed, (int)checkpoints.size(), (float)raceTimer.ReadSec());
		return;
	}

	if (other == finishLine)
	{
		// The finish line only counts once every checkpoint is passed
		// (crossing it right after the start, or going back and forth over it, does nothing)
		if (checkpointsPassed < (int)checkpoints.size())
		{
			TraceLog(LOG_INFO, "FINISH LINE crossed with %d/%d checkpoints, ignored", checkpointsPassed, (int)checkpoints.size());
			return;
		}

		App->audio->PlayFx(finish_fx);
		float lapTime = (float)raceTimer.ReadSec();
		RegisterLapTime(lapTime); // any full lap counts for the best time, even if it was too slow to win
		FinishRace(lapTime);
	}
}

// Sound ------------------------------------------------

static float Clamp01(float v)
{
	return fmaxf(0.0f, fminf(v, 1.0f));
}

void ModuleGame::LoadSounds()
{
	checkpoint_fx = App->audio->LoadFx("Assets/checkpoint.wav");
	finish_fx = App->audio->LoadFx("Assets/finish.wav");
	gear_shift_fx = App->audio->LoadFx("Assets/Audio/Fx/gear_shift.mp3");
	brake_fx = App->audio->LoadFx("Assets/Audio/Fx/brake_skid.mp3");
	handbrake_fx = App->audio->LoadFx("Assets/Audio/Fx/handbrake.mp3");
	crash_hard_fx = App->audio->LoadFx("Assets/Audio/Fx/crash_hard.mp3");
	crash_light_fx = App->audio->LoadFx("Assets/Audio/Fx/crash_light.mp3");
	countdown_fx = App->audio->LoadFx("Assets/Audio/Fx/countdown_start.mp3");
	win_fx = App->audio->LoadFx("Assets/Audio/Fx/race_win.mp3");
	lose_fx = App->audio->LoadFx("Assets/Audio/Fx/race_lose.mp3");
	restart_fx = App->audio->LoadFx("Assets/Audio/Fx/restart_whoosh.mp3");

	engine_loop = App->audio->LoadLoop("Assets/Audio/Fx/engine_loop.mp3");
	reverse_loop = App->audio->LoadLoop("Assets/Audio/Fx/reverse_beep.mp3");
	screech_loop = App->audio->LoadLoop("Assets/Audio/Fx/tire_screech_loop.mp3");
	scrape_loop = App->audio->LoadLoop("Assets/Audio/Fx/wall_scrape_loop.mp3");
	clock_loop = App->audio->LoadLoop("Assets/Audio/Fx/clock_ticking.mp3");

	audios.push_back(&checkpoint_fx);
	audios.push_back(&finish_fx);
	audios.push_back(&gear_shift_fx);
	audios.push_back(&brake_fx);
	audios.push_back(&handbrake_fx);
	audios.push_back(&crash_hard_fx);
	audios.push_back(&crash_light_fx);
	audios.push_back(&countdown_fx);
	audios.push_back(&win_fx);
	audios.push_back(&lose_fx);
	audios.push_back(&restart_fx);

	loops.push_back(&engine_loop);
	loops.push_back(&reverse_loop);
	loops.push_back(&screech_loop);
	loops.push_back(&scrape_loop);
	loops.push_back(&clock_loop);
}

void ModuleGame::UpdateCarAudio()
{
	if (car == NULL) return;

	float speed = car->body->body->GetLinearVelocity().Length();

	// Engine: the pitch follows the rpm. With the clutch pressed the rpm rise freely with the throttle,
	// so the engine revs on its own; more throttle sounds louder
	float rpm01 = (car->GetRpm() - car->GetIdleRpm()) / (car->GetRedLine() - car->GetIdleRpm());
	rpm01 = fmaxf(0.0f, fminf(rpm01, 1.2f));
	App->audio->SetLoop(engine_loop, 0.35f + 0.4f * car->GetGas(), 0.7f + 1.3f * rpm01);

	// Gear change (manual or automatic): mechanical clunk
	int gear = car->GetGear();
	if (gear != last_gear)
	{
		App->audio->PlayFx(gear_shift_fx, 0, 0.6f);
		last_gear = gear;
	}

	// Reverse gear: back-up beeps while it is engaged
	App->audio->SetLoop(reverse_loop, (gear == 0) ? 0.3f : 0.0f);

	// Tyres: they squeal once the slip angle passes the grip peak (~12 deg), louder the more it slides
	float slide = Clamp01((car->GetSlip() - 0.15f) / 0.35f) * Clamp01((speed - 2.0f) / 6.0f);
	App->audio->SetLoop(screech_loop, 0.7f * slide, 0.9f + 0.2f * slide);

	// Brake: skid when the pedal is stamped at speed
	bool braking = car->GetBrake() > 0.5f;
	if (braking && !was_braking && speed > 8.0f && gear != 0)
		App->audio->PlayFx(brake_fx, 0, 0.7f);
	was_braking = braking;

	// Handbrake: lever pulled
	bool handbrake = car->IsHandbrake();
	if (handbrake && !was_handbrake)
		App->audio->PlayFx(handbrake_fx, 0, 0.6f);
	was_handbrake = handbrake;
}

void ModuleGame::UpdateCollisionAudio()
{
	if (car == NULL) return;

	b2Body* b = car->body->body;

	// Touching a wall: any real contact (the checkpoints and the finish line are sensors)
	bool touching = false;
	for (b2ContactEdge* edge = b->GetContactList(); edge != NULL; edge = edge->next)
	{
		b2Contact* contact = edge->contact;
		if (contact->IsTouching() && !contact->GetFixtureA()->IsSensor() && !contact->GetFixtureB()->IsSensor())
		{
			touching = true;
			break;
		}
	}

	// Hit: the velocity jumps in one step much more than the tyres could do (~0.3 m/s per step).
	// Bigger jump, louder; a strong one is a crash
	b2Vec2 v = b->GetLinearVelocity();
	float dv = (v - last_velocity).Length();
	last_velocity = v;
	impact_cooldown = fmaxf(0.0f, impact_cooldown - PHYSICS_DT);

	if (touching && dv > 1.5f && impact_cooldown <= 0.0f)
	{
		App->audio->PlayFx((dv > 6.0f) ? crash_hard_fx : crash_light_fx, 0, fmaxf(0.3f, Clamp01(dv / 8.0f)));
		impact_cooldown = 0.3f;
	}

	// Scraping along the wall while it keeps touching and moving
	float speed = v.Length();
	App->audio->SetLoop(scrape_loop, (touching && speed > 1.5f) ? fminf(0.2f + speed / 20.0f, 0.8f) : 0.0f);
}

void ModuleGame::UpdateRaceAudio()
{
	// Clock ticking in the last seconds of the race
	bool lastSeconds = raceState == RaceState::RACING && RACE_TIME_LIMIT - raceTimer.ReadSec() <= LAST_SECONDS_WARNING;
	App->audio->SetLoop(clock_loop, lastSeconds ? 0.6f : 0.0f);
}

void ModuleGame::LoadMainMenuCanvas()
{
	slopSquadLambo = LoadTexture("Assets/bettersloplambo.png");
}

void ModuleGame::DrawMainMenuCanvas()
{
	App->renderer->SetBackgroundColor(BLACK);
	DrawTextureEx(slopSquadLambo, { (float)GetScreenWidth() / 4, (float)GetScreenHeight() / 10 }, 0, 0.8f, WHITE);
	DrawText("SlopSquad presents SlopRace", GetScreenWidth() / 4, GetScreenHeight() / 1.2f, 45, YELLOW);
}

void ModuleGame::DrawControlMenuCanvas()
{
	App->renderer->SetBackgroundColor(BLACK);

	if (!southernText)
	{
		DrawText("READ BEFORE PLAYING", GetScreenWidth() / 4, 70, 45, YELLOW);
		DrawText("This game is intended to be a realistic 2D racing game.", GetScreenWidth() / 4, 160, 20, YELLOW);
		DrawText("Therefore, this game uses a sequential gear system with a clutch.", GetScreenWidth() / 4, 200, 20, YELLOW);
		DrawText("Use WASD to Move the car.", GetScreenWidth() / 4, 240, 20, YELLOW);
		DrawText("Use SPACE to engage the clutch, then LMB increase gears, RMB to decrease them.", GetScreenWidth() / 4, 280, 20, YELLOW);
		DrawText("Use LSHIFT to engage the handbrake.", GetScreenWidth() / 4, 320, 20, YELLOW);
		DrawText("If you don't want to use the gear system, press Y to change it to automatic.", GetScreenWidth() / 4, 360, 20, YELLOW);
		DrawText("Press R to restart the race.", GetScreenWidth() / 4, 400, 20, YELLOW);
	}
	else
	{
		DrawText("Y'ALL READ THIS FIRST, HEAR?", GetScreenWidth() / 4, 70, 45, YELLOW);
		DrawText("This here's a real-deal 2D racin' game, sugar.", GetScreenWidth() / 4, 160, 20, YELLOW);
		DrawText("So we got a sequential gear box with a clutch, just like ol' Betsy.", GetScreenWidth() / 4, 200, 20, YELLOW);
		DrawText("Use WASD to steer that rig down the road.", GetScreenWidth() / 4, 240, 20, YELLOW);
		DrawText("Hold SPACE for the clutch, then LMB to shift up an' RMB to shift down.", GetScreenWidth() / 4, 280, 20, YELLOW);
		DrawText("Hold LSHIFT to yank that handbrake, darlin'.", GetScreenWidth() / 4, 320, 20, YELLOW);
		DrawText("Ain't fixin' to mess with gears? Press Y an' she'll shift herself.", GetScreenWidth() / 4, 360, 20, YELLOW);
		DrawText("Hit R t' start the race over, hear?", GetScreenWidth() / 4, 400, 20, YELLOW);
	}
}
