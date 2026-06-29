#version 330 core
in vec3 fragPos;
in vec2 texCoord;
in mat3 TBN;
in vec4 fragPosLightSpace;
in vec4 gl_FragCoord;

out vec4 FragColor;

// ─── material ─────────────────────────────────────────────────────────────
uniform vec3      baseColor;
uniform float     metallic;
uniform float     roughness;
uniform bool      useTexture;

uniform sampler2D albedoTex;
uniform bool      hasNormalMap;
uniform sampler2D normalTex;
uniform bool      hasORMMap;
uniform sampler2D ormTex;
uniform bool      hasAOMap;
uniform sampler2D aoTex;
uniform bool      hasRoughnessMap;
uniform sampler2D roughnessTex;
uniform bool      hasMetallicMap;
uniform sampler2D metallicTex;

// emission
uniform bool  isEmissive;
uniform vec3  emissionColor;
uniform float emissionStrength;

// ─── lighting ─────────────────────────────────────────────────────────────
uniform vec3  viewPos;
uniform float ambientIntensity;
uniform bool  sunEnabled;
uniform vec3  sunDir;
uniform vec3  sunColor;
uniform float sunIntensity;
uniform int   numPointLights;
uniform vec3  plPos[4];
uniform vec3  plColor[4];
uniform float plIntensity[4];
uniform float plRadius[4];
uniform bool  plEnabled[4];

// ─── shadow ───────────────────────────────────────────────────────────────
uniform sampler2DShadow shadowMap;
uniform bool  shadowEnabled;
uniform int   pcfRadius;
uniform float shadowBias;

// ─── SSAO ─────────────────────────────────────────────────────────────────
uniform sampler2D ssaoTex;
uniform bool      ssaoEnabled;
uniform float     ssaoPower;
uniform vec2      screenSize;

// ─── IBL ──────────────────────────────────────────────────────────────────
uniform bool        iblEnabled;
uniform float       iblIntensity;
uniform float       iblExposure;
uniform float       envStrength;
uniform sampler2D   envMap;          // equirectangular HDRI (diffuse / low-freq)
uniform sampler2D   envMapPrefilter; // same map used with mip-bias for specular
uniform bool        hasPrefilterMap;
uniform vec3        envRotation;     // X,Y,Z in radians

const float PI = 3.14159265359;

// ─── PBR helpers ──────────────────────────────────────────────────────────
float D_GGX(vec3 N, vec3 H, float rough) {
    float a  = rough * rough;
    float a2 = a * a;
    float d  = max(dot(N, H), 0.0);
    float denom = d * d * (a2 - 1.0) + 1.0;
    return a2 / (PI * denom * denom);
}

float G_SchlickGGX(float NdotV, float rough) {
    float r = rough + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}

float G_Smith(vec3 N, vec3 V, vec3 L, float rough) {
    return G_SchlickGGX(max(dot(N, V), 0.0), rough)
         * G_SchlickGGX(max(dot(N, L), 0.0), rough);
}

