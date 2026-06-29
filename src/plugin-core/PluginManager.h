#pragma once
#include "../ui/UIHelpers.h"
#include <vector>
#include <memory>
#include <string>
#include <unordered_set>
#include <iostream>
#include <filesystem>
#include <glm/glm.hpp>
#include <GL/glew.h>
#include <imgui.h>
#include "IPlugin.h"
#include "EngineContext.h"

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  using LibHandle = HMODULE;
  #define LOAD_LIB(path)        LoadLibraryA(path)
  #define GET_SYMBOL(lib, name) GetProcAddress(lib, name)
  #define CLOSE_LIB(lib)        FreeLibrary(lib)
#else
  #include <dlfcn.h>
  using LibHandle = void*;
  #define LOAD_LIB(path)        dlopen(path, RTLD_NOW | RTLD_LOCAL)
  #define GET_SYMBOL(lib, name) dlsym(lib, name)
  #define CLOSE_LIB(lib)        dlclose(lib)
#endif

// ─── PluginEntry ──────────────────────────────────────────────────────────────

struct PluginEntry {
    std::unique_ptr<IPlugin, std::function<void(IPlugin*)>> plugin;
    LibHandle   libHandle = nullptr;
    std::string libPath;

    IPlugin*       get()       { return plugin.get(); }
    const IPlugin* get() const { return plugin.get(); }
    bool isDynamic() const     { return libHandle != nullptr; }
};

// ─── PluginManager ────────────────────────────────────────────────────────────

class PluginManager {
public:
    // Register a compile-time (static) plugin
    template<typename T, typename... Args>
    T* add(Args&&... args) {
        auto* raw = new T(std::forward<Args>(args)...);
        PluginEntry entry;
        entry.plugin    = { raw, [](IPlugin* p){ delete p; } };
        entry.libHandle = nullptr;
        m_entries.push_back(std::move(entry));
        std::cout << "[PluginManager] Registered: " << raw->name()
                  << " v" << raw->version() << "\n";
        return raw;
    }

    // Load a pre-compiled .dll / .so at runtime
    bool loadDynamic(const std::string& path) {
        LibHandle lib = LOAD_LIB(path.c_str());
        if (!lib) {
            std::cerr << "[PluginManager] Failed to load: " << path << "\n";
#ifndef _WIN32
            std::cerr << "  reason: " << dlerror() << "\n";
#endif
            return false;
        }
        auto createFn  = reinterpret_cast<CreatePluginFn> (GET_SYMBOL(lib, "createPlugin"));
        auto destroyFn = reinterpret_cast<DestroyPluginFn>(GET_SYMBOL(lib, "destroyPlugin"));
        if (!createFn || !destroyFn) {
            std::cerr << "[PluginManager] " << path
                      << " missing createPlugin/destroyPlugin\n";
            CLOSE_LIB(lib);
            return false;
        }
        IPlugin* raw = createFn();
        if (!raw) { CLOSE_LIB(lib); return false; }

        PluginEntry entry;
        entry.plugin    = { raw, [destroyFn](IPlugin* p){ destroyFn(p); } };
        entry.libHandle = lib;
        entry.libPath   = path;
        std::cout << "[PluginManager] Loaded: " << raw->name()
                  << " v" << raw->version() << " from " << path << "\n";
        m_entries.push_back(std::move(entry));
        return true;
    }

    // Scan a directory and load all .dll / .so files found
    int loadDirectory(const std::string& dir) {
        namespace fs = std::filesystem;
        if (!fs::exists(dir)) {
            std::cout << "[PluginManager] Dir not found: " << dir << "\n";
            return 0;
        }
        int count = 0;
        for (auto& e : fs::directory_iterator(dir)) {
            auto ext = e.path().extension();
#ifdef _WIN32
            if (ext == ".dll" && loadDynamic(e.path().string())) count++;
#else
            if (ext == ".so"  && loadDynamic(e.path().string())) count++;
#endif
        }
        std::cout << "[PluginManager] Loaded " << count
                  << " dynamic plugin(s) from " << dir << "\n";
        return count;
    }

    bool unload(const std::string& name, EngineContext& ctx) {
        for (int i = 0; i < (int)m_entries.size(); i++) {
            if (m_entries[i].get()->name() == name) {
                if (m_initialized) m_entries[i].get()->onShutdown(ctx);
                LibHandle lib = m_entries[i].libHandle;
                m_entries.erase(m_entries.begin() + i);
                if (lib) CLOSE_LIB(lib);
                m_initializedSet.erase(name);
                std::cout << "[PluginManager] Unloaded: " << name << "\n";
                return true;
            }
        }
        return false;
    }

