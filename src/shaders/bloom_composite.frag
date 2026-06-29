#version 330 core
in  vec2 texCoord;
out vec4 FragColor;

uniform sampler2D scene;
uniform sampler2D bloomTex;
uniform float     intensity;

void main() {
    vec3 hdrColor  = texture(scene,    texCoord).rgb;
    vec3 bloomColor = texture(bloomTex, texCoord).rgb;
    FragColor = vec4(hdrColor + bloomColor * intensity, 1.0);
}
