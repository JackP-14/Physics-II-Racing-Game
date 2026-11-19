#include "Background.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModulePhysics.h"

#include <fstream>
#include <string>
#include<cstdio>
#include<cstdlib>

#define TRACK_FILEPATH "Assets/track_walls.txt"

bool Background::Start() {
	texture = LoadTexture("Assets/background.png");
	position = { 0.0f,0.0f };
	
	isEditing = false;
	if (LoadWalls(TRACK_FILEPATH)) {
		TraceLog(LOG_INFO, "Loaded %d wall loops from %s", (int)Walls.size(), TRACK_FILEPATH);
	}
	else
		TraceLog(LOG_INFO, "File at path %s not found", TRACK_FILEPATH);
	BuildColliders();

	return true;
}
void Background::UpdateScale() {
	float newScale = MapScale;

	if (IsKeyPressed(KEY_SLASH)) {
		if (MapScale > 1.0f) newScale = MapScale - 1.0f;
		else if (MapScale > 0.1f) newScale = MapScale - 0.1f;
	}
	if (IsKeyPressed(KEY_RIGHT_BRACKET)) {
		if (MapScale >= 1.0f) newScale = MapScale + 1.0f;
		else newScale = MapScale + 0.1f;
	}
	newScale = roundf(newScale * 10.0f) / 10.0f;
	if (newScale < 0.1f) newScale = 0.1f;

	if (newScale != MapScale) SetScale(newScale);
}
void Background::SetScale(float newScale) {
	float ratio = newScale / MapScale;
	for (vector<Vector2>& chain : Walls) {
		for (Vector2& p : chain) {
			p.x *= ratio;
			p.y *= ratio;
		}
	}
	MapScale = newScale;
	Apply();
}
bool Background::Draw() {
	renderer->Draw(texture, (int)position.x, (int)position.y, NULL, 0, 0, 0, MapScale);
	return true;
}
bool Background::CleanUp() {
	DestroyColliders();
	UnloadTexture(texture);
	return true;
}
//Texture2D texture;
//Vector2 position;

//------- BACKGROUND TRACK WALLS PARSER------ 

//file keywords: "loop" marks the beginning of a chain, and "end" closes it. remaining lines are pairs of "x y" coordinates for each chain point.

bool Background::LoadWalls(const char* path) {
	Walls.clear();
	ifstream file(path);
	if (!file.is_open())return false;

	vector<Vector2> wall_loop;
	string reader;

	// operator >> reads 1 word at a time, skipping white spaces.
	while (file >> reader) {
		if (reader == "loop") {
			wall_loop.clear();
		}
		else if (reader == "end") {
			if (wall_loop.size() >= 3) Walls.push_back(wall_loop);
			wall_loop.clear();
		}
		else if (reader == "scale") {
			string value;
			if (file >> value) MapScale = (float)atof(value.c_str());
		}
		else
		{
			//ASCII to Integer function
			int x = atoi(reader.c_str());
			int y;
			string reader2;
			if (file >> reader2) //tries to read next number into reader2. if it works, then it pushes back x and y as coordinates for a Vector2 point in wall_loop.
			{
				y = atoi(reader2.c_str());
				Vector2 newChainPoint = { (float)x, (float)y };
				wall_loop.push_back(newChainPoint);
			}
		}
	}
	return true;

}
bool Background::SaveWalls(const char* path) const
{
	ofstream file(path);
	if (!file.is_open())
	{
		TraceLog(LOG_ERROR, "Could not write into file %s", path);
		return false;
	}
	file << "scale " << MapScale << "\n";
	for (const vector<Vector2>& wall_loop : Walls) //travels the whole Walls vector and takes the current element as reference to wall_loop on each loop. 
	{
		file << "loop\n";
		for (const Vector2& p: wall_loop) //travels a loop and writes one Vector2 per line in the file.
			file << (int)roundf(p.x) << " " << (int)roundf(p.y) << "\n";
		file << "end\n";
	}

	return true;
}

// HANDLING FUNCTIONS FOR THE TRACK COLLIDERS
void Background::DestroyColliders() {
	for (PhysBody* w : wallBodies) {
		physics->DestroyBody(w);
	}
	wallBodies.clear();
}

void Background::BuildColliders() {
	DestroyColliders();

	for (vector<Vector2>& wall_loop : Walls) {

		vector<int> Points;

		for (const Vector2& p : wall_loop) {
			int x = (int)roundf(p.x);
			int y = (int)roundf(p.y);
			int n = (int)Points.size();

			// skip points that land too close to the previous one
			if (n >= 2 && abs(x - Points[n - 2]) < 2 && abs(y - Points[n - 1]) < 2) continue;

			Points.push_back(x);
			Points.push_back(y);
		}
		if (Points.size() >= 6) wallBodies.push_back(physics->CreateChain(0, 0, Points.data(), (int)Points.size()));
	}
}

void Background::Apply() {
	SaveWalls(TRACK_FILEPATH);
	BuildColliders();
}

//IN GAME MAP EDITOR FUNCTIONS

void Background::UpdateEditor() {
	if (IsKeyPressed(KEY_F2)) {
		isEditing = !isEditing;
		currentWall.clear();
	}
	if (!isEditing) return;

	int camX = renderer->camera.x;
	int camY = renderer->camera.y;
	//If left click & not clicking close to another point, then the MousePos is added to currentWall Vector.
	if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {

		//get mouse position on the world
		Vector2 worldMousePos = { (GetMouseX() - camX), (GetMouseY() - camY) };

		bool isTooClose = false;

		//this protects from creating points too close to each other,where box2d can crash
		if (!currentWall.empty()) {
			Vector2 lastPoint = currentWall.back();
			if (fabsf(worldMousePos.x - lastPoint.x) < 4.0f) {
				if (fabsf(worldMousePos.y - lastPoint.y) < 4.0f) {

					isTooClose = true;
				}

			}
		}
		if (!isTooClose)
		{
			currentWall.push_back(worldMousePos);
		}
	}

	//If enter is pressed & the current wall chain has 3 or more points, the chain is pushed back to the Walls Vector.
	if (IsKeyPressed(KEY_ENTER) && currentWall.size() >= 3) {
		Walls.push_back(currentWall);
		currentWall.clear();
		Apply();
	}

	//If z is pressed & the current Chain has more than 1 point, then the last point of the chain is deleted.
	if (IsKeyPressed(KEY_Z) && currentWall.size() >= 1) {
		currentWall.pop_back();
	}

	//if X is pressed & there is at least 1 finished chain in the Walls vector, then the last chain is deleted.
	if (IsKeyPressed(KEY_X) && !Walls.empty()) {
		Walls.pop_back();
		Apply();
	}

	//if C is Pressed, all finished chains and the current chain are cleared.
	if (IsKeyPressed(KEY_C)) {
		currentWall.clear();
		Walls.clear();
		Apply();
	}
}

void Background::DrawEditor() { //this draws the current unfinished chain.
	if (!isEditing) return;
	int camX = renderer->camera.x;
	int camY = renderer->camera.y;
	int n = (int)currentWall.size();
	for (int i = 0; i < n; i++) {
		renderer->DrawPointWorld(currentWall[i], 4.0f, YELLOW);
		if (i > 0) {
			renderer->DrawLineWorld(currentWall[i - 1], currentWall[i], YELLOW);
		}
	}
}