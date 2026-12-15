# Implementation and validation

## Part 1 — manual C++ tracing

The standalone executable and the original raytrace command share Part1/cli.hpp. The scene reader in raytracer.hpp pairs colors with objects, intensities with lights, and positions with spotlights alone. Positive fourth components represent sphere radii. Other geometry records describe planes.

Phase 1 fixes the screen at z = 0 with both axes spanning −1 to 1. Phase 2 forms right from the normalized cross product of forward and up, then recomputes up from right and forward. Each ray passes through a pixel center. The CPU renderer parallelizes independent rows with OpenMP when enabled.

The sphere solver uses the perpendicular distance from the center to the ray line. The nearest positive root gives the first hit. The plane equation uses the supplied coefficients directly, preserving the distance term. The shading normal is normalized and faces the incoming ray.

Part1/render.hpp adds ambient once and evaluates diffuse and specular light only for visible sources facing the surface. The specular coefficient is 0.7. Spotlight visibility stops at the light position. A blocker beyond the light has no effect.

The assignment describes dark tiles as half diffuse. In scene1, the reference pixel at (20,20) is (0,63,38). With diffuse alone scaled, the original renderer produced (0,89,77). Scaling both ambient and diffuse gives (0,64,38). The default follows the supplied images. The diffuse-only switch preserves the written rule. Specular remains independent of the checker.

Mirrors follow a reflected ray. Glass uses indices 1 and 1.5, takes the far root to find the exit and refracts again. A ray starting inside uses its first exit directly. A full sphere crossing consumes one step. The renderer permits five secondary steps and can still shade an opaque surface reached at that depth.

## Desktop OpenGL and WebGL2

OpenGL/main.cpp uploads the CPU scene records and screen basis. A single full-screen triangle invokes OpenGL/trace.frag once per pixel. The shader finds the closest hit, computes shadows and Phong illumination, and iterates over mirror and glass events. The offscreen framebuffer uses RGBA8. Readback flips rows for stb. The desktop shader accepts 64 objects and 16 lights.

Part2/shaders/raytracer.frag handles the interactive starter scene. scaleUV corrects for aspect ratio. inShadow exits at the first valid blocker. calcColor replaces recursion with a bounded loop. The floor uses equal tiles across negative and positive coordinates. Part2/main.js handles P on the first keydown and ignores auto-repeat. The interactive scene was rendered in Chrome with WebGL2 and the pause/resume behavior was checked.

## Scene validation

Mean absolute RGB channel difference on a 0–255 scale. The supplied reference images were compared locally with the CPU renders. Desktop GLSL ran under Mesa llvmpipe on Linux. These measurements assess visual agreement, not hardware performance.

| Scene | CPU vs supplied image | Desktop GL vs CPU |
|---|---:|---:|
| [1](Part1/output/scene1.png) | 1.373 | 0.0436 |
| [2](Part1/output/scene2.png) | 0.456 | 0.0003 |
| [21](Part1/output/scene21.png) | 1.307 | 0.0001 |
| [3](Part1/output/scene3.png) | 1.292 | 0.0042 |
| [4](Part1/output/scene4.png) | 2.041 | 0.0131 |
| [41](Part1/output/scene41.png) | 6.897 | 0.0977 |
| [5](Part1/output/scene5.png) | 0.355 | 0.0001 |
| [51](Part1/output/scene51.png) | 0.221 | 0.0001 |
| [6](Part1/output/scene6.png) | 2.070 | 0.0505 |

Scene41 has the largest residual. Fine distant checks are sensitive to sample placement. The renderer uses one center sample per pixel. The two camera modes produce identical PNGs for scene1.

## FFTW bonus

Part1/sampling.cpp renders an ambient-only checkerboard. Run sampling with a scene, output directory, optional tile width (default 0.25) and optional relative threshold (default 0.10). The scene spans four units on the plane, so 16 tiles give eight periods per axis. The negative coordinate offset scales with the tile width, keeping the central tiles uniform.

The 1024 × 1024 pilot uses 1,048,576 rays. A real-to-complex 2D FFT finds the largest absolute axis frequency reaching 10% of the strongest non-DC magnitude. This is 72 cycles per image. Taking 146 samples per side exceeds twice that value and uses 21,316 rays. The main peak remains at (8,8). At 12 samples per side the peak folds to 4 cycles per image.

Reconstruction zero-pads the spectrum, corrects the phase for pixel-center offsets, removes ambiguous Nyquist rows and columns and normalizes the inverse FFT. Errors are measured before display clipping. A second comparison uses a low-pass filtered dense reference.

| Samples per side | Rays | RMSE against dense image |
|---:|---:|---:|
| 12 | 144 | 0.3522 |
| 16 | 256 | 0.2490 |
| 32 | 1,024 | 0.1532 |
| 74 | 5,476 | 0.1533 |
| 146 | 21,316 | 0.0992 |
| 292 | 85,264 | 0.0749 |
| 584 | 341,056 | 0.0546 |

Sharp checker edges have harmonics beyond any finite cutoff. The threshold defines an experimental bandwidth. It cannot guarantee exact reconstruction, and individual sampling grids can produce similar or slightly higher errors as their alignment changes.

| Dense | 146 × 146 reconstruction | 12 × 12 reconstruction |
|---|---|---|
| ![Dense](Part1/bonus/output/1_dense.png) | ![146](Part1/bonus/output/5_nyquist_reconstructed.png) | ![12](Part1/bonus/output/8_under_reconstructed.png) |

[Full numerical report](Part1/bonus/output/report.txt) · [Spectra and reconstructions](Part1/bonus/output)
