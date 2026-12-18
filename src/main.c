#include "raylib.h"
#include "raymath.h"
#include "player.h"
#include "world.h"
#include "blur.h"
#include "weapon.h"
#include "enemy.h"
#include "ascension.h"
#include "dialogue.h"

#include <math.h>

#define GAME_TICK_RATE 60.0f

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

static Texture2D ApplyPlainShader(Shader shader, RenderTexture2D target,
                                  Texture2D source, int timeLocation,
                                  int progressLocation, int directionLocation)
{
    if (shader.id <= 0 || !IsRenderTextureValid(target))
        return source;

    float time = (float)GetTime();
    float progress = 0.07f;
    Vector2 direction = {1.0f, 0.0f};
    if (timeLocation >= 0)
        SetShaderValue(shader, timeLocation, &time, SHADER_UNIFORM_FLOAT);
    if (progressLocation >= 0)
        SetShaderValue(shader, progressLocation, &progress, SHADER_UNIFORM_FLOAT);
    if (directionLocation >= 0)
        SetShaderValue(shader, directionLocation, &direction, SHADER_UNIFORM_VEC2);

    Rectangle sourceRect = {0, 0, (float)source.width, -(float)source.height};
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginShaderMode(shader);
    DrawTextureRec(source, sourceRect, (Vector2){0, 0}, WHITE);
    EndShaderMode();
    EndTextureMode();
    return target.texture;
}

static void TurnCameraToward(Camera3D *camera, Vector3 target, float deltaTime)
{
    Vector3 currentForward = Vector3Normalize(
        Vector3Subtract(camera->target, camera->position));
    Vector3 desiredForward = Vector3Normalize(
        Vector3Subtract(target, camera->position));
    float focusDistance = fmaxf(1.0f,
                                Vector3Distance(camera->position, camera->target));
    float blend = 1.0f - expf(-0.8f * deltaTime);
    Vector3 forward = Vector3Normalize(
        Vector3Lerp(currentForward, desiredForward, blend));
    camera->target = Vector3Add(camera->position,
                                Vector3Scale(forward, focusDistance));
}

static void DrawAscensionEnding(const Ascension *ascension,
                                int viewportWidth, int viewportHeight)
{
    static const char *lines[] = {
        "The end?",
        "No. Never",
        "Your next oponnent, is...",
        "YOU"};
    static const float cutTimes[] = {0.0f, 2.5f, 5.0f, 7.0f};
    float elapsed = ascension->endingElapsed;
    int lineIndex = 0;
    for (int i = 1; i < 4; i++)
        if (elapsed >= cutTimes[i])
            lineIndex = i;

    if (elapsed < cutTimes[0])
        return;

    int fontSize = (lineIndex == 3) ? 52 : 28;
    const char *line = lines[lineIndex];
    int x = (viewportWidth - MeasureText(line, fontSize)) / 2;
    int y = (viewportHeight - fontSize) / 2;
    Color color = (lineIndex == 3) ? (Color){235, 35, 45, 255}
                                   : (Color){238, 231, 206, 255};
    DrawText(line, x, y, fontSize, color);
}

static void DrawDashIndicator(int screenWidth, int screenHeight)
{
    float scale = fmaxf(0.75f, fminf((float)screenWidth / 1280.0f,
                                    (float)screenHeight / 720.0f));
    float x = 46.0f * scale;
    float y = (float)screenHeight - 82.0f * scale;
    float triangleWidth = 25.0f * scale;
    float triangleHeight = 36.0f * scale;

    Color fastColor = RAYWHITE;
    DrawTriangle((Vector2){x, y},
                 (Vector2){x, y + triangleHeight},
                 (Vector2){x + triangleWidth, y + triangleHeight * 0.5f},
                 fastColor);
    DrawTriangle((Vector2){x + triangleWidth * 0.78f, y},
                 (Vector2){x + triangleWidth * 0.78f,
                           y + triangleHeight},
                 (Vector2){x + triangleWidth * 1.78f,
                           y + triangleHeight * 0.5f},
                 fastColor);

    DrawText("2x", (int)(x + triangleWidth * 2.5f), (int)(y + 4.0f * scale),
             (int)(28.0f * scale), RAYWHITE);
}

