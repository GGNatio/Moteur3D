#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>

namespace Engine {

// ── Texture Data ─────────────────────────────────────────────────────────────
struct TextureData {
    int width   = 0;
    int height  = 0;
    int channels = 0;
    std::vector<unsigned char> pixels;
    std::string path;
    bool loaded = false;
};

// ── Material Data ────────────────────────────────────────────────────────────
struct MaterialData {
    std::string name      = "Default";
    std::string path;                         // .mat file path

    // PBR-like properties
    glm::vec3 albedoColor  = {0.8f, 0.8f, 0.8f};
    float     opacity       = 1.0f;
    float     roughness     = 0.5f;
    float     metallic      = 0.0f;
    glm::vec3 emissiveColor = {0.0f, 0.0f, 0.0f};
    float     emissiveStrength = 0.0f;

    // Texture paths (relative to project Assets/)
    std::string albedoTexture;                // diffuse / base color map
    std::string normalTexture;                // normal map
    std::string roughnessTexture;             // roughness map
    std::string metallicTexture;              // metallic map
    std::string aoTexture;                    // ambient occlusion map
    std::string emissiveTexture;              // emissive map

    bool loaded = false;
};

// ── Vertex ───────────────────────────────────────────────────────────────────
struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texCoord;
    glm::vec3 color = {1.0f, 1.0f, 1.0f};
};

// ── Mesh Data ────────────────────────────────────────────────────────────────
struct MeshData {
    std::vector<Vertex>   vertices;
    std::vector<uint32_t> indices;
    std::string path;
    std::string name;
    std::string materialName;                 // associated material name (from mtl/fbx)
    bool loaded = false;

    // AABB bounding box
    glm::vec3 boundsMin = {0, 0, 0};
    glm::vec3 boundsMax = {0, 0, 0};

    void calculateBounds() {
        if (vertices.empty()) return;
        boundsMin = boundsMax = vertices[0].position;
        for (const auto& v : vertices) {
            boundsMin = glm::min(boundsMin, v.position);
            boundsMax = glm::max(boundsMax, v.position);
        }
    }
};

// ── Shader Data ──────────────────────────────────────────────────────────────
struct ShaderData {
    std::vector<char> spirvCode;
    std::string path;
    std::string name;
    bool loaded = false;
};

} // namespace Engine

