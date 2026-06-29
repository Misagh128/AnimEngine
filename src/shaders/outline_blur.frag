#version 330 core
in  vec2 texCoord;
out vec4 fragColor;

uniform sampler2D maskTex;
uniform vec2      texelSize;
uniform float     blurRadius;

void main() {

    float weights[5] = float[](0.227, 0.194, 0.121, 0.054, 0.016);
    float result = texture(maskTex, texCoord).r * weights[0];

    for (int i = 1; i <= 4; i++) {
        float offset = float(i) * blurRadius;
        result += texture(maskTex, texCoord + vec2(texelSize.x * offset, 0)).r * weights[i];
        result += texture(maskTex, texCoord - vec2(texelSize.x * offset, 0)).r * weights[i];
        result += texture(maskTex, texCoord + vec2(0, texelSize.y * offset)).r * weights[i];
        result += texture(maskTex, texCoord - vec2(0, texelSize.y * offset)).r * weights[i];
    }

    fragColor = vec4(result, result, result, 1.0);
}
