#ifndef PLAYER_H
#define PLAYER_H

#include "raylib.h"

typedef struct
{
    Camera3D camera;
    float speed;
    Vector2 velocity;
    float verticalVelocity;
    bool grounded;
} Player;

void PlayerInit(Player *player);
void PlayerUpdate(Player *player);

#endif
