#include "ascension.h"
#include "raymath.h"

#include <stddef.h>

void InitAscension(Ascension *ascension)
{
    if (ascension == NULL)
        return;

    *ascension = (Ascension){0};
    ascension->progressLocation = -1;
    ascension->timeLocation = -1;
    ascension->resolutionLocation = -1;
    ascension->shader = LoadShader(0, "assets/shaders/ascension.fs");
    if (ascension->shader.id <= 0)
    {
        TraceLog(LOG_WARNING, "Ascension shader failed to load.");
        return;
    }

    ascension->progressLocation = GetShaderLocation(ascension->shader, "progress");
    ascension->timeLocation = GetShaderLocation(ascension->shader, "time");
    ascension->resolutionLocation = GetShaderLocation(ascension->shader, "resolution");
}

void StartAscension(Ascension *ascension, Vector3 playerPosition,
                    Vector3 sunPosition)
{
    if (ascension == NULL || ascension->active || ascension->completed)
        return;

    ascension->elapsed = 0.0f;
    ascension->flightStart = playerPosition;
    ascension->sunPosition = sunPosition;
    Vector3 direction = Vector3Normalize(
        Vector3Subtract(sunPosition, playerPosition));
    ascension->flightDestination = Vector3Subtract(
        sunPosition, Vector3Scale(direction, 12.0f));
    ascension->active = true;
}

void UpdateAscension(Ascension *ascension, float deltaTime)
{
    if (ascension == NULL)
        return;

    if (deltaTime < 0.0f)
        deltaTime = 0.0f;
    if (ascension->completed)
    {
        ascension->endingElapsed += deltaTime;
        return;
    }
    if (!ascension->active)
        return;

    ascension->elapsed += deltaTime;
    if (ascension->elapsed >= ASCENSION_DURATION)
    {
        ascension->elapsed = ASCENSION_DURATION;
        ascension->active = false;
        ascension->completed = true;
        ascension->endingElapsed = 0.0f;
    }
}

void DrawAscension(Ascension *ascension, Texture2D source,
                   Rectangle destination)
{
    if (ascension == NULL || source.id == 0)
        return;

    if (ascension->shader.id <= 0)
    {
        DrawTexturePro(source,
                       (Rectangle){0, 0, (float)source.width,
                                   -(float)source.height},
                       destination, (Vector2){0, 0}, 0.0f, WHITE);
        return;
    }

    float progress = ascension->elapsed / ASCENSION_DURATION;
    float time = (float)GetTime();
    Vector2 resolution = {(float)source.width, (float)source.height};
    if (ascension->progressLocation >= 0)
        SetShaderValue(ascension->shader, ascension->progressLocation,
                       &progress, SHADER_UNIFORM_FLOAT);
    if (ascension->timeLocation >= 0)
        SetShaderValue(ascension->shader, ascension->timeLocation,
                       &time, SHADER_UNIFORM_FLOAT);
    if (ascension->resolutionLocation >= 0)
        SetShaderValue(ascension->shader, ascension->resolutionLocation,
                       &resolution, SHADER_UNIFORM_VEC2);

    BeginShaderMode(ascension->shader);
    DrawTexturePro(source,
                   (Rectangle){0, 0, (float)source.width,
                               -(float)source.height},
                   destination, (Vector2){0, 0}, 0.0f, WHITE);
    EndShaderMode();
}

void UnloadAscension(Ascension *ascension)
{
    if (ascension == NULL)
        return;
    if (ascension->shader.id > 0)
        UnloadShader(ascension->shader);
    *ascension = (Ascension){0};
}
