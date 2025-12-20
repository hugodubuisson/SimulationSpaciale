#include "sim.h"
#include <math.h>
#include <string.h>

float Sim_Randf(float a, float b) {
    return a + ((float)GetRandomValue(0, 1000000) / 1000000.0f) * (b - a);
}

float Sim_VecLen(Vector3 v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static Color Sim_NiceColor(void) {
    Color p[] = {
        {255, 92,  92, 255}, {255, 159, 67, 255}, {255, 206, 86, 255},
        {72,  207, 173,255}, {54,  162, 235,255}, {153, 102, 255,255},
        {255, 99,  132,255}, {75,  192, 192,255}, {255, 205, 86,255}
    };
    return p[GetRandomValue(0, (int)(sizeof(p) / sizeof(p[0])) - 1)];
}

/* reset scene */
void Sim_Reset(SimState* s) {
    for (int i = 0; i < MAX_BODIES; i++) {
        s->bodies[i].alive = false;
        s->trailCount[i] = 0;
        s->trailHead[i] = 0;
    }

    s->bodyCount = 0;
    s->selectedIndex = -1;

    s->paused = false;
    s->timeScale = 1.0f;

    s->enteringTimeScale = false;
    snprintf(s->timeScaleBuf, sizeof(s->timeScaleBuf), "1.0");

    s->draggingDir = false;
    s->dragTarget = (Vector3){ 0 };

    s->collisionsEnabled = false;
    s->trailsEnabled = false;

    s->editingBody = false;
    s->editField = 0;
    for (int k = 0; k < 5; k++) s->editBuf[k][0] = 0;
}

/* gestion du background (etoiles) */
void Sim_InitStars(SimState* s, int w, int h) {
    for (int i = 0; i < STAR_COUNT; i++) {
        s->stars[i] = (Vector2){ (float)GetRandomValue(0, w), (float)GetRandomValue(0, h) };
        s->starB[i] = (unsigned char)GetRandomValue(150, 255);
    }
}

/* position souris sur plan horizontal */
bool Sim_MouseOnPlaneY(Camera3D cam, float yPlane, Vector3* out) {
    Ray r = GetMouseRay(GetMousePosition(), cam);
    if (fabsf(r.direction.y) < 1e-6f) return false;

    float t = (yPlane - r.position.y) / r.direction.y;
    if (t <= 0.0f) return false;

    out->x = r.position.x + r.direction.x * t;
    out->y = yPlane;
    out->z = r.position.z + r.direction.z * t;
    return true;
}

/* trajectoires */
void Sim_TrailPush(SimState* s, int id, Vector3 p) {
    unsigned short h = s->trailHead[id];
    s->trails[id][h] = p;

    h = (unsigned short)((h + 1) % TRAIL_LEN);
    s->trailHead[id] = h;
    if (s->trailCount[id] < TRAIL_LEN) s->trailCount[id]++;
}

/* creer une boule */
void Sim_AddBody(SimState* s, Vector3 p) {
    int idx = -1;
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) { idx = i; break; }
    }
    if (idx < 0) return;

    float m = Sim_Randf(MASS_MIN, MASS_MAX);
    float sp = Sim_Randf(SPEED_MIN, SPEED_MAX);

    float theta = Sim_Randf(0.0f, 2.0f * (float)M_PI);
    float u = Sim_Randf(-1.0f, 1.0f);
    float sphi = sqrtf(1.0f - u * u);
    Vector3 dir = (Vector3){ sphi * cosf(theta), u, sphi * sinf(theta) };

    float t = (m - MASS_MIN) / (MASS_MAX - MASS_MIN);
    t = t * t;

    s->bodies[idx].pos = p;
    s->bodies[idx].vel = (Vector3){ dir.x * sp, dir.y * sp, dir.z * sp };
    s->bodies[idx].mass = m;
    s->bodies[idx].radius = RADIUS_MIN + t * (RADIUS_MAX - RADIUS_MIN);
    s->bodies[idx].color = Sim_NiceColor();
    s->bodies[idx].alive = true;

    s->trailCount[idx] = 0;
    s->trailHead[idx] = 0;
    Sim_TrailPush(s, idx, p);

    s->bodyCount++;
}

/* selection */
int Sim_PickBody(SimState* s, Camera3D cam) {
    Ray ray = GetMouseRay(GetMousePosition(), cam);
    int best = -1;
    float bestD = 1e9f;

    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) continue;
        RayCollision col = GetRayCollisionSphere(ray, s->bodies[i].pos, s->bodies[i].radius);
        if (col.hit && col.distance < bestD) {
            bestD = col.distance;
            best = i;
        }
    }
    return best;
}

