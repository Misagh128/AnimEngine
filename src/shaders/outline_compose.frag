#version 330 core
in  vec2 texCoord;
out vec4 fragColor;

uniform sampler2D sceneTexture;
uniform sampler2D maskTexture;
uniform vec3      outlineColor;
uniform float     outlineWidth;  // pixel radius (C++ sends width * 0.5)
uniform vec2      texelSize;

// ── Smooth outline with sub-pixel anti-aliasing ───────────────────────────────
// FIX A2: outlineWidth is now a pixel-radius value (0.5–4.0).
//   spread = outlineWidth  (already remapped by C++ as width * 0.5)
//   width=1 → spread=0.5 → very thin   |   width=8 → spread=4 → thick
// The previous spread = max(1.0, outlineWidth) made even width=1 appear thick.

void main() {
    vec4  scene    = texture(sceneTexture, texCoord);
    float maskHere = texture(maskTexture,  texCoord).r;

    // spread IS the pixel radius — no remapping needed here
    float spread = max(0.5, outlineWidth);
    float total  = 0.0;
    float weight = 0.0;

    // Circular Gaussian kernel with half-pixel sub-steps (reduces staircasing)
    const float STEP = 0.5;
    for (float x = -spread; x <= spread; x += STEP) {
        for (float y = -spread; y <= spread; y += STEP) {
            float d = length(vec2(x, y));
            if (d > spread + 0.5 || d < 0.001) continue;

            // Gaussian-like falloff: edge samples contribute more than far ones
            float w = 1.0 - smoothstep(spread * 0.5, spread, d);
            float n = texture(maskTexture, texCoord + vec2(x, y) * texelSize).r;

            total  += abs(maskHere - n) * w;
            weight += w;
        }
    }

    float edge = weight > 0.0 ? total / weight : 0.0;

    // Smoothstep for anti-aliased, sub-pixel edge transition
    edge = smoothstep(0.05, 0.4, edge);

    // Faint inner glow so outline looks graceful at grazing angles
    float inner = maskHere * 0.08;
    float alpha = clamp(edge + inner, 0.0, 1.0);

    fragColor = mix(scene, vec4(outlineColor, 1.0), alpha);
}
