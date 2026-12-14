"""Render course scenes using desktop OpenGL 3.3 and the BasicOpenGL GLFW DLL."""
import argparse
import ctypes as c
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
pointer = c.c_void_p
integer = c.c_int
string = c.c_char_p


def function(name, result, *args):
    address = glfw.glfwGetProcAddress(name.encode())
    if not address:
        raise RuntimeError(name)
    return c.WINFUNCTYPE(result, *args)(address)


def check(handle, stage, status):
    ok = integer()
    function('glGet' + stage + 'iv', None, integer, integer, pointer)(handle, status, c.byref(ok))
    if not ok.value:
        log = c.create_string_buffer(4096)
        function('glGet' + stage + 'InfoLog', None, integer, integer, pointer, pointer)(
            handle, len(log), None, log)
        raise RuntimeError(log.value.decode())


def build():
    program = function('glCreateProgram', integer)()
    vertex = """#version 330 core
    void main() {
        vec2 p = vec2(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1);
        gl_Position = vec4(p, 0, 1);
    }"""
    fragment = (HERE / 'trace.frag').read_text(encoding='utf8')
    for stage, source in [(0x8B31, vertex), (0x8B30, fragment)]:
        shader = function('glCreateShader', integer, integer)(stage)
        code = string(source.encode())
        function('glShaderSource', None, integer, integer, pointer, pointer)(
            shader, 1, c.byref(code), None)
        function('glCompileShader', None, integer)(shader)
        check(shader, 'Shader', 0x8B81)
        function('glAttachShader', None, integer, integer)(program, shader)
        function('glDeleteShader', None, integer)(shader)
    function('glLinkProgram', None, integer)(program)
    check(program, 'Program', 0x8B82)
    function('glUseProgram', None, integer)(program)
    vao = integer()
    function('glGenVertexArrays', None, integer, pointer)(1, c.byref(vao))
    function('glBindVertexArray', None, integer)(vao)
    return program


def upload(program, scene):
    location = function('glGetUniformLocation', integer, integer, string)

    def uniform(name, value):
        index = location(program, name.encode())
        if index < 0:
            raise ValueError(name)
        if isinstance(value, int):
            function('glUniform1i', None, integer, integer)(index, value)
        else:
            size = len(value)
            function(f'glUniform{size}fv', None, integer, integer, pointer)(
                index, 1, (c.c_float * size)(*value))

    rows = {tag: [] for tag in 'eufacdpi'}
    objects = []
    for line in scene.read_text().splitlines():
        fields = line.partition('#')[0].split()
        if not fields:
            continue
        tag, *values = fields
        if len(values) != 4:
            raise ValueError(line)
        record = list(map(float, values))
        if tag in ('o', 'r', 't'):
            objects.append(('ort'.index(tag), record))
        else:
            rows[tag].append(record)
    if len(objects) > 64 or len(rows['d']) > 16:
        raise ValueError('Scene exceeds shader capacity')
    if len(objects) != len(rows['c']) or len(rows['d']) != len(rows['i']):
        raise ValueError('Missing material or intensity')
    uniform('eye', rows['e'][0])
    uniform('up', rows['u'][0])
    uniform('forward', rows['f'][0])
    uniform('ambient', rows['a'][0][:3])
    uniform('objectCount', len(objects))
    for i, (kind, shape) in enumerate(objects):
        uniform(f'kind[{i}]', kind)
        uniform(f'geometry[{i}]', shape)
        uniform(f'material[{i}]', rows['c'][i])
    uniform('lightCount', len(rows['d']))
    spots = iter(rows['p'])
    for i, direction in enumerate(rows['d']):
        uniform(f'direction[{i}]', direction)
        uniform(f'intensity[{i}]', rows['i'][i][:3])
        if direction[3] == 1:
            uniform(f'spot[{i}]', next(spots))
    return uniform


def render(args):
    size = 1000
    glfw.glfwWindowHint(0x00020004, 0)  # GLFW_VISIBLE
    glfw.glfwWindowHint(0x00022002, 3)
    glfw.glfwWindowHint(0x00022003, 3)
    glfw.glfwCreateWindow.restype = pointer
    window = glfw.glfwCreateWindow(size, size, b'Ray tracer', None, None)
    if not window:
        raise RuntimeError('Could not create OpenGL window')
    glfw.glfwMakeContextCurrent(pointer(window))
    glfw.glfwGetProcAddress.restype = pointer
    print(function('glGetString', string, integer)(0x1F01).decode())
    program = build()
    function('glViewport', None, integer, integer, integer, integer)(0, 0, size, size)
    pixels = c.create_string_buffer(size * size * 3)
    draw = function('glDrawArrays', None, integer, integer, integer)
    read = function('glReadPixels', None, *([integer] * 6), pointer)
    args.output.mkdir(exist_ok=True, parents=True)
    for scene in args.scenes:
        uniform = upload(program, scene)
        uniform('resolution', [size, size])
        uniform('referenceGrid', args.reference_grid)
        uniform('referenceTiles', args.reference_tiles)
        draw(4, 0, 3)
        read(0, 0, size, size, 0x1907, 0x1401, pixels)
        error = function('glGetError', integer)()
        if error:
            raise RuntimeError(hex(error))
        image = Image.frombytes('RGB', (size, size), pixels.raw, 'raw', 'RGB', 0, -1)
        image.save(args.output / (scene.stem + '.png'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('scenes', type=Path, nargs='+')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--reference-grid', action='store_true')
    parser.add_argument('--reference-tiles', action='store_true')
    parser.add_argument('--glfw', type=Path, default=HERE.parents[1] / 'lib/windows/glfw3.dll')
    options = parser.parse_args()
    glfw = c.CDLL(str(options.glfw.resolve()))
    if not glfw.glfwInit():
        raise RuntimeError('GLFW initialization failed')
    try:
        render(options)
    finally:
        glfw.glfwTerminate()