/* collisions */
static void Sim_SolveCollisions(SimState* s) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) continue;

        for (int j = i + 1; j < MAX_BODIES; j++) {
            if (!s->bodies[j].alive) continue;

            Vector3 dp = (Vector3){
                s->bodies[j].pos.x - s->bodies[i].pos.x,
                s->bodies[j].pos.y - s->bodies[i].pos.y,
                s->bodies[j].pos.z - s->bodies[i].pos.z
            };

            float rSum = s->bodies[i].radius + s->bodies[j].radius;
            float d2 = dp.x * dp.x + dp.y * dp.y + dp.z * dp.z;

            if (d2 <= 1e-12f || d2 >= rSum * rSum) continue;

            float d = sqrtf(d2);
            Vector3 n = (Vector3){ dp.x / d, dp.y / d, dp.z / d };

            /* separation */
            float pen = rSum - d;
            float invMi = 1.0f / (s->bodies[i].mass > 1e-6f ? s->bodies[i].mass : 1.0f);
            float invMj = 1.0f / (s->bodies[j].mass > 1e-6f ? s->bodies[j].mass : 1.0f);
            float invS = invMi + invMj;

            float moveI = pen * (invMi / invS);
            float moveJ = pen * (invMj / invS);

            s->bodies[i].pos.x -= n.x * moveI; s->bodies[i].pos.y -= n.y * moveI; s->bodies[i].pos.z -= n.z * moveI;
            s->bodies[j].pos.x += n.x * moveJ; s->bodies[j].pos.y += n.y * moveJ; s->bodies[j].pos.z += n.z * moveJ;

            /* rebond elastique */
            Vector3 rv = (Vector3){
                s->bodies[i].vel.x - s->bodies[j].vel.x,
                s->bodies[i].vel.y - s->bodies[j].vel.y,
                s->bodies[i].vel.z - s->bodies[j].vel.z
            };

            float relN = rv.x * n.x + rv.y * n.y + rv.z * n.z;
            if (relN > 0.0f) continue;

            float mi = s->bodies[i].mass;
            float mj = s->bodies[j].mass;
            float denom = mi + mj; if (denom < 1e-6f) denom = 1.0f;

            float ci = (2.0f * mj) / denom;
            float cj = (2.0f * mi) / denom;

            s->bodies[i].vel.x -= ci * relN * n.x; s->bodies[i].vel.y -= ci * relN * n.y; s->bodies[i].vel.z -= ci * relN * n.z;
            s->bodies[j].vel.x += cj * relN * n.x; s->bodies[j].vel.y += cj * relN * n.y; s->bodies[j].vel.z += cj * relN * n.z;
        }
    }
}

/* physique */
void Sim_StepPhysics(SimState* s, float dt) {
    for (int i = 0; i < MAX_BODIES; i++) {
        if (!s->bodies[i].alive) continue;

        if (DRAG > 0.0f) {
            s->bodies[i].vel.x *= (1.0f - DRAG * dt);
            s->bodies[i].vel.y *= (1.0f - DRAG * dt);
            s->bodies[i].vel.z *= (1.0f - DRAG * dt);
        }

        s->bodies[i].pos.x += s->bodies[i].vel.x * dt;
        s->bodies[i].pos.y += s->bodies[i].vel.y * dt;
        s->bodies[i].pos.z += s->bodies[i].vel.z * dt;

        float r = s->bodies[i].radius;

        /* rebonds murs */
        if (s->bodies[i].pos.x - r < -WORLD_HALF) { s->bodies[i].pos.x = -WORLD_HALF + r; s->bodies[i].vel.x *= -1.0f; }
        if (s->bodies[i].pos.x + r > WORLD_HALF) { s->bodies[i].pos.x = WORLD_HALF - r; s->bodies[i].vel.x *= -1.0f; }

        if (s->bodies[i].pos.y - r < -WORLD_HALF) { s->bodies[i].pos.y = -WORLD_HALF + r; s->bodies[i].vel.y *= -1.0f; }
        if (s->bodies[i].pos.y + r > WORLD_HALF) { s->bodies[i].pos.y = WORLD_HALF - r; s->bodies[i].vel.y *= -1.0f; }

        if (s->bodies[i].pos.z - r < -WORLD_HALF) { s->bodies[i].pos.z = -WORLD_HALF + r; s->bodies[i].vel.z *= -1.0f; }
        if (s->bodies[i].pos.z + r > WORLD_HALF) { s->bodies[i].pos.z = WORLD_HALF - r; s->bodies[i].vel.z *= -1.0f; }

        if (s->trailsEnabled) Sim_TrailPush(s, i, s->bodies[i].pos);
    }

    if (s->collisionsEnabled) Sim_SolveCollisions(s);
}
