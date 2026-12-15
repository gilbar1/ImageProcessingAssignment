#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "../Part1/cli.hpp"
#include <iostream>
#include <memory>

namespace {
GLuint compile(GLenum type, const char* source) {
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) {
        char log[4096]={};
        glGetShaderInfoLog(shader,sizeof log,nullptr,log);
        throw std::runtime_error(log);
    }
    return shader;
}

GLuint program() {
    const char* vertex=R"(#version 330 core
        void main() {
            vec2 p=vec2(gl_VertexID==1 ? 3 : -1, gl_VertexID==2 ? 3 : -1);
            gl_Position=vec4(p,0,1);
        })";
    std::ifstream file(TRACE_SHADER);
    if (!file) throw std::runtime_error("Cannot open trace.frag");
    std::ostringstream fragment;
    fragment << file.rdbuf();
    GLuint id=glCreateProgram();
    for (GLuint shader : {compile(GL_VERTEX_SHADER,vertex),
                          compile(GL_FRAGMENT_SHADER,fragment.str().c_str())}) {
        glAttachShader(id,shader);
        glDeleteShader(shader);
    }
    glLinkProgram(id);
    GLint ok=0;
    glGetProgramiv(id,GL_LINK_STATUS,&ok);
    if (!ok) {
        char log[4096]={};
        glGetProgramInfoLog(id,sizeof log,nullptr,log);
        throw std::runtime_error(log);
    }
    glUseProgram(id);
    return id;
}

std::vector<unsigned char> gpu(const rt::Scene& scene, rt::Screen screen, int w, int h) {
    if (scene.objects.size()>64 || scene.lights.size()>16)
        throw std::runtime_error("OpenGL supports 64 objects and 16 lights");
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GLFW_TRUE);
    std::unique_ptr<GLFWwindow,decltype(&glfwDestroyWindow)> window(
        glfwCreateWindow(32,32,"Ray tracing",nullptr,nullptr),glfwDestroyWindow);
    if (!window) throw std::runtime_error("OpenGL 3.3 context unavailable");
    glfwMakeContextCurrent(window.get());
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) throw std::runtime_error("GLAD failed");
    std::cout << glGetString(GL_RENDERER) << std::endl;
    GLuint id=program();
    auto loc=[id](const std::string& name) {
        GLint pos=glGetUniformLocation(id,name.c_str());
        if (pos<0) throw std::runtime_error("Missing uniform "+name);
        return pos;
    };
    auto vec=[&](const std::string& name,rt::Vec v){glUniform3f(loc(name),v.x,v.y,v.z);};
    auto record=[&](const std::string& name,rt::Record v){glUniform4f(loc(name),v.xyz.x,v.xyz.y,v.xyz.z,v.w);};
    vec("eye",scene.eye.xyz); vec("screenCenter",screen.center);
    vec("horizontal",screen.horizontal); vec("vertical",screen.vertical);
    vec("ambient",scene.ambient);
    glUniform2f(loc("resolution"),w,h);
    glUniform1i(loc("diffuseOnly"),scene.diffuseOnly);
    glUniform1i(loc("objectCount"),int(scene.objects.size()));
    glUniform1i(loc("lightCount"),int(scene.lights.size()));
    for (size_t i=0;i<scene.objects.size();++i) {
        std::string index="["+std::to_string(i)+"]";
        const auto& obj=scene.objects[i];
        record("geometry"+index,obj.geometry);
        record("material"+index,obj.color);
        glUniform1i(loc("kind"+index),obj.material=='o'?0:obj.material=='r'?1:2);
    }
    for (size_t i=0;i<scene.lights.size();++i) {
        std::string index="["+std::to_string(i)+"]";
        const auto& light=scene.lights[i];
        record("direction"+index,light.direction);
        record("spot"+index,light.spot);
        vec("intensity"+index,light.intensity);
    }
    // An offscreen target keeps output dimensions independent of display scaling.
    GLuint vao,fb,buffer;
    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);
    glGenFramebuffers(1,&fb);
    glBindFramebuffer(GL_FRAMEBUFFER,fb);
    glGenRenderbuffers(1,&buffer);
    glBindRenderbuffer(GL_RENDERBUFFER,buffer);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,w,h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,buffer);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Cannot allocate OpenGL target");
    glViewport(0,0,w,h);
    glDisable(GL_DITHER);
    glDrawArrays(GL_TRIANGLES,0,3);
    std::vector<unsigned char> pixels(size_t(w)*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL render failed");
    for (int y=0;y<h/2;++y) {
        auto row=pixels.begin()+y*w*3;
        std::swap_ranges(row,row+w*3,pixels.begin()+(h-1-y)*w*3);
    }
    return pixels;
}
}

int main(int argc,char** argv) {
    if (!glfwInit()) { std::cerr<<"GLFW initialization failed\n"; return 1; }
    try { rt::renderFile(argc-1,argv+1,gpu); }
    catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        glfwTerminate();
        return 1;
    }
    glfwTerminate();
}
