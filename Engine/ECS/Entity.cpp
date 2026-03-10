#include "Entity.h"
#include <algorithm>

namespace Engine {

void Entity::setParent(Entity* parent) {
    // Remove from old parent
    if (m_parent) {
        m_parent->removeChild(this);
    }
    m_parent = parent;
    if (m_parent) {
        m_parent->m_children.push_back(this);
    }
}

void Entity::addChild(Entity* child) {
    if (!child || child == this) return;
    child->setParent(this);
}

void Entity::removeChild(Entity* child) {
    auto it = std::find(m_children.begin(), m_children.end(), child);
    if (it != m_children.end()) {
        m_children.erase(it);
        child->m_parent = nullptr;
    }
}

} // namespace Engine

