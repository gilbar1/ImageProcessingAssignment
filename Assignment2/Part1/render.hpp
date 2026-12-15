#pragma once
#include "raytracer.hpp"
#include <stb/stb_image_write.h>

namespace rt {
inline Screen freeScreen(const Scene& scene) {
    Vec forward=unit(scene.forward.xyz);
    Vec right=unit(cross(forward,scene.up.xyz));
    return {scene.eye.xyz+forward*scene.eye.w,right*scene.forward.w,
            cross(right,forward)*scene.up.w};
}
struct Hit { const Object* object=nullptr; double distance=infinity; Vec point, normal; };
inline Hit closest(const Scene& scene, Ray ray, double limit=infinity) {
    Hit hit;
    hit.distance=limit;
    for (const Object& object: scene.objects) {
        double t=intersect(ray,object.geometry);
        if (t<hit.distance) { hit.distance=t; hit.object=&object; }
    }
    if (hit.object) {
        hit.point=ray.origin+ray.direction*hit.distance;
        const Record& shape=hit.object->geometry;
        hit.normal=unit(shape.w>0 ? hit.point-shape.xyz : shape.xyz);
    }
    return hit;
}
inline Vec reflect(Vec direction, Vec normal) { return direction-normal*(2*dot(direction,normal)); }
// The normal points into the incident medium.
inline bool refract(Vec direction, Vec normal, double ratio, Vec& result) {
    double cosine=std::clamp(-dot(direction,normal),0.0,1.0);
    double discriminant=1-ratio*ratio*(1-cosine*cosine);
    if (discriminant<0) return false;
    result=unit(direction*ratio+normal*(ratio*cosine-std::sqrt(discriminant)));
    return true;
}
inline double checker(Vec p,double tile) {
    auto cell=[tile](double value) {
        return std::floor(value<0 ? (tile-value)/tile : value/tile);
    };
    return std::fmod(cell(p.x)+cell(p.y),2.0)==0 ? 1.0 : 0.5;
}
inline Vec shade(const Scene& scene, const Hit& hit, Vec incident, double tile) {
    const Record& material=hit.object->color;
    Vec n=dot(hit.normal,incident)>0 ? hit.normal*(-1) : hit.normal;
    double pattern=hit.object->geometry.w<=0 ? checker(hit.point,tile) : 1;
    // Match the sample images by tinting ambient and diffuse together.
    Vec result=product(scene.ambient,material.xyz)*(scene.diffuseOnly ? 1.0 : pattern);
    for (const Light& light: scene.lights) {
        Vec toward=light.direction.xyz*(-1);
        double limit=infinity;
        if (light.direction.w==1) {
            Vec delta=light.spot.xyz-hit.point;
            limit=std::sqrt(dot(delta,delta));
            if (limit<=epsilon) continue;
            toward=delta*(1/limit);
            if (-dot(toward,light.direction.xyz)<light.spot.w) continue;
        }
        double diffuse=dot(n,toward);
        if (diffuse<=0) continue;
        if (closest(scene,{hit.point+toward*epsilon,toward},limit-epsilon).object) continue;
        double specular=0.7*std::pow(std::max(0.0,dot(reflect(toward*(-1),n),incident*(-1))),material.w);
        result=result+product(light.intensity,material.xyz*(diffuse*pattern)+Vec{specular,specular,specular});
    }
    return result;
}
inline Vec trace(const Scene& scene, Ray ray, double tile=0.5, int depth=0) {
    Hit hit=closest(scene,ray);
    if (!hit.object) return {};
    if (hit.object->material=='o') return shade(scene,hit,ray.direction,tile);
    if (depth==5) return {};
    Vec outgoing;
    Vec origin=hit.point;
    if (hit.object->material=='r') {
        outgoing=reflect(ray.direction,hit.normal);
    } else {
        Vec internal=ray.direction;
        Vec outward=hit.normal;
        if (dot(ray.direction,hit.normal)<0) {
            if (!refract(ray.direction,hit.normal,1.0/1.5,internal)) return {};
            double exitT=intersect({origin,internal},hit.object->geometry,true);
            if (!std::isfinite(exitT)) return {};
            origin=origin+internal*exitT;
            outward=unit(origin-hit.object->geometry.xyz);
        }
        if (!refract(internal,outward*(-1),1.5,outgoing)) outgoing=reflect(internal,outward);
    }
    return trace(scene,{origin+outgoing*epsilon,outgoing},tile,depth+1);
}
inline std::vector<unsigned char> render(const Scene& scene, Screen screen, int width, int height, double tile=0.5) {
    std::vector<unsigned char> image(size_t(width)*height*3);
#ifdef _OPENMP
    #pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int y=0;y<height;++y) {
        for (int x=0;x<width;++x) {
            Vec rgb=trace(scene,cameraRay(scene.eye.xyz,screen,x,y,width,height),tile);
            size_t i=3*(size_t(y)*width+x);
            auto channel=[](double v){ return static_cast<unsigned char>(std::lround(255*std::clamp(v,0.0,1.0))); };
            image[i]=channel(rgb.x); image[i+1]=channel(rgb.y); image[i+2]=channel(rgb.z);
        }
    }
    return image;
}
inline void save(const std::string& path, const std::vector<unsigned char>& image,int width,int height) {
    if (!stbi_write_png(path.c_str(),width,height,3,image.data(),width*3))
        throw std::runtime_error("Could not write "+path);
}
}
