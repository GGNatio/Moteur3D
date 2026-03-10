#include "AssetManager.h"
#include "Core/Log.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace Engine {

AssetManager::AssetManager() {
    addSearchPath(".");
    LOG_INFO("AssetManager initialized.");
}

// ── Search path management ───────────────────────────────────────────────────

void AssetManager::addSearchPath(const std::string& path) {
    m_searchPaths.push_back(path);
}

std::string AssetManager::resolvePath(const std::string& relativePath) const {
    namespace fs = std::filesystem;

    // Direct path
    if (fs::exists(relativePath)) return relativePath;

    // Search paths
    for (const auto& sp : m_searchPaths) {
        fs::path full = fs::path(sp) / relativePath;
        if (fs::exists(full)) return full.string();
    }
    return relativePath;
}

// ── Textures ─────────────────────────────────────────────────────────────────

std::shared_ptr<TextureData> AssetManager::loadTexture(const std::string& path) {
    // Check cache
    auto it = m_textures.find(path);
    if (it != m_textures.end()) return it->second;

    std::string fullPath = resolvePath(path);
    auto tex = loadTextureFromFile(fullPath);
    if (tex) {
        m_textures[path] = tex;
    }
    return tex;
}

std::shared_ptr<TextureData> AssetManager::getTexture(const std::string& path) const {
    auto it = m_textures.find(path);
    return (it != m_textures.end()) ? it->second : nullptr;
}

bool AssetManager::hasTexture(const std::string& path) const {
    return m_textures.find(path) != m_textures.end();
}

std::shared_ptr<TextureData> AssetManager::loadTextureFromFile(const std::string& fullPath) {
    auto tex = std::make_shared<TextureData>();
    tex->path = fullPath;

    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(fullPath.c_str(), &tex->width, &tex->height, &tex->channels, 4);

    if (!data) {
        LOG_WARN("Failed to load texture: " << fullPath);
        return nullptr;
    }

    size_t size = tex->width * tex->height * 4;
    tex->pixels.assign(data, data + size);
    tex->channels = 4;
    tex->loaded = true;

    stbi_image_free(data);
    LOG_INFO("Texture loaded: " << fullPath << " (" << tex->width << "x" << tex->height << ")");
    return tex;
}

// ── Meshes ───────────────────────────────────────────────────────────────────

std::shared_ptr<MeshData> AssetManager::loadMesh(const std::string& path) {
    auto it = m_meshes.find(path);
    if (it != m_meshes.end()) return it->second;

    std::string fullPath = resolvePath(path);

    // Detect format by extension
    std::string ext = std::filesystem::path(fullPath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    std::shared_ptr<MeshData> mesh;
    if (ext == ".obj") {
        mesh = loadOBJ(fullPath);
    } else if (ext == ".dae") {
        mesh = loadDAE(fullPath);
    } else if (ext == ".fbx") {
        mesh = loadFBX(fullPath);
    } else if (ext == ".gltf" || ext == ".glb") {
        LOG_WARN("glTF/GLB import: convert to .obj or .dae for now: " << fullPath);
        return nullptr;
    } else {
        LOG_WARN("Unsupported mesh format '" << ext << "': " << fullPath);
        return nullptr;
    }

    if (mesh) {
        m_meshes[path] = mesh;
    }
    return mesh;
}

std::shared_ptr<MeshData> AssetManager::getMesh(const std::string& path) const {
    auto it = m_meshes.find(path);
    return (it != m_meshes.end()) ? it->second : nullptr;
}

bool AssetManager::hasMesh(const std::string& path) const {
    return m_meshes.find(path) != m_meshes.end();
}

std::shared_ptr<MeshData> AssetManager::loadOBJ(const std::string& fullPath) {
    std::ifstream file(fullPath);
    if (!file.is_open()) {
        LOG_WARN("Failed to load mesh: " << fullPath);
        return nullptr;
    }

    auto mesh = std::make_shared<MeshData>();
    mesh->path = fullPath;
    mesh->name = std::filesystem::path(fullPath).stem().string();

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> texCoords;
    std::string mtlLib;
    std::string currentMaterial;

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string type;
        iss >> type;

        if (type == "mtllib") {
            iss >> mtlLib;
        } else if (type == "usemtl") {
            iss >> currentMaterial;
            if (mesh->materialName.empty()) {
                mesh->materialName = currentMaterial;
            }
        } else if (type == "v") {
            glm::vec3 pos;
            iss >> pos.x >> pos.y >> pos.z;
            positions.push_back(pos);
        } else if (type == "vn") {
            glm::vec3 n;
            iss >> n.x >> n.y >> n.z;
            normals.push_back(n);
        } else if (type == "vt") {
            glm::vec2 uv;
            iss >> uv.x >> uv.y;
            texCoords.push_back(uv);
        } else if (type == "f") {
            // Parse face — supports v, v/vt, v/vt/vn, v//vn
            std::string vertStr;
            std::vector<Vertex> faceVerts;

            while (iss >> vertStr) {
                Vertex vert;
                int vi = 0, ti = 0, ni = 0;

                if (sscanf(vertStr.c_str(), "%d/%d/%d", &vi, &ti, &ni) == 3) {
                    vert.position = positions[vi - 1];
                    vert.texCoord = texCoords[ti - 1];
                    vert.normal   = normals[ni - 1];
                } else if (sscanf(vertStr.c_str(), "%d//%d", &vi, &ni) == 2) {
                    vert.position = positions[vi - 1];
                    vert.normal   = normals[ni - 1];
                } else if (sscanf(vertStr.c_str(), "%d/%d", &vi, &ti) == 2) {
                    vert.position = positions[vi - 1];
                    vert.texCoord = texCoords[ti - 1];
                } else {
                    vi = std::stoi(vertStr);
                    vert.position = positions[vi - 1];
                }
                faceVerts.push_back(vert);
            }

            // Triangulate (fan triangulation)
            for (size_t i = 1; i + 1 < faceVerts.size(); i++) {
                uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
                mesh->vertices.push_back(faceVerts[0]);
                mesh->vertices.push_back(faceVerts[i]);
                mesh->vertices.push_back(faceVerts[i + 1]);
                mesh->indices.push_back(base);
                mesh->indices.push_back(base + 1);
                mesh->indices.push_back(base + 2);
            }
        }
    }

    // Try to load associated .mtl file
    if (!mtlLib.empty()) {
        namespace fs = std::filesystem;
        fs::path mtlPath = fs::path(fullPath).parent_path() / mtlLib;
        if (fs::exists(mtlPath) && !mesh->materialName.empty()) {
            auto mat = loadMTL(mtlPath.string(), mesh->materialName);
            if (mat) {
                // Apply material color to vertices if no per-vertex color set
                for (auto& v : mesh->vertices) {
                    v.color = mat->albedoColor;
                }
            }
        }
    }

    mesh->calculateBounds();
    mesh->loaded = true;

    LOG_INFO("Mesh loaded: " << mesh->name << " (" << mesh->vertices.size()
             << " verts, " << mesh->indices.size() / 3 << " tris"
             << (mesh->materialName.empty() ? "" : ", mat=" + mesh->materialName) << ")");
    return mesh;
}

