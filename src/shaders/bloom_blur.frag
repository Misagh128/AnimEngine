#version 330 core
in  vec2 texCoord;
out vec4 FragColor;

uniform sampler2D image;
uniform vec2      texelSize;
uniform bool      horizontal;

// 9-tap Gaussian weights
const float weight[5] = float[](0.227027, 0.194595, 0.121622, 0.054054, 0.016216);

void main() {
    vec3 result = texture(image, texCoord).rgb * weight[0];
    if (horizontal) {
        for (int i = 1; i < 5; i++) {
            result += texture(image, texCoord + vec2(texelSize.x * i, 0.0)).rgb * weight[i];
            result += texture(image, texCoord - vec2(texelSize.x * i, 0.0)).rgb * weight[i];
        }
    } else {
        for (int i = 1; i < 5; i++) {
            result += texture(image, texCoord + vec2(0.0, texelSize.y * i)).rgb * weight[i];
            result += texture(image, texCoord - vec2(0.0, texelSize.y * i)).rgb * weight[i];
        }
    }
    FragColor = vec4(result, 1.0);
}
