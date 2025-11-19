#pragma once
#include <string>
#include <iostream>

std::string get_password() {
    std::string password;
    std::cout << "Enter password (will be padded to 16 characters): ";
    std::getline(std::cin, password);

    if (password.empty()) {
        std::cerr << "Password cannot be empty." << std::endl;
        return get_password();
    }
    
    // Дополняем или обрезаем до 16 символов
    if (password.length() < 16) {
        password.append(16 - password.length(), ' ');
    } else if (password.length() > 16) {
        password = password.substr(0, 16);
    }
    
    return password;
}
