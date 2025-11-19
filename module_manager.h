#pragma once
#include "encryption_interface.h"
#include <vector>
#include <string>
#include <map>
#include <iostream>
#include <filesystem>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <dlfcn.h>
#endif

namespace fs = std::filesystem;

class ModuleManager {
private:
    struct LoadedModule {
#ifdef _WIN32
        HMODULE handle;
#else
        void* handle;
#endif
        IEncryptionModule* module;
        std::string name;
        std::string extension;
    };
    
    std::vector<LoadedModule> modules;
    std::map<std::string, IEncryptionModule*> extension_to_module;

public:
    bool load_module(const std::string& lib_path) {
#ifdef _WIN32
        HMODULE handle = LoadLibraryA(lib_path.c_str());
#else
        void* handle = dlopen(lib_path.c_str(), RTLD_LAZY);
#endif
        if (!handle) {
#ifdef _WIN32
            std::cerr << "Cannot load module " << lib_path << ": error " << GetLastError() << std::endl;
#else
            std::cerr << "Cannot load module " << lib_path << ": " << dlerror() << std::endl;
#endif
            return false;
        }

#ifdef _WIN32
        auto create_func = (IEncryptionModule* (*)())GetProcAddress(handle, "create_module");
        auto destroy_func = (void (*)(IEncryptionModule*))GetProcAddress(handle, "destroy_module");
#else
        auto create_func = (IEncryptionModule* (*)())dlsym(handle, "create_module");
        auto destroy_func = (void (*)(IEncryptionModule*))dlsym(handle, "destroy_module");
#endif

        if (!create_func || !destroy_func) {
            std::cerr << "Invalid module interface: " << lib_path << std::endl;
#ifdef _WIN32
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
            return false;
        }

        IEncryptionModule* module = create_func();
        if (!module) {
            std::cerr << "Failed to create module instance: " << lib_path << std::endl;
#ifdef _WIN32
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
            return false;
        }

        LoadedModule loaded_module{handle, module, module->get_name(), module->get_extension()};
        modules.push_back(loaded_module);
        extension_to_module[module->get_extension()] = module;

        std::cout << "✓ Module loaded: " << module->get_name() << " (" << lib_path << ")" << std::endl;
        return true;
    }

    void unload_module(const std::string& module_name) {
        for (auto it = modules.begin(); it != modules.end(); ++it) {
            if (it->name == module_name) {
#ifdef _WIN32
                auto destroy_func = (void (*)(IEncryptionModule*))GetProcAddress(it->handle, "destroy_module");
#else
                auto destroy_func = (void (*)(IEncryptionModule*))dlsym(it->handle, "destroy_module");
#endif
                if (destroy_func) {
                    destroy_func(it->module);
                }
                extension_to_module.erase(it->extension);
#ifdef _WIN32
                FreeLibrary(it->handle);
#else
                dlclose(it->handle);
#endif
                modules.erase(it);
                std::cout << "Module unloaded: " << module_name << std::endl;
                return;
            }
        }
    }

    IEncryptionModule* get_module_by_extension(const std::string& extension) {
        auto it = extension_to_module.find(extension);
        return (it != extension_to_module.end()) ? it->second : nullptr;
    }

    std::vector<std::string> get_available_modules() const {
        std::vector<std::string> names;
        for (const auto& module : modules) {
            names.push_back(module.name + " (" + module.extension + ")");
        }
        return names;
    }

    ~ModuleManager() {
        for (auto& module : modules) {
#ifdef _WIN32
            auto destroy_func = (void (*)(IEncryptionModule*))GetProcAddress(module.handle, "destroy_module");
#else
            auto destroy_func = (void (*)(IEncryptionModule*))dlsym(module.handle, "destroy_module");
#endif
            if (destroy_func) {
                destroy_func(module.module);
            }
#ifdef _WIN32
            FreeLibrary(module.handle);
#else
            dlclose(module.handle);
#endif
        }
    }
};
