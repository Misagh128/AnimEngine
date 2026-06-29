#version 330 core
out float fragOcclusion;

in vec2 texCoord;

uniform sampler2D gNormal;       // view-space normals  (from GBuffer)
uniform sampler2D gDepth;        // depth texture       (from GBuffer)
uniform sampler2D texNoise;      // 4x4 tiling noise

uniform vec3  samples[64];       // hemisphere kernel
uniform int   kernelSize;

uniform mat4  projection;
uniform mat4  projectionInverse;
uniform vec2  noiseScale;        // screenSize / 4.0

uniform float radius;
uniform float bias;

// Reconstruct view-space position from depth
vec3 reconstructPosition(vec2 uv) {
    float depth = texture(gDepth, uv).r;
    // NDC position
    vec4 ndcPos = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    // View-space position
    vec4 viewPos = projectionInverse * ndcPos;
    return viewPos.xyz / viewPos.w;
}

void main() {
    // ── sample inputs ─────────────────────────────────
    vec3 normal    = normalize(texture(gNormal, texCoord).rgb * 2.0 - 1.0);
    vec3 fragPos   = reconstructPosition(texCoord);
    vec3 randomVec = normalize(texture(texNoise, texCoord * noiseScale).xyz);

    // ── TBN: rotate kernel to align with surface normal ──
    vec3 tangent   = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN       = mat3(tangent, bitangent, normal);

    // ── occlusion accumulation ────────────────────────
    float occlusion = 0.0;
    for (int i = 0; i < kernelSize; i++) {
        // Transform sample to view-space
        vec3 samplePos = TBN * samples[i];
        samplePos = fragPos + samplePos * radius;

        // Project sample to get its screen-space UV
        vec4 offset = projection * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        offset.xyz  = offset.xyz * 0.5 + 0.5;

        // Clamp to avoid sampling outside the screen
        if (offset.x < 0.0 || offset.x > 1.0 ||
            offset.y < 0.0 || offset.y > 1.0) continue;

        // Get the actual geometry depth at that screen position
        float sampleDepth = reconstructPosition(offset.xy).z;

        // Range check: don't occlude with geometry far away
        float rangeCheck = smoothstep(0.0, 1.0, radius / abs(fragPos.z - sampleDepth));

        // If the sample is behind the actual geometry → occlusion
        occlusion += (sampleDepth >= samplePos.z + bias ? 1.0 : 0.0) * rangeCheck;
    }

    occlusion = 1.0 - (occlusion / float(kernelSize));
    fragOcclusion = occlusion;
}
