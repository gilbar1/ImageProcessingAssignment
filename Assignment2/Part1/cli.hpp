#pragma once
#include "render.hpp"
#include <charconv>
#include <string_view>

namespace rt {
inline int dimension(std::string_view text) {
    int value=0;
    const char* end=text.data()+text.size();
    auto parsed=std::from_chars(text.data(),end,value);
    if (parsed.ec!=std::errc{} || parsed.ptr!=end || value<1 || value>16384)
        throw std::runtime_error("Expected a dimension between 1 and 16384");
    return value;
}

// Both executables pass their arguments starting at the scene path.
template<class Renderer>
inline void renderFile(int count, char** args, Renderer renderer) {
    if (count<2) throw std::runtime_error("Expected scene.txt output.png [fixed] [--size W H] [--diffuse-only]");
    auto scene=readScene(args[0]);
    bool fixed=false;
    int width=1000, height=1000;
    for (int i=2;i<count;++i) {
        std::string_view option=args[i];
        if (option=="fixed") fixed=true;
        else if (option=="--diffuse-only") scene.diffuseOnly=true;
        else if (option=="--size" && i+2<count) {
            width=dimension(args[++i]);
            height=dimension(args[++i]);
        } else throw std::runtime_error("Invalid or incomplete option: "+std::string(option));
    }
    auto screen=fixed ? fixedScreen() : freeScreen(scene);
    save(args[1],renderer(scene,screen,width,height),width,height);
}

inline void renderFile(int count, char** args) {
    renderFile(count,args,[](const Scene& scene, Screen screen, int w, int h) {
        return render(scene,screen,w,h);
    });
}
}
