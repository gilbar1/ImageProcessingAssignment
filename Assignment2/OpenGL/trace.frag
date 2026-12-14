#version 330 core
out vec4 fragColor;
uniform vec4 eye, up, forward;
uniform vec3 ambient;
uniform vec2 resolution;
uniform bool referenceGrid, referenceTiles;
uniform int objectCount, lightCount;
uniform vec4 geometry[64], material[64];
uniform int kind[64];
uniform vec4 direction[16], spot[16];
uniform vec3 intensity[16];
const float EPS = 0.0001;
const float FAR = 1e30;

float intersection(int i, vec3 origin, vec3 ray, bool exitOnly) {
    vec4 shape = geometry[i];
    if (shape.w <= 0.0) {
        float denom = dot(shape.xyz, ray);
        if (abs(denom) < 1e-7) return FAR;
        float t = -(dot(shape.xyz, origin) + shape.w) / denom;
        return t > EPS ? t : FAR;
    }
    vec3 offset = origin - shape.xyz;
    float b = dot(offset, ray);
    vec3 perpendicular = offset - b * ray;
    float disc = shape.w * shape.w - dot(perpendicular, perpendicular);
    if (disc < 0.0) return FAR;
    float root = sqrt(disc);
    if (!exitOnly && -b - root > EPS) return -b - root;
    return -b + root > EPS ? -b + root : FAR;
}

int closest(vec3 origin, vec3 ray, inout float limit) {
    int hit = -1;
    for (int i = 0; i < objectCount; ++i) {
        float t = intersection(i, origin, ray, false);
        if (t < limit) {
            hit = i;
            limit = t;
        }
    }
    return hit;
}

vec3 shade(int hit, vec3 p, vec3 normal, vec3 ray) {
    vec4 color = material[hit];
    vec2 cell = floor(p.xy * 2.0);
    bool dark = geometry[hit].w <= 0.0 && mod(cell.x + cell.y, 2.0) > 0.5;
    vec3 diffuse = dark ? 0.5 * color.rgb : color.rgb;
    vec3 result = ambient * (referenceTiles ? diffuse : color.rgb);
    vec3 n = faceforward(normal, ray, normal);
    for (int i = 0; i < lightCount; ++i) {
        vec3 light = -normalize(direction[i].xyz);
        float limit = FAR;
        if (direction[i].w == 1.0) {
            vec3 delta = spot[i].xyz - p;
            limit = length(delta) - EPS;
            if (limit <= 0.0) continue;
            vec3 toward = normalize(delta);
            if (dot(toward, light) < spot[i].w) continue;
            light = toward;
        }
        float cosine = dot(light, n);
        if (cosine <= 0.0 || closest(p + EPS * light, light, limit) >= 0) continue;
        float specular = pow(max(0.0, dot(reflect(-light, n), -ray)), color.w);
        result += intensity[i] * (cosine * diffuse + vec3(0.7 * specular));
    }
    return result;
}

vec3 trace(vec3 origin, vec3 ray) {
    for (int depth = 0; depth <= 5; ++depth) {
        float t = FAR;
        int hit = closest(origin, ray, t);
        if (hit < 0) break;
        origin += t * ray;
        vec4 shape = geometry[hit];
        vec3 n = normalize(shape.w > 0.0 ? origin - shape.xyz : shape.xyz);
        if (kind[hit] == 0) return shade(hit, origin, n, ray);
        if (depth == 5) break;
        if (kind[hit] == 1) {
            ray = reflect(ray, n);
        } else {
            if (dot(ray, n) < 0.0) {
                ray = refract(ray, n, 1.0 / 1.5);
                float exitT = intersection(hit, origin, ray, true);
                if (exitT == FAR) break;
                origin += exitT * ray;
                n = normalize(origin - shape.xyz);
            }
            vec3 outgoing = refract(ray, -n, 1.5);
            ray = dot(outgoing, outgoing) == 0.0 ? reflect(ray, n) : outgoing;
        }
        ray = normalize(ray);
        origin += EPS * ray;
    }
    return vec3(0.0);
}

void main() {
    vec3 f = normalize(forward.xyz);
    vec3 right = normalize(cross(f, up.xyz));
    vec2 pixel = gl_FragCoord.xy;
    // Empirical reference-image alignment in bottom-left framebuffer coordinates.
    if (referenceGrid) pixel -= vec2(0.5, 1.5);
    vec2 uv = (pixel / resolution - 0.5) * vec2(forward.w, up.w);
    vec3 ray = normalize(f * eye.w + right * uv.x + cross(right, f) * uv.y);
    fragColor = vec4(trace(eye.xyz, ray), 1.0);
}