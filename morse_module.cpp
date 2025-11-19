
#include "encryption_interface.h"
#include <unordered_map>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <string>
#include <cstdint>

using namespace std;

namespace {
    const unordered_map<char, string> MORSE_TABLE = {
        {'A', ".-"},      {'B', "-..."},    {'C', "-.-."},    {'D', "-.."},     {'E', "."},
        {'F', "..-."},    {'G', "--."},     {'H', "...."},    {'I', ".."},      {'J', ".---"},
        {'K', "-.-"},     {'L', ".-.."},    {'M', "--"},      {'N', "-."},      {'O', "---"},
        {'P', ".--."},    {'Q', "--.-"},    {'R', ".-."},     {'S', "..."},     {'T', "-"},
        {'U', "..-"},     {'V', "...-"},    {'W', ".--"},     {'X', "-..-"},    {'Y', "-.--"},
        {'Z', "--.."},
        {'0', "-----"},   {'1', ".----"},   {'2', "..---"},   {'3', "...--"},   {'4', "....-"},
        {'5', "....."},   {'6', "-...."},   {'7', "--..."},   {'8', "---.."},   {'9', "----."},
        {'.', ".-.-.-"},  {',', "--..--"},  {'?', "..--.."},  {'!', "-.-.--"},  {'\'', ".----."},
        {'"', ".-..-."},  {'(', "-.--."},   {')', "-.--.-"},  {'&', ".-..."},   {':', "---..."},
        {';', "-.-.-."},  {'=', "-...-"},   {'+', ".-.-."},   {'-', "-....-"},  {'_', "..--.-"},
        {'/', "-..-."},   {'@', ".--.-."},  {' ', "/"}
    };

    const unordered_map<string, char> MORSE_TABLE_REV = []{
        unordered_map<string, char> m;
        for (const auto & p : MORSE_TABLE) {
            m[p.second] = p.first;
        }
        return m;
    }();
}

vector<uint8_t> morse_encrypt_data(const vector<uint8_t> & payload) {
    vector<string> buffer;
    for (uint8_t c : payload) {
        auto it = MORSE_TABLE.find(static_cast<char>(c));
        if (it != MORSE_TABLE.end()) {
            buffer.push_back(it->second);
        } else {
            buffer.push_back(string(1, static_cast<char>(c)));
        }
    }

    vector<uint8_t> cipher;
    for (const auto & code : buffer) {
        for (char c : code) {
            cipher.push_back(static_cast<uint8_t>(c));
        }
        cipher.push_back(' ');
    }
    
    if (!cipher.empty()) {
        cipher.pop_back();
    }
    
    return cipher;
}

string encrypt_password_line(const string & line) {
    ostringstream oss;
    bool first = true;
    for (char c : line) {
        if (!first) {
            oss << " ";
        }
        first = false;
        
        auto it = MORSE_TABLE.find(c);
        if (it != MORSE_TABLE.end()) {
            oss << it->second;
        } else {
            oss << c;
        }
    }
    return oss.str();
}

string decrypt_password_line(const string & line) {
    istringstream iss(line);
    ostringstream oss;
    string code;

    while (iss >> code) {
        auto it = MORSE_TABLE_REV.find(code);
        if (it != MORSE_TABLE_REV.end()) {
            oss << it->second;
        } else {
            if (code.length() == 1) {
                oss << code;
            } else {
                oss << "[" << code << "]";
            }
        }
    }
    return oss.str();
}

vector<uint8_t> morse_encrypt(const vector<uint8_t> & payload, const string & password) {
    const auto encrypted_password = encrypt_password_line(password);
    auto cipher = morse_encrypt_data(payload);

    vector<uint8_t> result;
    result.reserve(cipher.size() + encrypted_password.size() + 2);
    
    for (char c : encrypted_password) {
        result.push_back(static_cast<uint8_t>(c));
    }
    result.push_back('\n');
    result.insert(result.end(), cipher.begin(), cipher.end());
    
    return result;
}

vector<uint8_t> morse_decrypt_data(const vector<uint8_t> & cipher_data) {
    vector<uint8_t> payload;
    string current_code;
    
    for (auto it = cipher_data.cbegin(); it != cipher_data.cend(); ++it) {
        char c = static_cast<char>(*it);
        
        if (c == ' ') {
            if (!current_code.empty()) {
                auto letter_it = MORSE_TABLE_REV.find(current_code);
                if (letter_it != MORSE_TABLE_REV.end()) {
                    payload.push_back(static_cast<uint8_t>(letter_it->second));
                } else {
                    for (char ch : current_code) {
                        payload.push_back(static_cast<uint8_t>(ch));
                    }
                }
                current_code.clear();
            }
        } else {
            current_code.push_back(c);
        }
    }
    
    if (!current_code.empty()) {
        auto letter_it = MORSE_TABLE_REV.find(current_code);
        if (letter_it != MORSE_TABLE_REV.end()) {
            payload.push_back(static_cast<uint8_t>(letter_it->second));
        } else {
            for (char ch : current_code) {
                payload.push_back(static_cast<uint8_t>(ch));
            }
        }
    }
    
    return payload;
}

vector<uint8_t> morse_decrypt(const vector<uint8_t> & cipher, const string & password) {
    string user_password_line;
    auto it = cipher.cbegin();
    for (; it != cipher.cend() && *it != '\n'; ++it) {
        user_password_line.push_back(static_cast<char>(*it));
    }
    
    if (it == cipher.cend()) {
        throw runtime_error("Invalid cipher format: missing password separator");
    }
    
    const auto user_password = decrypt_password_line(user_password_line);
    
    string expected_password = password;
    if (expected_password.length() < 16) {
        expected_password.append(16 - expected_password.length(), ' ');
    } else if (expected_password.length() > 16) {
        expected_password = expected_password.substr(0, 16);
    }
    
    string received_password = user_password;
    if (received_password.length() < 16) {
        received_password.append(16 - received_password.length(), ' ');
    } else if (received_password.length() > 16) {
        received_password = received_password.substr(0, 16);
    }
    
    if (received_password != expected_password) {
        throw runtime_error("Morse decryption failed: Invalid password");
    }

    ++it;
    vector<uint8_t> cipher_data(it, cipher.cend());
    return morse_decrypt_data(cipher_data);
}

class MorseModule : public IEncryptionModule {
public:
    vector<uint8_t> encrypt(const vector<uint8_t>& payload, const string& password) override {
        return morse_encrypt(payload, password);
    }
    
    vector<uint8_t> decrypt(const vector<uint8_t>& cipher, const string& password) override {
        return morse_decrypt(cipher, password);
    }
    
    string get_extension() const override { return ".morse"; }
    string get_name() const override { return "Morse"; }
};

extern "C" {
    MODULE_API IEncryptionModule* create_module() {
        return new MorseModule();
    }
    
    MODULE_API void destroy_module(IEncryptionModule* module) {
        delete module;
    }
}
