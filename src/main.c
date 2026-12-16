#include "raylib.h"
#include "raymath.h"
#include "player.h"
#include "world.h"
#include "blur.h"
#include "weapon.h"
#include "enemy.h"

typedef struct
{
    int time;
    int cameraPosition;
    int cameraForward;
    int cameraRight;
    int cameraUp;
    int cameraFov;
    int aspectRatio;
    int cloudBaseY;
    int cloudTopY;
} CloudUniforms;

static void DrawSky(Shader shader, CloudUniforms uniforms,
                    RenderTexture2D target, Texture2D whiteTexture,
                    Camera3D camera)
{
    Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    Vector3 up = Vector3Normalize(Vector3CrossProduct(right, forward));
    float time = (float)GetTime();
    float aspectRatio = (float)target.texture.width / target.texture.height;
    float cloudBaseY = 30.0f;
    float cloudTopY = 90.0f;

    SetShaderValue(shader, uniforms.time, &time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, uniforms.cameraPosition, &camera.position, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, uniforms.cameraForward, &forward, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, uniforms.cameraRight, &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, uniforms.cameraUp, &up, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, uniforms.cameraFov, &camera.fovy, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, uniforms.aspectRatio, &aspectRatio, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, uniforms.cloudBaseY, &cloudBaseY, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, uniforms.cloudTopY, &cloudTopY, SHADER_UNIFORM_FLOAT);

    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginShaderMode(shader);
    DrawTexturePro(whiteTexture,
                   (Rectangle){0, 0, 1, 1},
                   (Rectangle){0, 0, (float)target.texture.width,
                               (float)target.texture.height},
                   (Vector2){0, 0}, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();

    DrawTexturePro(target.texture,
                   (Rectangle){0, 0, (float)target.texture.width,
                               -(float)target.texture.height},
                   (Rectangle){0, 0, (float)GetScreenWidth(),
                               (float)GetScreenHeight()},
                   (Vector2){0, 0}, 0.0f, WHITE);
}

int main(void)
{
    // Anti aliasing :)
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(1280, 720, "Whispers");
    SetTargetFPS(60);

    Shader shader = LoadShader("assets/shaders/cloud.vs", "assets/shaders/cloud.fs");
    CloudUniforms uniforms = {
        GetShaderLocation(shader, "time"),
        GetShaderLocation(shader, "cameraPosition"),
        GetShaderLocation(shader, "cameraForward"),
        GetShaderLocation(shader, "cameraRight"),
        GetShaderLocation(shader, "cameraUp"),
        GetShaderLocation(shader, "cameraFov"),
        GetShaderLocation(shader, "aspectRatio"),
        GetShaderLocation(shader, "cloudBaseY"),
        GetShaderLocation(shader, "cloudTopY")};

    Image whiteImg = GenImageColor(1, 1, WHITE);
    Texture2D whiteTex = LoadTextureFromImage(whiteImg);
    UnloadImage(whiteImg);
    RenderTexture2D skyTarget = LoadRenderTexture(
        GetScreenWidth() / 4, GetScreenHeight() / 4);
    SetTextureFilter(skyTarget.texture, TEXTURE_FILTER_BILINEAR);

    Player player;
    PlayerInit(&player);
    WorldInit();
    BlurInit();
    Weapon weapon;
    WeaponInit(&weapon, player.camera);
    EnemySystem enemies;
    EnemySystemInit(&enemies, player.camera.position);
    InitAudioDevice();
    Sound pistolShot = LoadSound("assets/audio/gun-shot.mp3");
    Sound pistolReload = LoadSound("assets/audio/gun-reload.mp3");
    DisableCursor();

    Mesh sunMesh = GenMeshSphere(9.0f, 16, 16);
    Model sunModel = LoadModelFromMesh(sunMesh);

    while (!WindowShouldClose())
    {
        PlayerUpdate(&player);
        WorldUpdate(player.camera.position);
        WeaponUpdate(&weapon, player.camera);
        EnemySystemUpdate(&enemies, &player, weapon.shotThisFrame);

        if (weapon.shotThisFrame)
        {
            for (int i = 0; i < EnemySystemCapacity(); i++)
            {
                Vector3 hitPoint;
                if (WeaponHitsBox(&weapon, EnemyGetBounds(&enemies, i), &hitPoint))
                    EnemyApplyDamage(&enemies, i, WeaponGetDamage(&weapon));
            }
        }

        if (weapon.shotThisFrame)
            PlaySound(pistolShot);

        if (weapon.reloadTrigger)
        {
            PlaySound(pistolReload);
            weapon.reloadTrigger = false;
        }

        Vector3 sunPosition = {
            player.camera.position.x + 72.0f,
            player.camera.position.y + 48.0f,
            player.camera.position.z - 120.0f};

        BeginDrawing();
        ClearBackground(BLACK);

        DrawSky(shader, uniforms, skyTarget, whiteTex, player.camera);

        BlurRenderItem(player.camera,
                       sunModel,
                       sunPosition, 1);

        BeginMode3D(player.camera);
        WorldDraw();
        EnemySystemDraw(&enemies);
        WeaponDrawWorld(&weapon);
        EndMode3D();

        BlurDraw();
        WeaponDrawHUD(&weapon);

        DrawRectangleRounded((Rectangle){16, 16, 465, 58}, 0.25f, 8,
                             (Color){25, 38, 42, 175});
        DrawText("WHISPERS", 30, 23, 20, (Color){238, 231, 206, 255});
        DrawText("WASD andar  SHIFT correr  ESPACO pular  M1 atirar  R recarregar",
                 30, 49, 10, (Color){220, 226, 219, 255});
        DrawFPS(GetScreenWidth() - 82, 20);
        DrawCircle(GetScreenWidth() / 2, GetScreenHeight() / 2,
                   2.0f, (Color){245, 242, 224, 190});

        EndDrawing();
    }

    EnableCursor();
    BlurUnload();
    UnloadTexture(whiteTex);
    UnloadRenderTexture(skyTarget);
    UnloadShader(shader);
    UnloadSound(pistolShot);
    CloseAudioDevice();
    WeaponUnload(&weapon);
    EnemySystemUnload(&enemies);
    WorldUnload();
    CloseWindow();
    return 0;
}
