#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_BODIES 2000
#define MASS_MIN  1.0f
#define MASS_MAX  8.0f
#define SPEED_MIN 40.0f
#define SPEED_MAX 180.0f
#define FIXED_DT  (1.0f/120.0f)
#define DRAG 0.0f

#define RADIUS_MIN 0.3f
#define RADIUS_MAX 3.5f

#define WORLD_SIZE 200.0f
#define WORLD_HALF (WORLD_SIZE/2.0f)

#define STAR_COUNT 600

/* Trajectoires */
#define TRAIL_LEN 140

typedef struct {
    Vector3 pos, vel;
    float mass, radius;
    Color color;
    bool alive;
} Body;

static Body bodies[MAX_BODIES];
static int bodyCount = 0;
static int selectedBodyIndex = -1;

/* Etat general */
static bool isPaused = false;
static float simulationSpeed = 1.0f;

/* Saisie vitesse du temps */
static bool isEnteringTimeSpeed = false;
static char timeSpeedInput[32] = "1.0";

/* Drag direction (clic droit) */
static bool isDraggingDirection = false;
static Vector3 directionTargetPoint = { 0 };

/* Options */
static bool isCollisionEnabled = false;
static bool isTrailEnabled = false;

/* Mini editeur (E) */
static bool isBodyEditorOpen = false;
static int editorSelectedField = 0;
static char editorInputs[5][32];

/* Background etoiles */
static Vector2 starPositions[STAR_COUNT];
static unsigned char starBrightness[STAR_COUNT];

/* Trajectoires data */
static Vector3 bodyTrailPoints[MAX_BODIES][TRAIL_LEN];
static unsigned short bodyTrailCount[MAX_BODIES];
static unsigned short bodyTrailHead[MAX_BODIES];

/* ---------- petites fonctions utiles ---------- */
static float RandomFloat(float a, float b) {
    return a + ((float)GetRandomValue(0, 1000000) / 1000000.0f) * (b - a);
}
static float VectorLength3(Vector3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }

static Color RandomNiceColor(void) {
    Color palette[] = {
        {255, 92,  92, 255}, {255, 159, 67, 255}, {255, 206, 86, 255},
        {72,  207, 173,255}, {54,  162, 235,255}, {153, 102, 255,255},
        {255, 99,  132,255}, {75,  192, 192,255}, {255, 205, 86,255}
    };
    return palette[GetRandomValue(0, (int)(sizeof(palette) / sizeof(palette[0])) - 1)];
}

/* ---------- reset / init ---------- */
static void ResetWorld(void) {
    for (int i = 0; i < MAX_BODIES; i++) {
        bodies[i].alive = false;
        bodyTrailCount[i] = 0;
        bodyTrailHead[i] = 0;
    }

    bodyCount = 0;
    selectedBodyIndex = -1;

    isPaused = false;
    simulationSpeed = 1.0f;

    isEnteringTimeSpeed = false;
    isBodyEditorOpen = false;
    isDraggingDirection = false;

    isCollisionEnabled = false;
    isTrailEnabled = false;
}

/* gestion du background (etoiles) */
static void InitStars(int screenWidth, int screenHeight) {
    for (int i = 0; i < STAR_COUNT; i++) {
        starPositions[i] = (Vector2){ (float)GetRandomValue(0, screenWidth), (float)GetRandomValue(0, screenHeight) };
        starBrightness[i] = (unsigned char)GetRandomValue(150, 255);
    }
}
static void DrawSpaceBackground(void) {
    ClearBackground((Color) { 3, 3, 10, 255 });
    for (int i = 0; i < STAR_COUNT; i++) {
        Color c = (Color){ starBrightness[i], starBrightness[i], starBrightness[i], 255 };
        DrawPixelV(starPositions[i], c);
    }
}

/* position de la souris sur un plan horizontal */
static bool GetMousePointOnPlaneY(Camera3D camera, float yPlane, Vector3* outPoint) {
    Ray ray = GetMouseRay(GetMousePosition(), camera);
    if (fabsf(ray.direction.y) < 1e-6f) return false;

    float t = (yPlane - ray.position.y) / ray.direction.y;
    if (t <= 0.0f) return false;

    outPoint->x = ray.position.x + ray.direction.x * t;
    outPoint->y = yPlane;
    outPoint->z = ray.position.z + ray.direction.z * t;
    return true;
}

