#include "editor.h"
#include "sim.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ouvre editeur */
void Editor_Open(SimState* s) {
    if (s->selectedIndex < 0 || !s->bodies[s->selectedIndex].alive) return;

    Body* b = &s->bodies[s->selectedIndex];
    float sp = Sim_VecLen(b->vel);

    Vector3 dir = (sp > 1e-6f)
        ? (Vector3) { b->vel.x / sp, b->vel.y / sp, b->vel.z / sp }
    : (Vector3) { 1, 0, 0 };

    snprintf(s->editBuf[0], 32, "%.3f", sp);
    snprintf(s->editBuf[1], 32, "%.3f", b->radius);
    snprintf(s->editBuf[2], 32, "%.3f", dir.x);
    snprintf(s->editBuf[3], 32, "%.3f", dir.y);
    snprintf(s->editBuf[4], 32, "%.3f", dir.z);

    s->editField = 0;
    s->editingBody = true;
}

/* applique editeur */
void Editor_Apply(SimState* s) {
    if (s->selectedIndex < 0 || !s->bodies[s->selectedIndex].alive) { s->editingBody = false; return; }

    for (int k = 0; k < 5; k++) {
        for (size_t i = 0; i < strlen(s->editBuf[k]); i++) {
            if (s->editBuf[k][i] == ',') s->editBuf[k][i] = '.';
        }
    }

    float sp = (float)strtod(s->editBuf[0], NULL);
    float rad = (float)strtod(s->editBuf[1], NULL);
    float dx = (float)strtod(s->editBuf[2], NULL);
    float dy = (float)strtod(s->editBuf[3], NULL);
    float dz = (float)strtod(s->editBuf[4], NULL);

    if (sp < 0.0f) sp = 0.0f;
    if (sp > 2000.0f) sp = 2000.0f;

    if (rad < 0.05f) rad = 0.05f;
    if (rad > 20.0f) rad = 20.0f;

    float l = sqrtf(dx * dx + dy * dy + dz * dz);
    if (l < 1e-6f) { dx = 1.0f; dy = 0.0f; dz = 0.0f; l = 1.0f; }
    dx /= l; dy /= l; dz /= l;

    s->bodies[s->selectedIndex].radius = rad;
    s->bodies[s->selectedIndex].vel = (Vector3){ dx * sp, dy * sp, dz * sp };

    s->editingBody = false;
}

Rectangle Editor_BoxRect(void) {
    float w = 720.0f, h = 360.0f;
    return (Rectangle) { GetScreenWidth() / 2.0f - w / 2.0f, GetScreenHeight() / 2.0f - h / 2.0f, w, h };
}

Rectangle Editor_FieldRect(Rectangle box, int row) {
    float pad = 22.0f, titleH = 64.0f, rowH = 48.0f, labelW = 310.0f;
    float x = box.x + pad + labelW;
    float y = box.y + titleH + row * rowH + 8.0f;
    float w = box.width - (pad * 2 + labelW);
    return (Rectangle) { x, y, w, 34.0f };
}
