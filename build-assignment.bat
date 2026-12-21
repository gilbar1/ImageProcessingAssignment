@echo off
setlocal
cd /d "%~dp0"
rem Reuse an existing developer prompt, or discover the installed C++ tools.
where cl >nul 2>&1
if not errorlevel 1 goto compiler_ready
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_INSTALL=%%i"
if not defined VS_INSTALL (echo Visual Studio C++ Build Tools are required. & exit /b 1)
call "%VS_INSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
:compiler_ready
rem Preserve the old Assignment 2 command without linking it into Assignment 1.
if /i "%~1"=="raytrace" goto assignment2
if not exist lib\windows\glfw3.dll tar -xf BasicOpenGL-dependencies.zip
if not exist lib\windows\glfw3.dll exit /b 1
if not exist bin mkdir bin
>bin\glfw.def echo LIBRARY glfw3.dll
>>bin\glfw.def echo EXPORTS
for %%f in (glfwInit glfwTerminate glfwWindowHint glfwCreateWindow glfwDestroyWindow glfwMakeContextCurrent glfwGetProcAddress) do >>bin\glfw.def echo %%f
lib /nologo /def:bin\glfw.def /machine:x64 /out:bin\glfw3.lib
if errorlevel 1 exit /b 1
cl /nologo /EHsc /utf-8 /std:c++17 /Iinclude /Isrc src\main.cpp src\Shader.cpp src\Debugger.cpp src\glad.c src\stb_image.cpp src\stb_image_write.cpp bin\glfw3.lib opengl32.lib user32.lib gdi32.lib /Fo:bin\ /Fe:bin\assignment.exe
if errorlevel 1 exit /b 1
copy /y lib\windows\glfw3.dll bin\glfw3.dll >nul
bin\assignment.exe %*
exit /b %errorlevel%
:assignment2
call Assignment2\Part1\build.cmd
if errorlevel 1 exit /b 1
rem Remove only the leading 'raytrace' argument; retain all renderer options.
set "RENDER_ARGS=%*"
set "RENDER_ARGS=%RENDER_ARGS:* =%"
Assignment2\Part1\build\raytracer.exe %RENDER_ARGS%
exit /b %errorlevel%
