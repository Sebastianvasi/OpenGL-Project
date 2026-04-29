#version 410 core

in vec3 fWorldPos;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;

out vec4 fColor;

uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;

uniform vec3 lightDir;
uniform vec3 lightColor;

uniform vec3 fillLightDir;
uniform vec3 fillLightColor;

#define MAX_POINT_LIGHTS 8
uniform int pointLightCount;
uniform vec3 pointLightPos[MAX_POINT_LIGHTS];
uniform vec3 pointLightColor[MAX_POINT_LIGHTS];
uniform vec3 pointLightAtt[MAX_POINT_LIGHTS];

uniform float ambientStrengthDay;
uniform float ambientStrengthNight;
uniform float nightFactor;

uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D shadowMap;

uniform int fogEnabled;
uniform float fogDensity;
uniform vec4 fogColor;

uniform int useTexture;

float computeShadow(vec3 normalEye, vec3 lightDirEye)
{
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0) return 0.0;
    if (projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0) return 0.0;

    float closestDepth = texture(shadowMap, projCoords.xy).r;
    float currentDepth = projCoords.z;

    float bias = max(0.005 * (1.0 - dot(normalEye, lightDirEye)), 0.001);
    float shadow = (currentDepth - bias > closestDepth) ? 1.0 : 0.0;

    return shadow;
}

vec3 dirLightWithShadow(vec3 dirWorld, vec3 col, vec3 normalEye, vec3 viewDir)
{
    vec3 dirEye = normalize(vec3(view * vec4(dirWorld, 0.0)));
    vec3 L = normalize(-dirEye);

    float aStr = mix(ambientStrengthDay, ambientStrengthNight, nightFactor);
    vec3 ambient = aStr * col;

    float diff = max(dot(normalEye, L), 0.0);
    vec3 diffuse = diff * col;

    vec3 reflectDir = reflect(-L, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular = 0.35 * specCoeff * col;

    float shadow = (nightFactor < 0.5) ? computeShadow(normalEye, L) : 0.0;

    vec3 lit = ambient + (1.0 - shadow) * diffuse + (1.0 - shadow) * specular;
    float dayOn = 1.0 - nightFactor;

    return dayOn * lit;
}

vec3 fillDirLightNoShadow(vec3 dirWorld, vec3 col, vec3 normalEye)
{
    vec3 dirEye = normalize(vec3(view * vec4(dirWorld, 0.0)));
    vec3 L = normalize(-dirEye);

    float diff = max(dot(normalEye, L), 0.0);
    float dayOn = 1.0 - nightFactor;

    return dayOn * (diff * col);
}

vec3 pointLightContribution(int i, vec3 normalEye, vec3 viewDir, vec3 posEye)
{
    vec3 lpEye = vec3(view * vec4(pointLightPos[i], 1.0));
    vec3 Lvec = lpEye - posEye;
    float dist = length(Lvec);
    vec3 L = Lvec / max(dist, 0.0001);

    float att = 1.0 / (pointLightAtt[i].x + pointLightAtt[i].y * dist + pointLightAtt[i].z * dist * dist);

    vec3 ambient = 0.01 * pointLightColor[i];

    float diff = max(dot(normalEye, L), 0.0);
    vec3 diffuse = diff * pointLightColor[i] * 1.1;

    vec3 reflectDir = reflect(-L, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0), 64.0);
    vec3 specular = 0.35 * specCoeff * pointLightColor[i];

    float nightOn = nightFactor;
    return nightOn * (ambient + diffuse + specular) * att;
}

float computeFogFactor(float distEye)
{
    float f = exp(-pow(distEye * fogDensity, 2.0));
    return clamp(f, 0.0, 1.0);
}

void main()
{
    vec3 posEye = (view * vec4(fWorldPos, 1.0)).xyz;
    vec3 normalEye = normalize(normalMatrix * fNormal);
    vec3 viewDir = normalize(-posEye);

    vec3 lightSum = vec3(0.0);

    lightSum += dirLightWithShadow(lightDir, lightColor, normalEye, viewDir);
    lightSum += fillDirLightNoShadow(fillLightDir, fillLightColor, normalEye);

    for (int i = 0; i < pointLightCount; i++) {
        lightSum += pointLightContribution(i, normalEye, viewDir, posEye);
    }

    vec3 albedo = (useTexture != 0) ? texture(diffuseTexture, fTexCoords).rgb : vec3(0.70, 0.70, 0.70);
    vec3 specMap = (useTexture != 0) ? texture(specularTexture, fTexCoords).rgb : vec3(0.0);

    vec3 color = lightSum * albedo + lightSum * 0.20 * specMap;
    color = min(color, vec3(1.0));

    vec4 outCol = vec4(color, 1.0);

    if (fogEnabled != 0) {
        float distEye = length(posEye);
        float fogFactor = computeFogFactor(distEye);
        outCol = mix(fogColor, outCol, fogFactor);
    }

    fColor = outCol;
}
