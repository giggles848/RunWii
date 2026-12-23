#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>

enum { SOUND_READY, SOUND_GO };

void audio_init(void);
void audio_music(bool playing);
void audio_play(int sound);
void audio_close(void);

#endif
