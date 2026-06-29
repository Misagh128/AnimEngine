#pragma once
#include <cstdint>
#include <typeindex>
#include <string>
#include <memory>

// ─── Component base ───────────────────────────────────────────────────────────
struct Component {
    virtual ~Component() = default;
    virtual std::string            typeName() const = 0;
    virtual std::unique_ptr<Component> clone() const = 0;
    bool enabled = true;
};

#define COMPONENT_CLONE(T) \
    std::unique_ptr<Component> clone() const override { \
        return std::make_unique<T>(*this); \
    }

// ─── Component type ID ────────────────────────────────────────────────────────

using ComponentTypeID = std::type_index;

template<typename T>
ComponentTypeID componentTypeID() {
    return std::type_index(typeid(T));
}
