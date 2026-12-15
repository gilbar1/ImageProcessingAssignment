#version 300 es
precision highp float;
precision highp int;

struct Camera {
    vec3 pos;
    vec3 forward;
    vec3 right;
    vec3 up;
};

struct Plane {
    vec3 point;
    vec3 normal;
    vec3 color;
};

struct Sphere {
    vec3 center;
    float radius;
    vec3 color;
    int type; // 0: opaque, 1: reflective, 2: refractive
};

struct Light {
    vec3 position;
    vec3 direction;
    vec3 color;
    float shininess;
    float cutoff; // if > 0.0 then spotlight else directional light
};

struct HitInfo {
    vec3 rayOrigin;
    vec3 rayDir;
    float t;
    vec3 baseColor;
    int inside; // 1 if inside the sphere, 0 otherwise
    vec3 hitPoint;
    vec3 normal;
    int sphereIndex;
    int type; // diffuse, reflective or refractive
};

const int TYPE_DIFFUSE = 0;
const int TYPE_REFLECTIVE = 1;
const int TYPE_REFRACTIVE = 2;

const int MAX_SPHERES = 16;
const int MAX_LIGHTS = 4;
const int MAX_DEPTH = 5;

in vec2 vUV;
out vec4 FragColor;

uniform float uTime;
uniform ivec2 uResolution; // width and height of canvas
uniform vec3 uAmbient;


uniform Camera cam;
uniform Sphere uSpheres[MAX_SPHERES];
uniform int uNumSpheres;

uniform Light uLights[MAX_LIGHTS];
uniform int uNumLights;

uniform Plane uPlane;

vec3 checkerboardColor(vec3 rgbColor, vec3 hitPoint) {
    const float tileSize = 2.0;
    vec2 cell = floor(hitPoint.xz / tileSize);
    return mod(cell.x + cell.y, 2.0) == 0.0 ? rgbColor : 0.5 * rgbColor;
}

const float EPS = 0.0001;
const float FAR = 1e30;

// Returns both roots for a unit-length ray direction.
bool sphereRoots(vec3 origin, vec3 dir, Sphere sphere, out vec2 roots) {
    vec3 offset = origin - sphere.center;
    float b = dot(offset, dir);
    vec3 perpendicular = offset - b * dir;
    float disc = sphere.radius * sphere.radius - dot(perpendicular, perpendicular);
    if (disc < 0.0) return false;
    float root = sqrt(disc);
    roots = vec2(-b - root, -b + root);
    return true;
}

HitInfo intersectScene(vec3 origin, vec3 dir) {
    HitInfo hit;
    hit.rayOrigin = origin;
    hit.rayDir = dir;
    hit.t = FAR;
    hit.sphereIndex = -1;
    hit.inside = 0;
    hit.type = TYPE_DIFFUSE;
    vec3 normal = normalize(uPlane.normal);
    float denominator = dot(normal, dir);
    if (abs(denominator) > 1e-7) {
        float t = dot(uPlane.point - origin, normal) / denominator;
        if (t > EPS) {
            hit.t = t;
            hit.normal = normal;
            hit.baseColor = uPlane.color;
        }
    }
    for (int i = 0; i < uNumSpheres; ++i) {
        Sphere sphere = uSpheres[i];
        vec2 roots;
        if (!sphereRoots(origin, dir, sphere, roots)) continue;
        float t = roots.x > EPS ? roots.x : roots.y;
        if (t <= EPS || t >= hit.t) continue;
        hit.t = t;
        hit.sphereIndex = i;
        hit.normal = normalize(origin + t * dir - sphere.center);
        hit.inside = dot(hit.normal, dir) > 0.0 ? 1 : 0;
        hit.type = sphere.type;
        hit.baseColor = sphere.color;
    }
    hit.hitPoint = origin + hit.t * dir;
    return hit;
}

// Shadow rays only need the first blocker before the light.
bool inShadow(vec3 point, vec3 toward, float limit) {
    vec3 origin = point + EPS * toward;
    float end = limit - EPS;
    for (int i = 0; i < uNumSpheres; ++i) {
        vec2 roots;
        if (!sphereRoots(origin, toward, uSpheres[i], roots)) continue;
        float t = roots.x > EPS ? roots.x : roots.y;
        if (t > EPS && t < end) return true;
    }
    float denom = dot(uPlane.normal, toward);
    if (abs(denom) < 1e-7) return false;
    float t = dot(uPlane.point - origin, uPlane.normal) / denom;
    return t > EPS && t < end;
}

vec3 phong(HitInfo hit) {
    vec3 diffuseColor = hit.sphereIndex < 0 ? checkerboardColor(hit.baseColor, hit.hitPoint) : hit.baseColor;
    vec3 color = uAmbient * diffuseColor;
    vec3 normal = faceforward(hit.normal, hit.rayDir, hit.normal);
    for (int i = 0; i < uNumLights; ++i) {
        Light light = uLights[i];
        vec3 toward = -normalize(light.direction);
        float limit = FAR;
        if (light.cutoff > 0.0) {
            vec3 delta = light.position - hit.hitPoint;
            limit = length(delta);
            if (limit <= EPS) continue;
            toward = delta / limit;
            if (dot(-toward, normalize(light.direction)) < light.cutoff) continue;
        }
        float diffuse = dot(toward, normal);
        if (diffuse <= 0.0) continue;
        if (inShadow(hit.hitPoint, toward, limit)) continue;
        float specular = pow(max(dot(reflect(-toward, normal), -hit.rayDir), 0.0), light.shininess);
        color += light.color * (diffuse * diffuseColor + vec3(0.7 * specular));
    }
    return color;
}

vec3 calcColor(HitInfo hit) {
    for (int depth = 0; depth <= MAX_DEPTH; ++depth) {
        if (hit.t == FAR) break;
        if (hit.type == TYPE_DIFFUSE) return phong(hit);
        if (depth == MAX_DEPTH) break;
        vec3 origin = hit.hitPoint;
        vec3 dir;
        if (hit.type == TYPE_REFLECTIVE) {
            dir = reflect(hit.rayDir, hit.normal);
        } else {
            Sphere glass = uSpheres[hit.sphereIndex];
            vec3 internal = hit.rayDir;
            vec3 outward = hit.normal;
            if (hit.inside == 0) {
                internal = refract(internal, outward, 1.0 / 1.5);
                vec2 roots;
                if (!sphereRoots(origin, internal, glass, roots) || roots.y <= EPS) break;
                origin += internal * roots.y;
                outward = normalize(origin - glass.center);
            }
            dir = refract(internal, -outward, 1.5);
            if (dot(dir, dir) == 0.0) dir = reflect(internal, outward);
        }
        hit = intersectScene(origin + EPS * dir, normalize(dir));
    }
    return vec3(0.0);
}

vec2 scaleUV(vec2 uv) {
    return (2.0 * uv - 1.0) * vec2(float(uResolution.x) / float(uResolution.y), 1.0);
}

void main() {
    vec2 uv = scaleUV(vUV);
    vec3 dir = normalize(cam.forward + uv.x * cam.right + uv.y * cam.up);
    FragColor = vec4(clamp(calcColor(intersectScene(cam.pos, dir)), 0.0, 1.0), 1.0);
}
