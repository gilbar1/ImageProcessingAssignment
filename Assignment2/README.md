# Assignment 2 — Ray tracing

[Implementation and validation](EXPLANATION.md) · [Nine CPU renders](Part1/output) · [Sampling report](Part1/bonus/output/report.txt)

| Target | Purpose |
|---|---|
| Part1 / raytracer | Required manual C++17 ray tracing and stb PNG output |
| Part2 | Required interactive WebGL2 fragment shader |
| OpenGL / raygl | Additional desktop OpenGL 3.3 renderer for the same text scenes |
| Part1 / sampling | FFTW sampling and reconstruction experiment |

## Windows

From an x64 Native Tools Command Prompt in **Assignment2/Part1**, run the CPU renderer and optional FFTW experiment.

~~~bat
build.cmd bonus
build\raytracer.exe scenes\scene1.txt scene1.png
build\raytracer.exe scenes\scene1.txt fixed.png fixed
build\sampling.exe scenes\checkerboard.txt results\bonus
~~~

The bonus build downloads the BasicOpenGL double precision DLL and verifies its SHA-256. For offline use place libfftw3-3.dll in build first. Use build.cmd without bonus for the CPU renderer alone.

For desktop OpenGL run these commands in the same directory with Visual Studio x64 and CMake installed.

~~~bat
cmake -S . -B build-gl -A x64 -DBUILD_OPENGL=ON
cmake --build build-gl --config Release
build-gl\Release\raygl.exe scenes\scene6.txt glass.png --size 1000 1000
~~~

The CMake target extracts the course GLAD and GLFW dependencies into the build directory. Keep OpenGL/trace.frag in the source checkout. The shader is loaded at runtime.

The root batch script also accepts the renderer options and delegates them to this independent CPU executable. From the repository root run the following command. Running the batch file without arguments builds and runs Assignment 1.

~~~bat
build-assignment.bat raytrace Assignment2\Part1\scenes\scene1.txt scene1.png
~~~

## Linux

From **Assignment2/Part1**, with CMake, a C++17 compiler, libfftw3-dev and libglfw3-dev installed, run the following commands.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_OPENGL=ON -DBUILD_SAMPLING=ON
cmake --build build --parallel
build/raytracer scenes/scene1.txt cpu.png
build/raygl scenes/scene1.txt gl.png
build/sampling scenes/checkerboard.txt results/bonus
~~~

Both CMake options default to OFF. The CPU build uses OpenMP when available. Desktop GL needs a display and an OpenGL 3.3 implementation. On headless Linux use xvfb-run -a before the raygl command with Mesa installed.

Both renderers accept scene and output paths followed by optional arguments in any order.

- `fixed` selects the phase 1 screen. The default uses the free camera.
- `--size W H` sets the pixel grid. The default is 1000 × 1000. The scene controls the world-space screen dimensions.
- `--diffuse-only` applies the checker to diffuse light alone as described on page 3. The default also scales ambient to match the sample images.

## Interactive WebGL2

From **Assignment2/Part2** run `python -m http.server 8080` and open [the viewer](http://127.0.0.1:8080/). The starter HTML loads gl-matrix 3.4.3 from unpkg. Click the canvas, move with WASD, use Space/Shift for vertical motion and the mouse to look around. Press P once to start or pause animation. Escape releases the pointer.

## Sources

[BasicOpenGL](https://github.com/OfirGiladBGU/BasicOpenGL) provides the course dependencies. [WebGL-Raytracer](https://github.com/yachilT/WebGL-Raytracer) provides the interactive starter. The desktop fragment shader builds on the repository's existing OpenGL validation branch.
