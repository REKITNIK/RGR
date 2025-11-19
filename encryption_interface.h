#pragma once
#include <vector>
#include <string>
#include <cstdint>

#ifdef _WIN32
    #ifdef BUILD_DLL
        #define MODULE_API __declspec(dllexport)
    #else
        #define MODULE_API __declspec(dllimport)
    #endif
#else
    #define MODULE_API
#endif

class IEncryptionModule {
public:
    virtual ~IEncryptionModule() = default;
    virtual std::vector<uint8_t> encrypt(const std::vector<uint8_t>& payload, const std::string& password) = 0;
    virtual std::vector<uint8_t> decrypt(const std::vector<uint8_t>& cipher, const std::string& password) = 0;
    virtual std::string get_extension() const = 0;
    virtual std::string get_name() const = 0;
};

// Фабричные функции
extern "C" {
    MODULE_API IEncryptionModule* create_module();
    MODULE_API void destroy_module(IEncryptionModule* module);
}
