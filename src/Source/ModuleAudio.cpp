#include "Globals.h"
#include "Application.h"
#include "ModuleAudio.h"

#include "raylib.h"

ModuleAudio::ModuleAudio(Application* app, bool start_enabled) : Module(app, start_enabled)
{
	fx_count = 0;
	loop_count = 0;
	music = Music{ 0 };
	for (unsigned int i = 0; i < MAX_LOOPS; i++)
	{
		loops[i] = Music{ 0 };
		loop_started[i] = false;
	}
}

// Destructor
ModuleAudio::~ModuleAudio()
{}

// Called before render is available
bool ModuleAudio::Init()
{
	LOG("Loading Audio Mixer");
	bool ret = true;

	LOG("Loading raylib audio system");

	InitAudioDevice();

	return ret;
}

// Streams (music and loops) must be refilled every frame or they stop
update_status ModuleAudio::Update()
{
	if (IsMusicReady(music))
		UpdateMusicStream(music);

	for (unsigned int i = 0; i < loop_count; i++)
		UpdateMusicStream(loops[i]);

	return UPDATE_CONTINUE;
}

// Called before quitting
bool ModuleAudio::CleanUp()
{
	LOG("Freeing sound FX, closing Mixer and Audio subsystem");

	// Unload sounds
	for (unsigned int i = 0; i < fx_count; i++)
	{
		UnloadSound(fx[i]);
	}
	fx_count = 0;

	// Unload loops
	for (unsigned int i = 0; i < loop_count; i++)
	{
		StopMusicStream(loops[i]);
		UnloadMusicStream(loops[i]);
	}
	loop_count = 0;

	// Unload music
	if (IsMusicReady(music))
	{
		StopMusicStream(music);
		UnloadMusicStream(music);
	}

	CloseAudioDevice();

	return true;
}

// Play a music file
bool ModuleAudio::PlayMusic(const char* path, float fade_time)
{
	if(IsEnabled() == false)
		return false;

	if (IsMusicReady(music))
	{
		StopMusicStream(music);
		UnloadMusicStream(music);
	}

	music = LoadMusicStream(path);
	if (!IsMusicReady(music))
	{
		LOG("Cannot load music: %s", path);
		return false;
	}

	music.looping = true;
	PlayMusicStream(music);

	LOG("Successfully playing %s", path);

	return true;
}

void ModuleAudio::SetMusicLevel(float volume)
{
	if (IsMusicReady(music))
		SetMusicVolume(music, volume);
}

// Load WAV / MP3 / OGG
unsigned int ModuleAudio::LoadFx(const char* path)
{
	if(IsEnabled() == false)
		return 0;

	if (fx_count >= MAX_SOUNDS)
	{
		LOG("Cannot load sound %s: MAX_SOUNDS reached", path);
		return 0;
	}

	unsigned int ret = 0;

	Sound sound = LoadSound(path);

	if(sound.stream.buffer == NULL)
	{
		LOG("Cannot load sound: %s", path);
	}
	else
	{
		fx[fx_count++] = sound;
		ret = fx_count;
	}

	return ret;
}

void ModuleAudio::UnloadFx(unsigned int id)
{
	if (id == 0 || id > fx_count) return;

	StopSound(fx[id - 1]);
	UnloadSound(fx[id - 1]);
	fx[id - 1] = Sound{ 0 };
}

// Play WAV
bool ModuleAudio::PlayFx(unsigned int id, int repeat, float volume)
{
	if (IsEnabled() == false)
	{
		return false;
	}

	bool ret = false;

	// LoadFx returns 1-based ids (0 = failed to load): id N is stored in fx[N - 1]
	if (id > 0 && id <= fx_count)
	{
		SetSoundVolume(fx[id - 1], volume);
		PlaySound(fx[id - 1]);
		ret = true;
	}

	return ret;
}

// Looping sounds are music streams: they loop with no gap and their pitch can change while playing
unsigned int ModuleAudio::LoadLoop(const char* path)
{
	if (IsEnabled() == false)
		return 0;

	if (loop_count >= MAX_LOOPS)
	{
		LOG("Cannot load loop %s: MAX_LOOPS reached", path);
		return 0;
	}

	Music m = LoadMusicStream(path);
	if (!IsMusicReady(m))
	{
		LOG("Cannot load loop: %s", path);
		return 0;
	}

	m.looping = true;
	loops[loop_count] = m;
	loop_started[loop_count] = false;
	loop_count++;
	return loop_count; // 1-based like LoadFx
}

void ModuleAudio::UnloadLoop(unsigned int id)
{
	if (id == 0 || id > loop_count) return;

	StopMusicStream(loops[id - 1]);
	UnloadMusicStream(loops[id - 1]);
	loops[id - 1] = Music{ 0 };
}

void ModuleAudio::SetLoop(unsigned int id, float volume, float pitch)
{
	if (IsEnabled() == false || id == 0 || id > loop_count)
		return;

	unsigned int i = id - 1;

	if (volume <= 0.01f)
	{
		if (IsMusicStreamPlaying(loops[i]))
			PauseMusicStream(loops[i]);
		return;
	}

	SetMusicVolume(loops[i], volume);
	SetMusicPitch(loops[i], pitch);

	if (!IsMusicStreamPlaying(loops[i]))
	{
		if (loop_started[i]) ResumeMusicStream(loops[i]);
		else
		{
			PlayMusicStream(loops[i]);
			loop_started[i] = true;
		}
	}
}

void ModuleAudio::StopMusic()
{
	if (IsMusicReady(music))
	{
		StopMusicStream(music);
		UnloadMusicStream(music);
		music = Music{ 0 };
	}
}

void ModuleAudio::StopLoops()
{
	for (unsigned int i = 1; i <= loop_count; i++)
		SetLoop(i, 0.0f);
}
