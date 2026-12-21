# Image Processing Assignment

Built on the lecturer's [BasicOpenGL](https://github.com/OfirGiladBGU/BasicOpenGL).

## Assignment 1

[Hebrew walkthrough of our changes](ASSIGNMENT1_GUIDE_HE.md) · [Compute algorithms](image_compute.glsl) · [Regression tests](tests/validate_assignment1.py)

All four filters use the same compute pipeline. C++ loads the PNG, uploads an array,
selects a filter, reads the result and saves the PNG and TXT. All image-filter
calculations run on the GPU in a single invocation with readable sequential loops.
There are no rendering triangles, textures, fragment shaders or CPU filter fallbacks
in the Assignment 1 execution path. The context is still created through GLFW.

From the repository root on Windows run

```bat
build-assignment.bat
```

Requires Visual Studio C++ Build Tools, Windows tar and an OpenGL 4.3 driver.
The script locates Visual Studio with its installer tool. It extracts the lecturer's
GLFW, GLAD and GLM dependencies when needed. stb image decoding/encoding files are
copied unchanged from the same course repository. No image processing library is used.

The default input is `Lenna.png`. The default outputs are the original four PNG
and four comma-separated TXT filenames in the repository root. To keep those
reference files untouched during an experiment, choose an output directory

```bat
build-assignment.bat Lenna.png validation-results
```

The compute shader is loaded from `image_compute.glsl` in the working directory
for the batch build. The CMake build embeds its source path instead.

### CMake

On Windows with the C++ tools and CMake installed

```bat
cmake -S . -B build -A x64
cmake --build build --config Debug
build\Debug\assignment1.exe Lenna.png validation-results
```

On Linux install CMake, a C++17 compiler and GLFW development files (`libglfw3-dev`
on Ubuntu), then run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
build/assignment1 Lenna.png validation-results
```

A display and OpenGL 4.3 implementation are required. Headless Linux can use
`xvfb-run -a` with Mesa. CI runs the same compute shader through Mesa software GL.

### Validation

With Python and Pillow installed, run

```bat
python tests/validate_assignment1.py bin/assignment.exe
```

Use the CMake executable path if built with CMake. Tests compare every decoded pixel
against the original committed Lenna outputs and every TXT byte against its original
file. They also exercise small/non-square inputs, constant images, alpha-independent
RGB/RGBA loading and a missing-input error.

stb and the former WIC writer can encode identical pixels into different PNG bytes.
Output compatibility means identical pixel values, dimensions and TXT contents.
The original reference outputs are kept unchanged in Git.

The original course engine files remain available. The existing graphics Shader
constructor still works; an additional compute constructor is used by Assignment 1.
Only the Assignment 1-specific vertex/fragment shader was removed.

## Assignment 2

[CPU ray tracer, WebGL viewer and optional desktop renderer](Assignment2/README.md)
remain in `Assignment2`. Assignment 1 no longer includes or links Assignment 2 code.
The original root command remains a convenience wrapper

```bat
build-assignment.bat raytrace Assignment2\Part1\scenes\scene1.txt scene1.png
```

It now builds and runs Assignment 2's own executable through its existing build script.
