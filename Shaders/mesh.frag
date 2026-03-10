#version 450

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoord;
layout(location = 3) in vec3 fragWorldPos;

layout(location = 0) out vec4 outColor;

void main() {
    // Simple directional light
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.3));
    vec3 norm = normalize(fragNormal);

    float ambient = 0.25;
    float diffuse = max(dot(norm, lightDir), 0.0);
    // Also add a second fill light from opposite direction
    float fill = max(dot(norm, normalize(vec3(-0.3, 0.5, -0.5))), 0.0) * 0.3;
    float light = ambient + diffuse * 0.65 + fill;

    vec3 color = fragColor * light;
    outColor = vec4(color, 1.0);
}

