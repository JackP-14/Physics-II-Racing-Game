#pragma once
#include "Module.h"
#include "Globals.h"

#include <limits.h>

class ModuleRender : public Module
{
public:
	ModuleRender(Application* app, bool start_enabled = true);
	~ModuleRender();

	bool Init();
	update_status PreUpdate();
	update_status Update();
	update_status PostUpdate();
	bool CleanUp();

    void SetBackgroundColor(Color color);
	bool Draw(Texture2D texture, int x, int y, const Rectangle* section = NULL, double angle = 0, int pivot_x = 0, int pivot_y = 0, float scale = 1.0f) const;
    bool DrawText(const char* text, int x, int y, Font font, int spacing, Color tint) const;
	void DrawLineWorld(Vector2 pointA, Vector2 pointB, Color color) const;
	void DrawPointWorld(Vector2 point, float radius, Color color) const;

public:

	Color background;
    Rectangle camera;
};