
#include "encryption_interface.h"
#include <vector>
#include <string>
#include <algorithm>
#include <stdexcept>
#include <cstdint>
#include <random>

using namespace std;

namespace {
    const int DEFAULT_ROWS = 4;
    const int BLOCK_SIZE = 1024;
    
    random_device rd;
    mt19937_64 random_generator{rd()};
}

// Функция для создания ключа из пароля
vector<uint8_t> derive_key_from_password(const string& password) {
    vector<uint8_t> key(16, 0);
    
    // Простой способ создания ключа из пароля
    for (size_t i = 0; i < password.length() && i < 16; ++i) {
        key[i] = static_cast<uint8_t>(password[i]);
    }
    
    // Если пароль короче 16 символов, дополняем
    for (size_t i = password.length(); i < 16; ++i) {
        key[i] = 0x20 + i; // Дополняем уникальными значениями
    }
    
    return key;
}

// Функция для XOR шифрования (простой потоковый шифр)
vector<uint8_t> xor_encrypt(const vector<uint8_t>& data, const vector<uint8_t>& key) {
    vector<uint8_t> result;
    result.reserve(data.size());
    
    for (size_t i = 0; i < data.size(); ++i) {
        result.push_back(data[i] ^ key[i % key.size()]);
    }
    
    return result;
}

vector<uint8_t> xor_decrypt(const vector<uint8_t>& data, const vector<uint8_t>& key) {
    return xor_encrypt(data, key); // XOR симметричен
}

// Вспомогательные функции для Scytale шифра
vector<uint8_t> encrypt_scytale_block(const vector<uint8_t>& block, int rows = DEFAULT_ROWS) {
    if (block.empty()) return vector<uint8_t>();
    
    int cols = (block.size() + rows - 1) / rows;
    vector<uint8_t> cipher;
    cipher.reserve(block.size());
    
    for (int col = 0; col < cols; ++col) {
        for (int row = 0; row < rows; ++row) {
            int idx = row * cols + col;
            if (idx < block.size()) {
                cipher.push_back(block[idx]);
            } else {
                cipher.push_back(0x00);
            }
        }
    }
    return cipher;
}

vector<uint8_t> decrypt_scytale_block(const vector<uint8_t>& block, int rows = DEFAULT_ROWS) {
    if (block.empty()) return vector<uint8_t>();
    
    int cols = block.size() / rows;
    if (cols * rows != block.size()) {
        throw runtime_error("Invalid block size for Scytale decryption");
    }
    
    vector<uint8_t> plain(block.size());
    int k = 0;
    
    for (int col = 0; col < cols; ++col) {
        for (int row = 0; row < rows; ++row) {
            int idx = row * cols + col;
            if (idx < block.size()) {
                plain[idx] = block[k++];
            }
        }
    }
    return plain;
}

vector<uint8_t> scytale_encrypt_data(const vector<uint8_t> & payload) {
    if (payload.empty()) return vector<uint8_t>();
    
    const int block_size = BLOCK_SIZE;
    vector<uint8_t> cipher;
    cipher.reserve(payload.size());

    for (size_t offset = 0; offset < payload.size(); offset += block_size) {
        vector<uint8_t> block;
        size_t block_end = min(offset + block_size, payload.size());
        
        for (size_t i = offset; i < block_end; ++i) {
            block.push_back(payload[i]);
        }
        
        size_t original_size = block.size();
        size_t padded_size = ((original_size + DEFAULT_ROWS - 1) / DEFAULT_ROWS) * DEFAULT_ROWS;
        while (block.size() < padded_size) {
            block.push_back(0x00);
        }
        
        auto encrypted_block = encrypt_scytale_block(block);
        cipher.insert(cipher.end(), encrypted_block.begin(), encrypted_block.end());
    }
    return cipher;
}

vector<uint8_t> scytale_decrypt_data(const vector<uint8_t> & cipher) {
    if (cipher.empty()) return vector<uint8_t>();
    
    const int block_size = BLOCK_SIZE;
    vector<uint8_t> payload;
    payload.reserve(cipher.size());

    for (size_t offset = 0; offset < cipher.size(); offset += block_size) {
        vector<uint8_t> block;
        size_t block_end = min(offset + block_size, cipher.size());
        
        for (size_t i = offset; i < block_end; ++i) {
            block.push_back(cipher[i]);
        }
        
        auto decrypted_block = decrypt_scytale_block(block);
        
        size_t useful_data = block.size();
        while (useful_data > 0 && decrypted_block[useful_data - 1] == 0x00) {
            useful_data--;
        }
        
        if (useful_data > 0) {
            payload.insert(payload.end(), decrypted_block.begin(), decrypted_block.begin() + useful_data);
        }
    }
    return payload;
}

