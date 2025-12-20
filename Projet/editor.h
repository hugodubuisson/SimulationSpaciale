#ifndef EDITOR_H
#define EDITOR_H

#include "config.h"

void Editor_Open(SimState* s);
void Editor_Apply(SimState* s);

/* UI rectangles editeur */
Rectangle Editor_BoxRect(void);
Rectangle Editor_FieldRect(Rectangle box, int row);

#endif
