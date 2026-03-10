#include "SceneSerializer.h"
#include "Scene.h"
#include "ECS/Components.h"
#include "Core/Log.h"

#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cctype>

namespace Engine {

// ── Simple key=value serialization ───────────────────────────────────────────

static std::string vec3ToString(const glm::vec3& v) {
    std::ostringstream oss;
    oss << v.x << "," << v.y << "," << v.z;
    return oss.str();
}

static glm::vec3 stringToVec3(const std::string& s) {
    glm::vec3 v(0);
    sscanf(s.c_str(), "%f,%f,%f", &v.x, &v.y, &v.z);
    return v;
}

bool SceneSerializer::save(const Scene& scene, const std::string& filePath) {
    std::ofstream file(filePath);
    if (!file.is_open()) {
        LOG_ERROR("Failed to save scene to: " << filePath);
        return false;
    }

    file << "[Scene]\n";
    file << "name=" << scene.getName() << "\n\n";

    for (auto& entityPtr : scene.getAllEntities()) {
        EntityID id = entityPtr->getId();

        file << "[Entity]\n";
        file << "id=" << id << "\n";
        file << "name=" << entityPtr->getName() << "\n";

        // Parent
        if (entityPtr->getParent()) {
            file << "parent=" << entityPtr->getParent()->getId() << "\n";
        }

        // Transform (always present)
        if (scene.hasComponent<TransformComponent>(id)) {
            auto& t = const_cast<Scene&>(scene).getComponent<TransformComponent>(id);
            file << "transform.position=" << vec3ToString(t.position) << "\n";
            file << "transform.rotation=" << vec3ToString(t.rotation) << "\n";
            file << "transform.scale=" << vec3ToString(t.scale) << "\n";
        }

        // Camera
        if (scene.hasComponent<CameraComponent>(id)) {
            auto& c = const_cast<Scene&>(scene).getComponent<CameraComponent>(id);
            file << "camera.fov=" << c.fov << "\n";
            file << "camera.near=" << c.nearClip << "\n";
            file << "camera.far=" << c.farClip << "\n";
            file << "camera.primary=" << (c.primary ? 1 : 0) << "\n";
        }

        // Light
        if (scene.hasComponent<LightComponent>(id)) {
            auto& l = const_cast<Scene&>(scene).getComponent<LightComponent>(id);
            file << "light.type=" << static_cast<int>(l.type) << "\n";
            file << "light.color=" << vec3ToString(l.color) << "\n";
            file << "light.intensity=" << l.intensity << "\n";
        }

        // Mesh
        if (scene.hasComponent<MeshComponent>(id)) {
            auto& m = const_cast<Scene&>(scene).getComponent<MeshComponent>(id);
            file << "mesh.path=" << m.meshPath << "\n";
            file << "mesh.visible=" << (m.visible ? 1 : 0) << "\n";
        }

        // Material
        if (scene.hasComponent<MaterialComponent>(id)) {
            auto& mat = const_cast<Scene&>(scene).getComponent<MaterialComponent>(id);
            file << "material.path=" << mat.materialPath << "\n";
            file << "material.albedo=" << vec3ToString(mat.albedoColor) << "\n";
            file << "material.opacity=" << mat.opacity << "\n";
            file << "material.roughness=" << mat.roughness << "\n";
            file << "material.metallic=" << mat.metallic << "\n";
            file << "material.emissive=" << vec3ToString(mat.emissiveColor) << "\n";
            file << "material.emissiveStrength=" << mat.emissiveStrength << "\n";
            if (!mat.albedoTexture.empty()) file << "material.albedoTex=" << mat.albedoTexture << "\n";
            if (!mat.normalTexture.empty()) file << "material.normalTex=" << mat.normalTexture << "\n";
        }

        // Script
        if (scene.hasComponent<ScriptComponent>(id)) {
            auto& s = const_cast<Scene&>(scene).getComponent<ScriptComponent>(id);
            file << "script.class=" << s.className << "\n";
            file << "script.header=" << s.headerPath << "\n";
            file << "script.source=" << s.sourcePath << "\n";
        }

        // Rigidbody
        if (scene.hasComponent<RigidbodyComponent>(id)) {
            auto& rb = const_cast<Scene&>(scene).getComponent<RigidbodyComponent>(id);
            file << "rigidbody.type=" << static_cast<int>(rb.type) << "\n";
            file << "rigidbody.mass=" << rb.mass << "\n";
            file << "rigidbody.drag=" << rb.drag << "\n";
            file << "rigidbody.useGravity=" << (rb.useGravity ? 1 : 0) << "\n";
        }

        // Collider
        if (scene.hasComponent<ColliderComponent>(id)) {
            auto& col = const_cast<Scene&>(scene).getComponent<ColliderComponent>(id);
            file << "collider.shape=" << static_cast<int>(col.shape) << "\n";
            file << "collider.center=" << vec3ToString(col.center) << "\n";
            file << "collider.size=" << vec3ToString(col.size) << "\n";
            file << "collider.radius=" << col.radius << "\n";
            file << "collider.isTrigger=" << (col.isTrigger ? 1 : 0) << "\n";
        }

        file << "\n";
    }

    file.close();
    LOG_INFO("Scene saved: " << filePath);
    return true;
}

bool SceneSerializer::load(Scene& scene, const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        LOG_ERROR("Failed to load scene from: " << filePath);
        return false;
    }

