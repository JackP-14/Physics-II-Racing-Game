#include "Background.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModulePhysics.h"

#include <fstream>
#include <iomanip>
#include <string>
#include <algorithm>
#include <cmath>
#include<cstdio>
#include<cstdlib>

#define TRACK_FILEPATH "Assets/track_walls.txt"

#define MARGIN_LEFT 2000.0f
#define MARGIN_TOP  1000.0f

// Old track files stored walls in screen pixels at 50 px/m, already multiplied by "scale".
// This is a fixed historical constant on purpose: it must NOT follow PIXELS_PER_METER.
#define LEGACY_PIXELS_PER_METER 50.0f

float Background::RenderScale() const {
	return metersPerTexel * PIXELS_PER_METER;
}

// distance from point p to segment ab
static float DistPointSegment(Vector2 p, Vector2 a, Vector2 b) {
	float abx = b.x - a.x, aby = b.y - a.y;
	float len2 = abx * abx + aby * aby;
	float t = (len2 > 0.0f) ? ((p.x - a.x) * abx + (p.y - a.y) * aby) / len2 : 0.0f;
	t = fmaxf(0.0f, fminf(1.0f, t));
	float dx = p.x - (a.x + t * abx), dy = p.y - (a.y + t * aby);
	return sqrtf(dx * dx + dy * dy);
}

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
	LogTrackStats();

	return true;
}
// '/' and ']' change how many meters one texel of the map is (10% per press).
// Walls are stored in texel space, so they follow automatically and nothing accumulates error.
void Background::UpdateScale() {
	float newScale = metersPerTexel;

	if (IsKeyPressed(KEY_SLASH)) newScale = metersPerTexel / 1.1f;
	if (IsKeyPressed(KEY_RIGHT_BRACKET)) newScale = metersPerTexel * 1.1f;
	newScale = fmaxf(0.0005f, fminf(newScale, 1.0f));

	if (newScale != metersPerTexel) SetScale(newScale);
}
void Background::SetScale(float newMetersPerTexel) {
	metersPerTexel = newMetersPerTexel;
	Apply();
	LogTrackStats();
}
bool Background::Draw() {
	float s = RenderScale();
	renderer->Draw(texture, (int)(-MARGIN_LEFT * s +30), (int)(-MARGIN_TOP * s - 10), NULL, 0, 0, 0, s);
	return true;
}