vec3 F_Schlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Fresnel with roughness falloff for IBL ambient term
// (Lagarde & de Rousiers 2014)
vec3 F_SchlickRoughness(float cosTheta, vec3 F0, float rough) {
    return F0 + (max(vec3(1.0 - rough), F0) - F0)
              * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 calcPBR(vec3 N, vec3 V, vec3 L,
             vec3 lColor, float lIntensity,
             vec3 albedo, float metal, float rough, vec3 F0)
{
    vec3  H     = normalize(V + L);
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return vec3(0.0);

    float D  = D_GGX(N, H, rough);
    float G  = G_Smith(N, V, L, rough);
    vec3  F  = F_Schlick(max(dot(H, V), 0.0), F0);

    vec3 spec = (D * G * F) / (4.0 * max(dot(N, V), 0.0) * NdotL + 0.0001);
    vec3 kD   = (vec3(1.0) - F) * (1.0 - metal);

    return (kD * albedo / PI + spec) * lColor * lIntensity * NdotL;
}

float calcShadow(vec4 fragPosLS, vec3 N, vec3 L) {
    if (!shadowEnabled) return 1.0;
    vec3 projCoords = fragPosLS.xyz / fragPosLS.w * 0.5 + 0.5;
    if (projCoords.z > 1.0 || any(lessThan(projCoords.xy, vec2(0.0)))
                             || any(greaterThan(projCoords.xy, vec2(1.0))))
        return 1.0;
    float bias = max(shadowBias * (1.0 - max(dot(N, L), 0.0)), shadowBias * 0.1);
    float shadow = 0.0;
    vec2  ts     = 1.0 / vec2(textureSize(shadowMap, 0));
    int   r      = pcfRadius;
    float cnt    = float((2*r+1)*(2*r+1));
    for (int x = -r; x <= r; x++)
        for (int y = -r; y <= r; y++)
            shadow += texture(shadowMap, vec3(projCoords.xy + vec2(x,y)*ts,
                                             projCoords.z - bias));
    return shadow / cnt;
}

// Apply XYZ Euler rotation to environment sample direction
vec3 rotateEnv(vec3 d) {
    float cy = cos(envRotation.y), sy = sin(envRotation.y);
    d = vec3(cy*d.x + sy*d.z, d.y, -sy*d.x + cy*d.z);
    float cx = cos(envRotation.x), sx = sin(envRotation.x);
    d = vec3(d.x, cx*d.y - sx*d.z, sx*d.y + cx*d.z);
    float cz = cos(envRotation.z), sz = sin(envRotation.z);
    d = vec3(cz*d.x - sz*d.y, sz*d.x + cz*d.y, d.z);
    return d;
}

vec2 dirToEquirect(vec3 dir) {
    float u = 0.5 + atan(dir.z, dir.x) / (2.0 * PI);
    float v = 0.5 - asin(clamp(dir.y, -1.0, 1.0)) / PI;
    return vec2(u, v);
}

vec3 sampleEnv(vec3 dir) {
    dir = rotateEnv(dir);
    return texture(envMap, dirToEquirect(dir)).rgb;
}

// Specular IBL sampling — uses textureLod with a mip level derived from
// roughness when a prefilter map is available.  The prefilter map is the
// same equirectangular texture but with glGenerateMipmap called after load,
// so each mip level represents a progressively blurred (rougher) reflection.
// Mip selection follows the standard roughness^0.5 curve used in Epic's
// split-sum approximation (UE4 course notes, 2013).
//
// Fallback: when hasPrefilterMap is false (env map has no mipmaps) we
// blend R toward N by rough^2 — physically approximate but avoids
// the incorrect per-normal blurring of the old implementation.
vec3 sampleEnvSpecular(vec3 R, float rough, sampler2D prefilter) {
    vec3 dir = rotateEnv(R);
    if (hasPrefilterMap) {
        // Estimate available mip levels from texture size
        vec2 sz     = vec2(textureSize(prefilter, 0));
        float maxMip = floor(log2(max(sz.x, sz.y)));
        float mip    = rough * maxMip;
        return textureLod(prefilter, dirToEquirect(dir), mip).rgb;
    } else {
        // Approximate: blur by bending R toward N proportional to rough^2
        vec3 N        = normalize(TBN[2]);
        vec3 blurredR = normalize(mix(R, N, rough * rough));
        return texture(envMap, dirToEquirect(rotateEnv(blurredR))).rgb;
    }
}

// BRDF approximation (Karis 2014 split-sum analytic fit)
vec2 envBRDFApprox(float NdotV, float rough) {
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572,  0.022);
    const vec4 c1 = vec4( 1.0,  0.0425,  1.040, -0.040);
    vec4 r  = rough * c0 + c1;
    float a = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
    return vec2(-1.04, 1.04) * a + r.zw;
}

