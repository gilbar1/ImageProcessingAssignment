#include "render.hpp"
#include <iostream>
int main(int argc,char** argv) {
    try {
        if (argc<3 || argc>4) throw std::runtime_error("Usage: raytracer scene.txt output.png [fixed]");
        auto scene=rt::readScene(argv[1]);
        if (argc==4 && std::string(argv[3])!="fixed") throw std::runtime_error("Expected fixed");
        auto screen=argc==4 ? rt::fixedScreen() : rt::freeScreen(scene);
        rt::save(argv[2],rt::render(scene,screen,1000,1000),1000,1000);
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