// Основные функции шифрования/дешифрования
vector<uint8_t> scytale_encrypt(const vector<uint8_t> & payload, const string & password) {
    // Создаем ключ из пароля
    auto key = derive_key_from_password(password);
    
    // Генерируем случайный salt для проверки пароля
    vector<uint8_t> salt(16);
    for (int i = 0; i < 16; ++i) {
        salt[i] = random_generator() % 256;
    }
    
    // Шифруем salt с помощью ключа (для проверки пароля при дешифровке)
    auto encrypted_salt = xor_encrypt(salt, key);
    
    // Шифруем данные с помощью Scytale
    auto scytale_cipher = scytale_encrypt_data(payload);
    
    // Дополнительно шифруем результат XOR с ключом
    auto final_cipher = xor_encrypt(scytale_cipher, key);

    // Формируем итоговый файл
    vector<uint8_t> result;
    result.reserve(encrypted_salt.size() + 4 + final_cipher.size());
    
    // Добавляем зашифрованный salt
    result.insert(result.end(), encrypted_salt.begin(), encrypted_salt.end());
    
    // Добавляем размер данных
    uint32_t data_size = payload.size();
    result.push_back((data_size >> 24) & 0xFF);
    result.push_back((data_size >> 16) & 0xFF);
    result.push_back((data_size >> 8) & 0xFF);
    result.push_back(data_size & 0xFF);
    
    // Добавляем зашифрованные данные
    result.insert(result.end(), final_cipher.begin(), final_cipher.end());
    
    return result;
}

vector<uint8_t> scytale_decrypt(const vector<uint8_t> & cipher, const string & password) {
    if (cipher.size() < 20) { // salt (16) + size (4)
        throw runtime_error("Scytale decryption error: cipher too short");
    }
    
    // Создаем ключ из пароля
    auto key = derive_key_from_password(password);
    
    // Извлекаем зашифрованный salt (первые 16 байт)
    vector<uint8_t> encrypted_salt(cipher.begin(), cipher.begin() + 16);
    
    // Пытаемся расшифровать salt для проверки пароля
    auto decrypted_salt = xor_decrypt(encrypted_salt, key);
    
    // Проверяем, что salt выглядит правдоподобно (не все нули)
    bool valid_salt = false;
    for (auto byte : decrypted_salt) {
        if (byte != 0) {
            valid_salt = true;
            break;
        }
    }
    
    if (!valid_salt) {
        throw runtime_error("Scytale decryption failed: Invalid password");
    }
    
    // Извлекаем размер данных
    auto size_it = cipher.begin() + 16;
    uint32_t data_size = (static_cast<uint32_t>(*size_it) << 24) |
                        (static_cast<uint32_t>(*(size_it + 1)) << 16) |
                        (static_cast<uint32_t>(*(size_it + 2)) << 8) |
                        (static_cast<uint32_t>(*(size_it + 3)));
    
    // Извлекаем зашифрованные данные
    vector<uint8_t> encrypted_data(cipher.begin() + 20, cipher.end());
    
    // Расшифровываем XOR
    auto scytale_cipher = xor_decrypt(encrypted_data, key);
    
    // Расшифровываем Scytale
    auto decrypted_data = scytale_decrypt_data(scytale_cipher);
    
    // Обрезаем до оригинального размера
    if (decrypted_data.size() > data_size) {
        decrypted_data.resize(data_size);
    }
    
    return decrypted_data;
}

// Реализация модуля Scytale
class ScytaleModule : public IEncryptionModule {
public:
    vector<uint8_t> encrypt(const vector<uint8_t>& payload, const string& password) override {
        return scytale_encrypt(payload, password);
    }
    
    vector<uint8_t> decrypt(const vector<uint8_t>& cipher, const string& password) override {
        return scytale_decrypt(cipher, password);
    }
    
    string get_extension() const override { return ".scytale"; }
    string get_name() const override { return "Scytale"; }
};

// Фабричные функции для динамической загрузки
extern "C" {
    IEncryptionModule* create_module() {
        return new ScytaleModule();
    }
    
    void destroy_module(IEncryptionModule* module) {
        delete module;
    }
}
