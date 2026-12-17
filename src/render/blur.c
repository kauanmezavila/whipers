
#include "raylib.h"
#include "blur.h"

static RenderTexture2D itemTarget;
static RenderTexture2D blurHorizontal;
static RenderTexture2D blurVertical;

static Shader blurShader;

static int directionLoc = -1;
static int texelSizeLoc = -1;
static int radiusLoc = -1;

static int blurWidth;
static int blurHeight;

static bool blurReady = false;

void BlurInit(void)
{
    if (blurReady)
        return;

    blurWidth = GetScreenWidth() / 2;
    blurHeight = GetScreenHeight() / 2;

    itemTarget = LoadRenderTexture(blurWidth, blurHeight);
    blurHorizontal = LoadRenderTexture(blurWidth, blurHeight);
    blurVertical = LoadRenderTexture(blurWidth, blurHeight);

    if (!IsRenderTextureValid(itemTarget) ||
        !IsRenderTextureValid(blurHorizontal) ||
        !IsRenderTextureValid(blurVertical))
    {
        TraceLog(LOG_ERROR, "Failed to create blur render textures.");
        BlurUnload();
        return;
    }

    blurShader = LoadShader(
        0,
        "assets/shaders/blur.fs");

    if (blurShader.id == 0)
    {
        TraceLog(LOG_ERROR, "Failed to load blur shader.");
        BlurUnload();
        return;
    }

    directionLoc = GetShaderLocation(
        blurShader, "direction");

    texelSizeLoc = GetShaderLocation(
        blurShader, "texelSize");

    radiusLoc = GetShaderLocation(
        blurShader, "radius");

    float texelSize[2] = {
        1.0f / blurWidth,
        1.0f / blurHeight};

    float radius = 1.5f;

    if (texelSizeLoc >= 0)
        SetShaderValue(
            blurShader,
            texelSizeLoc,
            texelSize,
            SHADER_UNIFORM_VEC2);

    if (radiusLoc >= 0)
        SetShaderValue(
            blurShader,
            radiusLoc,
            &radius,
            SHADER_UNIFORM_FLOAT);

    blurReady = true;
}

static void BlurPass(
    RenderTexture2D source,
    RenderTexture2D destination,
    float x,
    float y)
{
    float direction[2] = {x, y};

    if (directionLoc >= 0)
        SetShaderValue(
            blurShader,
            directionLoc,
            direction,
            SHADER_UNIFORM_VEC2);

    BeginTextureMode(destination);

    ClearBackground(BLANK);

    BeginShaderMode(blurShader);

    DrawTextureRec(
        source.texture,
        (Rectangle){
            0, 0,
            (float)source.texture.width,
            -(float)source.texture.height},
        (Vector2){0, 0},
        WHITE);

    EndShaderMode();

    EndTextureMode();
}

void BlurRenderItem(
    Camera3D camera,
    Model model,
    Vector3 position,
    float scale)
{
    if (!blurReady)
        return;

    BeginTextureMode(itemTarget);

    ClearBackground(BLANK);

    BeginMode3D(camera);

    DrawModel(
        model,
        position,
        scale,
        (Color){255, 180, 70, 255});

    EndMode3D();

    EndTextureMode();

    BlurPass(
        itemTarget,
        blurHorizontal,
        1.0f,
        0.0f);

    BlurPass(
        blurHorizontal,
        blurVertical,
        0.0f,
        1.0f);
}

void BlurDraw(int destinationWidth, int destinationHeight)
{
    if (!blurReady || destinationWidth <= 0 || destinationHeight <= 0)
        return;

    DrawTexturePro(
        blurVertical.texture,

        (Rectangle){
            0, 0,
            (float)blurVertical.texture.width,
            -(float)blurVertical.texture.height},

        (Rectangle){
            0, 0,
            (float)destinationWidth,
            (float)destinationHeight},

        (Vector2){0, 0},
        0.0f,
        WHITE);
}

void BlurUnload(void)
{
    if (IsRenderTextureValid(itemTarget))
        UnloadRenderTexture(itemTarget);

    if (IsRenderTextureValid(blurHorizontal))
        UnloadRenderTexture(blurHorizontal);

    if (IsRenderTextureValid(blurVertical))
        UnloadRenderTexture(blurVertical);

    if (blurShader.id > 0)
        UnloadShader(blurShader);

    itemTarget = (RenderTexture2D){0};
    blurHorizontal = (RenderTexture2D){0};
    blurVertical = (RenderTexture2D){0};
    blurShader = (Shader){0};

    blurReady = false;
}