int main(void)
{
    InitWindow(1280, 720, "Whispers");
    SetTargetFPS(60);

    Shader cloudShader = LoadShader("assets/shaders/cloud.vs", "assets/shaders/cloud.fs");
    Shader deathShader = {0};
    Shader dashShader = LoadShader(0, "assets/shaders/dash.fs");
    Shader plainShader = LoadShader(0, "assets/shaders/plain.fs");
    Ascension ascension;
    InitAscension(&ascension);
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
    float menuGround = WorldGetHeight(0.0f, 0.0f);
    player.camera.position = (Vector3){0.0f, menuGround + 23.0f, 42.0f};
    player.camera.target = (Vector3){0.0f, menuGround + 3.0f, 0.0f};
    BlurInit();
    Weapon weapon = {0};
    EnemySystem enemies = {0};
    bool systemsReady = false;

    InitAudioDevice();
    Sound pistolShot = LoadSound("assets/audio/gun-shot.mp3");
    Sound pistolReload = LoadSound("assets/audio/gun-reload.mp3");
    Music musicAmbient = LoadMusicStream("assets/audio/ambient.mp3");
    Music musicDeath = LoadMusicStream("assets/audio/death.mp3");
    PlayMusicStream(musicAmbient);
    EnableCursor();

    Mesh sunMesh = GenMeshSphere(9.0f, 16, 16);
    Model sunModel = LoadModelFromMesh(sunMesh);

    bool playerDead = false;
    double playerDeathTime = 0.0;
    bool showMenu = true;
    bool running = true;

    int enemyCounter = 0;

    int tick = 0;
    float tickAccumulator = 0.0f;
    bool introLineSaid = false;
    bool enemyDialogue3Said = false;
    bool enemyDialogue4Said = false;
    bool enemyDialogue5Said = false;
    while (running && !WindowShouldClose())
    {
        if (IsKeyPressed(KEY_F11))
            ToggleFullscreen();

        if (playerDead)
            UpdateMusicStream(musicDeath);
        else
            UpdateMusicStream(musicAmbient);

        if (showMenu)
        {
            WorldUpdate(player.camera.position);
            Vector2 mouse = GetMousePosition();
            mouse.x *= (float)gameTarget.texture.width / GetScreenWidth();
            mouse.y *= (float)gameTarget.texture.height / GetScreenHeight();
            float buttonWidth = 280.0f;
            float buttonHeight = 66.0f;
            float buttonX = (gameTarget.texture.width - buttonWidth) * 0.5f;
            float firstButtonY = gameTarget.texture.height * 0.52f;
            Rectangle playButton = {buttonX, firstButtonY,
                                    buttonWidth, buttonHeight};
            Rectangle quitButton = {buttonX, firstButtonY + 84.0f,
                                    buttonWidth, buttonHeight};

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                CheckCollisionPointRec(mouse, quitButton))
            {
                running = false;
                break;
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                CheckCollisionPointRec(mouse, playButton))
            {
                showMenu = false;
                tick = 0;
                tickAccumulator = 0.0f;
                introLineSaid = false;
                enemyDialogue3Said = false;
                enemyDialogue4Said = false;
                enemyDialogue5Said = false;
                DisableCursor();
                Vector3 forward = Vector3Normalize(
                    Vector3Subtract(player.camera.target, player.camera.position));
                float spawnX = 0.0f;
                float spawnZ = 6.0f;
                player.camera.position = (Vector3){
                    spawnX, WorldGetHeight(spawnX, spawnZ) + 46.0f, spawnZ};
                player.camera.target = Vector3Add(player.camera.position,
                                                  Vector3Scale(forward, 4.0f));
                player.velocity = (Vector2){0};
                player.verticalVelocity = 0.0f;
                player.grounded = false;
                WeaponInit(&weapon, player.camera);
                EnemySystemInit(&enemies, player.camera.position);
                systemsReady = true;
                WorldUpdate(player.camera.position);
            }
        }

        if (!showMenu && !playerDead && !ascension.active && !ascension.completed)
        {
            tickAccumulator += GetFrameTime();
            const float tickInterval = 1.0f / GAME_TICK_RATE;
            while (tickAccumulator >= tickInterval)
            {
                tickAccumulator -= tickInterval;
                tick++;
            }
            PlayerUpdate(&player);
            WorldUpdate(player.camera.position);
            WeaponUpdate(&weapon, player.camera);
            EnemySystemUpdate(&enemies, &player, weapon.shotThisFrame);

            if (!introLineSaid && tick >= 1)
            {
                say("HAAAA where im falling??");
                introLineSaid = true;
            }

            if (enemyCounter >= 3 && !enemyDialogue3Said)
            {
                say("What are those things?? Good luck that i was with my gun before i come here...");
                enemyDialogue3Said = true;
            }

            if (enemyCounter >= 4 && !enemyDialogue4Said)
            {
                say("What is this place? Am i dead?");
                enemyDialogue4Said = true;
            }

            if (enemyCounter >= 5 && !enemyDialogue5Said)
            {
                say("I only remember of grabing my gun because someone broke in my house...");
                enemyDialogue5Said = true;
            }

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
                say("Damn, this gun needs a bigger magazine...");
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
                    StopMusicStream(musicAmbient);
                    PlayMusicStream(musicDeath);
                    deathShader = LoadShader(0, "assets/shaders/death.fs");
                    if (deathShader.id == 0)
                        TraceLog(LOG_WARNING, "Death shader failed to load; showing the scene without its filter.");
                    else
                        deathTimeLocation = GetShaderLocation(deathShader, "time");
                    break;
                }
            }

            if (!playerDead && enemyCounter >= 20)
            {
                Vector3 ascensionSunPosition = {
                    player.camera.position.x + 72.0f,
                    player.camera.position.y + 48.0f,
                    player.camera.position.z - 120.0f};
                StartAscension(&ascension, player.camera.position,
                               ascensionSunPosition);
            }
        }

        if (ascension.active || ascension.completed)
            UpdateAscension(&ascension, GetFrameTime());

        // Death holds its effect for five seconds; the ending holds its final
        // card for three seconds before returning to a fresh title menu.
        bool returnToMenu = (playerDead && GetTime() - playerDeathTime >= 5.0) ||
                            (ascension.completed && ascension.endingElapsed >= 10.0f);
        if (returnToMenu)
        {
            if (systemsReady)
            {
                WeaponUnload(&weapon);
                EnemySystemUnload(&enemies);
                systemsReady = false;
            }

            if (deathShader.id > 0)
            {
                UnloadShader(deathShader);
                deathShader = (Shader){0};
                deathTimeLocation = -1;
            }

            StopMusicStream(musicDeath);
            PlayMusicStream(musicAmbient);
            playerDead = false;
            playerDeathTime = 0.0;
            showMenu = true;
            enemyCounter = 0;
            tick = 0;
            tickAccumulator = 0.0f;
            introLineSaid = false;
            enemyDialogue3Said = false;
            enemyDialogue4Said = false;
            enemyDialogue5Said = false;

            // Keep the loaded ascension shader, but clear this run's state.
            ascension.active = false;
            ascension.completed = false;
            ascension.elapsed = 0.0f;
            ascension.endingElapsed = 0.0f;
            ascension.flightStart = (Vector3){0};
            ascension.flightDestination = (Vector3){0};
            ascension.sunPosition = (Vector3){0};

            PlayerInit(&player);
            menuGround = WorldGetHeight(0.0f, 0.0f);
            player.camera.position = (Vector3){0.0f, menuGround + 23.0f, 42.0f};
            player.camera.target = (Vector3){0.0f, menuGround + 3.0f, 0.0f};
            WorldUpdate(player.camera.position);
            EnableCursor();
        }

        if (ascension.active || ascension.completed)
        {
            float progress = ascension.elapsed / ASCENSION_DURATION;
            float easedProgress = progress * progress * (3.0f - 2.0f * progress);
            Vector3 oldPosition = player.camera.position;
            player.camera.position = Vector3Lerp(ascension.flightStart,
                                                 ascension.flightDestination,
                                                 easedProgress);
            player.camera.target = Vector3Add(
                player.camera.target,
                Vector3Subtract(player.camera.position, oldPosition));
            if (ascension.active)
                WorldUpdate(player.camera.position);
        }

        Vector3 sunPosition = (ascension.active || ascension.completed)
                                  ? ascension.sunPosition
                              : showMenu
                                  ? (Vector3){player.camera.position.x + 24.0f,
                                              player.camera.position.y + 8.0f,
                                              player.camera.position.z - 48.0f}
                                  : (Vector3){player.camera.position.x + 72.0f,
                                              player.camera.position.y + 48.0f,
                                              player.camera.position.z - 120.0f};
        if (!playerDead && (ascension.active || ascension.completed))
            TurnCameraToward(&player.camera, sunPosition, GetFrameTime());

        if (ascension.completed)
        {
            BeginDrawing();
            BeginTextureMode(gameTarget);
            ClearBackground(BLACK);
            DrawAscensionEnding(&ascension, gameTarget.texture.width,
                                gameTarget.texture.height);
            EndTextureMode();

            Texture2D endingTexture = ApplyPlainShader(
                plainShader, cameraTarget, gameTarget.texture,
                plainTimeLocation, plainProgressLocation,
                plainDirectionLocation);
            ClearBackground(BLACK);
            DrawTexturePro(endingTexture,
                           (Rectangle){0, 0, (float)endingTexture.width,
                                       -(float)endingTexture.height},
                           (Rectangle){0, 0, (float)GetScreenWidth(),
                                       (float)GetScreenHeight()},
                           (Vector2){0, 0}, 0.0f, WHITE);
            DrawSay();
            EndDrawing();
            continue;
        }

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
        if (!showMenu)
        {
            EnemySystemDraw(&enemies);
            WeaponDrawWorld(&weapon);
        }
        EndMode3D();

        BlurDraw(gameTarget.texture.width, gameTarget.texture.height);
        if (showMenu)
        {
            Vector2 mouse = GetMousePosition();
            mouse.x *= (float)gameTarget.texture.width / GetScreenWidth();
            mouse.y *= (float)gameTarget.texture.height / GetScreenHeight();
            float buttonWidth = 280.0f;
            float buttonHeight = 66.0f;
            float buttonX = (gameTarget.texture.width - buttonWidth) * 0.5f;
            float firstButtonY = gameTarget.texture.height * 0.52f;
            Rectangle playButton = {buttonX, firstButtonY,
                                    buttonWidth, buttonHeight};
            Rectangle quitButton = {buttonX, firstButtonY + 84.0f,
                                    buttonWidth, buttonHeight};
            int titleSize = 76;
            const char *title = "Whispers";
            DrawText(title,
                     (gameTarget.texture.width - MeasureText(title, titleSize)) / 2,
                     (int)(gameTarget.texture.height * 0.25f), titleSize,
                     (Color){245, 239, 220, 255});

            bool playHovered = CheckCollisionPointRec(mouse, playButton);
            DrawRectangleRounded(playButton, 0.24f, 10,
                                 playHovered ? (Color){221, 194, 132, 240}
                                             : (Color){27, 34, 34, 220});
            const char *playLabel = "Play";
            DrawText(playLabel,
                     (gameTarget.texture.width - MeasureText(playLabel, 28)) / 2,
                     (int)(playButton.y + 17.0f), 28,
                     playHovered ? (Color){20, 25, 24, 255} : RAYWHITE);

            bool quitHovered = CheckCollisionPointRec(mouse, quitButton);
            DrawRectangleRounded(quitButton, 0.24f, 10,
                                 quitHovered ? (Color){221, 194, 132, 240}
                                             : (Color){27, 34, 34, 220});
            const char *quitLabel = "Quit";
            DrawText(quitLabel,
                     (gameTarget.texture.width - MeasureText(quitLabel, 28)) / 2,
                     (int)(quitButton.y + 17.0f), 28,
                     quitHovered ? (Color){20, 25, 24, 255} : RAYWHITE);
        }
        else
        {
            WeaponDrawHUD(&weapon, gameTarget.texture.width,
                          gameTarget.texture.height);
            DrawRectangleRounded((Rectangle){16, 16, 465, 58}, 0.25f, 8,
                                 (Color){25, 38, 42, 175});
            DrawText("- Don't miss any of them", 30, 23, 20,
                     (Color){238, 231, 206, 255});
            DrawText(TextFormat("%02i / 20", enemyCounter),
                     30, 49, 15, (Color){220, 226, 219, 255});
            DrawFPS(gameTarget.texture.width - 82, 20);
            DrawCircle(gameTarget.texture.width / 2, gameTarget.texture.height / 2,
                       2.0f, (Color){245, 242, 224, 190});
            if (!playerDead && player.sprinting)
                DrawDashIndicator(gameTarget.texture.width,
                                  gameTarget.texture.height);
        }
        EndTextureMode();

        Texture2D cameraTexture = ApplyPlainShader(
            plainShader, cameraTarget, gameTarget.texture,
            plainTimeLocation, plainProgressLocation,
            plainDirectionLocation);

        ClearBackground(BLACK);
        Rectangle cameraSource = {0, 0, (float)cameraTexture.width,
                                  -(float)cameraTexture.height};
        if (playerDead && deathShader.id > 0)
        {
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
        else if (!playerDead && ascension.active)
        {
            DrawAscension(&ascension, cameraTexture,
                          (Rectangle){0, 0, (float)GetScreenWidth(),
                                      (float)GetScreenHeight()});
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
        // Render dialogue on the real screen after post-processing so it stays
        // legible and uses the actual window dimensions (including fullscreen).
        DrawSay();
        EndDrawing();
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
    UnloadAscension(&ascension);
    UnloadModel(sunModel);
    UnloadSound(pistolShot);
    UnloadSound(pistolReload);
    UnloadMusicStream(musicAmbient);
    UnloadMusicStream(musicDeath);
    CloseAudioDevice();
    if (systemsReady)
    {
        WeaponUnload(&weapon);
        EnemySystemUnload(&enemies);
    }
    ClearSayQueue();
    WorldUnload();
    CloseWindow();
    return 0;
}
