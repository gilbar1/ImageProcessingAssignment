# Image Processing Assignment

Built on [BasicOpenGL](https://github.com/OfirGiladBGU/BasicOpenGL).

On Windows, run `build-assignment.bat` from the repository root with Visual Studio C++ Build Tools, Windows tar, and an OpenGL 4.3 driver. The script unpacks the bundled build dependencies on first run. It writes four PNG images and four comma-separated TXT files into the repository root.

See `ASSIGNMENT.txt` for the algorithms and implementation notes.

## Assignment 2 — Ray Tracing

[Part 1 (C++ ray tracer) and Part 2 (WebGL fragment shader)](Assignment2/README.md) are in the `Assignment2` directory.

Run `build-assignment.bat raytrace Assignment2\Part1\scenes\scene1.txt scene1.png` to build the same C++ executable and render Assignment 2 Part 1 through the project's existing entry point. Running the build command without arguments performs the earlier image-processing assignment.
