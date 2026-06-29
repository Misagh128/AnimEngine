#version 330 core

in vec3 nearPoint;
in vec3 farPoint;
in mat4 fragView;
in mat4 fragProj;

out vec4 FragColor;

uniform float near;
uniform float far;
uniform vec3  gridColor;
uniform float cellSize;       // world-space size per major cell (default 1.0)
uniform int   subdivisions;   // sub-lines per cell (default 5)
uniform int   showAxes;       // 1 = draw red/green X/Z axes

float gridLine(vec2 coord) {
    vec2 g = abs(fract(coord - 0.5) - 0.5) / fwidth(coord);
    return 1.0 - min(min(g.x, g.y), 1.0);
}

float computeDepth(vec3 pos) {
    vec4 clip = fragProj * fragView * vec4(pos, 1.0);
    return clip.z / clip.w;
}

float linearizeDepth(float d) {
    return (2.0 * near * far) / (far + near - d * (far - near));
}

void main() {
    float t = -nearPoint.y / (farPoint.y - nearPoint.y);
    if (t <= 0.0) discard;

    vec3 pos = nearPoint + t * (farPoint - nearPoint);

    gl_FragDepth = computeDepth(pos) * 0.5 + 0.5;

    float linDepth = linearizeDepth(gl_FragDepth);
    float linFar   = linearizeDepth(1.0);
    float fade     = max(0.0, 1.0 - (linDepth / linFar) * 1.5);
    if (fade <= 0.001) discard;

    mat3 rotT   = transpose(mat3(fragView));
    vec3 camPos = -rotT * vec3(fragView[3]);
    float camDist = max(0.1, abs(camPos.y));

    // ── LOD grid scaling ──────────────────────────────────────────────────────
    // cellSize controls the base world-space unit; subdivisions adds fine lines.
    // We keep the log-based auto-LOD but start from cellSize instead of 2.0.
    float minCell = max(0.01, cellSize);
    float scale1  = minCell * pow(10.0, floor(log(camDist / minCell) / log(10.0)));
    float scale2  = scale1 * 10.0;
    float blend   = fract(log(camDist / minCell) / log(10.0));

    float g1    = gridLine(pos.xz / scale1);
    float g2    = gridLine(pos.xz / scale2);
    float alpha = mix(g1, g2 * 0.5, smoothstep(0.4, 0.9, blend)) * fade;

    // ── Sub-grid (finer lines at subdivisions) ────────────────────────────────
    if (subdivisions > 1) {
        float subScale = scale1 / float(subdivisions);
        float gs       = gridLine(pos.xz / subScale) * 0.35;
        alpha = max(alpha, gs * fade);
    }

    if (alpha < 0.01) discard;

    vec3 col = gridColor;

    // ── Axes ──────────────────────────────────────────────────────────────────
    if (showAxes != 0) {
        float axisW = 0.02 / scale1;
        float axisBlend = 0.85;
        if (abs(pos.z) < axisW * scale1) col = mix(col, vec3(0.72, 0.12, 0.12), axisBlend); // X axis red
        if (abs(pos.x) < axisW * scale1) col = mix(col, vec3(0.12, 0.55, 0.12), axisBlend); // Z axis green
    }

    FragColor = vec4(col, alpha);
}
