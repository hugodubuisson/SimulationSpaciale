#include "render.h"
#include "editor.h"
#include "sim.h"
#include <math.h>
#include <string.h>

/* fond etoiles */
void Render_DrawBackground(SimState* s) {
    ClearBackground((Color) { 3, 3, 10, 255 });
    for (int i = 0; i < STAR_COUNT; i++) {
        Color c = (Color){ s->starB[i], s->starB[i], s->starB[i], 255 };
        DrawPixelV(s->stars[i], c);
    }
}

/* trajectoires */
static void Render_DrawTrails3D(SimState* s) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) continue;

        unsigned short cnt = s->trailCount[i];
        if (cnt < 2) continue;

        unsigned short head = s->trailHead[i];
        unsigned short start = (unsigned short)((head + TRAIL_LEN - cnt) % TRAIL_LEN);

        for (unsigned short k = 1; k < cnt; k++) {
            unsigned short a = (unsigned short)((start + k - 1) % TRAIL_LEN);
            unsigned short b = (unsigned short)((start + k) % TRAIL_LEN);

            int alpha = 40 + (int)(160.0f * ((float)k / (float)cnt));
            Color c = s->bodies[i].color;
            c.a = (unsigned char)alpha;

            DrawLine3D(s->trails[i][a], s->trails[i][b], c);
            if ((k % 8) == 0) DrawSphere(s->trails[i][b], 0.12f, c);
        }
    }
}

void Render_DrawWorld3D(SimState* s) {
    if (s->trailsEnabled) Render_DrawTrails3D(s);

    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) continue;

        Color col = s->bodies[i].color;
        if (i == s->selectedIndex) {
            col = (Color){ 255,255,255,255 };
            DrawSphereWires(s->bodies[i].pos, s->bodies[i].radius * 1.2f, 10, 10, YELLOW);
        }

        DrawSphere(s->bodies[i].pos, s->bodies[i].radius, col);

        Vector3 tip = (Vector3){
            s->bodies[i].pos.x + s->bodies[i].vel.x * 0.05f,
            s->bodies[i].pos.y + s->bodies[i].vel.y * 0.05f,
            s->bodies[i].pos.z + s->bodies[i].vel.z * 0.05f
        };
        DrawLine3D(s->bodies[i].pos, tip, WHITE);
    }

    if (s->draggingDir && s->selectedIndex >= 0 && s->bodies[s->selectedIndex].alive) {
        DrawLine3D(s->bodies[s->selectedIndex].pos, s->dragTarget, YELLOW);
        DrawSphereWires(s->dragTarget, 0.3f, 8, 8, YELLOW);
    }
}

/* HUD */
void Render_DrawHud(SimState* s) {
    Rectangle p = (Rectangle){ 10, 10, 560, 200 };
    DrawRectangleRounded(p, 0.12f, 8, (Color) { 5, 5, 15, 220 });
    DrawRectangleRoundedLines(p, 0.12f, 8, (Color) { 120, 150, 255, 200 });

    int x = 24, y = 22;
    DrawText("CENTRE DE CONTROLE SPATIAL", x, y, 18, RAYWHITE); y += 26;
    DrawLine(x, y, x + 510, y, (Color) { 90, 110, 180, 255 }); y += 8;

    DrawText(TextFormat("OBJETS: %4d", s->bodyCount), x, y, 18, (Color) { 200, 220, 255, 255 }); y += 22;
    DrawText(TextFormat("VITESSE TEMPORELLE: x%.2f", s->timeScale), x, y, 18, (Color) { 255, 220, 140, 255 }); y += 22;

    DrawText(TextFormat("COLLISIONS: %s", s->collisionsEnabled ? "ACTIVEES" : "DESACTIVEES"),
        x, y, 18, s->collisionsEnabled ? GREEN : ORANGE); y += 22;

    DrawText(TextFormat("TRAJECTOIRES: %s", s->trailsEnabled ? "ACTIVEES" : "DESACTIVEES"),
        x, y, 18, s->trailsEnabled ? GREEN : ORANGE); y += 22;

    DrawText(TextFormat("ETAT: %s", s->paused ? "EN PAUSE" : "EN MARCHE"),
        x, y, 18, s->paused ? ORANGE : GREEN); y += 24;

    if (s->selectedIndex >= 0 && s->bodies[s->selectedIndex].alive)
        DrawText("OBJET SELECTIONNE", x, y, 20, (Color) { 180, 255, 180, 255 });
    else
        DrawText("AUCUN OBJET SELECTIONNE", x, y, 20, (Color) { 255, 180, 180, 255 });

    int cy = (int)(p.y + p.height + 8);
    DrawText("[CLIC GAUCHE] Ajouter/Selectionner   [CLIC DROIT] Direction (drag)", x, cy, 16, (Color) { 190, 190, 210, 255 });
    cy += 18;

    if (s->editingBody || s->enteringTimeScale) {
        DrawText("[E] Editer boule   [C] Fermer menu   [V] Vitesse temps   [K] Collisions   [T] Trajectoires   [R] Reinit   [ESPACE] Pause",
            x, cy, 16, (Color) { 190, 190, 210, 255 });
    }
    else {
        DrawText("[E] Editer boule   [V] Vitesse temps   [K] Collisions   [T] Trajectoires   [R] Reinit   [ESPACE] Pause",
            x, cy, 16, (Color) { 190, 190, 210, 255 });
    }
}

