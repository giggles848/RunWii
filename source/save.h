#ifndef SAVE_H
#define SAVE_H

#include <stdbool.h>
#include <stddef.h>

/* The same values the original keeps in its Flash cookie. */
typedef struct {
    int max_level, max_level_intense;
    double max_difficulty, max_difficulty_intense;
    int infinite_completions;
    int intensity;                     /* 0 normal, 1 fast, 2 intense */
    int song_muted, sound_muted;
    int costume;
} save_data;

extern save_data save;

void save_init(const char *program_path);
bool save_available(void);
bool save_write(void);
bool save_level(const char *text);
bool load_level(char *text, size_t size);

#endif
