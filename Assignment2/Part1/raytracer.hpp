#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace rt {
struct Vec { double x=0, y=0, z=0; };
inline Vec operator+(Vec a, Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec operator*(Vec a, double s) { return {a.x*s,a.y*s,a.z*s}; }
inline Vec product(Vec a, Vec b) { return {a.x*b.x,a.y*b.y,a.z*b.z}; }
inline double dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec unit(Vec a) { double n=std::sqrt(dot(a,a)); if (!(n>0)) throw std::runtime_error("Zero direction"); return a*(1/n); }
inline Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
struct Record { Vec xyz; double w=0; };
struct Object { char material; Record geometry; Record color; };
struct Light { Record direction, spot; Vec intensity; };
struct Scene {
    Record eye, up, forward;
    Vec ambient;
    bool diffuseOnly=false;
    std::vector<Object> objects;
    std::vector<Light> lights;
};

inline Scene readScene(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open " + path);
    Scene scene;
    std::vector<Record> colors, spots, intensities;
    std::string line;
    while (std::getline(input,line)) {
        std::istringstream row(line);
        char tag;
        if (!(row >> tag) || tag=='#') continue;
        Record v;
        if (!(row >> v.xyz.x >> v.xyz.y >> v.xyz.z >> v.w)) throw std::runtime_error("Invalid row: "+line);
        switch(tag) {
            case 'e': scene.eye=v; break;
            case 'u': scene.up=v; break;
            case 'f': scene.forward=v; break;
            case 'a': scene.ambient=v.xyz; break;
            case 'o': case 't': case 'r': scene.objects.push_back({tag,v,{}}); break;
            case 'c': colors.push_back(v); break;
            case 'd': scene.lights.push_back({v,{},{}}); break;
            case 'p': spots.push_back(v); break;
            case 'i': intensities.push_back(v); break;
            default: throw std::runtime_error("Unknown row: "+line);
        }
    }
    if (scene.objects.size()!=colors.size() || scene.lights.size()!=intensities.size())
        throw std::runtime_error("Mismatched object colors or light intensities");
    for (size_t i=0;i<colors.size();++i) scene.objects[i].color=colors[i];
    size_t nextSpot=0;
    for (size_t i=0;i<scene.lights.size();++i) {
        Light& l=scene.lights[i];
        l.direction.xyz=unit(l.direction.xyz);
        l.intensity=intensities[i].xyz;
        if (l.direction.w==1) l.spot=spots.at(nextSpot++);
    }
    if (nextSpot!=spots.size()) throw std::runtime_error("Mismatched spotlight positions");
    return scene;
}

struct Ray { Vec origin, direction; };
constexpr double epsilon=1e-6;
constexpr double infinity=std::numeric_limits<double>::infinity();
struct Screen { Vec center, horizontal, vertical; };
inline Screen fixedScreen() { return {{0,0,0},{2,0,0},{0,2,0}}; }
inline Ray cameraRay(Vec eye, const Screen& screen, int x, int y, int width, int height) {
    Vec target=screen.center+screen.horizontal*((x+0.5)/width-0.5)
                         +screen.vertical*(0.5-(y+0.5)/height);
    return {eye,unit(target-eye)};
}

inline double intersect(Ray ray, const Record& geometry, bool farRoot=false) {
    if (geometry.w<=0) {
        double denom=dot(geometry.xyz,ray.direction);
        if (std::abs(denom)<1e-12) return infinity;
        double t=-(dot(geometry.xyz,ray.origin)+geometry.w)/denom;
        return t>epsilon ? t : infinity;
    }
    Vec offset=ray.origin-geometry.xyz;
    double b=dot(offset,ray.direction);
    // Closest approach avoids cancellation for distant cameras.
    Vec perpendicular=offset-ray.direction*b;
    double disc=geometry.w*geometry.w-dot(perpendicular,perpendicular);
    if (disc<0) return infinity;
    double root=std::sqrt(disc);
    double nearT=-b-root, farT=-b+root;
    if (!farRoot && nearT>epsilon) return nearT;
    return farT>epsilon ? farT : infinity;
}
} // namespace rt
