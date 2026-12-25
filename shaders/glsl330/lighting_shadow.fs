#version 330

// Input vertex attributes (from lighting_shadow.vs)
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;
in vec4 fragPosLightSpace;

// Input uniform values
uniform sampler2D texture0;
uniform sampler2D shadowMap;
uniform vec4 colDiffuse;

// 3D green-channel noise controls
uniform float noiseScale;      // e.g. 0.02
uniform float noiseGreenDelta; // e.g. 10.0 / 255.0
uniform int noiseEnabled;      // 1 = enabled, 0 = disabled

// Output fragment color
out vec4 finalColor;

#define MAX_LIGHTS        4
#define LIGHT_DIRECTIONAL 0
#define LIGHT_POINT       1

struct Light {
    int enabled;
    int type;
    vec3 position;
    vec3 target;
    vec4 color;
};

// Input lighting values
uniform Light lights[MAX_LIGHTS];
uniform vec4 ambient;
uniform vec3 viewPos;

float Hash31(vec3 p)
{
    p = fract(p * vec3(443.897, 441.423, 437.195));
    p += dot(p, p.yzx + 19.19);
    return fract((p.x + p.y) * p.z);
}

float ValueNoise3D(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float n000 = Hash31(i + vec3(0.0, 0.0, 0.0));
    float n100 = Hash31(i + vec3(1.0, 0.0, 0.0));
    float n010 = Hash31(i + vec3(0.0, 1.0, 0.0));
    float n110 = Hash31(i + vec3(1.0, 1.0, 0.0));
    float n001 = Hash31(i + vec3(0.0, 0.0, 1.0));
    float n101 = Hash31(i + vec3(1.0, 0.0, 1.0));
    float n011 = Hash31(i + vec3(0.0, 1.0, 1.0));
    float n111 = Hash31(i + vec3(1.0, 1.0, 1.0));

    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);

    float nxy0 = mix(nx00, nx10, f.y);
    float nxy1 = mix(nx01, nx11, f.y);

    return mix(nxy0, nxy1, f.z);
}

float CalcShadow(vec4 lightSpacePos, vec3 normal, vec3 lightDir)
{
    if (abs(lightSpacePos.w) < 0.0001) return 0.0;

    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float bias = max(0.004 * (1.0 - dot(normal, lightDir)), 0.001);
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));

    float shadow = 0.0;
    for (int x = -1; x <= 1; x++)
    {
        for (int y = -1; y <= 1; y++)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main()
{
    vec4 texelColor = texture(texture0, fragTexCoord);
    vec3 normal = normalize(fragNormal);
    vec3 viewD = normalize(viewPos - fragPosition);
    vec4 tint = colDiffuse * fragColor;

    if (noiseEnabled == 1)
    {
        float scale = (noiseScale > 0.0) ? noiseScale : 0.02;
        float delta = (noiseGreenDelta >= 0.0) ? noiseGreenDelta : (10.0 / 255.0);
        float noise3D = ValueNoise3D(fragPosition * scale) * 2.0 - 1.0;
        tint.g = clamp(tint.g + noise3D * delta, 0.0, 1.0);
    }

    vec3 lightDot = vec3(0.0);
    vec3 specular = vec3(0.0);
    float shadowFactor = 0.0;

    for (int i = 0; i < MAX_LIGHTS; i++)
    {
        if (lights[i].enabled == 1)
        {
            vec3 light = vec3(0.0);

            if (lights[i].type == LIGHT_DIRECTIONAL)
            {
                light = normalize(lights[i].position - lights[i].target);
            }
            else if (lights[i].type == LIGHT_POINT)
            {
                light = normalize(lights[i].position - fragPosition);
            }

            float NdotL = max(dot(normal, light), 0.0);
            float s = (i == 0) ? CalcShadow(fragPosLightSpace, normal, light) : 0.0;

            lightDot += lights[i].color.rgb * NdotL * (1.0 - s);

            if (NdotL > 0.0 && s < 0.99)
            {
                float specCo = pow(max(0.0, dot(viewD, reflect(-light, normal))), 16.0);
                specular += specCo * (1.0 - s);
            }

            if (i == 0) shadowFactor = s;
        }
    }

    vec4 lit = texelColor * ((tint + vec4(specular, 0.0)) * vec4(lightDot, 1.0));
    vec4 amb = texelColor * (ambient / 10.0) * tint * (1.0 - 0.35 * shadowFactor);

    vec4 color = lit + amb;
    color.a = texelColor.a * tint.a;

    // Gamma correction
    finalColor = pow(max(color, vec4(0.0)), vec4(1.0 / 2.2));
}