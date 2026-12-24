@echo off
rem Graf Cizici - derleme (MinGW-w64 / MSYS2 gcc)
gcc -O2 -Wall -Isrc src\arayuz.c src\planarlik_kontrol.c src\planar_cizim.c -o graf.exe -mwindows -lgdi32 -luser32 -lm
if %errorlevel% neq 0 (
    echo Derleme basarisiz.
    exit /b 1
)
echo Derleme tamam: graf.exe
