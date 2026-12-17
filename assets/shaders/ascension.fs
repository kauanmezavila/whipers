
#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform float progress;
uniform vec2 resolution;
uniform float time;

out vec4 finalColor;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main()
{
    vec2 uv = fragTexCoord;

    vec4 source = texture(texture0, uv);
    vec3 color = source.rgb;

    float p = clamp(progress, 0.0, 1.0);

    // Progressão suave
    float early = smoothstep(0.0, 0.45, p);
    float mid = smoothstep(0.25, 0.75, p);
    float late = smoothstep(0.65, 1.0, p);

    // Intensidade central
    vec2 centered = uv - 0.5;
    float distanceFromCenter = length(centered);

    // Brilho dourado
    vec3 gold = vec3(1.0, 0.68, 0.20);
    vec3 paleGold = vec3(1.0, 0.88, 0.52);

    // Transformação de cores
    color = mix(color, color * gold * 1.35, early * 0.35);
    color = mix(color, paleGold, mid * 0.22);

    // Intensidade luminosa progressiva
    float brightness = early * 0.12 + mid * 0.35 + late * 0.8;

    // Halo central
    float halo = exp(-distanceFromCenter * 4.0);
    color += gold * halo * mid * 0.45;

    // Raios de luz
    float angle = atan(centered.y, centered.x);
    float rays = pow(
        max(0.0, sin(angle * 12.0 + time * 0.8)),
        12.0
    );

    color += gold * rays * mid * 0.18;

    color += paleGold * mid * 0.5;

    // Bloom simulado
    float glow = brightness * (0.5 + halo * 0.5);
    color += paleGold * glow;

    // Branqueamento progressivo
    color = mix(color, vec3(1.0), late * 0.45);

    // Flash final
    float flash = smoothstep(0.88, 1.0, p);
    color = mix(color, vec3(1.0), flash);

    finalColor = vec4(color, source.a) * fragColor;
}