    bool reload(const std::string& name, EngineContext& ctx) {
        // Fix #12: save the lib path before unloading, then if reload fails
        // we log that the plugin is gone rather than silently losing it.
        std::string savedPath;
        for (auto& e : m_entries) {
            if (e.get()->name() == name && e.isDynamic()) {
                savedPath = e.libPath;
                break;
            }
        }
        if (savedPath.empty()) {
            std::cerr << "[PluginManager] reload: '" << name
                      << "' not found or not dynamic\n";
            return false;
        }

        unload(name, ctx);  // plugin is now gone

        if (loadDynamic(savedPath)) {
            m_entries.back().get()->onInit(ctx);
            m_initializedSet.insert(m_entries.back().get()->name());
            std::cout << "[PluginManager] Reloaded: " << name << "\n";
            return true;
        }

        // Fix #12: reload failed — plugin is now absent, warn clearly
        std::cerr << "[PluginManager] reload FAILED for '" << name
                  << "' from " << savedPath
                  << " — plugin is no longer active.\n";
        return false;
    }

    void initAll(EngineContext& ctx) {
        for (auto& e : m_entries) {
            if (!e.get()->enabled) continue;
            e.get()->onInit(ctx);
            m_initializedSet.insert(e.get()->name());
        }
        m_initialized = true;
    }

    // Initialize plugins that were added after initAll() (e.g. runtime-loaded)
    void initPending(EngineContext& ctx) {
        if (!m_initialized) return;
        for (auto& e : m_entries) {
            if (!e.get()->enabled) continue;
            if (m_initializedSet.count(e.get()->name()) == 0) {
                e.get()->onInit(ctx);
                m_initializedSet.insert(e.get()->name());
            }
        }
    }

    void updateAll    (EngineContext& ctx) {
        for (auto& e : m_entries)
            if (e.get()->enabled) e.get()->onUpdate(ctx);
    }

    bool dispatchKeyEvent(EngineContext& ctx, const KeyEvent& ev) {
        for (auto& e : m_entries)
            if (e.get()->enabled && hasCapability(e.get()->capabilities(), PluginCapability::Input))
                if (e.get()->onKeyEvent(ctx, ev)) return true;
        return false;
    }

    bool dispatchMouseButton(EngineContext& ctx, const MouseButtonEvent& ev) {
        for (auto& e : m_entries)
            if (e.get()->enabled && hasCapability(e.get()->capabilities(), PluginCapability::Input))
                if (e.get()->onMouseButton(ctx, ev)) return true;
        return false;
    }

    bool dispatchScroll(EngineContext& ctx, const ScrollEvent& ev) {
        for (auto& e : m_entries)
            if (e.get()->enabled && hasCapability(e.get()->capabilities(), PluginCapability::Input))
                if (e.get()->onScroll(ctx, ev)) return true;
        return false;
    }

    void renderSceneAll(EngineContext& ctx, const glm::mat4& view, const glm::mat4& proj) {
        for (auto& e : m_entries)
            if (e.get()->enabled && hasCapability(e.get()->capabilities(), PluginCapability::Render))
                e.get()->onRenderScene(ctx, view, proj);
    }

    void renderUIAll(EngineContext& ctx) {
        for (auto& e : m_entries)
            if (e.get()->enabled && hasCapability(e.get()->capabilities(), PluginCapability::UI))
                e.get()->onRenderUI(ctx);
    }

    void shutdownAll(EngineContext& ctx) {
        for (int i = (int)m_entries.size() - 1; i >= 0; i--)
            m_entries[i].get()->onShutdown(ctx);
        for (int i = (int)m_entries.size() - 1; i >= 0; i--) {
            LibHandle lib = m_entries[i].libHandle;
            m_entries[i].plugin.reset();
            if (lib) CLOSE_LIB(lib);
        }
        m_entries.clear();
        m_initializedSet.clear();
        m_initialized = false;
    }

    const std::vector<PluginEntry>& entries()    const { return m_entries; }
    std::vector<PluginEntry>&       entriesMut()       { return m_entries; }
    int count() const { return (int)m_entries.size(); }

    template<typename T>
    T* find() {
        for (auto& e : m_entries)
            if (auto* p = dynamic_cast<T*>(e.get())) return p;
        return nullptr;
    }

private:
    std::vector<PluginEntry>        m_entries;
    std::unordered_set<std::string> m_initializedSet;
    bool                            m_initialized = false;
};
