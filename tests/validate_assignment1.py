"""Run the real compute executable and compare its decoded images and TXT files.

Usage: python tests/validate_assignment1.py path/to/assignment1[.exe]
Requires Pillow. Test files are written to the ignored validation-results folder.
"""
from pathlib import Path
import subprocess
import sys
import shutil
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(sys.argv[1]).resolve()
RESULTS = ROOT / "validation-results"
RESULTS.mkdir(exist_ok=True)
PAIRS = [("Grayscale", "Grayscale"), ("Haftone", "Halftone"),
         ("FloyedSteinberg", "FloyedSteinberg"), ("Canny", "Canny")]


def run(input_path, output_dir):
    subprocess.run([str(EXE), str(input_path), str(output_dir)], cwd=ROOT,
                   check=True, timeout=90)


def check_files(output_dir, size):
    images = {}
    for png, txt in PAIRS:
        image = Image.open(output_dir / (png + ".png"))
        expected_size = (size[0]*2, size[1]*2) if txt == "Halftone" else size
        assert image.size == expected_size, (png, image.size)
        assert image.mode == "L", (png, image.mode)
        data = list(image.tobytes())
        raw = (output_dir / (txt + ".txt")).read_bytes()
        assert raw and all(c in b"0123456789," for c in raw), txt
        values = [int(s) for s in raw.split(b",")]
        step = 255 if txt in ("Canny", "Halftone") else 17
        assert values == [(v + step//2)//step for v in data], txt
        if txt in ("Canny", "Halftone"):
            assert set(data) <= {0, 255}, txt
        if txt == "FloyedSteinberg":
            assert all(v % 17 == 0 for v in data), txt
        images[txt] = image.copy()
    return images


# The repository's pre-refactor outputs are the golden reference.
golden = RESULTS / "lenna"
run(ROOT / "Lenna.png", golden)
check_files(golden, (256, 256))
for png, txt in PAIRS:
    actual = Image.open(golden / (png + ".png"))
    expected = Image.open(ROOT / (png + ".png"))
    assert actual.size == expected.size and actual.tobytes() == expected.tobytes(), png
    assert (golden / (txt + ".txt")).read_bytes() == (ROOT / (txt + ".txt")).read_bytes(), txt
print("PASS: all golden PNG pixels and all four TXT files match")

# The required no-argument entry point loads/saves relative to the current folder.
default_dir = RESULTS / "default-entry"
default_dir.mkdir(exist_ok=True)
shutil.copyfile(ROOT / "Lenna.png", default_dir / "Lenna.png")
shutil.copyfile(ROOT / "image_compute.glsl", default_dir / "image_compute.glsl")
subprocess.run([str(EXE)], cwd=default_dir, check=True, timeout=90)
for png, txt in PAIRS:
    assert Image.open(default_dir / (png + ".png")).tobytes() == Image.open(golden / (png + ".png")).tobytes()
    assert (default_dir / (txt + ".txt")).read_bytes() == (golden / (txt + ".txt")).read_bytes()

# Tiny and non-square images exercise loops, incomplete 3x3 neighbourhoods,
# halftone row addressing, both scan directions, and no-neighbour diffusion.
for width, height in [(1, 1), (1, 7), (7, 1), (2, 2), (3, 5), (9, 7)]:
    for value in [0, 58, 255]:
        input_path = RESULTS / "constant.png"
        Image.new("RGBA", (width, height), (value, value, value, 37)).save(input_path)
        output_dir = RESULTS / "constant"
        run(input_path, output_dir)
        images = check_files(output_dir, (width, height))
        assert set(images["Grayscale"].tobytes()) == {value}
        assert set(images["Canny"].tobytes()) == {0}, (width, height, value)

# Colour input with varying alpha, odd width and real edges. Alpha is ignored.
size = (9, 7)
image = Image.new("RGBA", size)
image.putdata([(255 if x >= 4 else 0, y*29, x*17, (x*37+y*11) % 256)
               for y in range(7) for x in range(9)])
path = RESULTS / "colour.png"
image.save(path)
run(path, RESULTS / "colour")
images = check_files(RESULTS / "colour", size)
expected_gray = [sum(image.tobytes()[i:i+3])//3 for i in range(0, len(image.tobytes()), 4)]
assert list(images["Grayscale"].tobytes()) == expected_gray
dots = images["Halftone"]
for y in range(7):
    for x in range(9):
        value = expected_gray[y*9+x]
        whites = (value*4+127)//255
        for dy in range(2):
            for dx in range(2):
                rank = [[0, 2], [3, 1]][dy][dx]
                assert dots.getpixel((2*x+dx, 2*y+dy)) == (255 if rank < whites else 0)

image.convert("RGB").save(path)
run(path, RESULTS / "rgb")
for png, txt in PAIRS:
    assert (RESULTS / "colour" / (txt + ".txt")).read_bytes() == (RESULTS / "rgb" / (txt + ".txt")).read_bytes(), png

failure = subprocess.run([str(EXE), str(RESULTS / "does-not-exist.png")],
                         cwd=ROOT, capture_output=True, timeout=10)
assert failure.returncode != 0 and b"Cannot load image" in failure.stderr
print("PASS: 18 constant/boundary cases, odd-size colour/RGB input, and missing-input error")