    // Temporary entity data during parsing
    struct EntityData {
        uint32_t id = 0;
        std::string name;
        int parentId = -1;
        bool hasTransform = false;
        TransformComponent transform;
        bool hasCamera = false;
        CameraComponent camera;
        bool hasLight = false;
        LightComponent light;
        bool hasMesh = false;
        MeshComponent mesh;
        bool hasMaterial = false;
        MaterialComponent material;
        bool hasScript = false;
        ScriptComponent script;
        bool hasRigidbody = false;
        RigidbodyComponent rigidbody;
        bool hasCollider = false;
        ColliderComponent collider;
    };

    std::vector<EntityData> entities;
    EntityData* current = nullptr;

    std::string line;
    while (std::getline(file, line)) {
        // Trim
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        if (line.empty()) continue;

        if (line == "[Scene]") {
            continue;
        }
        if (line == "[Entity]") {
            entities.emplace_back();
            current = &entities.back();
            continue;
        }

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        if (key == "name" && !current) {
            scene.setName(val);
            continue;
        }
        if (!current) continue;

        if (key == "id") current->id = std::stoul(val);
        else if (key == "name") current->name = val;
        else if (key == "parent") current->parentId = std::stoi(val);
        else if (key == "transform.position") { current->hasTransform = true; current->transform.position = stringToVec3(val); }
        else if (key == "transform.rotation") { current->hasTransform = true; current->transform.rotation = stringToVec3(val); }
        else if (key == "transform.scale")    { current->hasTransform = true; current->transform.scale = stringToVec3(val); }
        else if (key == "camera.fov")     { current->hasCamera = true; current->camera.fov = std::stof(val); }
        else if (key == "camera.near")    { current->hasCamera = true; current->camera.nearClip = std::stof(val); }
        else if (key == "camera.far")     { current->hasCamera = true; current->camera.farClip = std::stof(val); }
        else if (key == "camera.primary") { current->hasCamera = true; current->camera.primary = (val == "1"); }
        else if (key == "light.type")      { current->hasLight = true; current->light.type = static_cast<LightType>(std::stoi(val)); }
        else if (key == "light.color")     { current->hasLight = true; current->light.color = stringToVec3(val); }
        else if (key == "light.intensity") { current->hasLight = true; current->light.intensity = std::stof(val); }
        else if (key == "mesh.path")    { current->hasMesh = true; current->mesh.meshPath = val; }
        else if (key == "mesh.visible") { current->hasMesh = true; current->mesh.visible = (val == "1"); }
        else if (key == "material.path")     { current->hasMaterial = true; current->material.materialPath = val; }
        else if (key == "material.albedo")   { current->hasMaterial = true; current->material.albedoColor = stringToVec3(val); }
        else if (key == "material.opacity")  { current->hasMaterial = true; current->material.opacity = std::stof(val); }
        else if (key == "material.roughness"){ current->hasMaterial = true; current->material.roughness = std::stof(val); }
        else if (key == "material.metallic") { current->hasMaterial = true; current->material.metallic = std::stof(val); }
        else if (key == "material.emissive") { current->hasMaterial = true; current->material.emissiveColor = stringToVec3(val); }
        else if (key == "material.emissiveStrength") { current->hasMaterial = true; current->material.emissiveStrength = std::stof(val); }
        else if (key == "material.albedoTex") { current->hasMaterial = true; current->material.albedoTexture = val; }
        else if (key == "material.normalTex") { current->hasMaterial = true; current->material.normalTexture = val; }
        else if (key == "script.class")  { current->hasScript = true; current->script.className = val; }
        else if (key == "script.header") { current->hasScript = true; current->script.headerPath = val; }
        else if (key == "script.source") { current->hasScript = true; current->script.sourcePath = val; }
        else if (key == "rigidbody.type")       { current->hasRigidbody = true; current->rigidbody.type = static_cast<RigidbodyType>(std::stoi(val)); }
        else if (key == "rigidbody.mass")       { current->hasRigidbody = true; current->rigidbody.mass = std::stof(val); }
        else if (key == "rigidbody.drag")       { current->hasRigidbody = true; current->rigidbody.drag = std::stof(val); }
        else if (key == "rigidbody.useGravity") { current->hasRigidbody = true; current->rigidbody.useGravity = (val == "1"); }
        else if (key == "collider.shape")     { current->hasCollider = true; current->collider.shape = static_cast<ColliderShape>(std::stoi(val)); }
        else if (key == "collider.center")    { current->hasCollider = true; current->collider.center = stringToVec3(val); }
        else if (key == "collider.size")      { current->hasCollider = true; current->collider.size = stringToVec3(val); }
        else if (key == "collider.radius")    { current->hasCollider = true; current->collider.radius = std::stof(val); }
        else if (key == "collider.isTrigger") { current->hasCollider = true; current->collider.isTrigger = (val == "1"); }
    }

