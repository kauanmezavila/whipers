#include "weapon.h"
#include "world.h"
#include "raymath.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define WEAPON_SPRITE_PATH "assets/weapons/pistol.png"
#define WEAPON_SHOT_SPRITE_PATH "assets/weapons/pistol-shot.png"
#define PISTOL_MAGAZINE 15
#define PISTOL_RESERVE 300
#define PISTOL_DAMAGE 34.0f
#define PISTOL_RANGE 100.0f
#define PISTOL_FIRE_INTERVAL 0.22f
#define PISTOL_RELOAD_TIME 2

static Texture2D LoadSpriteTexture(const char *path)
{
    Image image = LoadImage(path);
    if (!IsImageValid(image))
        return (Texture2D){0};

    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

    // Keep a transparent guard texel around tightly cropped sprites. Bilinear
    // sampling at the texture boundary otherwise clamps to the last artwork
    // pixel and can expose a hard dark seam.
    Image paddedImage = GenImageColor(image.width + 2, image.height + 2, BLANK);
    if (IsImageValid(paddedImage))
    {
        ImageFormat(&paddedImage, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        Color *source = (Color *)image.data;
        Color *destination = (Color *)paddedImage.data;
        for (int y = 0; y < image.height; y++)
        {
            memcpy(destination + (size_t)(y + 1) * (size_t)paddedImage.width + 1,
                   source + (size_t)y * (size_t)image.width,
                   (size_t)image.width * sizeof(*source));
        }
        UnloadImage(image);
        image = paddedImage;
    }

    size_t pixelCount = (size_t)image.width * (size_t)image.height;
    Color *sourcePixels = malloc(pixelCount * sizeof(*sourcePixels));
    if (sourcePixels != NULL)
    {
        Color *imagePixels = (Color *)image.data;
        memcpy(sourcePixels, imagePixels, pixelCount * sizeof(*sourcePixels));

        // Bilinear filtering blends RGB from transparent pixels at the sprite
        // edge. Extend nearby visible colors into zero-alpha pixels to prevent
        // that hidden black RGB from creating a dark outline when scaled up.
        for (int y = 0; y < image.height; y++)
        {
            for (int x = 0; x < image.width; x++)
            {
                size_t index = (size_t)y * (size_t)image.width + (size_t)x;
                if (sourcePixels[index].a != 0)
                    continue;

                unsigned int red = 0;
                unsigned int green = 0;
                unsigned int blue = 0;
                unsigned int weight = 0;
                for (int offsetY = -1; offsetY <= 1; offsetY++)
                {
                    for (int offsetX = -1; offsetX <= 1; offsetX++)
                    {
                        if (offsetX == 0 && offsetY == 0)
                            continue;
                        int neighborX = x + offsetX;
                        int neighborY = y + offsetY;
                        if (neighborX < 0 || neighborX >= image.width ||
                            neighborY < 0 || neighborY >= image.height)
                            continue;

                        Color neighbor = sourcePixels[
                            (size_t)neighborY * (size_t)image.width +
                            (size_t)neighborX];
                        if (neighbor.a == 0)
                            continue;

                        red += (unsigned int)neighbor.r * neighbor.a;
                        green += (unsigned int)neighbor.g * neighbor.a;
                        blue += (unsigned int)neighbor.b * neighbor.a;
                        weight += neighbor.a;
                    }
                }

                if (weight > 0)
                {
                    imagePixels[index].r = (unsigned char)(red / weight);
                    imagePixels[index].g = (unsigned char)(green / weight);
                    imagePixels[index].b = (unsigned char)(blue / weight);
                    // Keep the original alpha at zero.
                }
            }
        }

        free(sourcePixels);
    }

    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    return texture;
}

static void BeginReload(Weapon *weapon)
{
    if (weapon->reloading || weapon->ammoInMagazine >= weapon->magazineCapacity ||
        weapon->reserveAmmo <= 0)
        return;

    weapon->reloading = true;
    weapon->reloadTrigger = true;
    weapon->reloadEndTime = GetTime() + PISTOL_RELOAD_TIME;
}

void WeaponInit(Weapon *weapon, Camera3D camera)
{
    *weapon = (Weapon){0};
    weapon->magazineCapacity = PISTOL_MAGAZINE;
    weapon->ammoInMagazine = PISTOL_MAGAZINE;
    weapon->reserveAmmo = PISTOL_RESERVE;
    weapon->damage = PISTOL_DAMAGE;
    weapon->range = PISTOL_RANGE;
    weapon->fireInterval = PISTOL_FIRE_INTERVAL;
    weapon->shotRay.position = camera.position;

    if (FileExists(WEAPON_SPRITE_PATH))
    {
        weapon->sprite = LoadSpriteTexture(WEAPON_SPRITE_PATH);
        weapon->spriteLoaded = weapon->sprite.id > 0;
        if (weapon->spriteLoaded)
            SetTextureFilter(weapon->sprite, TEXTURE_FILTER_BILINEAR);
    }

    if (FileExists(WEAPON_SHOT_SPRITE_PATH))
    {
        weapon->spriteShot = LoadSpriteTexture(WEAPON_SHOT_SPRITE_PATH);
        weapon->shotSpriteLoaded = weapon->spriteShot.id > 0;
        if (weapon->shotSpriteLoaded)
            SetTextureFilter(weapon->spriteShot, TEXTURE_FILTER_BILINEAR);
    }
}

void WeaponUpdate(Weapon *weapon, Camera3D camera)
{
    double now = GetTime();
    weapon->shotThisFrame = false;
    if (weapon->tracerActive && now > weapon->tracerEndTime)
        weapon->tracerActive = false;

    if (weapon->reloading && now >= weapon->reloadEndTime)
    {
        int needed = weapon->magazineCapacity - weapon->ammoInMagazine;
        int loaded = (needed < weapon->reserveAmmo) ? needed : weapon->reserveAmmo;
        weapon->ammoInMagazine += loaded;
        weapon->reserveAmmo -= loaded;
        weapon->reloading = false;
    }

    if (IsKeyPressed(KEY_R))
        BeginReload(weapon);

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || weapon->reloading ||
        now < weapon->nextShotTime)
        return;

    if (weapon->ammoInMagazine <= 0)
    {
        BeginReload(weapon);
        return;
    }

    Vector2 screenCenter = {
        (float)GetScreenWidth() * 0.5f,
        (float)GetScreenHeight() * 0.5f};
    weapon->shotRay = GetScreenToWorldRay(screenCenter, camera);
    weapon->shotRay.direction = Vector3Normalize(weapon->shotRay.direction);
    weapon->tracerEnd = Vector3Add(
        weapon->shotRay.position,
        Vector3Scale(weapon->shotRay.direction, weapon->range));

    Vector3 terrainHit;
    weapon->tracerHitTerrain = WorldRaycastTerrain(
        weapon->shotRay, weapon->range, &terrainHit);
    if (weapon->tracerHitTerrain)
        weapon->tracerEnd = terrainHit;

    weapon->ammoInMagazine--;
    weapon->nextShotTime = now + weapon->fireInterval;
    weapon->tracerEndTime = now + 0.25;
    weapon->shotThisFrame = true;
    weapon->tracerActive = true;
}

