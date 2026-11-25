#pragma once
#include "Module.h"

#include "raylib.h"
#include <vector>

class Background
{
public:
	Background(ModuleRender* _renderer, ModulePhysics* _physics) { renderer = _renderer; physics = _physics; }
	bool Start();
	bool Draw();
	bool CleanUp();
	Vector2 getPosition() {
		return position;
	}

	//Map editor Functions:
	void UpdateEditor(int camX, int camY);
	void DrawEditor(int camX, int camY);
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

	ModuleRender* renderer;
	ModulePhysics* physics;
	Texture2D texture;
	Vector2 position;

	//variables for Loading/Saving Creating/destroyng the chain colliders list
	vector<vector<Vector2>> Walls;
	vector<PhysBody*> wallBodies;

	//variables for in game map editor
	vector<Vector2> currentWall;
	bool isEditing = false; //toggled on/off with F2
};