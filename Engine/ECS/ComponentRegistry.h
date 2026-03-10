#pragma once

#include "Entity.h"
#include <unordered_map>
#include <typeindex>
#include <any>
#include <stdexcept>
#include <optional>

namespace Engine {

/// Simple component storage using std::any, keyed by (type, entityID).
class ComponentRegistry {
public:
    template<typename T>
    void add(EntityID entityId, const T& component) {
        auto key = makeKey<T>(entityId);
        m_components[key] = component;
    }

    template<typename T>
    void remove(EntityID entityId) {
        auto key = makeKey<T>(entityId);
        m_components.erase(key);
    }

    template<typename T>
    bool has(EntityID entityId) const {
        auto key = makeKey<T>(entityId);
        return m_components.find(key) != m_components.end();
    }

    template<typename T>
    T& get(EntityID entityId) {
        auto key = makeKey<T>(entityId);
        auto it = m_components.find(key);
        if (it == m_components.end()) {
            throw std::runtime_error("Entity does not have the requested component");
        }
        return std::any_cast<T&>(it->second);
    }

    template<typename T>
    const T& get(EntityID entityId) const {
        auto key = makeKey<T>(entityId);
        auto it = m_components.find(key);
        if (it == m_components.end()) {
            throw std::runtime_error("Entity does not have the requested component");
        }
        return std::any_cast<const T&>(it->second);
    }

    /// Remove all components for a given entity
    void removeAll(EntityID entityId) {
        for (auto it = m_components.begin(); it != m_components.end();) {
            if (it->first.second == entityId) {
                it = m_components.erase(it);
            } else {
                ++it;
            }
        }
    }

private:
    using Key = std::pair<std::type_index, EntityID>;

    struct KeyHash {
        size_t operator()(const Key& k) const {
            auto h1 = std::hash<std::type_index>{}(k.first);
            auto h2 = std::hash<EntityID>{}(k.second);
            return h1 ^ (h2 << 1);
        }
    };

    template<typename T>
    static Key makeKey(EntityID id) {
        return { std::type_index(typeid(T)), id };
    }

    std::unordered_map<Key, std::any, KeyHash> m_components;
};

} // namespace Engine