void WeaponDrawWorld(const Weapon *weapon)
{
    if (!weapon->tracerActive)
        return;

    DrawLine3D(weapon->shotRay.position, weapon->tracerEnd, (Color){255, 220, 120, 220});
    if (weapon->tracerHitTerrain)
        DrawSphere(weapon->tracerEnd, 0.07f, (Color){255, 170, 70, 255});
}

void WeaponDrawHUD(const Weapon *weapon, int viewportWidth, int viewportHeight)
{
    int screenWidth = viewportWidth;
    int screenHeight = viewportHeight;

    const Texture2D *sprite = weapon->spriteLoaded ? &weapon->sprite : NULL;
    if (weapon->shotSpriteLoaded && GetTime() < weapon->tracerEndTime)
        sprite = &weapon->spriteShot;

    if (sprite != NULL)
    {
        float spriteWidth = fmaxf(1.0f, (float)sprite->width - 2.0f);
        float spriteHeight = fmaxf(1.0f, (float)sprite->height - 2.0f);
        float maxWidth = screenWidth * 0.50f;
        float maxHeight = screenHeight * 0.68f;
        float scale = fminf(maxWidth / spriteWidth,
                            maxHeight / spriteHeight);
        float width = spriteWidth * scale;
        float height = spriteHeight * scale;
        Rectangle source = {1, 1, spriteWidth, spriteHeight};
        Rectangle destination = {screenWidth - width + 20.0f,
                                 screenHeight - height + 12.0f,
                                 width, height};
        DrawTexturePro(*sprite, source, destination,
                       (Vector2){0, 0}, 0.0f, WHITE);
    }

    const char *ammoText = weapon->reloading
                               ? "RELOADING..."
                               : TextFormat("%02i / %02i", weapon->ammoInMagazine, weapon->reserveAmmo);
    int textWidth = MeasureText(ammoText, 20);
    DrawText(ammoText, screenWidth - textWidth - 24, screenHeight - 34,
             20, (Color){242, 237, 218, 235});

    if (weapon->shotThisFrame)
        DrawCircle(screenWidth / 2, screenHeight / 2, 5.0f,
                   (Color){255, 224, 150, 210});
}

bool WeaponHitsBox(const Weapon *weapon, BoundingBox target, Vector3 *hitPoint)
{
    if (!weapon->shotThisFrame)
        return false;

    RayCollision collision = GetRayCollisionBox(weapon->shotRay, target);
    if (!collision.hit || collision.distance > weapon->range)
        return false;

    float terrainDistance = Vector3Distance(weapon->shotRay.position,
                                            weapon->tracerEnd);
    if (weapon->tracerHitTerrain && collision.distance > terrainDistance)
        return false;

    if (hitPoint != NULL)
        *hitPoint = collision.point;
    return true;
}

float WeaponGetDamage(const Weapon *weapon)
{
    return weapon->damage;
}

void WeaponUnload(Weapon *weapon)
{
    if (weapon->spriteLoaded)
        UnloadTexture(weapon->sprite);
    if (weapon->shotSpriteLoaded)
        UnloadTexture(weapon->spriteShot);
    *weapon = (Weapon){0};
}