// ── Shaders ──────────────────────────────────────────────────────────────────

std::shared_ptr<ShaderData> AssetManager::loadShader(const std::string& path) {
    auto it = m_shaders.find(path);
    if (it != m_shaders.end()) return it->second;

    std::string fullPath = resolvePath(path);
    auto shader = loadSPIRV(fullPath);
    if (shader) {
        m_shaders[path] = shader;
    }
    return shader;
}

std::shared_ptr<ShaderData> AssetManager::getShader(const std::string& path) const {
    auto it = m_shaders.find(path);
    return (it != m_shaders.end()) ? it->second : nullptr;
}

std::shared_ptr<ShaderData> AssetManager::loadSPIRV(const std::string& fullPath) {
    std::ifstream file(fullPath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        LOG_WARN("Failed to load shader: " << fullPath);
        return nullptr;
    }

    auto shader = std::make_shared<ShaderData>();
    shader->path = fullPath;
    shader->name = std::filesystem::path(fullPath).stem().string();

    size_t size = file.tellg();
    shader->spirvCode.resize(size);
    file.seekg(0);
    file.read(shader->spirvCode.data(), static_cast<std::streamsize>(size));
    shader->loaded = true;

    LOG_INFO("Shader loaded: " << shader->name << " (" << size << " bytes)");
    return shader;
}

// ── Built-in primitives ──────────────────────────────────────────────────────

