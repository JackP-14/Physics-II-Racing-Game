#include "Globals.h"
#include "Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include <math.h>

ModuleRender::ModuleRender(Application* app, bool start_enabled) : Module(app, start_enabled)
{
    background = RAYWHITE;
}

// Destructor
ModuleRender::~ModuleRender()
{}

// Called before render is available
bool ModuleRender::Init()
{
	LOG("Creating Renderer context");
	bool ret = true;

	return ret;
}

// PreUpdate: clear buffer
update_status ModuleRender::PreUpdate()
{
	return UPDATE_CONTINUE;
}

// Update: debug camera
update_status ModuleRender::Update()
{
    ClearBackground(background);

    // NOTE: This function setups render batching system for
    // maximum performance, all consecutive Draw() calls are
    // not processed until EndDrawing() is called
    BeginDrawing();

	return UPDATE_CONTINUE;
}

// PostUpdate present buffer to screen
update_status ModuleRender::PostUpdate()
{
    // Draw everything in our batch!
    DrawFPS(10, 10);

    EndDrawing();

	return UPDATE_CONTINUE;
}

// Called before quitting
bool ModuleRender::CleanUp()
{
	return true;
}

void ModuleRender::SetBackgroundColor(Color color)
{
	background = color;
}

// Draw to screen
bool ModuleRender::Draw(Texture2D texture, int x, int y, const Rectangle* section, double angle, int pivot_x, int pivot_y, float scale) const
{
	bool ret = true;

    Rectangle src = { 0.0f, 0.0f, (float)texture.width, (float)texture.height };
    if (section != NULL) src = *section;

    Rectangle dest = { x + camera.x, y + camera.y, src.width * scale, src.height * scale };

    Vector2 origin = { pivot_x * scale, pivot_y * scale };

    DrawTexturePro(texture, src, dest, origin, (float)angle, WHITE);
	return ret;
}

bool ModuleRender::DrawText(const char * text, int x, int y, Font font, int spacing, Color tint) const
{
    bool ret = true;

    Vector2 position = { (float)x, (float)y };

    DrawTextEx(font, text, position, (float)font.baseSize, (float)spacing, tint);

    return ret;
}
void ModuleRender::DrawLineWorld(Vector2 pointA, Vector2 pointB, Color color) const {
    DrawLineV({ pointA.x + camera.x, pointA.y + camera.y }, { pointB.x + camera.x, pointB.y + camera.y }, color);
}
void ModuleRender::DrawPointWorld(Vector2 point, float radius, Color color) const {
    DrawCircleV({ point.x + camera.x, point.y + camera.y }, radius, color);
}