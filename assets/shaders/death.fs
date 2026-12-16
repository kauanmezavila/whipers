#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

uniform sampler2D texture0;
uniform float time;

// Pseudo-random
float hash(float n)
{
    return fract(sin(n) * 43758.5453);
}

float noise(float x)
{
    float i = floor(x);
    float f = fract(x);
    f = f * f * (3.0 - 2.0 * f);

    return mix(hash(i), hash(i + 1.0), f);
}

void main()
{
    vec2 uv = fragTexCoord;

    float t = time;

    // Timing
    float transition = smoothstep(0.0, 2.0, t);
    float bloodPhase = smoothstep(1.5, 3.5, t);
    float glitchPhase = smoothstep(4.0, 4.3, t);

    // Original image
    vec4 original = texture(texture0, uv);

    // Grayscale
    float gray = dot(
        original.rgb,
        vec3(0.299, 0.587, 0.114)
    );

    vec3 bw = vec3(gray);

    // Red transition
    vec3 red = vec3(0.75, 0.015, 0.025);

    // Dripping effect
    float columns = 35.0;

    float column = floor(uv.x * columns);
    float randomValue = hash(column + 12.5);

    float dripSpeed = 0.18 + randomValue * 0.35;
    float dripStart = randomValue * 0.8;

    float dripLength = 0.12 + randomValue * 0.3;

    float drip = fract(
        uv.y * 1.0 + t * dripSpeed + dripStart
    );

    float dripMask = smoothstep(
        0.0,
        0.025,
        dripLength - drip
    );

    // Irregular vertical streaks
    float streak = smoothstep(
        0.025,
        0.0,
        abs(fract(uv.x * columns) - 0.5)
    );

    float blood = streak * dripMask;

    // Blood takes over the image
    vec3 bloodColor = mix(
        red,
        vec3(0.12, 0.0, 0.008),
        blood * 0.55
    );

    vec3 result = mix(bw, bloodColor, bloodPhase);

    // Red tint transition
    result = mix(
        result,
        result * 0.25 + red * 0.75,
        transition
    );

    // GLITCH
    float glitchNoise = hash(floor(t * 18.0));

    float glitchActive =
        step(0.82, glitchNoise) * glitchPhase;

    float glitchOffset = glitchActive *
        (hash(floor(uv.y * 40.0 + t * 30.0)) - 0.5)
        * 0.08;

    vec2 glitchUV = uv;

    glitchUV.x += glitchOffset;

    // RGB separation
    float r = texture(
        texture0,
        glitchUV + vec2(0.012 * glitchActive, 0.0)
    ).r;

    float g = texture(
        texture0,
        glitchUV
    ).g;

    float b = texture(
        texture0,
        glitchUV - vec2(0.012 * glitchActive, 0.0)
    ).b;

    vec3 glitchRGB = vec3(r, g, b);

    // Horizontal digital noise
    float horizontalNoise = step(
        0.94,
        hash(floor(uv.y * 120.0 + t * 50.0))
    );

    glitchRGB += horizontalNoise * glitchActive * 0.35;

    // Blend glitch into final image
    result = mix(
        result,
        glitchRGB,
        glitchActive * 0.65
    );

    finalColor = vec4(result, original.a) * fragColor;
}
