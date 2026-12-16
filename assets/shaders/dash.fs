#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

uniform sampler2D texture0;

uniform float time;
uniform float dashProgress; // 0.0 -> 1.0
uniform vec2 dashDirection; // Direction of movement

void main()
{
    vec2 uv = fragTexCoord;

    // Effect intensity
    float intensity = sin(dashProgress * 3.14159);

    // Direction
    vec2 direction = normalize(dashDirection + vec2(0.0001));

    // Chromatic aberration
    float chroma = 0.012 * intensity;

    float r = texture(
        texture0,
        uv - direction * chroma
    ).r;

    float g = texture(texture0, uv).g;

    float b = texture(
        texture0,
        uv + direction * chroma
    ).b;

    vec4 original = texture(texture0, uv);

    vec3 color = vec3(r, g, b);

    // Energy distortion
    float wave = sin(
        uv.y * 35.0 + time * 25.0
    ) * 0.003 * intensity;

    vec2 distortedUV = uv + direction * wave;

    vec4 distorted = texture(texture0, distortedUV);

    color = mix(color, distorted.rgb, intensity * 0.5);


    color = mix(
        color,
        color * 0.45,
        intensity
    );

    // Glow
    color += intensity * 0.1;

    // Brightness
    color *= 1.0 + intensity * 0.65;

    // Alpha
    finalColor = vec4(color, original.a) * fragColor;
}
