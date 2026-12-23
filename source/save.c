/* Progress and the editor's level, stored next to the program on SD or USB. */
#include <fat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "save.h"

save_data save = { 1, 1, 20, 20, 0, 0, 0, 0, 0 };

static bool mounted;
static char folder[256] = "sd:/apps/RunWii";

void save_init(const char *program_path)
{
    mounted = fatInitDefault();
    if (!mounted)
        return;

    /* The Homebrew Channel passes the path of boot.dol. */
    if (program_path && strchr(program_path, ':')) {
        const char *slash = strrchr(program_path, '/');
        if (slash && (size_t)(slash - program_path) < sizeof(folder)) {
            memcpy(folder, program_path, slash - program_path);
            folder[slash - program_path] = 0;
        }
    } else {
        mkdir("sd:/apps", 0777);
        mkdir(folder, 0777);
    }

    char path[300];
    snprintf(path, sizeof(path), "%s/save.txt", folder);
    FILE *f = fopen(path, "r");
    if (!f) {
        /* A write that was interrupted leaves only the temporary file. */
        snprintf(path, sizeof(path), "%s/save.tmp", folder);
        f = fopen(path, "r");
    }
    if (!f)
        return;
    char line[96], key[48];
    double value;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%47[^=]=%lf", key, &value) != 2 || value != value)
            continue;
        if (!strcmp(key, "maxAdvLevel"))           save.max_level = (int)value;
        else if (!strcmp(key, "maxAdvLevelInt"))   save.max_level_intense = (int)value;
        else if (!strcmp(key, "maxDifficulty"))    save.max_difficulty = value;
        else if (!strcmp(key, "maxDifficultyInt")) save.max_difficulty_intense = value;
        else if (!strcmp(key, "infCompletions"))   save.infinite_completions = (int)value;
        else if (!strcmp(key, "intensity"))        save.intensity = (int)value;
        else if (!strcmp(key, "songMuted"))        save.song_muted = value != 0;
        else if (!strcmp(key, "soundMuted"))       save.sound_muted = value != 0;
        else if (!strcmp(key, "costumeSelected"))  save.costume = (int)value;
    }
    fclose(f);
}

bool save_available(void)
{
    return mounted;
}

/* Write to a temporary file first so a power cut cannot lose everything. */
static bool write_file(const char *name, const char *text)
{
    if (!mounted)
        return false;
    char path[300], temp[300];
    snprintf(path, sizeof(path), "%s/%s.txt", folder, name);
    snprintf(temp, sizeof(temp), "%s/%s.tmp", folder, name);
    FILE *f = fopen(temp, "w");
    if (!f)
        return false;
    bool ok = fputs(text, f) >= 0;
    ok = fclose(f) == 0 && ok;
    if (!ok)
        return false;
    remove(path);
    return rename(temp, path) == 0;
}

bool save_write(void)
{
    char text[512];
    snprintf(text, sizeof(text),
             "maxAdvLevel=%d\nmaxAdvLevelInt=%d\nmaxDifficulty=%f\nmaxDifficultyInt=%f\n"
             "infCompletions=%d\nintensity=%d\nsongMuted=%d\nsoundMuted=%d\ncostumeSelected=%d\n",
             save.max_level, save.max_level_intense, save.max_difficulty, save.max_difficulty_intense,
             save.infinite_completions, save.intensity, save.song_muted, save.sound_muted, save.costume);
    return write_file("save", text);
}

bool save_level(const char *text)
{
    return write_file("level", text);
}

bool load_level(char *text, size_t size)
{
    if (!mounted)
        return false;
    char path[300];
    snprintf(path, sizeof(path), "%s/level.txt", folder);
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    size_t n = fread(text, 1, size - 1, f);
    fclose(f);
    while (n && (text[n - 1] == '\n' || text[n - 1] == '\r' || text[n - 1] == ' '))
        n--;
    text[n] = 0;
    return n > 0;
}
