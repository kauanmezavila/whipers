#include "weapon.h"
#include "world.h"
#include "raymath.h"

#include <math.h>
#include <stddef.h>

#define WEAPON_SPRITE_PATH "assets/weapons/pistol.png"
#define WEAPON_SHOT_SPRITE_PATH "assets/weapons/pistol-shot.png"
#define PISTOL_MAGAZINE 15
#define PISTOL_RESERVE 300
#define PISTOL_DAMAGE 34.0f
#define PISTOL_RANGE 100.0f
#define PISTOL_FIRE_INTERVAL 0.22f
#define PISTOL_RELOAD_TIME 2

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
        weapon->sprite = LoadTexture(WEAPON_SPRITE_PATH);
        weapon->spriteLoaded = weapon->sprite.id > 0;
        if (weapon->spriteLoaded)
            SetTextureFilter(weapon->sprite, TEXTURE_FILTER_BILINEAR);
    }

    if (FileExists(WEAPON_SHOT_SPRITE_PATH))
    {
        weapon->spriteShot = LoadTexture(WEAPON_SHOT_SPRITE_PATH);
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
        float maxWidth = screenWidth * 0.50f;
        float maxHeight = screenHeight * 0.68f;
        float scale = fminf(maxWidth / sprite->width,
                            maxHeight / sprite->height);
        float width = sprite->width * scale;
        float height = sprite->height * scale;
        Rectangle source = {0, 0, (float)sprite->width,
                            (float)sprite->height};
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