// Size of the track in METERS, to compare against the car (CAR_WIDTH_M wide, ~5 m minimum turn radius)
void Background::LogTrackStats() const {
	TraceLog(LOG_INFO, "MAP: %.4f m/texel, image %.1f x %.1f m, car %.1f x %.1f m",
		metersPerTexel, texture.width * metersPerTexel, texture.height * metersPerTexel, CAR_LENGTH_M, CAR_WIDTH_M);

	if (Walls.size() < 2) return;

	// For each wall vertex: distance to the closest segment of ANY OTHER loop = corridor width there
	vector<float> widths;
	for (size_t i = 0; i < Walls.size(); ++i) {
		for (const Vector2& pt : Walls[i]) {
			Vector2 p = { pt.x * metersPerTexel, pt.y * metersPerTexel };
			float best = 1e30f;
			for (size_t j = 0; j < Walls.size(); ++j) {
				if (j == i) continue;
				const vector<Vector2>& other = Walls[j];
				for (size_t k = 0; k < other.size(); ++k) {
					const Vector2& a = other[k];
					const Vector2& b = other[(k + 1) % other.size()];
					best = fminf(best, DistPointSegment(p, { a.x * metersPerTexel, a.y * metersPerTexel }, { b.x * metersPerTexel, b.y * metersPerTexel }));
				}
			}
			widths.push_back(best);
		}
	}
	if (widths.empty()) return;
	sort(widths.begin(), widths.end());
	float minW = widths.front(), medW = widths[widths.size() / 2];
	TraceLog(LOG_INFO, "TRACK: corridor width min %.1f m, median %.1f m (car is %.1f m wide)", minW, medW, CAR_WIDTH_M);
	if (minW < CAR_WIDTH_M * 1.5f) TraceLog(LOG_WARNING, "TRACK: narrowest corridor is under 1.5x the car width, the car will not fit comfortably");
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

	// New format: "meters_per_texel v" and points in texel space.
	// Legacy format: "scale S" and points in screen pixels (50 px/m) already multiplied by S.
	bool hasMetersPerTexel = false;
	float legacyScale = 1.0f;

	// operator >> reads 1 word at a time, skipping white spaces.
	while (file >> reader) {
		if (reader == "loop") {
			wall_loop.clear();
		}
		else if (reader == "end") {
			if (wall_loop.size() >= 3) Walls.push_back(wall_loop);
			wall_loop.clear();
		}
		else if (reader == "meters_per_texel") {
			string value;
			if (file >> value) { metersPerTexel = (float)atof(value.c_str()); hasMetersPerTexel = true; }
		}
		else if (reader == "scale") {
			string value;
			if (file >> value) legacyScale = (float)atof(value.c_str());
		}
		else
		{
			float x = (float)atof(reader.c_str());
			string reader2;
			if (file >> reader2) //tries to read next number into reader2. if it works, then it pushes back x and y as coordinates for a Vector2 point in wall_loop.
			{
				float y = (float)atof(reader2.c_str());
				wall_loop.push_back({ x, y });
			}
		}
	}

	if (!hasMetersPerTexel) {
		// Migrate legacy file: texel = pixels / S, meters per texel = S / 50. The track looks exactly as before.
		if (legacyScale <= 0.0f) legacyScale = 1.0f;
		for (vector<Vector2>& chain : Walls)
			for (Vector2& p : chain) { p.x /= legacyScale; p.y /= legacyScale; }
		metersPerTexel = legacyScale / LEGACY_PIXELS_PER_METER;
		TraceLog(LOG_INFO, "Track file was in the legacy pixel format: converted in memory (%.4f m/texel). It is saved in the new format on the next edit.", metersPerTexel);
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
	file << "meters_per_texel " << std::setprecision(8) << metersPerTexel << "\n";
	file << std::fixed << std::setprecision(3);
	for (const vector<Vector2>& wall_loop : Walls) //travels the whole Walls vector and takes the current element as reference to wall_loop on each loop. 
	{
		file << "loop\n";
		for (const Vector2& p: wall_loop) //travels a loop and writes one Vector2 (texel space) per line in the file.
			file << p.x << " " << p.y << "\n";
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

		vector<b2Vec2> Points; // METERS

		for (const Vector2& p : wall_loop) {
			b2Vec2 m(p.x * metersPerTexel, p.y * metersPerTexel);

			// skip points that land too close to the previous one (Box2D asserts on tiny edges)
			if (!Points.empty() && (m - Points.back()).Length() < 0.04f) continue;

			Points.push_back(m);
		}
		// a loop also needs its last edge (last -> first) to be long enough
		while (Points.size() > 3 && (Points.back() - Points.front()).Length() < 0.04f) Points.pop_back();

		if (Points.size() >= 3) wallBodies.push_back(physics->CreateChainLoopMeters(Points.data(), (int)Points.size()));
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
	float pxPerTexel = RenderScale();
	//If left click & not clicking close to another point, then the MousePos is added to currentWall Vector.
	if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {

		//get mouse position on the map, in texel space (screen px -> world px -> texels)
		Vector2 worldMousePos = { (GetMouseX() - camX) / pxPerTexel, (GetMouseY() - camY) / pxPerTexel };

		bool isTooClose = false;

		//this protects from creating points too close to each other,where box2d can crash (checked in screen pixels)
		if (!currentWall.empty()) {
			Vector2 lastPoint = currentWall.back();
			if (fabsf(worldMousePos.x - lastPoint.x) * pxPerTexel < 4.0f) {
				if (fabsf(worldMousePos.y - lastPoint.y) * pxPerTexel < 4.0f) {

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
	float pxPerTexel = RenderScale();
	for (int i = 0; i < n; i++) {
		Vector2 p = { currentWall[i].x * pxPerTexel, currentWall[i].y * pxPerTexel };
		renderer->DrawPointWorld(p, 4.0f, YELLOW);
		if (i > 0) {
			Vector2 prev = { currentWall[i - 1].x * pxPerTexel, currentWall[i - 1].y * pxPerTexel };
			renderer->DrawLineWorld(prev, p, YELLOW);
		}
	}
}