// ACES Filmic tonemap (Hill 2017 fitted coefficients)
// Better highlight roll-off than Reinhard; preserves saturation.
vec3 ACESFilmic(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x*(a*x+b))/(x*(c*x+d)+e), 0.0, 1.0);
}

void main() {
    // ── Emission early-out ────────────────────────────────────────────────
    if (isEmissive) {
        vec3 emit = emissionColor * emissionStrength;
        emit *= mix(vec3(1.0), emissionColor, metallic);
        emit  = ACESFilmic(emit);
        emit  = pow(emit, vec3(1.0 / 2.2));
        FragColor = vec4(emit, 1.0);
        return;
    }

    // ── Albedo ────────────────────────────────────────────────────────────
    vec3 albedo = useTexture
        ? pow(texture(albedoTex, texCoord).rgb, vec3(2.2))
        : baseColor;

    // ── Normal ────────────────────────────────────────────────────────────
    vec3 N = hasNormalMap
        ? normalize(TBN * (texture(normalTex, texCoord).rgb * 2.0 - 1.0))
        : normalize(TBN[2]);

    // ── ORM ──────────────────────────────────────────────────────────────
    float ao    = 1.0;
    float rough = roughness;
    float metal = metallic;

    if (hasORMMap) {
        vec3 orm = texture(ormTex, texCoord).rgb;
        ao = orm.r; rough = orm.g; metal = orm.b;
    } else {
        if (hasAOMap)        ao    = texture(aoTex,        texCoord).r;
        if (hasRoughnessMap) rough = texture(roughnessTex, texCoord).r;
        if (hasMetallicMap)  metal = texture(metallicTex,  texCoord).r;
    }

    // ── SSAO ─────────────────────────────────────────────────────────────
    if (ssaoEnabled) {
        vec2  uv  = gl_FragCoord.xy / screenSize;
        float val = texture(ssaoTex, uv).r;
        ao *= pow(val, ssaoPower);
    }

    // ── Direct lighting ───────────────────────────────────────────────────
    vec3 V  = normalize(viewPos - fragPos);
    vec3 F0 = mix(vec3(0.04), albedo, metal);
    vec3 Lo = vec3(0.0);

    if (sunEnabled) {
        vec3  L = normalize(-sunDir);
        float s = calcShadow(fragPosLightSpace, N, L);
        Lo += s * calcPBR(N, V, L, sunColor, sunIntensity, albedo, metal, rough, F0);
    }

    for (int i = 0; i < numPointLights; i++) {
        if (!plEnabled[i]) continue;
        vec3  L     = normalize(plPos[i] - fragPos);
        float dist  = length(plPos[i] - fragPos);
        float atten = clamp(1.0 - dist / plRadius[i], 0.0, 1.0);
        atten *= atten;
        Lo += calcPBR(N, V, L, plColor[i], plIntensity[i]*atten, albedo, metal, rough, F0);
    }

    // ── Ambient + IBL ─────────────────────────────────────────────────────
    vec3 ambient = vec3(ambientIntensity) * albedo * ao;

    if (iblEnabled) {
        float NdotV = max(dot(N, V), 0.0);

        // Energy-conserving diffuse IBL using roughness-attenuated Fresnel
        vec3 kS   = F_SchlickRoughness(NdotV, F0, rough);
        vec3 kD   = (vec3(1.0) - kS) * (1.0 - metal);
        vec3 irr  = sampleEnv(N) * envStrength * iblIntensity * iblExposure;
        ambient  += kD * irr * albedo * ao;

        // Specular IBL — textureLod-based when mips available
        vec3 R      = reflect(-V, N);
        vec3 specE  = sampleEnvSpecular(R, rough, envMapPrefilter)
                    * envStrength * iblIntensity * iblExposure;
        vec2 brdf   = envBRDFApprox(NdotV, rough);
        ambient    += (kS * brdf.x + brdf.y) * specE * ao;
    }

    vec3 color = ambient + Lo;

    // ── ACES Filmic tonemap + gamma ───────────────────────────────────────
    color = ACESFilmic(color);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
