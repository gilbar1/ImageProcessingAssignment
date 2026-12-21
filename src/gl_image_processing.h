#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <Shader.h>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

// All four filters use this same route:
// CPU array -> GPU buffers -> compute shader -> CPU array.
// GLFW, GLAD and Shader come from the lecturer's BasicOpenGL repository.
class GlImageProcessing {
    enum Filter { Gray, Halftone, Floyd, Canny }; // Matches 'mode' in the shader.
    static constexpr GLenum storage = 0x90D2; // GL_SHADER_STORAGE_BUFFER
    static constexpr GLbitfield readbackBarrier = 0x0200; // GL_BUFFER_UPDATE_BARRIER_BIT

    GLFWwindow* window = nullptr;
    std::unique_ptr<Shader> shader;
    int width;
    int height;
    size_t count;

    // The lecturer's GLAD covers 3.3. Load only the two additional compute calls.
    using Dispatch = void (APIENTRY*)(GLuint, GLuint, GLuint);
    using Barrier = void (APIENTRY*)(GLbitfield);
    Dispatch dispatch = nullptr;
    Barrier barrier = nullptr;

    template<class T> static T function(const char* name) {
        const auto address = glfwGetProcAddress(name);
        const auto number = reinterpret_cast<std::intptr_t>(address);
        if (number == 0 || number == 1 || number == 2 || number == 3 || number == -1)
            throw std::runtime_error(std::string("Missing OpenGL function: ") + name);
        return reinterpret_cast<T>(address);
    }

    void close() {
        // Delete the program while its context still exists.
        shader.reset();
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
    }

    std::vector<unsigned char> run(Filter filter, const std::vector<unsigned char>& pixels) {
        const size_t inputCount = filter == Gray ? count * 4 : count;
        const size_t outputCount = filter == Halftone ? count * 4 : count;
        if (pixels.size() != inputCount) throw std::runtime_error("Wrong filter input size");

        // GLSL uint[] has four bytes per element. This changes storage, not values.
        const std::vector<GLuint> input(pixels.begin(), pixels.end());
        std::vector<GLuint> output(outputCount);
        const GLsizeiptr bytes = GLsizeiptr(count * sizeof(GLuint));
        GLuint buffers[4] = {};
        glGenBuffers(4, buffers);
        // Binding 0 = input, 1 = scratch (N vec4), 2 = result, 3 = Canny queue.
        const GLsizeiptr sizes[] = {
            GLsizeiptr(input.size() * sizeof(GLuint)), bytes * 4,
            GLsizeiptr(output.size() * sizeof(GLuint)), bytes
        };
        for (GLuint i = 0; i < 4; ++i) {
            glBindBuffer(storage, buffers[i]);
            glBufferData(storage, sizes[i], i == 0 ? input.data() : nullptr, GL_DYNAMIC_COPY);
            glBindBufferBase(storage, i, buffers[i]);
        }
        if (glGetError() != GL_NO_ERROR) {
            glDeleteBuffers(4, buffers);
            throw std::runtime_error("GPU buffer allocation failed");
        }

        shader->Bind();
        shader->SetUniform1i("width", width);
        shader->SetUniform1i("height", height);
        shader->SetUniform1i("mode", filter);
        // One invocation executes ordinary loops on the GPU. Keeping the order
        // makes the algorithms easy to follow and preserves error diffusion.
        dispatch(1, 1, 1);
        barrier(readbackBarrier);
        glBindBuffer(storage, buffers[2]);
        glGetBufferSubData(storage, 0, sizes[2], output.data());
        glDeleteBuffers(4, buffers);
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("GPU processing failed");
        return std::vector<unsigned char>(output.begin(), output.end());
    }

public:
    GlImageProcessing(int w, int h, const char* shaderPath = "image_compute.glsl")
        : width(w), height(h), count(size_t(w) * h) {
        if (w < 1 || h < 1 || count > size_t(std::numeric_limits<int>::max()) / 4)
            throw std::runtime_error("Image dimensions are too large");
        try {
            if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            // A context is required, but this window is never used for drawing.
            window = glfwCreateWindow(1, 1, "Assignment 1 compute", nullptr, nullptr);
            if (!window) throw std::runtime_error("An OpenGL 4.3 context is required");
            glfwMakeContextCurrent(window);
            if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
                throw std::runtime_error("GLAD initialization failed");
            dispatch = function<Dispatch>("glDispatchCompute");
            barrier = function<Barrier>("glMemoryBarrier");
            shader = std::make_unique<Shader>(shaderPath, Shader::Stage::Compute);
            // Ensure the largest scratch/input/output block fits on this GPU.
            GLint64 maxBlock = 0;
            glGetInteger64v(0x90DE, &maxBlock); // GL_MAX_SHADER_STORAGE_BLOCK_SIZE
            if (count * 16 > size_t(maxBlock)) throw std::runtime_error("Image exceeds GPU storage limit");
        } catch (...) {
            close();
            throw;
        }
    }
    ~GlImageProcessing() { close(); }
    GlImageProcessing(const GlImageProcessing&) = delete;
    GlImageProcessing& operator=(const GlImageProcessing&) = delete;

    std::vector<unsigned char> grayscale(const std::vector<unsigned char>& rgba) {
        return run(Gray, rgba);
    }
    std::vector<unsigned char> halftone(const std::vector<unsigned char>& gray) {
        return run(Halftone, gray);
    }
    std::vector<unsigned char> floydSteinberg(const std::vector<unsigned char>& gray) {
        return run(Floyd, gray);
    }
    std::vector<unsigned char> canny(const std::vector<unsigned char>& gray) {
        return run(Canny, gray);
    }
};
