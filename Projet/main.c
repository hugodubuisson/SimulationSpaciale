#include "raylib.h"
#include "config.h"
#include "sim.h"
#include "editor.h"
#include "render.h"

#include <stdlib.h> 
#include <stdio.h>
#include <time.h>
#include <string.h>

static SimState sim;

int main(void) {
    const int W = 1200, H = 800;
    InitWindow(W, H, "Simulation spatiale 3D - collisions (K) + trajectoires (T)");
    SetTargetFPS(240);

    Camera3D cam = { 0 };
    cam.position = (Vector3){ 60.0f, 60.0f, 60.0f };
    cam.target = (Vector3){ 0.0f, 0.0f, 0.0f };
    cam.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    cam.fovy = 45.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    SetRandomSeed((unsigned int)time(NULL));
    Sim_Reset(&sim);
    Sim_InitStars(&sim, W, H);

    double acc = 0.0, prev = GetTime();

    while (!WindowShouldClose()) {

        /* raccourcis globaux */
        if (!sim.editingBody && !sim.enteringTimeScale) {
            if (IsKeyPressed(KEY_SPACE)) sim.paused = !sim.paused;
            if (IsKeyPressed(KEY_R)) Sim_Reset(&sim);
            if (IsKeyPressed(KEY_K)) sim.collisionsEnabled = !sim.collisionsEnabled;
            if (IsKeyPressed(KEY_T)) sim.trailsEnabled = !sim.trailsEnabled;
        }

        /* ouvrir/fermer editeur (E) */
        if (!sim.enteringTimeScale && IsKeyPressed(KEY_E)) {
            if (sim.editingBody) sim.editingBody = false;
            else Editor_Open(&sim);
        }

        if (sim.editingBody) {
            if (IsKeyPressed(KEY_C)) sim.editingBody = false;
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) Editor_Apply(&sim);

            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                Rectangle box = Editor_BoxRect();
                Vector2 mp = GetMousePosition();
                for (int i = 0; i < 5; i++) {
                    if (CheckCollisionPointRec(mp, Editor_FieldRect(box, i))) {
                        sim.editField = i;
                        break;
                    }
                }
            }

            int ch;
            while ((ch = GetCharPressed()) > 0) {
                if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',' || ch == '-') {
                    size_t len = strlen(sim.editBuf[sim.editField]);
                    if (len + 1 < sizeof(sim.editBuf[0])) {
                        sim.editBuf[sim.editField][len] = (char)ch;
                        sim.editBuf[sim.editField][len + 1] = 0;
                    }
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                size_t len = strlen(sim.editBuf[sim.editField]);
                if (len) sim.editBuf[sim.editField][len - 1] = 0;
            }
        }
        else {
            /* clic gauche : selection ou ajout */
            if (!sim.enteringTimeScale && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                int p = Sim_PickBody(&sim, cam);
                if (p >= 0) sim.selectedIndex = p;
                else {
                    Vector3 pos;
                    if (Sim_MouseOnPlaneY(cam, 0.0f, &pos)) Sim_AddBody(&sim, pos);
                }
            }

            /* clic droit : changer direction (drag) */
            if (!sim.enteringTimeScale && IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
                if (sim.selectedIndex >= 0 && sim.bodies[sim.selectedIndex].alive) {
                    Vector3 pos;
                    if (Sim_MouseOnPlaneY(cam, sim.bodies[sim.selectedIndex].pos.y, &pos)) {
                        sim.draggingDir = true;
                        sim.dragTarget = pos;
                    }
                }
            }

            if (sim.draggingDir && IsMouseButtonDown(MOUSE_RIGHT_BUTTON)) {
                if (sim.selectedIndex >= 0 && sim.bodies[sim.selectedIndex].alive) {
                    Vector3 pos;
                    if (Sim_MouseOnPlaneY(cam, sim.bodies[sim.selectedIndex].pos.y, &pos))
                        sim.dragTarget = pos;
                }
            }

            if (sim.draggingDir && IsMouseButtonReleased(MOUSE_RIGHT_BUTTON)) {
                if (sim.selectedIndex >= 0 && sim.bodies[sim.selectedIndex].alive) {
                    Body* b = &sim.bodies[sim.selectedIndex];
                    Vector3 d = (Vector3){
                        sim.dragTarget.x - b->pos.x,
                        sim.dragTarget.y - b->pos.y,
                        sim.dragTarget.z - b->pos.z
                    };

                    float l = Sim_VecLen(d);
                    float sp = Sim_VecLen(b->vel);
                    if (l > 1e-4f) {
                        d.x /= l; d.y /= l; d.z /= l;
                        b->vel = (Vector3){ d.x * sp, d.y * sp, d.z * sp };
                    }
                }
                sim.draggingDir = false;
            }

            /* menu vitesse temps (V) */
            if (!sim.enteringTimeScale && IsKeyPressed(KEY_V)) {
                snprintf(sim.timeScaleBuf, sizeof(sim.timeScaleBuf), "%.3f", sim.timeScale);
                sim.enteringTimeScale = true;
            }

            if (sim.enteringTimeScale) {
                int ch;
                while ((ch = GetCharPressed()) > 0) {
                    if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',') {
                        size_t len = strlen(sim.timeScaleBuf);
                        if (len + 1 < sizeof(sim.timeScaleBuf)) {
                            sim.timeScaleBuf[len] = (char)ch;
                            sim.timeScaleBuf[len + 1] = 0;
                        }
                    }
                }
                if (IsKeyPressed(KEY_BACKSPACE)) {
                    size_t len = strlen(sim.timeScaleBuf);
                    if (len) sim.timeScaleBuf[len - 1] = 0;
                }
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                    for (size_t i = 0; i < strlen(sim.timeScaleBuf); i++)
                        if (sim.timeScaleBuf[i] == ',') sim.timeScaleBuf[i] = '.';

                    float v = (float)strtod(sim.timeScaleBuf, NULL);
                    if (v > 0.0f) {
                        if (v < 0.05f) v = 0.05f;
                        if (v > 50.0f) v = 50.0f;
                        sim.timeScale = v;
                    }
                    sim.enteringTimeScale = false;
                }
                if (IsKeyPressed(KEY_C)) sim.enteringTimeScale = false;
            }
        }

        /* dt fixe */
        double now = GetTime();
        acc += (now - prev);
        prev = now;

        if (!sim.paused && !sim.editingBody) {
            while (acc >= FIXED_DT) {
                Sim_StepPhysics(&sim, FIXED_DT * sim.timeScale);
                acc -= FIXED_DT;
            }
        }
        else {
            acc = 0.0;
        }

        /* rendu */
        BeginDrawing();
        Render_DrawBackground(&sim);

        BeginMode3D(cam);
        Render_DrawWorld3D(&sim);
        EndMode3D();

        Render_DrawHud(&sim);
        Render_DrawTimeScaleOverlay(&sim);
        Render_DrawEditorOverlay(&sim);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
