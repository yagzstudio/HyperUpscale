@echo off
setlocal

rem ============================================================
rem  HyperUpscaler - Windows derleme scripti
rem  Gereksinim: MinGW-w64 veya TDM-GCC (g++ C++17)
rem ============================================================

where g++ >nul 2>nul
if errorlevel 1 (
    echo [HATA] g++ bulunamadi. MinGW-w64 veya TDM-GCC kurup PATH'e ekleyin.
    pause
    exit /b 1
)

echo [1/2] Derleniyor (optimize, yerel CPU)...
g++ -std=c++17 -O3 -march=native main.cpp -o HyperUpscaler.exe -mwindows -lcomdlg32 -lgdi32 -lshell32
if errorlevel 1 goto :fail

echo.
echo [TAMAM] HyperUpscaler.exe olusturuldu.
goto :end

:fail
echo.
echo [HATA] Derleme basarisiz.

:end
pause
endlocal
