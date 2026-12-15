
#ifndef BLUR_H
#define BLUR_H

#include "raylib.h"

void BlurInit(void);

void BlurRenderItem(
    Camera3D camera,
    Model model,
    Vector3 position,
    float scale
);

void BlurDraw(void);

void BlurUnload(void);

#endif