/* ---------- trajectoires ---------- */
static void PushTrailPoint(int bodyIndex, Vector3 point) {
    unsigned short head = bodyTrailHead[bodyIndex];
    bodyTrailPoints[bodyIndex][head] = point;
    head = (unsigned short)((head + 1) % TRAIL_LEN);
    bodyTrailHead[bodyIndex] = head;
    if (bodyTrailCount[bodyIndex] < TRAIL_LEN) bodyTrailCount[bodyIndex]++;
}

/* ---------- creation / selection ---------- */
static void AddBody(Vector3 spawnPos) {
    int freeIndex = -1;
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) { freeIndex = i; break; }
    }
    if (freeIndex < 0) return;

    float mass = RandomFloat(MASS_MIN, MASS_MAX);
    float speed = RandomFloat(SPEED_MIN, SPEED_MAX);

    /* direction aleatoire sur sphere */
    float theta = RandomFloat(0.0f, 2.0f * (float)M_PI);
    float u = RandomFloat(-1.0f, 1.0f);
    float s = sqrtf(1.0f - u * u);
    Vector3 direction = (Vector3){ s * cosf(theta), u, s * sinf(theta) };

    /* rayon: grosse variation visible */
    float normalizedMass = (mass - MASS_MIN) / (MASS_MAX - MASS_MIN);
    normalizedMass = normalizedMass * normalizedMass;

    bodies[freeIndex].pos = spawnPos;
    bodies[freeIndex].vel = (Vector3){ direction.x * speed, direction.y * speed, direction.z * speed };
    bodies[freeIndex].mass = mass;
    bodies[freeIndex].radius = RADIUS_MIN + normalizedMass * (RADIUS_MAX - RADIUS_MIN);
    bodies[freeIndex].color = RandomNiceColor();
    bodies[freeIndex].alive = true;

    bodyTrailCount[freeIndex] = 0;
    bodyTrailHead[freeIndex] = 0;
    PushTrailPoint(freeIndex, spawnPos);

    bodyCount++;
}

static int PickBodyUnderMouse(Camera3D camera) {
    Ray ray = GetMouseRay(GetMousePosition(), camera);
    int closestIndex = -1;
    float closestDist = 1e9f;

    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) continue;
        RayCollision hit = GetRayCollisionSphere(ray, bodies[i].pos, bodies[i].radius);
        if (hit.hit && hit.distance < closestDist) {
            closestDist = hit.distance;
            closestIndex = i;
        }
    }
    return closestIndex;
}

/* ---------- collisions ---------- */
static void SolveCollisions(void) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) continue;
        for (int j = i + 1; j < MAX_BODIES; j++) {
            if (!bodies[j].alive) continue;

            Vector3 deltaPos = (Vector3){
                bodies[j].pos.x - bodies[i].pos.x,
                bodies[j].pos.y - bodies[i].pos.y,
                bodies[j].pos.z - bodies[i].pos.z
            };

            float sumRadius = bodies[i].radius + bodies[j].radius;
            float dist2 = deltaPos.x * deltaPos.x + deltaPos.y * deltaPos.y + deltaPos.z * deltaPos.z;
            if (dist2 <= 1e-12f || dist2 >= sumRadius * sumRadius) continue;

            float dist = sqrtf(dist2);
            Vector3 normal = (Vector3){ deltaPos.x / dist, deltaPos.y / dist, deltaPos.z / dist };

            /* separation */
            float penetration = sumRadius - dist;
            float invMassA = 1.0f / (bodies[i].mass > 1e-6f ? bodies[i].mass : 1.0f);
            float invMassB = 1.0f / (bodies[j].mass > 1e-6f ? bodies[j].mass : 1.0f);
            float invMassSum = invMassA + invMassB;

            float moveA = penetration * (invMassA / invMassSum);
            float moveB = penetration * (invMassB / invMassSum);

            bodies[i].pos.x -= normal.x * moveA; bodies[i].pos.y -= normal.y * moveA; bodies[i].pos.z -= normal.z * moveA;
            bodies[j].pos.x += normal.x * moveB; bodies[j].pos.y += normal.y * moveB; bodies[j].pos.z += normal.z * moveB;

            /* rebond elastique sur la normale */
            Vector3 relativeVel = (Vector3){
                bodies[i].vel.x - bodies[j].vel.x,
                bodies[i].vel.y - bodies[j].vel.y,
                bodies[i].vel.z - bodies[j].vel.z
            };

            float relOnNormal = relativeVel.x * normal.x + relativeVel.y * normal.y + relativeVel.z * normal.z;
            if (relOnNormal > 0.0f) continue;

            float massA = bodies[i].mass, massB = bodies[j].mass;
            float denom = massA + massB; if (denom < 1e-6f) denom = 1.0f;

            float coefA = (2.0f * massB) / denom;
            float coefB = (2.0f * massA) / denom;

            bodies[i].vel.x -= coefA * relOnNormal * normal.x; bodies[i].vel.y -= coefA * relOnNormal * normal.y; bodies[i].vel.z -= coefA * relOnNormal * normal.z;
            bodies[j].vel.x += coefB * relOnNormal * normal.x; bodies[j].vel.y += coefB * relOnNormal * normal.y; bodies[j].vel.z += coefB * relOnNormal * normal.z;
        }
    }
}

