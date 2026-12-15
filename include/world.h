#ifndef WORLD_H
#define WORLD_H

#include "raylib.h"
#include <stdbool.h>

void WorldInit(void);
void WorldUpdate(Vector3 playerPosition);
void WorldDraw(void);
void WorldUnload(void);

float WorldGetHeight(float x, float z);
bool WorldRaycastTerrain(Ray ray, float maxDistance, Vector3 *hitPoint);

#endif
