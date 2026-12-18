
#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

uniform sampler2D texture0;
uniform float uTime;
uniform float uIntensity;
uniform float uPulse;

void main()
{
    vec2 uv = fragTexCoord;

    // Chromatic aberration
    float aberration = 0.0012 * uIntensity;

    float r = texture(
        texture0,
        uv + vec2(aberration, 0.0)
    ).r;

    float g = texture(texture0, uv).g;

    float b = texture(
        texture0,
        uv - vec2(aberration, 0.0)
    ).b;

    vec3 color = vec3(r, g, b);

    // Luminance
    float luminance = dot(
        color,
        vec3(0.299, 0.587, 0.114)
    );

    // Blood red color grading
    vec3 bloodColor = vec3(
        luminance * 1.35,
        luminance * 0.18,
        luminance * 0.15
    );

    color = mix(
        color,
        bloodColor,
        clamp(uIntensity * 0.48, 0.0, 1.0)
    );

    // Animated pulse
    float pulse = sin(uTime * 5.0) * 0.5 + 0.5;

    color += vec3(0.12, 0.0, 0.0)
        * pulse
        * uPulse
        * uIntensity;

    // Vignette
    float dist = distance(uv, vec2(0.5));

    float vignette = smoothstep(
        0.35,
        0.85,
        dist
    );

    color *= 1.0 - vignette * 0.35 * uIntensity;

    // Red haze
    float haze = sin(
        uv.y * 8.0 + uTime * 0.7
    ) * 0.5 + 0.5;

    color += vec3(0.06, 0.008, 0.0)
        * haze
        * uIntensity
        * 0.15;

    // Film grain
    float noise = fract(
        sin(dot(uv * uTime, vec2(12.9898, 78.233)))
        * 43758.5453
    );

    color += (noise - 0.5)
        * 0.025
        * uIntensity;

    finalColor = vec4(
        clamp(color, 0.0, 1.0),
        1.0
    ) * fragColor;
}
