#ifndef SIM_H
#define SIM_H

#include "config.h"

float Sim_Randf(float a, float b);
float Sim_VecLen(Vector3 v);

void Sim_Reset(SimState* s);
void Sim_InitStars(SimState* s, int w, int h);

bool Sim_MouseOnPlaneY(Camera3D cam, float yPlane, Vector3* out);
int  Sim_PickBody(SimState* s, Camera3D cam);

void Sim_AddBody(SimState* s, Vector3 p);
void Sim_StepPhysics(SimState* s, float dt);

void Sim_TrailPush(SimState* s, int id, Vector3 p);

#endif
