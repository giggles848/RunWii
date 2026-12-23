/* The music loop and the two countdown beeps. */
#include <asndlib.h>
#include <gccore.h>
#include <mp3player.h>

#include "audio.h"
#include "beep_go_bin.h"
#include "beep_ready_bin.h"
#include "music_mp3.h"

#define BEEP_RATE 32000
#define BEEP_VOLUME 200

void audio_init(void)
{
    ASND_Init();
    ASND_Pause(0);
    MP3Player_Init();
    DCFlushRange((void *)beep_go_bin, beep_go_bin_size);
    DCFlushRange((void *)beep_ready_bin, beep_ready_bin_size);
}

/* Called every frame: starts the song again when it ends. */
void audio_music(bool playing)
{
    if (playing && !MP3Player_IsPlaying())
        MP3Player_PlayBuffer(music_mp3, music_mp3_size, NULL);
    else if (!playing && MP3Player_IsPlaying())
        MP3Player_Stop();
}

void audio_play(int sound)
{
    const void *data = sound == SOUND_GO ? beep_go_bin : beep_ready_bin;
    u32 size = sound == SOUND_GO ? beep_go_bin_size : beep_ready_bin_size;
    s32 voice = ASND_GetFirstUnusedVoice();

    /* Voice 0 belongs to the MP3 player. */
    if (voice > 0)
        ASND_SetVoice(voice, VOICE_MONO_16BIT, BEEP_RATE, 0, (void *)data, size,
                      BEEP_VOLUME, BEEP_VOLUME, NULL);
}

void audio_close(void)
{
    MP3Player_Stop();
    ASND_End();
}
