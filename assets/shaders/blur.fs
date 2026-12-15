
#version 330

in vec2 fragTexCoord;

uniform sampler2D texture0;
uniform vec2 direction;
uniform vec2 texelSize;
uniform float radius;

out vec4 finalColor;

void main()
{
    vec2 stepUV = texelSize * direction * radius;

    vec4 samples[9];

    samples[0] = texture(texture0, fragTexCoord - stepUV * 4.0);
    samples[1] = texture(texture0, fragTexCoord - stepUV * 3.0);
    samples[2] = texture(texture0, fragTexCoord - stepUV * 2.0);
    samples[3] = texture(texture0, fragTexCoord - stepUV);
    samples[4] = texture(texture0, fragTexCoord);
    samples[5] = texture(texture0, fragTexCoord + stepUV);
    samples[6] = texture(texture0, fragTexCoord + stepUV * 2.0);
    samples[7] = texture(texture0, fragTexCoord + stepUV * 3.0);
    samples[8] = texture(texture0, fragTexCoord + stepUV * 4.0);

    float weights[9] = float[](
        0.016216, 0.054054, 0.121621,
        0.194594, 0.227027,
        0.194594, 0.121621,
        0.054054, 0.016216
    );

    vec3 rgb = vec3(0.0);
    float alpha = 0.0;

    for (int i = 0; i < 9; i++)
    {
        rgb += samples[i].rgb * samples[i].a * weights[i];
        alpha += samples[i].a * weights[i];
    }

    if (alpha > 0.0001)
        rgb /= alpha;

    finalColor = vec4(rgb, alpha);
}