/* ---------- physique ---------- */
static void StepPhysics(float dt) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) continue;

        if (DRAG > 0.0f) {
            bodies[i].vel.x *= (1.0f - DRAG * dt);
            bodies[i].vel.y *= (1.0f - DRAG * dt);
            bodies[i].vel.z *= (1.0f - DRAG * dt);
        }

        bodies[i].pos.x += bodies[i].vel.x * dt;
        bodies[i].pos.y += bodies[i].vel.y * dt;
        bodies[i].pos.z += bodies[i].vel.z * dt;

        float r = bodies[i].radius;

        /* rebonds sur les murs */
        if (bodies[i].pos.x - r < -WORLD_HALF) { bodies[i].pos.x = -WORLD_HALF + r; bodies[i].vel.x *= -1.0f; }
        if (bodies[i].pos.x + r > WORLD_HALF) { bodies[i].pos.x = WORLD_HALF - r; bodies[i].vel.x *= -1.0f; }

        if (bodies[i].pos.y - r < -WORLD_HALF) { bodies[i].pos.y = -WORLD_HALF + r; bodies[i].vel.y *= -1.0f; }
        if (bodies[i].pos.y + r > WORLD_HALF) { bodies[i].pos.y = WORLD_HALF - r; bodies[i].vel.y *= -1.0f; }

        if (bodies[i].pos.z - r < -WORLD_HALF) { bodies[i].pos.z = -WORLD_HALF + r; bodies[i].vel.z *= -1.0f; }
        if (bodies[i].pos.z + r > WORLD_HALF) { bodies[i].pos.z = WORLD_HALF - r; bodies[i].vel.z *= -1.0f; }

        /* enregistrement trajectoire */
        if (isTrailEnabled) PushTrailPoint(i, bodies[i].pos);
    }

    if (isCollisionEnabled) SolveCollisions();
}

/* ---------- rendu ---------- */
static void DrawTrails3D(void) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) continue;
        unsigned short count = bodyTrailCount[i];
        if (count < 2) continue;

        unsigned short head = bodyTrailHead[i];
        unsigned short start = (unsigned short)((head + TRAIL_LEN - count) % TRAIL_LEN);

        for (unsigned short k = 1; k < count; k++) {
            unsigned short a = (unsigned short)((start + k - 1) % TRAIL_LEN);
            unsigned short b = (unsigned short)((start + k) % TRAIL_LEN);

            int alpha = 40 + (int)(160.0f * ((float)k / (float)count));
            Color c = bodies[i].color; c.a = (unsigned char)alpha;

            DrawLine3D(bodyTrailPoints[i][a], bodyTrailPoints[i][b], c);
            if ((k % 8) == 0) DrawSphere(bodyTrailPoints[i][b], 0.12f, c);
        }
    }
}

