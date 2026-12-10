#version 130

in vec3 vFragPos;
in vec3 vNormal;
in vec2 vTexCoord;
in mat3 vTBN;

uniform vec3 uViewPos;

// Material
uniform vec3 uMatAmbient;
uniform vec3 uMatDiffuse;
uniform vec3 uMatSpecular;
uniform float uMatShininess;
uniform float uAlpha;

// Lights (2 lights)
uniform vec3 uLightPos[2];
uniform vec3 uLightColor[2];
uniform float uLightEnabled[2];

// Textures & Normal Mapping
uniform int uUseTexture;
uniform sampler2D uTexture;
uniform int uUseNormalMap;
uniform sampler2D uNormalMap;
uniform float uTexScale;

// Highlight (selection / valid move)
uniform vec3 uHighlightColor;
uniform float uHighlightStrength;

// Fog
uniform int uUseFog;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

out vec4 FragColor;

void main() {
    vec2 uv = vTexCoord * uTexScale;

    vec3 baseDiffuse = uMatDiffuse;
    vec3 baseAmbient = uMatAmbient;
    if (uUseTexture == 1) {
        vec3 texColor = texture(uTexture, uv).rgb;
        baseDiffuse *= texColor;
        baseAmbient *= texColor;
    }

    vec3 N = normalize(vNormal);
    if (uUseNormalMap == 1) {
        vec3 nMap = texture(uNormalMap, uv).rgb;
        nMap = normalize(nMap * 2.0 - 1.0);
        N = normalize(vTBN * nMap);
    }

    vec3 V = normalize(uViewPos - vFragPos);
    vec3 result = baseAmbient * 0.25;

    for (int i = 0; i < 2; ++i) {
        if (uLightEnabled[i] < 0.5) continue;

        vec3 L = normalize(uLightPos[i] - vFragPos);
        float dist = length(uLightPos[i] - vFragPos);
        float atten = 1.0 / (1.0 + 0.015 * dist + 0.002 * dist * dist);

        // Diffuse
        float diff = max(dot(N, L), 0.0);
        vec3 diffuse = diff * baseDiffuse * uLightColor[i];

        // Specular (Blinn-Phong)
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), max(uMatShininess, 1.0));
        vec3 specular = spec * uMatSpecular * uLightColor[i];

        result += (diffuse + specular) * atten;
    }

    // Apply selection / valid move highlight
    result = mix(result, uHighlightColor, clamp(uHighlightStrength, 0.0, 1.0));

    // Apply distance fog
    if (uUseFog == 1) {
        float camDist = length(uViewPos - vFragPos);
        float fogFactor = clamp((camDist - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);
        result = mix(result, uFogColor, fogFactor);
    }

    FragColor = vec4(result, uAlpha);
}
