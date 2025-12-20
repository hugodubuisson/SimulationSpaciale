#ifndef RENDER_H
#define RENDER_H

#include "config.h"

void Render_DrawBackground(SimState* s);
void Render_DrawWorld3D(SimState* s);
void Render_DrawHud(SimState* s);

void Render_DrawTimeScaleOverlay(SimState* s);
void Render_DrawEditorOverlay(SimState* s);

#endif