static void DrawWorld3D(void) {
    if (isTrailEnabled) DrawTrails3D();

    for (int i = 0; i < MAX_BODIES; i++) {
        if (!bodies[i].alive) continue;

        Color col = bodies[i].color;
        if (i == selectedBodyIndex) {
            col = (Color){ 255,255,255,255 };
            DrawSphereWires(bodies[i].pos, bodies[i].radius * 1.2f, 10, 10, YELLOW);
        }

        DrawSphere(bodies[i].pos, bodies[i].radius, col);

        Vector3 tip = (Vector3){
            bodies[i].pos.x + bodies[i].vel.x * 0.05f,
            bodies[i].pos.y + bodies[i].vel.y * 0.05f,
            bodies[i].pos.z + bodies[i].vel.z * 0.05f
        };
        DrawLine3D(bodies[i].pos, tip, WHITE);
    }

    if (isDraggingDirection && selectedBodyIndex >= 0 && bodies[selectedBodyIndex].alive) {
        DrawLine3D(bodies[selectedBodyIndex].pos, directionTargetPoint, YELLOW);
        DrawSphereWires(directionTargetPoint, 0.3f, 8, 8, YELLOW);
    }
}

/* ---------- menus ---------- */
static void StartTimeScaleEntry(void) {
    snprintf(timeSpeedInput, sizeof(timeSpeedInput), "%.3f", simulationSpeed);
    isEnteringTimeSpeed = true;
}
static void ApplyTimeScaleEntry(void) {
    for (size_t i = 0; i < strlen(timeSpeedInput); i++) if (timeSpeedInput[i] == ',') timeSpeedInput[i] = '.';
    float v = (float)strtod(timeSpeedInput, NULL);
    if (v > 0.0f) {
        if (v < 0.05f) v = 0.05f;
        if (v > 50.0f) v = 50.0f;
        simulationSpeed = v;
    }
    isEnteringTimeSpeed = false;
}

static void StartEditor(void) {
    if (selectedBodyIndex < 0 || !bodies[selectedBodyIndex].alive) return;
    Body* b = &bodies[selectedBodyIndex];

    float speed = VectorLength3(b->vel);
    Vector3 dir = (speed > 1e-6f) ? (Vector3) { b->vel.x / speed, b->vel.y / speed, b->vel.z / speed } : (Vector3) { 1, 0, 0 };

    snprintf(editorInputs[0], 32, "%.3f", speed);
    snprintf(editorInputs[1], 32, "%.3f", b->radius);
    snprintf(editorInputs[2], 32, "%.3f", dir.x);
    snprintf(editorInputs[3], 32, "%.3f", dir.y);
    snprintf(editorInputs[4], 32, "%.3f", dir.z);

    editorSelectedField = 0;
    isBodyEditorOpen = true;
}

static void ApplyEditor(void) {
    if (selectedBodyIndex < 0 || !bodies[selectedBodyIndex].alive) { isBodyEditorOpen = false; return; }

    for (int k = 0; k < 5; k++)
        for (size_t i = 0; i < strlen(editorInputs[k]); i++)
            if (editorInputs[k][i] == ',') editorInputs[k][i] = '.';

    float speed = (float)strtod(editorInputs[0], NULL);
    float radius = (float)strtod(editorInputs[1], NULL);
    float dx = (float)strtod(editorInputs[2], NULL);
    float dy = (float)strtod(editorInputs[3], NULL);
    float dz = (float)strtod(editorInputs[4], NULL);

    if (speed < 0.0f) speed = 0.0f; if (speed > 2000.0f) speed = 2000.0f;
    if (radius < 0.05f) radius = 0.05f; if (radius > 20.0f) radius = 20.0f;

    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 1e-6f) { dx = 1.0f; dy = 0.0f; dz = 0.0f; len = 1.0f; }
    dx /= len; dy /= len; dz /= len;

    bodies[selectedBodyIndex].radius = radius;
    bodies[selectedBodyIndex].vel = (Vector3){ dx * speed, dy * speed, dz * speed };

    isBodyEditorOpen = false;
}