std::shared_ptr<MeshData> AssetManager::getCubeMesh() {
    auto it = m_meshes.find("__builtin_cube");
    if (it != m_meshes.end()) return it->second;

    auto mesh = std::make_shared<MeshData>();
    mesh->name = "Cube";
    mesh->path = "__builtin_cube";

    // 24 vertices (4 per face, with proper normals)
    struct FaceData { glm::vec3 normal; glm::vec3 v[4]; glm::vec2 uv[4]; };
    FaceData faces[] = {
        // Front
        {{0,0,1},  {{-0.5f,-0.5f,0.5f},{0.5f,-0.5f,0.5f},{0.5f,0.5f,0.5f},{-0.5f,0.5f,0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
        // Back
        {{0,0,-1}, {{0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},{-0.5f,0.5f,-0.5f},{0.5f,0.5f,-0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
        // Right
        {{1,0,0},  {{0.5f,-0.5f,0.5f},{0.5f,-0.5f,-0.5f},{0.5f,0.5f,-0.5f},{0.5f,0.5f,0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
        // Left
        {{-1,0,0}, {{-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,0.5f},{-0.5f,0.5f,0.5f},{-0.5f,0.5f,-0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
        // Top
        {{0,1,0},  {{-0.5f,0.5f,0.5f},{0.5f,0.5f,0.5f},{0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
        // Bottom
        {{0,-1,0}, {{-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},{0.5f,-0.5f,0.5f},{-0.5f,-0.5f,0.5f}},
                   {{0,0},{1,0},{1,1},{0,1}}},
    };

    for (auto& f : faces) {
        uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
        for (int i = 0; i < 4; i++) {
            mesh->vertices.push_back({f.v[i], f.normal, f.uv[i]});
        }
        mesh->indices.push_back(base); mesh->indices.push_back(base+1); mesh->indices.push_back(base+2);
        mesh->indices.push_back(base); mesh->indices.push_back(base+2); mesh->indices.push_back(base+3);
    }

    mesh->calculateBounds();
    mesh->loaded = true;
    m_meshes["__builtin_cube"] = mesh;
    return mesh;
}

std::shared_ptr<MeshData> AssetManager::getSphereMesh(int segments, int rings) {
    auto it = m_meshes.find("__builtin_sphere");
    if (it != m_meshes.end()) return it->second;

    auto mesh = std::make_shared<MeshData>();
    mesh->name = "Sphere";
    mesh->path = "__builtin_sphere";

    for (int y = 0; y <= rings; y++) {
        for (int x = 0; x <= segments; x++) {
            float xSeg = static_cast<float>(x) / segments;
            float ySeg = static_cast<float>(y) / rings;
            float xPos = std::cos(xSeg * 2.0f * static_cast<float>(M_PI)) * std::sin(ySeg * static_cast<float>(M_PI));
            float yPos = std::cos(ySeg * static_cast<float>(M_PI));
            float zPos = std::sin(xSeg * 2.0f * static_cast<float>(M_PI)) * std::sin(ySeg * static_cast<float>(M_PI));

            Vertex v;
            v.position = glm::vec3(xPos, yPos, zPos) * 0.5f;
            v.normal   = glm::vec3(xPos, yPos, zPos);
            v.texCoord = glm::vec2(xSeg, ySeg);
            mesh->vertices.push_back(v);
        }
    }

    for (int y = 0; y < rings; y++) {
        for (int x = 0; x < segments; x++) {
            uint32_t i0 = y * (segments + 1) + x;
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + segments + 1;
            uint32_t i3 = i2 + 1;

            mesh->indices.push_back(i0); mesh->indices.push_back(i2); mesh->indices.push_back(i1);
            mesh->indices.push_back(i1); mesh->indices.push_back(i2); mesh->indices.push_back(i3);
        }
    }

    mesh->calculateBounds();
    mesh->loaded = true;
    m_meshes["__builtin_sphere"] = mesh;
    return mesh;
}

std::shared_ptr<MeshData> AssetManager::getPlaneMesh() {
    auto it = m_meshes.find("__builtin_plane");
    if (it != m_meshes.end()) return it->second;

    auto mesh = std::make_shared<MeshData>();
    mesh->name = "Plane";
    mesh->path = "__builtin_plane";

    mesh->vertices = {
        {{-0.5f, 0.0f,  0.5f}, {0,1,0}, {0,1}, {0.4f, 0.4f, 0.45f}},
        {{ 0.5f, 0.0f,  0.5f}, {0,1,0}, {1,1}, {0.4f, 0.4f, 0.45f}},
        {{ 0.5f, 0.0f, -0.5f}, {0,1,0}, {1,0}, {0.4f, 0.4f, 0.45f}},
        {{-0.5f, 0.0f, -0.5f}, {0,1,0}, {0,0}, {0.4f, 0.4f, 0.45f}},
    };
    mesh->indices = {0, 1, 2, 0, 2, 3};

    mesh->calculateBounds();
    mesh->loaded = true;
    m_meshes["__builtin_plane"] = mesh;
    return mesh;
}

void AssetManager::clear() {
    m_textures.clear();
    m_meshes.clear();
    m_shaders.clear();
    m_materials.clear();
    LOG_INFO("AssetManager cleared.");
}

std::shared_ptr<MeshData> AssetManager::getGridMesh(int halfExtent, float spacing) {
    auto it = m_meshes.find("__builtin_grid");
    if (it != m_meshes.end()) return it->second;

    auto mesh = std::make_shared<MeshData>();
    mesh->name = "Grid";
    mesh->path = "__builtin_grid";

    // Grid color: subtle gray
    glm::vec3 lineColor = {0.35f, 0.35f, 0.38f};
    glm::vec3 axisColorX = {0.6f, 0.2f, 0.2f}; // red for X axis
    glm::vec3 axisColorZ = {0.2f, 0.2f, 0.6f}; // blue for Z axis
    float lineWidth = 0.02f; // thin quads

    auto addLine = [&](glm::vec3 a, glm::vec3 b, float w, glm::vec3 color) {
        glm::vec3 dir = glm::normalize(b - a);
        // Perpendicular in the XZ plane
        glm::vec3 perp = glm::vec3(-dir.z, 0.0f, dir.x) * w;
        glm::vec3 up = {0, 1, 0};

        uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
        mesh->vertices.push_back({a - perp, up, {0,0}, color});
        mesh->vertices.push_back({a + perp, up, {1,0}, color});
        mesh->vertices.push_back({b + perp, up, {1,1}, color});
        mesh->vertices.push_back({b - perp, up, {0,1}, color});
        mesh->indices.push_back(base);
        mesh->indices.push_back(base + 1);
        mesh->indices.push_back(base + 2);
        mesh->indices.push_back(base);
        mesh->indices.push_back(base + 2);
        mesh->indices.push_back(base + 3);
    };

    float ext = static_cast<float>(halfExtent);

    // Lines along X (varying Z)
    for (int i = -halfExtent; i <= halfExtent; i++) {
        float z = static_cast<float>(i) * spacing;
        glm::vec3 color = (i == 0) ? axisColorX : lineColor;
        float w = (i == 0) ? lineWidth * 2.0f : lineWidth;
        addLine({-ext, 0.001f, z}, {ext, 0.001f, z}, w, color);
    }

    // Lines along Z (varying X)
    for (int i = -halfExtent; i <= halfExtent; i++) {
        float x = static_cast<float>(i) * spacing;
        glm::vec3 color = (i == 0) ? axisColorZ : lineColor;
        float w = (i == 0) ? lineWidth * 2.0f : lineWidth;
        addLine({x, 0.001f, -ext}, {x, 0.001f, ext}, w, color);
    }

    mesh->calculateBounds();
    mesh->loaded = true;
    m_meshes["__builtin_grid"] = mesh;
    return mesh;
}

// ── Materials ────────────────────────────────────────────────────────────────

std::shared_ptr<MaterialData> AssetManager::loadMaterial(const std::string& path) {
    auto it = m_materials.find(path);
    if (it != m_materials.end()) return it->second;

    std::string fullPath = resolvePath(path);
    auto mat = loadMaterialFromFile(fullPath);
    if (mat) {
        m_materials[path] = mat;
        m_materials[mat->name] = mat;  // also index by name
    }
    return mat;
}

std::shared_ptr<MaterialData> AssetManager::getMaterial(const std::string& name) const {
    auto it = m_materials.find(name);
    return (it != m_materials.end()) ? it->second : nullptr;
}

bool AssetManager::hasMaterial(const std::string& name) const {
    return m_materials.find(name) != m_materials.end();
}

std::shared_ptr<MaterialData> AssetManager::createDefaultMaterial(const std::string& name,
                                                                    const glm::vec3& color) {
    auto mat = std::make_shared<MaterialData>();
    mat->name = name;
    mat->albedoColor = color;
    mat->loaded = true;
    m_materials[name] = mat;
    return mat;
}

std::vector<std::string> AssetManager::getMaterialNames() const {
    std::vector<std::string> names;
    for (auto& [key, mat] : m_materials) {
        // Avoid duplicates (we store by path AND name)
        if (key == mat->name) {
            names.push_back(key);
        }
    }
    return names;
}

std::vector<std::string> AssetManager::getImportedMeshNames() const {
    std::vector<std::string> names;
    for (auto& [key, mesh] : m_meshes) {
        // Skip builtins
        if (key.rfind("__builtin_", 0) == 0) continue;
        names.push_back(key);
    }
    return names;
}

bool AssetManager::saveMaterial(const MaterialData& mat, const std::string& filePath) {
    namespace fs = std::filesystem;
    fs::create_directories(fs::path(filePath).parent_path());

    std::ofstream file(filePath);
    if (!file.is_open()) {
        LOG_WARN("Failed to save material: " << filePath);
        return false;
    }

    file << "[Material]\n";
    file << "name=" << mat.name << "\n";
    file << "albedo=" << mat.albedoColor.r << "," << mat.albedoColor.g << "," << mat.albedoColor.b << "\n";
    file << "opacity=" << mat.opacity << "\n";
    file << "roughness=" << mat.roughness << "\n";
    file << "metallic=" << mat.metallic << "\n";
    file << "emissive=" << mat.emissiveColor.r << "," << mat.emissiveColor.g << "," << mat.emissiveColor.b << "\n";
    file << "emissiveStrength=" << mat.emissiveStrength << "\n";
    if (!mat.albedoTexture.empty())    file << "albedoTexture=" << mat.albedoTexture << "\n";
    if (!mat.normalTexture.empty())    file << "normalTexture=" << mat.normalTexture << "\n";
    if (!mat.roughnessTexture.empty()) file << "roughnessTexture=" << mat.roughnessTexture << "\n";
    if (!mat.metallicTexture.empty())  file << "metallicTexture=" << mat.metallicTexture << "\n";
    if (!mat.aoTexture.empty())        file << "aoTexture=" << mat.aoTexture << "\n";
    if (!mat.emissiveTexture.empty())  file << "emissiveTexture=" << mat.emissiveTexture << "\n";

    file.close();
    LOG_INFO("Material saved: " << mat.name << " -> " << filePath);
    return true;
}

std::shared_ptr<MaterialData> AssetManager::loadMaterialFromFile(const std::string& fullPath) {
    std::ifstream file(fullPath);
    if (!file.is_open()) {
        LOG_WARN("Failed to load material: " << fullPath);
        return nullptr;
    }

    auto mat = std::make_shared<MaterialData>();
    mat->path = fullPath;

    std::string line;
    while (std::getline(file, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty() || line[0] == '[') continue;

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        if (key == "name") mat->name = val;
        else if (key == "albedo") sscanf(val.c_str(), "%f,%f,%f", &mat->albedoColor.r, &mat->albedoColor.g, &mat->albedoColor.b);
        else if (key == "opacity") mat->opacity = std::stof(val);
        else if (key == "roughness") mat->roughness = std::stof(val);
        else if (key == "metallic") mat->metallic = std::stof(val);
        else if (key == "emissive") sscanf(val.c_str(), "%f,%f,%f", &mat->emissiveColor.r, &mat->emissiveColor.g, &mat->emissiveColor.b);
        else if (key == "emissiveStrength") mat->emissiveStrength = std::stof(val);
        else if (key == "albedoTexture") mat->albedoTexture = val;
        else if (key == "normalTexture") mat->normalTexture = val;
        else if (key == "roughnessTexture") mat->roughnessTexture = val;
        else if (key == "metallicTexture") mat->metallicTexture = val;
        else if (key == "aoTexture") mat->aoTexture = val;
        else if (key == "emissiveTexture") mat->emissiveTexture = val;
    }

    mat->loaded = true;
    LOG_INFO("Material loaded: " << mat->name);
    return mat;
}

// ── MTL Parser (OBJ companion) ──────────────────────────────────────────────

std::shared_ptr<MaterialData> AssetManager::loadMTL(const std::string& mtlPath, const std::string& matName) {
    // Check cache
    if (hasMaterial(matName)) return getMaterial(matName);

    std::ifstream file(mtlPath);
    if (!file.is_open()) {
        LOG_WARN("Failed to load MTL: " << mtlPath);
        return nullptr;
    }

    namespace fs = std::filesystem;
    fs::path mtlDir = fs::path(mtlPath).parent_path();

    std::shared_ptr<MaterialData> result;
    std::shared_ptr<MaterialData> current;

    std::string line;
    while (std::getline(file, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string keyword;
        iss >> keyword;

        if (keyword == "newmtl") {
            std::string name;
            iss >> name;
            current = std::make_shared<MaterialData>();
            current->name = name;
            current->path = mtlPath;
            current->loaded = true;
            m_materials[name] = current;
            if (name == matName) result = current;
        } else if (current) {
            if (keyword == "Kd") {
                iss >> current->albedoColor.r >> current->albedoColor.g >> current->albedoColor.b;
            } else if (keyword == "Ks") {
                // Specular — approximate metallic
                float r, g, b;
                iss >> r >> g >> b;
                current->metallic = (r + g + b) / 3.0f;
            } else if (keyword == "Ns") {
                float ns;
                iss >> ns;
                // Convert OBJ shininess (0-1000) to roughness (1-0)
                current->roughness = 1.0f - std::min(ns / 1000.0f, 1.0f);
            } else if (keyword == "d") {
                iss >> current->opacity;
            } else if (keyword == "Tr") {
                float tr;
                iss >> tr;
                current->opacity = 1.0f - tr;
            } else if (keyword == "Ke") {
                iss >> current->emissiveColor.r >> current->emissiveColor.g >> current->emissiveColor.b;
                float emMax = std::max({current->emissiveColor.r, current->emissiveColor.g, current->emissiveColor.b});
                if (emMax > 0.0f) current->emissiveStrength = emMax;
            } else if (keyword == "map_Kd") {
                std::string texFile;
                iss >> texFile;
                fs::path texPath = mtlDir / texFile;
                if (fs::exists(texPath)) {
                    current->albedoTexture = texPath.string();
                } else {
                    current->albedoTexture = texFile;
                }
            } else if (keyword == "map_Bump" || keyword == "bump" || keyword == "map_bump") {
                std::string texFile;
                iss >> texFile;
                fs::path texPath = mtlDir / texFile;
                current->normalTexture = fs::exists(texPath) ? texPath.string() : texFile;
            } else if (keyword == "map_Ks") {
                std::string texFile;
                iss >> texFile;
                fs::path texPath = mtlDir / texFile;
                current->metallicTexture = fs::exists(texPath) ? texPath.string() : texFile;
            }
        }
    }

    if (result) {
        LOG_INFO("MTL material loaded: " << result->name << " from " << mtlPath);
    }
    return result;
}

// ── DAE (Collada) Basic Loader ──────────────────────────────────────────────

std::shared_ptr<MeshData> AssetManager::loadDAE(const std::string& fullPath) {
    std::ifstream file(fullPath);
    if (!file.is_open()) {
        LOG_WARN("Failed to load DAE/FBX: " << fullPath);
        return nullptr;
    }

    // Basic XML-ish text parser for COLLADA <float_array> geometry data
    auto mesh = std::make_shared<MeshData>();
    mesh->path = fullPath;
    mesh->name = std::filesystem::path(fullPath).stem().string();

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());

    // Helper: extract float array from <float_array ...>data</float_array>
    auto extractFloats = [&](const std::string& idContains) -> std::vector<float> {
        std::vector<float> result;
        std::string searchTag = "float_array";
        size_t pos = 0;
        while ((pos = content.find("<" + searchTag, pos)) != std::string::npos) {
            // Check if this float_array's id contains the search string
            size_t tagEnd = content.find('>', pos);
            if (tagEnd == std::string::npos) break;
            std::string tagContent = content.substr(pos, tagEnd - pos);
            if (tagContent.find(idContains) == std::string::npos) {
                pos = tagEnd;
                continue;
            }
            size_t dataStart = tagEnd + 1;
            size_t dataEnd = content.find("</" + searchTag + ">", dataStart);
            if (dataEnd == std::string::npos) break;
            std::string data = content.substr(dataStart, dataEnd - dataStart);
            std::istringstream iss(data);
            float f;
            while (iss >> f) result.push_back(f);
            break;
        }
        return result;
    };

    // Try to find positions, normals
    auto posFloats = extractFloats("position");
    if (posFloats.empty()) posFloats = extractFloats("Position");
    if (posFloats.empty()) posFloats = extractFloats("mesh-positions");

    auto normFloats = extractFloats("normal");
    if (normFloats.empty()) normFloats = extractFloats("Normal");

    if (posFloats.size() < 3) {
        LOG_WARN("DAE: No position data found in " << fullPath);
        return nullptr;
    }

    // Build vertices from positions
    std::vector<glm::vec3> positions;
    for (size_t i = 0; i + 2 < posFloats.size(); i += 3) {
        positions.push_back({posFloats[i], posFloats[i+1], posFloats[i+2]});
    }

    std::vector<glm::vec3> normals;
    for (size_t i = 0; i + 2 < normFloats.size(); i += 3) {
        normals.push_back({normFloats[i], normFloats[i+1], normFloats[i+2]});
    }

    // Try to find triangle indices: <p> inside <triangles> or <polylist>
    auto findIndices = [&](const std::string& tag) -> std::vector<int> {
        std::vector<int> result;
        size_t pos = content.find("<" + tag);
        if (pos == std::string::npos) return result;
        size_t pStart = content.find("<p>", pos);
        if (pStart == std::string::npos) return result;
        pStart += 3;
        size_t pEnd = content.find("</p>", pStart);
        if (pEnd == std::string::npos) return result;
        std::string data = content.substr(pStart, pEnd - pStart);
        std::istringstream iss(data);
        int idx;
        while (iss >> idx) result.push_back(idx);
        return result;
    };

    auto triIndices = findIndices("triangles");
    if (triIndices.empty()) triIndices = findIndices("polylist");

    if (!triIndices.empty()) {
        // Determine stride (how many indices per vertex — depends on inputs)
        // Count <input> elements inside <triangles>
        int inputCount = 0;
        size_t triPos = content.find("<triangles");
        if (triPos == std::string::npos) triPos = content.find("<polylist");
        if (triPos != std::string::npos) {
            size_t endTag = content.find(">", triPos);
            // Simplified: count <input elements between <triangles> and </triangles>
            size_t searchEnd = content.find("</", triPos + 1);
            std::string triBlock = content.substr(triPos, searchEnd - triPos);
            size_t ip = 0;
            while ((ip = triBlock.find("<input", ip)) != std::string::npos) {
                inputCount++;
                ip += 6;
            }
        }
        int stride = std::max(inputCount, 1);

        for (size_t i = 0; i + (stride * 3 - 1) < triIndices.size(); i += stride * 3) {
            for (int v = 0; v < 3; v++) {
                int posIdx = triIndices[i + v * stride];
                Vertex vert;
                if (posIdx >= 0 && posIdx < (int)positions.size()) {
                    vert.position = positions[posIdx];
                }
                if (stride > 1 && !normals.empty()) {
                    int normIdx = triIndices[i + v * stride + 1];
                    if (normIdx >= 0 && normIdx < (int)normals.size()) {
                        vert.normal = normals[normIdx];
                    }
                }
                uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
                mesh->vertices.push_back(vert);
                mesh->indices.push_back(base);
            }
        }
    } else {
        // Fallback: just use positions as triangle soup
        for (size_t i = 0; i + 2 < positions.size(); i += 3) {
            for (int v = 0; v < 3; v++) {
                Vertex vert;
                vert.position = positions[i + v];
                if (i + v < normals.size()) vert.normal = normals[i + v];
                uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
                mesh->vertices.push_back(vert);
                mesh->indices.push_back(base);
            }
        }
    }

    if (mesh->vertices.empty()) {
        LOG_WARN("DAE: No geometry extracted from " << fullPath);
        return nullptr;
    }

    mesh->calculateBounds();
    mesh->loaded = true;

    LOG_INFO("DAE mesh loaded: " << mesh->name << " (" << mesh->vertices.size()
             << " verts, " << mesh->indices.size() / 3 << " tris)");
    return mesh;
}

// ── FBX Loader (ASCII + binary detection) ───────────────────────────────────

std::shared_ptr<MeshData> AssetManager::loadFBX(const std::string& fullPath) {
    // First, check if it's binary FBX (starts with "Kaydara FBX Binary")
    {
        std::ifstream check(fullPath, std::ios::binary);
        if (!check.is_open()) {
            LOG_WARN("Failed to open FBX: " << fullPath);
            return nullptr;
        }
        char header[21] = {};
        check.read(header, 20);
        if (std::string(header, 18) == "Kaydara FBX Binary") {
            LOG_WARN("Binary FBX detected: " << fullPath
                     << ". Convert to ASCII FBX, OBJ or DAE using Blender "
                     << "(File > Export > FBX, check 'ASCII' option).");
            return nullptr;
        }
    }

    // Parse ASCII FBX
    std::ifstream file(fullPath);
    if (!file.is_open()) {
        LOG_WARN("Failed to open FBX: " << fullPath);
        return nullptr;
    }

    auto mesh = std::make_shared<MeshData>();
    mesh->path = fullPath;
    mesh->name = std::filesystem::path(fullPath).stem().string();

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());

    // ASCII FBX: look for Vertices: and PolygonVertexIndex: arrays
    auto extractDoubleArray = [&](const std::string& keyword) -> std::vector<double> {
        std::vector<double> result;
        size_t pos = content.find(keyword);
        if (pos == std::string::npos) return result;

        // Find the opening '*' count and then the 'a:' data line
        size_t aPos = content.find("a:", pos);
        if (aPos == std::string::npos || aPos - pos > 500) return result;
        aPos += 2; // skip "a:"

        // Read until we hit a closing brace at the start of a line
        size_t endPos = content.find("\n\t\t}", aPos);
        if (endPos == std::string::npos) endPos = content.find("\n\t}", aPos);
        if (endPos == std::string::npos) endPos = content.find("\n}", aPos);
        if (endPos == std::string::npos) endPos = std::min(aPos + 1000000, content.size());

        std::string data = content.substr(aPos, endPos - aPos);
        // Replace commas with spaces for easy parsing
        for (char& c : data) {
            if (c == ',') c = ' ';
        }
        std::istringstream iss(data);
        double val;
        while (iss >> val) {
            result.push_back(val);
        }
        return result;
    };

    auto extractIntArray = [&](const std::string& keyword) -> std::vector<int> {
        std::vector<int> result;
        size_t pos = content.find(keyword);
        if (pos == std::string::npos) return result;

        size_t aPos = content.find("a:", pos);
        if (aPos == std::string::npos || aPos - pos > 500) return result;
        aPos += 2;

        size_t endPos = content.find("\n\t\t}", aPos);
        if (endPos == std::string::npos) endPos = content.find("\n\t}", aPos);
        if (endPos == std::string::npos) endPos = content.find("\n}", aPos);
        if (endPos == std::string::npos) endPos = std::min(aPos + 1000000, content.size());

        std::string data = content.substr(aPos, endPos - aPos);
        for (char& c : data) {
            if (c == ',') c = ' ';
        }
        std::istringstream iss(data);
        int val;
        while (iss >> val) {
            result.push_back(val);
        }
        return result;
    };

    auto verticesRaw = extractDoubleArray("Vertices:");
    auto indicesRaw  = extractIntArray("PolygonVertexIndex:");
    auto normalsRaw  = extractDoubleArray("Normals:");
    auto uvsRaw      = extractDoubleArray("UV:");

    if (verticesRaw.size() < 3) {
        LOG_WARN("FBX: No vertex data found in " << fullPath
                 << ". Ensure the file is ASCII FBX format.");
        return nullptr;
    }

    // Build positions array
    std::vector<glm::vec3> positions;
    for (size_t i = 0; i + 2 < verticesRaw.size(); i += 3) {
        positions.push_back({(float)verticesRaw[i], (float)verticesRaw[i+1], (float)verticesRaw[i+2]});
    }

    std::vector<glm::vec3> normals;
    for (size_t i = 0; i + 2 < normalsRaw.size(); i += 3) {
        normals.push_back({(float)normalsRaw[i], (float)normalsRaw[i+1], (float)normalsRaw[i+2]});
    }

    std::vector<glm::vec2> uvs;
    for (size_t i = 0; i + 1 < uvsRaw.size(); i += 2) {
        uvs.push_back({(float)uvsRaw[i], (float)uvsRaw[i+1]});
    }

    if (indicesRaw.empty()) {
        // No index data — use positions directly as triangles
        for (size_t i = 0; i + 2 < positions.size(); i += 3) {
            for (int v = 0; v < 3; v++) {
                Vertex vert;
                vert.position = positions[i + v];
                if (i + v < normals.size()) vert.normal = normals[i + v];
                if (i + v < uvs.size()) vert.texCoord = uvs[i + v];
                uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
                mesh->vertices.push_back(vert);
                mesh->indices.push_back(base);
            }
        }
    } else {
        // FBX uses negative indices to mark polygon end:
        // e.g. [0, 1, -3] means triangle (0, 1, 2)  (negate and subtract 1 for last)
        std::vector<int> polygon;
        int vertCounter = 0;

        for (int rawIdx : indicesRaw) {
            int actualIdx;
            bool endOfPoly;
            if (rawIdx < 0) {
                actualIdx = -(rawIdx + 1);  // FBX convention: ~idx = -(idx+1)
                endOfPoly = true;
            } else {
                actualIdx = rawIdx;
                endOfPoly = false;
            }
            polygon.push_back(actualIdx);

            if (endOfPoly) {
                // Triangulate polygon (fan from first vertex)
                for (size_t i = 1; i + 1 < polygon.size(); i++) {
                    int indices[3] = { polygon[0], polygon[i], polygon[i + 1] };
                    for (int vi = 0; vi < 3; vi++) {
                        Vertex vert;
                        int posIdx = indices[vi];
                        if (posIdx >= 0 && posIdx < (int)positions.size()) {
                            vert.position = positions[posIdx];
                        }
                        // Normals in FBX can be per-vertex or per-polygon-vertex
                        int normIdx = vertCounter - (int)polygon.size() + (vi == 0 ? 0 : (int)i + vi - 1);
                        if (normIdx >= 0 && normIdx < (int)normals.size()) {
                            vert.normal = normals[normIdx];
                        } else if (posIdx < (int)normals.size()) {
                            vert.normal = normals[posIdx];
                        }
                        if (posIdx < (int)uvs.size()) {
                            vert.texCoord = uvs[posIdx];
                        }
                        uint32_t base = static_cast<uint32_t>(mesh->vertices.size());
                        mesh->vertices.push_back(vert);
                        mesh->indices.push_back(base);
                    }
                }
                polygon.clear();
            }
            vertCounter++;
        }
    }

    if (mesh->vertices.empty()) {
        LOG_WARN("FBX: No geometry extracted from " << fullPath);
        return nullptr;
    }

    mesh->calculateBounds();
    mesh->loaded = true;

    LOG_INFO("FBX mesh loaded: " << mesh->name << " (" << mesh->vertices.size()
             << " verts, " << mesh->indices.size() / 3 << " tris)");
    return mesh;
}

// ── Find associated textures ─────────────────────────────────────────────────

std::vector<std::string> AssetManager::findAssociatedTextures(const std::string& meshFilePath) {
    namespace fs = std::filesystem;
    std::vector<std::string> textures;

    fs::path meshDir = fs::path(meshFilePath).parent_path();
    if (!fs::exists(meshDir)) return textures;

    // Common image extensions
    std::vector<std::string> imageExts = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".tif", ".tiff"};

    for (auto& entry : fs::directory_iterator(meshDir)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        for (auto& ie : imageExts) {
            if (ext == ie) {
                textures.push_back(entry.path().string());
                break;
            }
        }
    }

    return textures;
}

// ── Import mesh to project ───────────────────────────────────────────────────

ImportResult AssetManager::importMeshToProject(const std::string& srcFile,
                                                const std::string& meshesDir,
                                                const std::string& texturesDir,
                                                const std::string& materialsDir) {
    namespace fs = std::filesystem;
    ImportResult result;

    if (!fs::exists(srcFile)) {
        result.error = "Source file does not exist: " + srcFile;
        return result;
    }

    // 1. Copy mesh file
    fs::create_directories(meshesDir);
    fs::path srcPath(srcFile);
    fs::path destMesh = fs::path(meshesDir) / srcPath.filename();
    if (fs::exists(destMesh)) {
        result.error = "Mesh already exists: " + srcPath.filename().string();
        return result;
    }
    fs::copy_file(srcPath, destMesh);
    result.meshPath = destMesh.string();

    // 2. Copy associated MTL file (for OBJ)
    std::string ext = srcPath.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    if (ext == ".obj") {
        fs::path mtlPath = srcPath.parent_path() / (srcPath.stem().string() + ".mtl");
        if (fs::exists(mtlPath)) {
            fs::path destMtl = fs::path(meshesDir) / mtlPath.filename();
            if (!fs::exists(destMtl)) {
                fs::copy_file(mtlPath, destMtl);
            }
        }
    }

    // 3. Find and copy associated textures
    auto textures = findAssociatedTextures(srcFile);
    fs::create_directories(texturesDir);
    for (auto& texPath : textures) {
        fs::path texSrc(texPath);
        fs::path texDest = fs::path(texturesDir) / texSrc.filename();
        if (!fs::exists(texDest)) {
            fs::copy_file(texSrc, texDest);
            result.texturePaths.push_back(texDest.string());
            LOG_INFO("Texture copied: " << texSrc.filename().string());
        }
    }

    // 4. Load the mesh to get material info
    auto meshData = loadMesh(destMesh.string());

    // 5. Create a material file
    fs::create_directories(materialsDir);
    std::string matName = srcPath.stem().string() + "_mat";
    MaterialData matData;
    matData.name = matName;

    // If the mesh had an associated material from MTL, use it
    if (meshData && !meshData->materialName.empty() && hasMaterial(meshData->materialName)) {
        auto existingMat = getMaterial(meshData->materialName);
        matData = *existingMat;
        matData.name = matName;

        // Update texture paths to point to the project's textures directory
        auto updateTexPath = [&](std::string& texRef) {
            if (texRef.empty()) return;
            fs::path texFile(texRef);
            fs::path inProject = fs::path(texturesDir) / texFile.filename();
            if (fs::exists(inProject)) {
                texRef = inProject.string();
            }
        };
        updateTexPath(matData.albedoTexture);
        updateTexPath(matData.normalTexture);
        updateTexPath(matData.roughnessTexture);
        updateTexPath(matData.metallicTexture);
        updateTexPath(matData.aoTexture);
        updateTexPath(matData.emissiveTexture);
    } else {
        // If textures were found, try to assign the first one as albedo
        if (!result.texturePaths.empty()) {
            matData.albedoTexture = result.texturePaths[0];
            // Try to detect normal/roughness maps by filename convention
            for (auto& tp : result.texturePaths) {
                std::string lower = fs::path(tp).stem().string();
                std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
                if (lower.find("normal") != std::string::npos || lower.find("nrm") != std::string::npos) {
                    matData.normalTexture = tp;
                } else if (lower.find("rough") != std::string::npos) {
                    matData.roughnessTexture = tp;
                } else if (lower.find("metal") != std::string::npos) {
                    matData.metallicTexture = tp;
                } else if (lower.find("ao") != std::string::npos || lower.find("occlusion") != std::string::npos) {
                    matData.aoTexture = tp;
                } else if (lower.find("emissive") != std::string::npos || lower.find("emit") != std::string::npos) {
                    matData.emissiveTexture = tp;
                }
            }
        }
    }

    fs::path matFilePath = fs::path(materialsDir) / (matName + ".mat");
    saveMaterial(matData, matFilePath.string());
    result.materialPath = matFilePath.string();

    // Cache the material
    matData.path = matFilePath.string();
    matData.loaded = true;
    auto matPtr = std::make_shared<MaterialData>(matData);
    m_materials[matName] = matPtr;
    m_materials[matFilePath.string()] = matPtr;

    // Pre-load textures into cache
    for (auto& tp : result.texturePaths) {
        loadTexture(tp);
    }

    result.success = true;
    LOG_INFO("Mesh imported to project: " << srcPath.filename().string()
             << " (" << result.texturePaths.size() << " textures, mat=" << matName << ")");
    return result;
}

} // namespace Engine

