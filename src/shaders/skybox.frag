#version 330 core
in  vec3 localPos;
out vec4 FragColor;

uniform sampler2D envMap;
uniform float     strength;
uniform float     exposure;
uniform vec3      envRotation; // X,Y,Z in radians

const float PI = 3.14159265359;

vec3 rotateDir(vec3 d) {
    // Y (pan)
    float cy = cos(envRotation.y), sy = sin(envRotation.y);
    d = vec3(cy*d.x + sy*d.z, d.y, -sy*d.x + cy*d.z);
    // X (tilt)
    float cx = cos(envRotation.x), sx = sin(envRotation.x);
    d = vec3(d.x, cx*d.y - sx*d.z, sx*d.y + cx*d.z);
    // Z (roll)
    float cz = cos(envRotation.z), sz = sin(envRotation.z);
    d = vec3(cz*d.x - sz*d.y, sz*d.x + cz*d.y, d.z);
    return d;
}

vec2 dirToUV(vec3 dir) {
    float u = 0.5 + atan(dir.z, dir.x) / (2.0 * PI);
    float v = 0.5 - asin(clamp(dir.y, -1.0, 1.0)) / PI;
    return vec2(u, v);
}

void main() {
    vec3 dir   = normalize(localPos);
    dir        = rotateDir(dir);
    vec2 uv    = dirToUV(dir);
    vec3 color = texture(envMap, uv).rgb;

    color *= strength * exposure;
    color  = color / (color + vec3(1.0));
    color  = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