static Rectangle GetEditorBoxRect(void) {
    float w = 720.0f, h = 360.0f;
    return (Rectangle) { GetScreenWidth() / 2.0f - w / 2, GetScreenHeight() / 2.0f - h / 2, w, h };
}
static Rectangle GetEditorFieldRect(Rectangle box, int row) {
    float pad = 22.0f, titleH = 64.0f, rowH = 48.0f, labelW = 310.0f;
    float x = box.x + pad + labelW;
    float y = box.y + titleH + row * rowH + 8.0f;
    float w = box.width - (pad * 2 + labelW);
    return (Rectangle) { x, y, w, 34.0f };
}

static void DrawEditorOverlay(void) {
    const char* labels[5] = {
        "Vitesse (0 a 2000)",
        "Rayon (0.05 a 20)",
        "Direction X (-1 a 1)",
        "Direction Y (-1 a 1)",
        "Direction Z (-1 a 1)"
    };

    Rectangle box = GetEditorBoxRect();
    DrawRectangleRounded(box, 0.08f, 8, Fade(BLACK, 0.80f));
    DrawRectangleRoundedLines(box, 0.08f, 8, Fade(RAYWHITE, 0.65f));

    int tx = (int)box.x + 22;
    int ty = (int)box.y + 16;
    DrawText("EDITEUR DE BOULE (E)", tx, ty, 24, RAYWHITE);
    DrawLine(tx, ty + 30, tx + (int)box.width - 44, ty + 30, Fade(RAYWHITE, 0.35f));

    for (int i = 0; i < 5; i++) {
        float rowY = box.y + 64.0f + i * 48.0f;
        Color c = (i == editorSelectedField) ? (Color) { 255, 220, 140, 255 } : (Color) { 190, 190, 210, 255 };
        DrawText(labels[i], (int)box.x + 22, (int)rowY + 14, 18, c);

        Rectangle r = GetEditorFieldRect(box, i);
        DrawRectangleRec(r, Fade(RAYWHITE, (i == editorSelectedField) ? 0.18f : 0.10f));
        DrawRectangleLinesEx(r, 2.0f, (i == editorSelectedField) ? RAYWHITE : Fade(RAYWHITE, 0.50f));
        DrawText(editorInputs[i], (int)r.x + 10, (int)r.y + 7, 18, RAYWHITE);

        if (i == editorSelectedField && (((int)(GetTime() * 2.0)) % 2 == 0)) {
            int tw = MeasureText(editorInputs[i], 18);
            int cx = (int)r.x + 10 + tw + 2;
            DrawLine(cx, (int)r.y + 6, cx, (int)r.y + 26, RAYWHITE);
        }
    }

    int by = (int)(box.y + box.height - 62);
    DrawText("Clic gauche sur un champ pour le selectionner.", (int)box.x + 22, by, 18, LIGHTGRAY);
    DrawText("Entree = Appliquer   C = Fermer", (int)box.x + 22, by + 22, 18, LIGHTGRAY);
}

/* interface en haut a gauche */
static void DrawHud(void) {
    Rectangle panel = (Rectangle){ 10, 10, 560, 200 };
    DrawRectangleRounded(panel, 0.12f, 8, (Color) { 5, 5, 15, 220 });
    DrawRectangleRoundedLines(panel, 0.12f, 8, (Color) { 120, 150, 255, 200 });

    int x = 24, y = 22;
    DrawText("CENTRE DE CONTROLE SPATIAL", x, y, 18, RAYWHITE); y += 26;
    DrawLine(x, y, x + 510, y, (Color) { 90, 110, 180, 255 }); y += 8;

    DrawText(TextFormat("OBJETS: %4d", bodyCount), x, y, 18, (Color) { 200, 220, 255, 255 }); y += 22;
    DrawText(TextFormat("VITESSE TEMPORELLE: x%.2f", simulationSpeed), x, y, 18, (Color) { 255, 220, 140, 255 }); y += 22;

    DrawText(TextFormat("COLLISIONS: %s", isCollisionEnabled ? "ACTIVEES" : "DESACTIVEES"),
        x, y, 18, isCollisionEnabled ? GREEN : ORANGE); y += 22;

    DrawText(TextFormat("TRAJECTOIRES: %s", isTrailEnabled ? "ACTIVEES" : "DESACTIVEES"),
        x, y, 18, isTrailEnabled ? GREEN : ORANGE); y += 22;

    DrawText(TextFormat("ETAT: %s", isPaused ? "EN PAUSE" : "EN MARCHE"),
        x, y, 18, isPaused ? ORANGE : GREEN); y += 24;

    if (selectedBodyIndex >= 0 && bodies[selectedBodyIndex].alive)
        DrawText("OBJET SELECTIONNE", x, y, 20, (Color) { 180, 255, 180, 255 });
    else
        DrawText("AUCUN OBJET SELECTIONNE", x, y, 20, (Color) { 255, 180, 180, 255 });

    int cy = (int)(panel.y + panel.height + 8);
    DrawText("[CLIC GAUCHE] Ajouter/Selectionner   [CLIC DROIT] Direction (drag)", x, cy, 16, (Color) { 190, 190, 210, 255 });
    cy += 18;

    if (isBodyEditorOpen || isEnteringTimeSpeed) {
        DrawText("[E] Editer boule   [C] Fermer menu   [V] Vitesse temps   [K] Collisions   [T] Trajectoires   [R] Reinit   [ESPACE] Pause",
            x, cy, 16, (Color) { 190, 190, 210, 255 });
    }
    else {
        DrawText("[E] Editer boule   [V] Vitesse temps   [K] Collisions   [T] Trajectoires   [R] Reinit   [ESPACE] Pause",
            x, cy, 16, (Color) { 190, 190, 210, 255 });
    }
}

