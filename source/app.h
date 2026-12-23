#ifndef APP_H
#define APP_H

#include <stdbool.h>

typedef struct {
    bool left, right, up, down, jump, confirm_held;      /* held */
    bool move_left, move_right, move_up, move_down;      /* pressed, with repeat */
    bool confirm, back, pause, replay, quit;             /* pressed this frame */
} input;

void app_init(void);
bool app_frame(const input *in);      /* false once the player chooses the Wii Menu */
void app_shutdown(void);

#endif
