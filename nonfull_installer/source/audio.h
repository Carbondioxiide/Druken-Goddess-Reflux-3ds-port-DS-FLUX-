#pragma once
#include <stdbool.h>

void voice_play(const char *path);
void voice_stop(void);
void effect_play(const char *path);
void choice_sound(bool okay);
bool music_init(void);
bool music_play(const char *path, bool loop);
void music_stop(void);
void tally_sound(bool completed, bool level, bool stats);
void music_volume(float volume);
int audio_level(int channel);
void audio_set_level(int channel, int level);
void music_update(void);
void music_exit(void);
const char *music_status(void);