int main(void) {
    const int screenWidth = 1200, screenHeight = 800;
    InitWindow(screenWidth, screenHeight, "Simulation spatiale 3D - collisions (K) + trajectoires (T)");
    SetTargetFPS(240);

    Camera3D camera = { 0 };
    camera.position = (Vector3){ 60.0f, 60.0f, 60.0f };
    camera.target = (Vector3){ 0.0f, 0.0f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    SetRandomSeed((unsigned int)time(NULL));
    ResetWorld();
    InitStars(screenWidth, screenHeight);

    double accumulator = 0.0, prevTime = GetTime();

    while (!WindowShouldClose()) {

        if (!isBodyEditorOpen && !isEnteringTimeSpeed) {
            if (IsKeyPressed(KEY_SPACE)) isPaused = !isPaused;
            if (IsKeyPressed(KEY_R)) ResetWorld();
            if (IsKeyPressed(KEY_K)) isCollisionEnabled = !isCollisionEnabled;
            if (IsKeyPressed(KEY_T)) isTrailEnabled = !isTrailEnabled;
        }

        if (!isEnteringTimeSpeed && IsKeyPressed(KEY_E)) {
            if (isBodyEditorOpen) isBodyEditorOpen = false;
            else StartEditor();
        }

        if (isBodyEditorOpen) {
            if (IsKeyPressed(KEY_C)) isBodyEditorOpen = false;
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) ApplyEditor();

            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                Rectangle box = GetEditorBoxRect();
                Vector2 mp = GetMousePosition();
                for (int i = 0; i < 5; i++) {
                    if (CheckCollisionPointRec(mp, GetEditorFieldRect(box, i))) { editorSelectedField = i; break; }
                }
            }

            int ch;
            while ((ch = GetCharPressed()) > 0) {
                if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',' || ch == '-') {
                    size_t len = strlen(editorInputs[editorSelectedField]);
                    if (len + 1 < sizeof(editorInputs[0])) {
                        editorInputs[editorSelectedField][len] = (char)ch;
                        editorInputs[editorSelectedField][len + 1] = 0;
                    }
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                size_t len = strlen(editorInputs[editorSelectedField]);
                if (len) editorInputs[editorSelectedField][len - 1] = 0;
            }
        }
        else {
            if (!isEnteringTimeSpeed && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                int picked = PickBodyUnderMouse(camera);
                if (picked >= 0) selectedBodyIndex = picked;
                else {
                    Vector3 spawnPos;
                    if (GetMousePointOnPlaneY(camera, 0.0f, &spawnPos)) AddBody(spawnPos);
                }
            }

            if (!isEnteringTimeSpeed && IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
                if (selectedBodyIndex >= 0 && bodies[selectedBodyIndex].alive) {
                    Vector3 pos;
                    if (GetMousePointOnPlaneY(camera, bodies[selectedBodyIndex].pos.y, &pos)) {
                        isDraggingDirection = true;
                        directionTargetPoint = pos;
                    }
                }
            }
            if (isDraggingDirection && IsMouseButtonDown(MOUSE_RIGHT_BUTTON)) {
                if (selectedBodyIndex >= 0 && bodies[selectedBodyIndex].alive) {
                    Vector3 pos;
                    if (GetMousePointOnPlaneY(camera, bodies[selectedBodyIndex].pos.y, &pos))
                        directionTargetPoint = pos;
                }
            }
            if (isDraggingDirection && IsMouseButtonReleased(MOUSE_RIGHT_BUTTON)) {
                if (selectedBodyIndex >= 0 && bodies[selectedBodyIndex].alive) {
                    Body* b = &bodies[selectedBodyIndex];
                    Vector3 newDir = (Vector3){
                        directionTargetPoint.x - b->pos.x,
                        directionTargetPoint.y - b->pos.y,
                        directionTargetPoint.z - b->pos.z
                    };
                    float dirLen = VectorLength3(newDir);
                    float speed = VectorLength3(b->vel);

                    if (dirLen > 1e-4f) {
                        newDir.x /= dirLen; newDir.y /= dirLen; newDir.z /= dirLen;
                        b->vel = (Vector3){ newDir.x * speed, newDir.y * speed, newDir.z * speed };
                    }
                }
                isDraggingDirection = false;
            }

            if (!isEnteringTimeSpeed && IsKeyPressed(KEY_V)) StartTimeScaleEntry();

            if (isEnteringTimeSpeed) {
                int ch;
                while ((ch = GetCharPressed()) > 0) {
                    if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',') {
                        size_t len = strlen(timeSpeedInput);
                        if (len + 1 < sizeof(timeSpeedInput)) {
                            timeSpeedInput[len] = (char)ch;
                            timeSpeedInput[len + 1] = 0;
                        }
                    }
                }
                if (IsKeyPressed(KEY_BACKSPACE)) {
                    size_t len = strlen(timeSpeedInput);
                    if (len) timeSpeedInput[len - 1] = 0;
                }
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) ApplyTimeScaleEntry();
                if (IsKeyPressed(KEY_C)) isEnteringTimeSpeed = false;
            }
        }

        double now = GetTime();
        accumulator += (now - prevTime);
        prevTime = now;

        if (!isPaused && !isBodyEditorOpen) {
            while (accumulator >= FIXED_DT) {
                StepPhysics(FIXED_DT * simulationSpeed);
                accumulator -= FIXED_DT;
            }
        }
        else accumulator = 0.0;

        BeginDrawing();
        DrawSpaceBackground();

        BeginMode3D(camera);
        DrawWorld3D();
        EndMode3D();

        DrawHud();

        if (isEnteringTimeSpeed) {
            Rectangle box = (Rectangle){ GetScreenWidth() / 2.0f - 210, GetScreenHeight() / 2.0f - 60, 420, 120 };
            DrawRectangleRounded(box, 0.08f, 8, Fade(BLACK, 0.7f));
            DrawRectangleRoundedLines(box, 0.08f, 8, Fade(RAYWHITE, 0.6f));

            int tx = (int)box.x + 18;
            int ty = (int)box.y + 16;
            DrawText("Entrer la vitesse du temps (x):", tx, ty, 20, RAYWHITE);

            Rectangle field = (Rectangle){ box.x + 16, box.y + 50, box.width - 32, 40 };
            DrawRectangleRec(field, Fade(RAYWHITE, 0.1f));
            DrawRectangleLinesEx(field, 2.0f, RAYWHITE);

            int textX = (int)field.x + 10, textY = (int)field.y + 9;
            DrawText(timeSpeedInput, textX, textY, 24, RAYWHITE);

            if (((int)(GetTime() * 2.0)) % 2 == 0) {
                int tw = MeasureText(timeSpeedInput, 24);
                DrawLine(textX + tw + 2, textY, textX + tw + 2, textY + 24, RAYWHITE);
            }

            DrawText("Entree = Valider   C = Annuler", tx, (int)(box.y + box.height - 28), 18, LIGHTGRAY);
        }

        if (isBodyEditorOpen) DrawEditorOverlay();

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
