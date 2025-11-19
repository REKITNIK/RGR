#!/bin/bash
echo "Building Windows DLLs using MinGW cross-compiler"

# Проверяем, установлен ли mingw
if ! command -v x86_64-w64-mingw32-g++ &> /dev/null; then
    echo "MinGW-w64 not found! Installing..."
    sudo apt-get update
    sudo apt-get install -y mingw-w64
fi

# Компилируем DLL модули для Windows
x86_64-w64-mingw32-g++ -DBUILD_DLL -shared morse_module.cpp -o morse.dll -std=c++17 -static-libgcc -static-libstdc++
x86_64-w64-mingw32-g++ -DBUILD_DLL -shared aes_module.cpp -o aes.dll -std=c++17 -static-libgcc -static-libstdc++
x86_64-w64-mingw32-g++ -DBUILD_DLL -shared scytale_module.cpp -o scytale.dll -std=c++17 -static-libgcc -static-libstdc++

# Компилируем основную программу для Windows
x86_64-w64-mingw32-g++ main.cpp -o main.exe -std=c++17 -static-libgcc -static-libstdc++

echo "Build complete: morse.dll, aes.dll, scytale.dll, main.exe"
