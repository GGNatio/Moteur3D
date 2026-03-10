#pragma once

#include "AssetTypes.h"
#include <string>
#include <unordered_map>
#include <memory>
#include <vector>
#include <filesystem>

namespace Engine {

/// Result of importing a mesh + its associated material/textures
struct ImportResult {
    bool success = false;
    std::string meshPath;                     // relative path in project
    std::string materialPath;                 // .mat file created
    std::vector<std::string> texturePaths;    // textures copied
    std::string error;
};

class AssetManager {
public:
    AssetManager();
    ~AssetManager() = default;

    // ── Textures ─────────────────────────────────────────────────────────
    std::shared_ptr<TextureData> loadTexture(const std::string& path);
    std::shared_ptr<TextureData> getTexture(const std::string& path) const;
    bool                         hasTexture(const std::string& path) const;

    // ── Meshes ───────────────────────────────────────────────────────────
    std::shared_ptr<MeshData>    loadMesh(const std::string& path);
    std::shared_ptr<MeshData>    getMesh(const std::string& path) const;
    bool                         hasMesh(const std::string& path) const;

    // ── Materials ────────────────────────────────────────────────────────
    std::shared_ptr<MaterialData> loadMaterial(const std::string& path);
    std::shared_ptr<MaterialData> getMaterial(const std::string& name) const;
    bool                          hasMaterial(const std::string& name) const;
    std::shared_ptr<MaterialData> createDefaultMaterial(const std::string& name,
                                                         const glm::vec3& color = {0.8f, 0.8f, 0.8f});
    bool saveMaterial(const MaterialData& mat, const std::string& filePath);

    // ── Shaders ──────────────────────────────────────────────────────────
    std::shared_ptr<ShaderData>  loadShader(const std::string& path);
    std::shared_ptr<ShaderData>  getShader(const std::string& path) const;

    // ── Import helpers ───────────────────────────────────────────────────
    /// Import a mesh file into the project. Copies the file, its textures
    /// (from the same directory), and creates a .mat material file.
    ImportResult importMeshToProject(const std::string& srcFile,
                                     const std::string& meshesDir,
                                     const std::string& texturesDir,
                                     const std::string& materialsDir);

    // ── Built-in primitives ──────────────────────────────────────────────
    std::shared_ptr<MeshData>    getCubeMesh();
    std::shared_ptr<MeshData>    getSphereMesh(int segments = 32, int rings = 16);
    std::shared_ptr<MeshData>    getPlaneMesh();
    std::shared_ptr<MeshData>    getGridMesh(int halfExtent = 50, float spacing = 1.0f);

    // ── Stats ────────────────────────────────────────────────────────────
    size_t getTextureCount()  const { return m_textures.size(); }
    size_t getMeshCount()     const { return m_meshes.size(); }
    size_t getShaderCount()   const { return m_shaders.size(); }
    size_t getMaterialCount() const { return m_materials.size(); }

    /// Get all loaded material names
    std::vector<std::string> getMaterialNames() const;

    /// Get all loaded mesh names/paths (excluding builtins starting with __)
    std::vector<std::string> getImportedMeshNames() const;

    void clear();

    // ── Search paths ─────────────────────────────────────────────────────
    void addSearchPath(const std::string& path);
    std::string resolvePath(const std::string& relativePath) const;

private:
    std::shared_ptr<TextureData>  loadTextureFromFile(const std::string& fullPath);
    std::shared_ptr<MeshData>     loadOBJ(const std::string& fullPath);
    std::shared_ptr<MeshData>     loadDAE(const std::string& fullPath);
    std::shared_ptr<MeshData>     loadFBX(const std::string& fullPath);
    std::shared_ptr<ShaderData>   loadSPIRV(const std::string& fullPath);
    std::shared_ptr<MaterialData> loadMTL(const std::string& mtlPath, const std::string& matName);
    std::shared_ptr<MaterialData> loadMaterialFromFile(const std::string& fullPath);

    /// Find textures in the same directory as a mesh file
    std::vector<std::string> findAssociatedTextures(const std::string& meshFilePath);

    std::unordered_map<std::string, std::shared_ptr<TextureData>>  m_textures;
    std::unordered_map<std::string, std::shared_ptr<MeshData>>     m_meshes;
    std::unordered_map<std::string, std::shared_ptr<ShaderData>>   m_shaders;
    std::unordered_map<std::string, std::shared_ptr<MaterialData>> m_materials;

    std::vector<std::string> m_searchPaths;
};

} // namespace Engine

