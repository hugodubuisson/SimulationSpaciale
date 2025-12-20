#ifndef CONFIG_H
#define CONFIG_H

#include "raylib.h"
#include <stdbool.h>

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

/* Etat global */
typedef struct {
    Body bodies[MAX_BODIES];
    int bodyCount;
    int selectedIndex;

    bool paused;
    float timeScale;

    /* saisie vitesse du temps (V) */
    bool enteringTimeScale;
    char timeScaleBuf[32];

    /* drag direction (clic droit) */
    bool draggingDir;
    Vector3 dragTarget;

    /* options */
    bool collisionsEnabled;
    bool trailsEnabled;

    /* editeur boule (E) */
    bool editingBody;
    int editField;          /* 0..4 */
    char editBuf[5][32];    /* vitesse, rayon, dirx, diry, dirz */

    /* background etoiles */
    Vector2 stars[STAR_COUNT];
    unsigned char starB[STAR_COUNT];

    /* trajectoires */
    Vector3 trails[MAX_BODIES][TRAIL_LEN];
    unsigned short trailCount[MAX_BODIES];
    unsigned short trailHead[MAX_BODIES];
} SimState;

#endif
