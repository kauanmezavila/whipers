#version 330

in vec2 fragTexCoord;
out vec4 finalColor;

uniform float time;
uniform vec3 cameraPosition;
uniform vec3 cameraForward;
uniform vec3 cameraRight;
uniform vec3 cameraUp;
uniform float cameraFov;
uniform float aspectRatio;
uniform float cloudBaseY;
uniform float cloudTopY;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float hash31(vec3 p)
{
    return hash21(p.xy + p.z * vec2(37.0, 17.0));
}

float valueNoise(vec3 p)
{
    vec3 cell = floor(p);
    vec3 local = fract(p);
    vec3 blend = local * local * (3.0 - 2.0 * local);

    float c000 = hash31(cell + vec3(0.0, 0.0, 0.0));
    float c100 = hash31(cell + vec3(1.0, 0.0, 0.0));
    float c010 = hash31(cell + vec3(0.0, 1.0, 0.0));
    float c110 = hash31(cell + vec3(1.0, 1.0, 0.0));
    float c001 = hash31(cell + vec3(0.0, 0.0, 1.0));
    float c101 = hash31(cell + vec3(1.0, 0.0, 1.0));
    float c011 = hash31(cell + vec3(0.0, 1.0, 1.0));
    float c111 = hash31(cell + vec3(1.0, 1.0, 1.0));

    float z0 = mix(mix(c000, c100, blend.x), mix(c010, c110, blend.x), blend.y);
    float z1 = mix(mix(c001, c101, blend.x), mix(c011, c111, blend.x), blend.y);
    return mix(z0, z1, blend.z);
}

float fbm(vec3 p)
{
    float sum = 0.0;
    float amplitude = 0.5;

    for (int i = 0; i < 2; i++)
    {
        sum += amplitude * valueNoise(p);
        p *= 2.0;
        amplitude *= 0.5;
    }

    return sum;
}

void main()
{
    vec2 uv = fragTexCoord;
    float halfFov = radians(cameraFov) * 0.5;
    vec2 screen = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    vec3 rayDirection = normalize(cameraForward
        + cameraRight * screen.x * aspectRatio * tan(halfFov)
        + cameraUp * screen.y * tan(halfFov));

    vec3 skyTop = vec3(0.25, 0.45, 0.85);
    vec3 skyBottom = vec3(0.60, 0.78, 0.95);
    float skyGradient = clamp(rayDirection.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 sky = mix(skyBottom, skyTop, skyGradient);
    float ridge = 0
        + (fbm(vec3(rayDirection.x * 3.0, 30.0,
                    rayDirection.z * 3.0)) - 0.5) * 0.035;

    float horizon = smoothstep(ridge - 0.008, ridge + 0.008,
                            rayDirection.y);

    vec3 distantLand = vec3(0.31, 0.39, 0.37);
    sky = mix(distantLand, sky, horizon);

    float enterDistance = 0.0;
    float exitDistance = 0.0;
    bool intersectsCloudLayer = false;

    if (abs(rayDirection.y) > 0.0001)
    {
        float distanceToBase = (cloudBaseY - cameraPosition.y) / rayDirection.y;
        float distanceToTop = (cloudTopY - cameraPosition.y) / rayDirection.y;
        enterDistance = max(0.0, min(distanceToBase, distanceToTop));
        exitDistance = max(distanceToBase, distanceToTop);
        intersectsCloudLayer = exitDistance > enterDistance && exitDistance > 0.0;
    }
    else if (cameraPosition.y >= cloudBaseY && cameraPosition.y <= cloudTopY)
    {
        enterDistance = 0.0;
        exitDistance = 1200.0;
        intersectsCloudLayer = true;
    }

    if (intersectsCloudLayer)
    {
        exitDistance = min(exitDistance, enterDistance + 600.0);
        float stepLength = (exitDistance - enterDistance) / 12.0;
        float cloudAlpha = 0.0;
        vec3 cloudColor = vec3(0.0);

        for (int i = 0; i < 12; i++)
        {
            float distanceAlongRay = enterDistance + (float(i) + 0.5) * stepLength;
            vec3 worldPosition = cameraPosition + rayDirection * distanceAlongRay;
            float height = worldPosition.y;

            float heightShape = smoothstep(cloudBaseY, cloudBaseY + 12.0, height)
                * (1.0 - smoothstep(cloudTopY - 18.0, cloudTopY, height));
            vec3 cloudPosition = worldPosition * vec3(0.018, 0.045, 0.018);
            cloudPosition.x += time * 0.002;
            float density = fbm(cloudPosition);
            float cloudShape = smoothstep(0.30, 0.52, density) * heightShape;

            float sampleAlpha = 1.0 - exp(-cloudShape * stepLength * 0.025);
            float lighting = smoothstep(0.34, 0.55, density);
            vec3 sampleColor = mix(vec3(0.52, 0.56, 0.66),
                                   vec3(1.0, 0.99, 0.97), lighting);
            cloudColor += sampleColor * sampleAlpha * (1.0 - cloudAlpha);
            cloudAlpha += sampleAlpha * (1.0 - cloudAlpha);

            if (cloudAlpha > 0.98) break;
        }

        vec3 resolvedCloudColor = cloudColor / max(cloudAlpha, 0.0001);
        sky = mix(sky, resolvedCloudColor, cloudAlpha);
    }

    finalColor = vec4(sky, 1.0);
}
