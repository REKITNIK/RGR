#include <iostream>
#include <string>
#include <cstdlib>
#include <filesystem>
#include <vector>
#include <cstdint>
#include "file.h"
#include "prompt.h"
#include "module_manager.h"

using namespace std;
namespace fs = std::filesystem;

void show_usage(int argc, char** argv) {
    cerr << "Usage:" << endl
        << "  " << argv[0] << " encrypt <file_path> <module_name>" << endl
        << "  " << argv[0] << " decrypt <file_path>" << endl
        << "  " << argv[0] << " list" << endl
        << endl
        << "Available modules: Morse, AES, Scytale" << endl;
}

string encrypted_file_path(const string& original_path, const string& extension) {
    fs::path filepath(original_path);
    fs::path new_path = filepath.parent_path() / (filepath.filename().string() + extension);
    return new_path.string();
}

string decrypted_file_path(const string& encrypted_path) {
    fs::path filepath(encrypted_path);
    string stem = filepath.stem().string();
    
    if (stem.find("decrypted_") == 0) {
        fs::path result = filepath.parent_path() / stem;
        return result.string();
    }
    
    fs::path result = filepath.parent_path() / ("decrypted_" + stem);
    return result.string();
}

void load_available_modules(ModuleManager& module_manager) {
    vector<string> module_paths;
    
#ifdef _WIN32
    // Windows DLL names
    module_paths = {"morse.dll", "aes.dll", "scytale.dll"};
#else
    // Linux SO names  
    module_paths = {"./libmorse.so", "./libaes.so", "./libscytale.so"};
#endif
    
    cout << "Loading modules..." << endl;
    for (const auto& path : module_paths) {
        if (fs::exists(path)) {
            if (module_manager.load_module(path)) {
                cout << "✓ Successfully loaded: " << path << endl;
            } else {
                cout << "✗ Failed to load: " << path << endl;
            }
        } else {
            cout << "✗ Module not found: " << path << endl;
        }
    }
}


int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "RUS");
    
    if (argc < 2) {
        show_usage(argc, argv);
        return 1;
    }

    // Инициализируем менеджер модулей
    ModuleManager module_manager;
    load_available_modules(module_manager);

    const string command = argv[1];
    
    if (command == "list") {
        auto modules = module_manager.get_available_modules();
        if (modules.empty()) {
            cout << "No encryption modules available." << endl;
#ifdef _WIN32
            cout << "Make sure .dll files are in the current directory." << endl;
#else
            cout << "Make sure .so files are in the current directory." << endl;
#endif
        } else {
            cout << "Available encryption modules:" << endl;
            for (const auto& module : modules) {
                cout << "  • " << module << endl;
            }
        }
        return 0;
    }

    if (command != "e" && command != "d" && command != "encrypt" && command != "decrypt") {
        cerr << "Unknown command: " << command << endl;
        show_usage(argc, argv);
        return 1;
    }

    if (command == "e" || command == "encrypt") {
        if (argc < 4) {
            cerr << "Missing arguments for encryption" << endl;
            show_usage(argc, argv);
            return 1;
        }

        const string file_path = argv[2];
        const string module_name = argv[3];
        
        if (!fs::exists(file_path)) {
            cerr << "File not found: " << file_path << endl;
            return 1;
        }

        // Получаем список доступных модулей для поиска
        auto available_modules = module_manager.get_available_modules();
        IEncryptionModule* module = nullptr;
        
        // Ищем модуль по имени
        for (const auto& ext : {".morse", ".block", ".scytale"}) {
            module = module_manager.get_module_by_extension(ext);
            if (module && module->get_name() == module_name) {
                break;
            }
        }

        if (!module) {
            cerr << "Module not found: " << module_name << endl;
            if (!available_modules.empty()) {
                cout << "Available modules: ";
                for (const auto& mod : available_modules) {
                    // Извлекаем только имя модуля из строки "Name (.extension)"
                    size_t pos = mod.find(" (");
                    if (pos != string::npos) {
                        cout << mod.substr(0, pos) << " ";
                    } else {
                        cout << mod << " ";
                    }
                }
                cout << endl;
            } else {
                cout << "No modules available. Check if library files are present." << endl;
            }
            return 1;
        }

        const auto password = get_password();
        auto payload = read_file_binary(file_path);
        
        try {
            cout << "Encrypting with " << module->get_name() << "..." << endl;
            const auto cipher = module->encrypt(payload, password);
            auto encrypted_path = encrypted_file_path(file_path, module->get_extension());
            write_file_binary(encrypted_path, cipher);
            cout << "✓ " << module->get_name() << " encryption successful: " << encrypted_path << endl;
        } catch (const exception& ex) {
            cerr << "✗ Encryption failed: " << ex.what() << endl;
            return 1;
        }
    } 
    else if (command == "d" || command == "decrypt") {
        if (argc < 3) {
            cerr << "Missing file path for decryption" << endl;
            show_usage(argc, argv);
            return 1;
        }

        const string file_path = argv[2];
        if (!fs::exists(file_path)) {
            cerr << "File not found: " << file_path << endl;
            return 1;
        }

        // Определяем модуль по расширению файла
        fs::path filepath(file_path);
        string extension = filepath.extension().string();
        
        IEncryptionModule* module = module_manager.get_module_by_extension(extension);
        if (!module) {
            cerr << "No module found for extension: " << extension << endl;
            auto available_modules = module_manager.get_available_modules();
            if (!available_modules.empty()) {
                cout << "Supported extensions: ";
                for (const auto& mod : available_modules) {
                    size_t start = mod.find("(");
                    size_t end = mod.find(")");
                    if (start != string::npos && end != string::npos) {
                        cout << mod.substr(start + 1, end - start - 1) << " ";
                    }
                }
                cout << endl;
            }
            return 1;
        }

        const auto password = get_password();
        auto cipher = read_file_binary(file_path);
        
        try {
            cout << "Decrypting with " << module->get_name() << "..." << endl;
            auto payload = module->decrypt(cipher, password);
            auto decrypted_path = decrypted_file_path(file_path);
            write_file_binary(decrypted_path, payload);
            cout << "✓ " << module->get_name() << " decryption successful: " << decrypted_path << endl;
        } catch (const exception& ex) {
            cerr << "✗ Decryption failed: " << ex.what() << endl;
            return 1;
        }
    }
    
    return 0;
}
