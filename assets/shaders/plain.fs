
#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

uniform sampler2D texture0;

uniform float time;
uniform float dashProgress;
uniform vec2 dashDirection;

// CRT curvature
vec2 crtCurve(vec2 uv)
{
    uv = uv * 2.0 - 1.0;

    float curvature = 0.025;

    uv *= 1.0 + curvature * vec2(
        uv.y * uv.y,
        uv.x * uv.x
    );

    return uv * 0.5 + 0.5;
}

// Pseudo-random noise
float random(vec2 p)
{
    return fract(
        sin(dot(p, vec2(127.1, 311.7)))
        * 43758.5453
    );
}

void main()
{
    vec2 uv = fragTexCoord;

    float intensity = sin(dashProgress * 3.14159) * 0.5;

    // CRT curvature
    vec2 curvedUV = crtCurve(uv);

    // Screen boundaries
    float border =
        step(0.0, curvedUV.x) *
        step(curvedUV.x, 1.0) *
        step(0.0, curvedUV.y) *
        step(curvedUV.y, 1.0);

    // VHS horizontal distortion
    float distortion = sin(
        curvedUV.y * 90.0 + time * 8.0
    ) * 0.0008;

    distortion += sin(
        curvedUV.y * 17.0 - time * 3.0
    ) * 0.0005;

    // Subtle tracking interference
    float tracking = step(
        0.995,
        sin(curvedUV.y * 12.0 + time * 2.0) * 0.5 + 0.5
    );

    distortion += tracking * 0.005;

    vec2 distortedUV = curvedUV;
    distortedUV.x += distortion;

    // Chromatic aberration
    float chroma = 0.0015 + intensity * 0.002;

    float r = texture(
        texture0,
        distortedUV + vec2(chroma, 0.0)
    ).r;

    float g = texture(
        texture0,
        distortedUV
    ).g;

    float b = texture(
        texture0,
        distortedUV - vec2(chroma, 0.0)
    ).b;

    vec4 original = texture(texture0, uv);

    vec3 color = vec3(r, g, b);

    // Subtle scanlines
    float scanlines = sin(
        curvedUV.y * 900.0
    ) * 0.025;

    color -= scanlines;

    // Subtle phosphor pattern
    float phosphor = sin(
        curvedUV.x * 1200.0
    ) * 0.005;

    color -= phosphor;

    // VHS noise
    float noise = random(
        floor(curvedUV * vec2(900.0, 500.0))
        + floor(time * 24.0)
    );

    color += (noise - 0.5) * 0.015;

    // Analog color bleeding
    color.r += sin(
        curvedUV.y * 30.0 + time * 4.0
    ) * 0.003;

    // Subtle vignette
    vec2 vignetteUV = curvedUV * (1.0 - curvedUV);

    float vignette = pow(
        vignetteUV.x * vignetteUV.y * 16.0,
        0.22
    );

    color *= mix(0.90, 1.0, vignette);

    // Subtle CRT glow
    color += color * 0.035;

    // VHS flicker
    float flicker = 1.0 -
        random(vec2(floor(time * 30.0), 0.0)) * 0.008;

    color *= flicker;

    // Dash effect
    color = mix(
        color,
        color * 0.45,
        intensity * 0.5
    );

    color += intensity * 0.005;

    // Final output
    color = clamp(color, 0.0, 1.0);

    finalColor = vec4(
        color,
        original.a * border
    ) * fragColor;
}
