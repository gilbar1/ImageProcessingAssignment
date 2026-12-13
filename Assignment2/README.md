# Assignment 2 - Ray tracing

## Part 1 � C++

The repository's original `build-assignment.bat` also builds the Part 1 renderer into its existing `bin/assignment.exe`. From the repository root, run `build-assignment.bat raytrace Assignment2\Part1\scenes\scene1.txt scene1.png`. The normal `build-assignment.bat` command still runs the earlier image-processing program. The `raytrace` argument selects CPU ray tracing in the existing C++ entry point before the previous OpenGL image-processing setup. The standalone instructions below remain available when working directly inside `Assignment2/Part1`.

From an **x64 Native Tools Command Prompt for Visual Studio**, open `Part1` and run:

```bat
build.cmd
build\raytracer.exe scenes\scene1.txt scene1.png
build\raytracer.exe scenes\scene1.txt fixed.png fixed
```

The default camera uses the scene's eye, up and forward records and its screen distance and dimensions. The optional fixed mode uses the square at z = 0. The image is 1000 x 1000 RGB pixels. Use any of the nine supplied scene files. On Linux or macOS the core renderer can also be built with a C++17 compiler:

```sh
c++ -std=c++17 -O2 -Iinclude main.cpp stb_image_write.cpp -o raytracer
./raytracer scenes/scene6.txt scene6.png
```

### Sampling bonus

From `Part1`:

```bat
build.cmd bonus
build\sampling.exe scenes\checkerboard.txt
```

The bonus build uses the x64 double-precision FFTW DLL distributed by BasicOpenGL. It downloads the DLL on first use and checks its SHA-256. For offline builds, place the course's `lib/windows/libfftw3-3.dll` in `Part1/build` before running the command. On Linux/macOS with FFTW3 installed, compile `sampling.cpp` and `stb_image_write.cpp` with `-Iinclude -lfftw3`.

The experiment uses a front-facing checkerboard, tile width 0.125, and one primary ray per pixel. It writes the pilot and resampled RGB images and their centered log-magnitude spectra. The measured cutoff is the largest absolute axis frequency whose magnitude exceeds 1% of the strongest non-DC coefficient. The threshold makes the numerical bandwidth definition reproducible. A discontinuous ideal checkerboard has unbounded bandwidth. A finite pilot only estimates the frequencies resolved on its grid.

| Measurement | Pilot | Resampled |
|---|---:|---:|
| Samples per axis | 256 | 241 |
| Primary rays | 65,536 | 58,081 |
| Highest retained axis frequency (cycles across the field) | 120 | 120 |
| Normalized amplitude at (8, 8) | 0.0457419 | 0.0455968 |

The measured Nyquist bound is 240 samples per axis. Using 241 exceeds it. The dominant checkerboard component changes by about 0.32%. Sampling from scratch with the new grid also changes the placement of samples next to square edges.

## Part 2 � WebGL2

From `Part2`, run `python -m http.server 8080` and open http://127.0.0.1:8080/. The starter page loads gl-matrix 3.4.3 from unpkg. Click the canvas to capture the mouse. Use WASD, Space, Shift and the mouse to move. P controls scene animation.

## Source and changes

- The repository root's `src/main.cpp` routes `raytrace scene.txt output.png [fixed]` into the Part 1 renderer. The root `build-assignment.bat` compiles the stb PNG writer and forwards arguments to the existing `assignment.exe`. Running it without arguments keeps the original image-processing entry point.

- Part 1 uses BasicOpenGL's stb PNG header and its writer implementation. The CPU renderer has its own entry point and needs no OpenGL context. Source: https://github.com/OfirGiladBGU/BasicOpenGL
- `Part1/raytracer.hpp` defines the scene records and implements parsing, pixel-center rays and ray/object intersections.
- `Part1/render.hpp` implements the free camera, nearest-hit selection, Phong shading, bounded spotlight visibility, checkerboard diffuse modulation and secondary rays. Mirror and glass surfaces take the outgoing ray's color. Crossing an entire glass sphere consumes one of the five secondary steps.
- `Part1/main.cpp` selects the camera and writes the image. `sampling.cpp` implements the separate FFTW experiment. `build.cmd` and `fftw.def` support Windows builds.
- Part 2 uses the course WebGL project. In `shaders/raytracer.frag`, `intersectScene` selects the nearest sphere or plane and `scaleUV` corrects for aspect ratio. `phong` evaluates the direct light and shadow rays. `calcColor` follows up to five mirror or glass events iteratively. `main` renders the scene in place of the starter UV gradient. Source: https://github.com/yachilT/WebGL-Raytracer

## Alignment with course material

- PS 3 slides 32-42 and 07-3DTrans pages 28-29 introduce cross products and an orthonormal basis. `freeScreen` builds right from `forward x up` and screen up from `right x forward`. These vectors correspond to the camera basis in 08-Projections pages 6-13.
- PS 4 slides 3-11 and 19-22 derive sphere and plane intersections and rays through pixels. `cameraRay` takes each pixel center and maps it to a world-space screen point. `scaleUV` does the corresponding viewport scaling in the fragment shader.
- PS 4 slides 24-40 define ambient, diffuse, specular, shadows and secondary reflection rays. `shade` and `phong` implement these terms. The WebGL application supplies `uAmbient` explicitly as `(0.1, 0.1, 0.1)`.
- PS 5 slides 3-5 describe the fragment shader's inputs, uniforms and output, and forbid recursive function calls. `calcColor` uses a bounded loop for reflection and refraction.
- 05-RenderPipeline and 06-2DTrans describe coordinate spaces and projection. The CPU program maps pixel centers back to world-space rays. The WebGL program rasterizes a full-screen quad and traces one ray per fragment.

## Validation

The CPU renderer produced all nine supplied scenes. The sphere test checked central and missed rays. Additional checks covered the nearest hit, parallel planes, a transparent sphere's two interfaces, depth cutoff, spotlight cone, shadows and occluders behind a spotlight. RGB values differed from the supplied images by mean absolute channel errors between 0.22 and 11.18 on the 0-255 scale. In scene1, a dark plane pixel at (20,20) was (0,89,77) versus reference (0,63,38). The difference matches half of the plane's ambient contribution. The implementation applies the stated factor 0.5 to diffuse lighting on dark tiles.

The fragment shader was compiled, linked and rendered using Chrome WebGL2. The offline browser test provided gl-matrix 3.4.4 locally; the distributed starter still requests its original 3.4.3 CDN dependency.

