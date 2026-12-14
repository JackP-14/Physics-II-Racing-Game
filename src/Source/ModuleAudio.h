#pragma once

#include "Module.h"

#define MAX_SOUNDS	32
#define MAX_LOOPS	8
#define DEFAULT_MUSIC_FADE_TIME 2.0f

class ModuleAudio : public Module
{
public:

	ModuleAudio(Application* app, bool start_enabled = true);
	~ModuleAudio();

	bool Init();
	update_status Update();
	bool CleanUp();

	// Play a music file (loops until another one is played)
	bool PlayMusic(const char* path, float fade_time = DEFAULT_MUSIC_FADE_TIME);

	// Volume of the music (0..1)
	void SetMusicLevel(float volume);

	// Load a sound in memory
	unsigned int LoadFx(const char* path);
	void UnloadFx(unsigned int id);

	// Play a previously loaded sound (volume 0..1)
	bool PlayFx(unsigned int fx, int repeat = 0, float volume = 1.0f);

	// Load a sound that loops with no gap (engine, tyres...). It starts silent
	unsigned int LoadLoop(const char* path);
	void UnloadLoop(unsigned int id);

	// Call it every frame: volume 0 pauses the loop, pitch 1 is the normal speed
	void SetLoop(unsigned int loop, float volume, float pitch = 1.0f);

	// Silence every loop (race restart, game over...)
	void StopMusic();
	void StopLoops();

private:

	Music music;
	Sound fx[MAX_SOUNDS];
	unsigned int fx_count;

	Music loops[MAX_LOOPS];
	bool loop_started[MAX_LOOPS];
	unsigned int loop_count;
};
