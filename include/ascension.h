#ifndef ASCENSION_H
#define ASCENSION_H

#include "raylib.h"
#include <stdbool.h>

#define ASCENSION_DURATION 20.0f

typedef struct Ascension
{
    Shader shader;
    int progressLocation;
    int timeLocation;
    int resolutionLocation;
    float elapsed;
    float endingElapsed;
    Vector3 flightStart;
    Vector3 flightDestination;
    Vector3 sunPosition;
    bool active;
    bool completed;
} Ascension;

void InitAscension(Ascension *ascension);
void StartAscension(Ascension *ascension, Vector3 playerPosition,
                    Vector3 sunPosition);
void UpdateAscension(Ascension *ascension, float deltaTime);
void DrawAscension(Ascension *ascension, Texture2D source,
                   Rectangle destination);
void UnloadAscension(Ascension *ascension);

#endif
