@echo off
setlocal
pushd "%~dp0" || exit /b 1
where cl >nul 2>&1 || (echo Run this from an x64 Native Tools Command Prompt for Visual Studio. & exit /b 1)
if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /O2 /openmp /Iinclude main.cpp stb_image_write.cpp /Fo:build\ /Fe:build\raytracer.exe
if errorlevel 1 exit /b 1
if /i not "%~1"=="bonus" exit /b 0
if not exist build\libfftw3-3.dll (
    powershell -NoProfile -Command "$ErrorActionPreference='Stop'; Invoke-WebRequest 'https://raw.githubusercontent.com/OfirGiladBGU/BasicOpenGL/main/lib/windows/libfftw3-3.dll' -OutFile 'build/libfftw3-3.dll'"
    if errorlevel 1 exit /b 1
)
powershell -NoProfile -Command "if ([BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes('build/libfftw3-3.dll'))).Replace('-','') -ne '001A835D2F25AC0661580D67DB5622157C28481C06A7F3EF45AD939839BF54A1') { exit 1 }"
if errorlevel 1 exit /b 1
lib /nologo /machine:x64 /def:fftw.def /out:build\fftw.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /openmp /Iinclude sampling.cpp stb_image_write.cpp build\fftw.lib /Fo:build\ /Fe:build\sampling.exe
exit /b %errorlevel%
