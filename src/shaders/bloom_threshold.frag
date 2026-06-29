#version 330 core
in  vec2 texCoord;
out vec4 FragColor;

uniform sampler2D scene;
uniform float     threshold;

void main() {
    vec3 color = texture(scene, texCoord).rgb;
    // Luminance
    float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
    // Only pass pixels brighter than threshold
    FragColor = (brightness > threshold) ? vec4(color, 1.0) : vec4(0.0);
}
