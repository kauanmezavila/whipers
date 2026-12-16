
#include "raylib.h"
#include "raymath.h"
#include "player.h"
#include "world.h"

#include <math.h>

#define PLAYER_EYE_HEIGHT 1.4f
#define SPRINT_MULTIPLIER 5.0f
#define MOVE_ACCELERATION 7.0f
#define MOVE_FRICTION 5.0f
#define MOUSE_SENSITIVITY 0.003f
#define JUMP_SPEED 8.0f
#define GRAVITY 22.0f

void PlayerInit(Player *player)
{
    player->camera.position = (Vector3){0, 2, 6};
    player->camera.target = (Vector3){0, 2, 5};
    player->camera.up = (Vector3){0, 1, 0};
    player->camera.fovy = 75;
    player->camera.projection = CAMERA_PERSPECTIVE;

    player->speed = 5.0f;
    player->velocity = (Vector2){0};
    player->verticalVelocity = 0.0f;
    player->grounded = true;
    player->sprinting = false;
}

void PlayerUpdate(Player *player)
{
    float deltaTime = GetFrameTime();

    Vector2 mouseDelta = GetMouseDelta();
    Vector3 rotation = {
        mouseDelta.x * MOUSE_SENSITIVITY * RAD2DEG,
        mouseDelta.y * MOUSE_SENSITIVITY * RAD2DEG,
        0.0f};
    UpdateCameraPro(&player->camera, (Vector3){0}, rotation, 0.0f);

    Vector2 input = {0};
    if (IsKeyDown(KEY_W))
        input.y += 1.0f;
    if (IsKeyDown(KEY_S))
        input.y -= 1.0f;
    if (IsKeyDown(KEY_D))
        input.x += 1.0f;
    if (IsKeyDown(KEY_A))
        input.x -= 1.0f;

    if (Vector2LengthSqr(input) > 0.0f)
        input = Vector2Normalize(input);

    float targetSpeed = player->speed;
    player->sprinting = Vector2LengthSqr(input) > 0.0f &&
                        (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
    if (player->sprinting)
        targetSpeed *= SPRINT_MULTIPLIER;

    Vector2 desiredVelocity = {
        input.y * targetSpeed,
        input.x * targetSpeed};

    float response = Vector2LengthSqr(input) > 0.0f
                         ? MOVE_ACCELERATION
                         : MOVE_FRICTION;
    float blend = 1.0f - expf(-response * deltaTime);
    player->velocity = Vector2Lerp(player->velocity, desiredVelocity, blend);

    Vector3 movement = {
        player->velocity.x * deltaTime,
        player->velocity.y * deltaTime,
        0.0f};
    UpdateCameraPro(&player->camera, movement, (Vector3){0}, 0.0f);

    float groundHeight = WorldGetHeight(
        player->camera.position.x,
        player->camera.position.z);
    float floorHeight = groundHeight + PLAYER_EYE_HEIGHT;
    float previousCameraY = player->camera.position.y;

    if (player->camera.position.y <= floorHeight &&
        player->verticalVelocity <= 0.0f)
    {
        player->camera.position.y = floorHeight;
        player->verticalVelocity = 0.0f;
        player->grounded = true;
    }
    else
    {
        player->grounded = false;
    }

    if (player->grounded && IsKeyPressed(KEY_SPACE))
    {
        player->verticalVelocity = JUMP_SPEED;
        player->grounded = false;
    }

    if (!player->grounded)
    {
        player->verticalVelocity -= GRAVITY * deltaTime;
        player->camera.position.y +=
            player->verticalVelocity * deltaTime;

        if (player->camera.position.y <= floorHeight)
        {
            player->camera.position.y = floorHeight;
            player->verticalVelocity = 0.0f;
            player->grounded = true;
        }
    }

    player->camera.target.y +=
        player->camera.position.y - previousCameraY;
}