    // Now create entities (first pass: create all, second pass: parent)
    // Map old ID -> new entity pointer
    std::unordered_map<uint32_t, Entity*> idMap;

    for (auto& ed : entities) {
        auto& entity = scene.createEntity(ed.name);
        idMap[ed.id] = &entity;

        if (ed.hasTransform) {
            auto& t = scene.getComponent<TransformComponent>(entity.getId());
            t = ed.transform;
        }
        if (ed.hasCamera)    scene.addComponent<CameraComponent>(entity.getId(), ed.camera);
        if (ed.hasLight)     scene.addComponent<LightComponent>(entity.getId(), ed.light);
        if (ed.hasMesh)      scene.addComponent<MeshComponent>(entity.getId(), ed.mesh);
        if (ed.hasMaterial)  scene.addComponent<MaterialComponent>(entity.getId(), ed.material);
        if (ed.hasScript) {
            ed.script.generated = true;
            scene.addComponent<ScriptComponent>(entity.getId(), ed.script);
        }
        if (ed.hasRigidbody) scene.addComponent<RigidbodyComponent>(entity.getId(), ed.rigidbody);
        if (ed.hasCollider)  scene.addComponent<ColliderComponent>(entity.getId(), ed.collider);
    }

    // Set parent-child relationships
    for (auto& ed : entities) {
        if (ed.parentId >= 0) {
            auto parentIt = idMap.find(static_cast<uint32_t>(ed.parentId));
            auto childIt  = idMap.find(ed.id);
            if (parentIt != idMap.end() && childIt != idMap.end()) {
                childIt->second->setParent(parentIt->second);
            }
        }
    }

    LOG_INFO("Scene loaded: " << filePath << " (" << entities.size() << " entities)");
    return true;
}

