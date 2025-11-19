#!/bin/bash
echo "Building Linux shared libraries (.so)"

# Компилируем модули
g++ -fPIC -shared morse_module.cpp -o libmorse.so -std=c++17
g++ -fPIC -shared aes_module.cpp -o libaes.so -std=c++17
g++ -fPIC -shared scytale_module.cpp -o libscytale.so -std=c++17

# Компилируем основную программу
g++ main.cpp -o main -ldl -std=c++17

echo "Build complete: libmorse.so, libaes.so, libscytale.so, main"