/* menu vitesse temps */
void Render_DrawTimeScaleOverlay(SimState* s) {
    if (!s->enteringTimeScale) return;

    Rectangle box = (Rectangle){ GetScreenWidth() / 2.0f - 210, GetScreenHeight() / 2.0f - 60, 420, 120 };
    DrawRectangleRounded(box, 0.08f, 8, Fade(BLACK, 0.7f));
    DrawRectangleRoundedLines(box, 0.08f, 8, Fade(RAYWHITE, 0.6f));

    int tx = (int)box.x + 18;
    int ty = (int)box.y + 16;
    DrawText("Entrer la vitesse du temps (x):", tx, ty, 20, RAYWHITE);

    Rectangle f = (Rectangle){ box.x + 16, box.y + 50, box.width - 32, 40 };
    DrawRectangleRec(f, Fade(RAYWHITE, 0.1f));
    DrawRectangleLinesEx(f, 2.0f, RAYWHITE);

    int textX = (int)f.x + 10, textY = (int)f.y + 9;
    DrawText(s->timeScaleBuf, textX, textY, 24, RAYWHITE);

    if (((int)(GetTime() * 2.0)) % 2 == 0) {
        int tw = MeasureText(s->timeScaleBuf, 24);
        DrawLine(textX + tw + 2, textY, textX + tw + 2, textY + 24, RAYWHITE);
    }

    DrawText("Entree = Valider   C = Annuler", tx, (int)(box.y + box.height - 28), 18, LIGHTGRAY);
}

/* editeur boule */
void Render_DrawEditorOverlay(SimState* s) {
    if (!s->editingBody) return;

    const char* labels[5] = {
        "Vitesse (0 a 2000)",
        "Rayon (0.05 a 20)",
        "Direction X (-1 a 1)",
        "Direction Y (-1 a 1)",
        "Direction Z (-1 a 1)"
    };

    Rectangle box = Editor_BoxRect();
    DrawRectangleRounded(box, 0.08f, 8, Fade(BLACK, 0.80f));
    DrawRectangleRoundedLines(box, 0.08f, 8, Fade(RAYWHITE, 0.65f));

    int tx = (int)box.x + 22;
    int ty = (int)box.y + 16;
    DrawText("EDITEUR DE BOULE (E)", tx, ty, 24, RAYWHITE);
    DrawLine(tx, ty + 30, tx + (int)box.width - 44, ty + 30, Fade(RAYWHITE, 0.35f));

    for (int i = 0; i < 5; i++) {
        float rowY = box.y + 64.0f + i * 48.0f;
        Color c = (i == s->editField) ? (Color) { 255, 220, 140, 255 } : (Color) { 190, 190, 210, 255 };
        DrawText(labels[i], (int)box.x + 22, (int)rowY + 14, 18, c);

        Rectangle r = Editor_FieldRect(box, i);
        DrawRectangleRec(r, Fade(RAYWHITE, (i == s->editField) ? 0.18f : 0.10f));
        DrawRectangleLinesEx(r, 2.0f, (i == s->editField) ? RAYWHITE : Fade(RAYWHITE, 0.50f));
        DrawText(s->editBuf[i], (int)r.x + 10, (int)r.y + 7, 18, RAYWHITE);

        if (i == s->editField && (((int)(GetTime() * 2.0)) % 2 == 0)) {
            int tw = MeasureText(s->editBuf[i], 18);
            int cx = (int)r.x + 10 + tw + 2;
            DrawLine(cx, (int)r.y + 6, cx, (int)r.y + 26, RAYWHITE);
        }
    }

    int by = (int)(box.y + box.height - 62);
    DrawText("Clic gauche sur un champ pour le selectionner.", (int)box.x + 22, by, 18, LIGHTGRAY);
    DrawText("Entree = Appliquer   C = Fermer", (int)box.x + 22, by + 22, 18, LIGHTGRAY);
}
