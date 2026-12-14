# Desktop OpenGL scene renderer

Run from the repository root in 64-bit Windows PowerShell with Python 3 and an OpenGL 3.3 driver. Extract GLFW from the repository dependencies once if needed.

```powershell
if (!(Test-Path lib/windows/glfw3.dll)) { tar -xf BasicOpenGL-dependencies.zip }
python -m pip install Pillow
$scenes = (Get-ChildItem Assignment2/Part1/scenes/scene*.txt).FullName
python Assignment2/OpenGL/render.py --output gpu $scenes
python Assignment2/OpenGL/render.py --reference-grid --reference-tiles --output comparison $scenes
```

The Python host creates a hidden GLFW context, uploads the scene and saves RGB PNGs. The fragment shader traces the rays, including shadows, reflection and refraction. It supports the supplied free-camera scenes with up to 64 objects and 16 lights. Use a dedicated output directory to avoid replacing existing images.

The default uses pixel centers and halves only diffuse lighting on dark tiles. The two independent switches approximate the supplied reference PNGs. The grid switch offsets samples by (-0.5, -1.5) pixels in bottom-left coordinates. The tile switch also halves ambient on dark squares. These settings are empirical comparisons, not course requirements. The original Part 1 and FFT programs remain the submission paths for C++.
