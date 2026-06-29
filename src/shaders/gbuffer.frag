#version 330 core
in vec3 viewNormal;

layout(location = 0) out vec3 outNormal;

void main() {
    // Store view-space normal in [0,1] range
    outNormal = normalize(viewNormal) * 0.5 + 0.5;
}