// ── Entity File Sync ─────────────────────────────────────────────────────────

static std::string sanitizeClassName(const std::string& name) {
    std::string result;
    for (char c : name) {
        if (std::isalnum(c)) result += c;
        else if (c == ' ') result += '_';
    }
    if (!result.empty() && std::isdigit(result[0])) result = "_" + result;
    if (result.empty()) result = "Entity";
    return result;
}

void SceneSerializer::syncEntityFiles(const Scene& scene, const std::string& entitiesDir) {
    namespace fs = std::filesystem;

    fs::create_directories(entitiesDir);

    // Copy ScriptBase.h from Scripts/ to Entities/ so entity scripts can find it
    fs::path scriptsDir = fs::path(entitiesDir).parent_path() / "Scripts";
    fs::path scriptBaseSrc = scriptsDir / "ScriptBase.h";
    fs::path scriptBaseDst = fs::path(entitiesDir) / "ScriptBase.h";
    if (fs::exists(scriptBaseSrc)) {
        // Always update ScriptBase.h (it's engine-provided, not user code)
        try {
            fs::copy_file(scriptBaseSrc, scriptBaseDst, fs::copy_options::overwrite_existing);
        } catch (...) {}
    }

    // Only create script files for entities that have a ScriptComponent
    for (auto& entityPtr : scene.getAllEntities()) {
        uint32_t id = entityPtr->getId();
        if (!scene.hasComponent<ScriptComponent>(id)) continue;

        auto& sc = scene.getComponent<ScriptComponent>(id);
        if (sc.className.empty()) continue;

        std::string className = sc.className;
        fs::path entityDir = fs::path(entitiesDir) / className;
        fs::create_directories(entityDir);

        fs::path hppPath = entityDir / (className + ".hpp");
        fs::path cppPath = entityDir / (className + ".cpp");

        // Only create if they don't exist (don't overwrite user code!)
        if (!fs::exists(hppPath)) {
            std::ofstream hpp(hppPath);
            hpp << "#pragma once\n\n";
            hpp << "// Auto-generated entity script for: " << entityPtr->getName() << "\n";
            hpp << "// Modify this file to add custom behavior.\n";
            hpp << "// Use transform.position / transform.rotation / transform.scale to move.\n\n";
            hpp << "#include \"ScriptBase.h\"\n\n";
            hpp << "namespace Game {\n\n";
            hpp << "class " << className << " : public ScriptBase {\n";
            hpp << "public:\n";
            hpp << "    " << className << "() = default;\n";
            hpp << "    ~" << className << "() override = default;\n\n";
            hpp << "    void onCreate() override;\n";
            hpp << "    void onUpdate(float dt) override;\n";
            hpp << "    void onDestroy() override;\n\n";
            hpp << "private:\n";
            hpp << "    float m_speed = 5.0f;\n";
            hpp << "};\n\n";
            hpp << "} // namespace Game\n";
            hpp.close();
        }

        if (!fs::exists(cppPath)) {
            std::ofstream cpp(cppPath);
            cpp << "#include \"" << className << ".hpp\"\n\n";
            cpp << "namespace Game {\n\n";
            cpp << "void " << className << "::onCreate() {\n";
            cpp << "    // Called once when Play starts\n";
            cpp << "}\n\n";
            cpp << "void " << className << "::onUpdate(float dt) {\n";
            cpp << "    // Called every frame during Play\n";
            cpp << "    //\n";
            cpp << "    // Examples:\n";
            cpp << "    // transform.position.z -= m_speed * dt;   // move forward\n";
            cpp << "    // transform.rotation.y += 45.0f * dt;     // rotate 45 deg/sec\n";
            cpp << "    // transform.position.x += m_speed * dt;   // move right\n";
            cpp << "}\n\n";
            cpp << "void " << className << "::onDestroy() {\n";
            cpp << "    // Called when Play stops\n";
            cpp << "}\n\n";
            cpp << "} // namespace Game\n";
            cpp.close();
        }
    }
}

} // namespace Engine

