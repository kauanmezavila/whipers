#ifndef WEAPON_H
#define WEAPON_H

#include "raylib.h"
#include <stdbool.h>

typedef struct Weapon
{
    Texture2D sprite;
    Texture2D spriteShot;
    Texture2D machineGunSprite;
    Texture2D machineGunSpriteShot;
    bool spriteLoaded;
    bool shotSpriteLoaded;
    bool machineGunSpriteLoaded;
    bool machineGunShotSpriteLoaded;

    int magazineCapacity;
    int ammoInMagazine;
    int reserveAmmo;
    float damage;
    float range;
    float fireInterval;
    double nextShotTime;
    double reloadEndTime;
    double tracerEndTime;
    bool reloading;
    bool automaticFire;
    bool shotThisFrame;
    bool tracerHitTerrain;
    bool reloadTrigger;

    Ray shotRay;
    Vector3 tracerEnd;
} Weapon;

void WeaponInit(Weapon *weapon, Camera3D camera);
void WeaponActivateMachineGun(Weapon *weapon);
void WeaponUpdate(Weapon *weapon, Camera3D camera);
void WeaponDrawHUD(const Weapon *weapon, int viewportWidth, int viewportHeight);
void WeaponUnload(Weapon *weapon);

bool WeaponHitsBox(const Weapon *weapon, BoundingBox target, Vector3 *hitPoint);
float WeaponGetDamage(const Weapon *weapon);

#endif
