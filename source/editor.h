#ifndef EDITOR_H
#define EDITOR_H

#include "app.h"

typedef enum { EDITOR_STAY, EDITOR_PLAYTEST, EDITOR_EXIT } editor_result;

void editor_open(void);            /* loads the saved level, or makes a random one */
void editor_resume(void);          /* back from a playtest */
editor_result editor_frame(const input *in);

#endif
