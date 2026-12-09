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

	void SetScale(float newScale);

	ModuleRender* renderer;
	ModulePhysics* physics;
	Texture2D texture;
	Vector2 position;
	float MapScale = 0.5f;

	//variables for Loading/Saving Creating/destroyng the chain colliders list
	vector<vector<Vector2>> Walls;
	vector<PhysBody*> wallBodies;

	//variables for in game map editor
	vector<Vector2> currentWall;
	bool isEditing = false; //toggled on/off with F2
};