#pragma once
#include "Globals.h"
#include "Module.h"

#include "box2d/box2d.h" 

#include "raylib.h"
#include <vector>
using namespace std;

class ModulePhysics;
class ModuleRender;


class Background
{
public:
	Background(ModuleRender* _renderer, ModulePhysics* _physics) { renderer = _renderer; physics = _physics; }
	bool Start();
	void UpdateScale();
	bool Draw();
	bool CleanUp();
	Vector2 getPosition() {
		return position;
	}

	//Map editor Functions:
	void UpdateEditor();
	void DrawEditor();
	bool IsEditing() const {
		return isEditing;
	}
private:
	//load walls called at ModuleGame start
	bool LoadWalls(const char* path);
	bool SaveWalls(const char* path) const;
	void BuildColliders();
	void DestroyColliders();
	//Saves changes and rebuilds colliders
	void Apply();

	//Changes the image <-> world relation (metersPerTexel) and rebuilds the colliders
	void SetScale(float newMetersPerTexel);
	//Logs the size of the track in meters, to compare it with the car
	void LogTrackStats() const;
	//Screen pixels per texel (render only): metersPerTexel * PIXELS_PER_METER
	float RenderScale() const;

	ModuleRender* renderer;
	ModulePhysics* physics;
	Texture2D texture;
	Vector2 position;

	// MAP SCALE CONTRACT: the world is in meters. The image and the walls are authored in
	// TEXEL space (pixels of background.png). The ONLY link between both is this number:
	//   world meters = texels * metersPerTexel
	// Rescaling the track relative to the car means changing this value, nothing else.
	float metersPerTexel = 0.01f;

	//variables for Loading/Saving Creating/destroyng the chain colliders list
	vector<vector<Vector2>> Walls; // texel space
	vector<PhysBody*> wallBodies;

	//variables for in game map editor
	vector<Vector2> currentWall;
	bool isEditing = false; //toggled on/off with F2
};
