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
}

int main(void)
{
    InitWindow(1280, 720, "Whispers");
    SetTargetFPS(60);

    Shader cloudShader = LoadShader("assets/shaders/cloud.vs", "assets/shaders/cloud.fs");
    Shader deathShader = {0};
    Shader dashShader = LoadShader(0, "assets/shaders/dash.fs");
    Shader plainShader = LoadShader(0, "assets/shaders/plain.fs");
    int deathTimeLocation = -1;
    int dashTimeLocation = -1;
    int dashProgressLocation = -1;
    int dashDirectionLocation = -1;
    int plainTimeLocation = -1;
    int plainProgressLocation = -1;
    int plainDirectionLocation = -1;
    if (dashShader.id > 0)
    {
        dashTimeLocation = GetShaderLocation(dashShader, "time");
        dashProgressLocation = GetShaderLocation(dashShader, "dashProgress");
        dashDirectionLocation = GetShaderLocation(dashShader, "dashDirection");
    }
    else
    {
        TraceLog(LOG_WARNING, "Dash shader failed to load; dash will work without its visual effect.");
    }
    if (plainShader.id > 0)
    {
        plainTimeLocation = GetShaderLocation(plainShader, "time");
        plainProgressLocation = GetShaderLocation(plainShader, "dashProgress");
        plainDirectionLocation = GetShaderLocation(plainShader, "dashDirection");
    }
    else
    {
        TraceLog(LOG_WARNING, "Plain camera shader failed to load.");
    }
    CloudUniforms uniforms = {
        GetShaderLocation(cloudShader, "time"),
        GetShaderLocation(cloudShader, "cameraPosition"),
        GetShaderLocation(cloudShader, "cameraForward"),
        GetShaderLocation(cloudShader, "cameraRight"),
        GetShaderLocation(cloudShader, "cameraUp"),
        GetShaderLocation(cloudShader, "cameraFov"),
        GetShaderLocation(cloudShader, "aspectRatio"),
        GetShaderLocation(cloudShader, "cloudBaseY"),
        GetShaderLocation(cloudShader, "cloudTopY")};

    Image whiteImage = GenImageColor(1, 1, WHITE);
    Texture2D whiteTexture = LoadTextureFromImage(whiteImage);
    UnloadImage(whiteImage);
    RenderTexture2D skyTarget = LoadRenderTexture(
        GetScreenWidth() / 4, GetScreenHeight() / 4);
    SetTextureFilter(skyTarget.texture, TEXTURE_FILTER_BILINEAR);
    RenderTexture2D gameTarget = LoadRenderTexture(
        GetScreenWidth(), GetScreenHeight());
    RenderTexture2D cameraTarget = LoadRenderTexture(
        GetScreenWidth(), GetScreenHeight());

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
    Music musicAmbient = LoadMusicStream("assets/audio/ambient.mp3");
    Music musicDeath = LoadMusicStream("assets/audio/death.mp3");
    PlayMusicStream(musicAmbient);
    PlayMusicStream(musicDeath);
    DisableCursor();

    Mesh sunMesh = GenMeshSphere(9.0f, 16, 16);
    Model sunModel = LoadModelFromMesh(sunMesh);

    bool playerDead = false;
    double playerDeathTime = 0.0;

    int enemyCounter = 0;

    while (!WindowShouldClose())
    {
        if (IsKeyPressed(KEY_F11))
            ToggleFullscreen();

        if (!playerDead)
        {
            UpdateMusicStream(musicAmbient);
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
                PlaySound(pistolShot);
            }

            if (weapon.reloadTrigger)
            {
                PlaySound(pistolReload);
                weapon.reloadTrigger = false;
            }

            for (int i = 0; i < EnemySystemCapacity(); i++)
            {
                unsigned int events = EnemyConsumeEvents(&enemies, i);
                if (events & ENEMY_EVENT_DIED)
                {
                    enemyCounter++;
                    TraceLog(LOG_INFO, "Enemie %d died.", i);
                }

                if (events & ENEMY_EVENT_ATTACK_READY)
                {
                    if (!EnemyIsActive(&enemies, i))
                        continue;
                    playerDead = true;
                    playerDeathTime = GetTime();
                    deathShader = LoadShader(0, "assets/shaders/death.fs");
                    if (deathShader.id == 0)
                        TraceLog(LOG_WARNING, "Death shader failed to load; showing the scene without its filter.");
                    else
                        deathTimeLocation = GetShaderLocation(deathShader, "time");
                    break;
                }
            }
        }

        Vector3 sunPosition = {
            player.camera.position.x + 72.0f,
            player.camera.position.y + 48.0f,
            player.camera.position.z - 120.0f};

        BeginDrawing();
        DrawSky(cloudShader, uniforms, skyTarget, whiteTexture, player.camera);
        BlurRenderItem(player.camera, sunModel, sunPosition, 1.0f);

        BeginTextureMode(gameTarget);
        ClearBackground(BLACK);
        DrawTexturePro(skyTarget.texture,
                       (Rectangle){0, 0, (float)skyTarget.texture.width,
                                   -(float)skyTarget.texture.height},
                       (Rectangle){0, 0, (float)gameTarget.texture.width,
                                   (float)gameTarget.texture.height},
                       (Vector2){0, 0}, 0.0f, WHITE);

        BeginMode3D(player.camera);
        WorldDraw();
        EnemySystemDraw(&enemies);
        WeaponDrawWorld(&weapon);
        EndMode3D();

        BlurDraw(gameTarget.texture.width, gameTarget.texture.height);
        WeaponDrawHUD(&weapon, gameTarget.texture.width,
                      gameTarget.texture.height);
        DrawRectangleRounded((Rectangle){16, 16, 465, 58}, 0.25f, 8,
                             (Color){25, 38, 42, 175});
        DrawText("- Don't miss any of them", 30, 23, 20, (Color){238, 231, 206, 255});
        DrawText(TextFormat("%02i / 200", enemyCounter),
                 30, 49, 15, (Color){220, 226, 219, 255});
        DrawFPS(gameTarget.texture.width - 82, 20);
        DrawCircle(gameTarget.texture.width / 2, gameTarget.texture.height / 2,
                   2.0f, (Color){245, 242, 224, 190});
        EndTextureMode();

        Rectangle gameSource = {0, 0, (float)gameTarget.texture.width,
                                -(float)gameTarget.texture.height};
        Texture2D cameraTexture = gameTarget.texture;
        if (plainShader.id > 0)
        {
            float plainTime = (float)GetTime();
            float plainProgress = 0.07f;
            Vector2 plainDirection = {1.0f, 0.0f};
            if (plainTimeLocation >= 0)
                SetShaderValue(plainShader, plainTimeLocation, &plainTime,
                               SHADER_UNIFORM_FLOAT);
            if (plainProgressLocation >= 0)
                SetShaderValue(plainShader, plainProgressLocation, &plainProgress,
                               SHADER_UNIFORM_FLOAT);
            if (plainDirectionLocation >= 0)
                SetShaderValue(plainShader, plainDirectionLocation, &plainDirection,
                               SHADER_UNIFORM_VEC2);

            BeginTextureMode(cameraTarget);
            ClearBackground(BLACK);
            BeginShaderMode(plainShader);
            DrawTextureRec(gameTarget.texture, gameSource, (Vector2){0, 0}, WHITE);
            EndShaderMode();
            EndTextureMode();
            cameraTexture = cameraTarget.texture;
        }

        ClearBackground(BLACK);
        Rectangle cameraSource = {0, 0, (float)cameraTexture.width,
                                  -(float)cameraTexture.height};
        if (playerDead && deathShader.id > 0)
        {
            UpdateMusicStream(musicDeath);
            float deathElapsed = (float)(GetTime() - playerDeathTime);
            if (deathTimeLocation >= 0)
                SetShaderValue(deathShader, deathTimeLocation,
                               &deathElapsed, SHADER_UNIFORM_FLOAT);
            BeginShaderMode(deathShader);
            DrawTexturePro(cameraTexture, cameraSource,
                           (Rectangle){0, 0, (float)GetScreenWidth(),
                                       (float)GetScreenHeight()},
                           (Vector2){0, 0}, 0.0f, WHITE);
            EndShaderMode();
        }
        else if (!playerDead && player.sprinting && dashShader.id > 0)
        {
            Vector3 forward = Vector3Normalize(
                Vector3Subtract(player.camera.target, player.camera.position));
            Vector3 right = Vector3Normalize(
                Vector3CrossProduct(forward, player.camera.up));
            Vector3 screenUp = Vector3Normalize(
                Vector3CrossProduct(right, forward));
            Vector3 dashWorld = {player.velocity.x, 0.0f,
                                 player.velocity.y};
            Vector2 dashDirection = {
                Vector3DotProduct(dashWorld, right),
                -Vector3DotProduct(dashWorld, screenUp)};
            dashDirection = Vector2Normalize(dashDirection);
            float dashTime = (float)GetTime();
            float dashProgress = 0.5f + 0.25f * sinf(dashTime * 8.0f);
            SetShaderValue(dashShader, dashTimeLocation, &dashTime,
                           SHADER_UNIFORM_FLOAT);
            SetShaderValue(dashShader, dashProgressLocation, &dashProgress,
                           SHADER_UNIFORM_FLOAT);
            SetShaderValue(dashShader, dashDirectionLocation, &dashDirection,
                           SHADER_UNIFORM_VEC2);
            BeginShaderMode(dashShader);
            DrawTexturePro(cameraTexture, cameraSource,
                           (Rectangle){0, 0, (float)GetScreenWidth(),
                                       (float)GetScreenHeight()},
                           (Vector2){0, 0}, 0.0f, WHITE);
            EndShaderMode();
        }
        else
        {
            DrawTexturePro(cameraTexture, cameraSource,
                           (Rectangle){0, 0, (float)GetScreenWidth(),
                                       (float)GetScreenHeight()},
                           (Vector2){0, 0}, 0.0f, WHITE);
        }
        EndDrawing();

        if (playerDead && GetTime() - playerDeathTime >= 5.0)
            break;
    }

    EnableCursor();
    BlurUnload();
    UnloadTexture(whiteTexture);
    UnloadRenderTexture(skyTarget);
    UnloadRenderTexture(gameTarget);
    UnloadRenderTexture(cameraTarget);
    if (deathShader.id > 0)
        UnloadShader(deathShader);
    if (dashShader.id > 0)
        UnloadShader(dashShader);
    if (plainShader.id > 0)
        UnloadShader(plainShader);
    if (cloudShader.id > 0)
        UnloadShader(cloudShader);
    UnloadModel(sunModel);
    UnloadSound(pistolShot);
    UnloadSound(pistolReload);
    UnloadMusicStream(musicAmbient);
    UnloadMusicStream(musicDeath);
    CloseAudioDevice();
    WeaponUnload(&weapon);
    EnemySystemUnload(&enemies);
    WorldUnload();
    CloseWindow();
    return 0;
}
