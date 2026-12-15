#include "cli.hpp"
#include <iostream>
int main(int argc,char** argv) {
    try {
        rt::renderFile(argc-1,argv+1);
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
