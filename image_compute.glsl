#version 430
// Deliberately one invocation, for readable sequential loops and stable output.
layout(local_size_x = 1) in;
// Same four buffers for every filter. For grayscale, input contains RGBA.
// RGBA for mode 0, one grayscale value per pixel for the other modes.
layout(std430, binding = 0) readonly buffer Input { uint pixels[]; };
layout(std430, binding = 1) buffer Scratch { vec4 work[]; };
layout(std430, binding = 2) buffer Output { uint result[]; };
layout(std430, binding = 3) buffer Queue { uint pending[]; };
uniform int width;
uniform int height;
// mode: 0 = grayscale, 1 = halftone, 2 = Floyd-Steinberg, 3 = Canny.
uniform int mode;
// Convert a 2D pixel coordinate to its row-major array index.
int pos(int x, int y) { return y * width + x; }
bool inside(int x, int y) { return x >= 0 && x < width && y >= 0 && y < height; }
float blur(int x, int y) { return work[pos(x,y)].x; }

// Input is RGBA: four uint values per source pixel. Alpha is ignored.
// Integer division matches floor((R+G+B)/3) in the previous fragment shader.
void grayscale() {
    for (int p = 0; p < width * height; ++p) {
        int firstChannel = 4 * p;
        result[p] = (pixels[firstChannel] + pixels[firstChannel+1] + pixels[firstChannel+2]) / 3u;
    }
}

// Input is grayscale. One source pixel becomes a 2x2 binary output cell.
void halftone() {
    const int ranks[4] = int[4](0, 2, 3, 1);
    int outputWidth = width * 2;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int whites = int(floor(float(pixels[pos(x,y)]) * 4.0 / 255.0 + 0.5));
            for (int dy = 0; dy < 2; ++dy) {
                for (int dx = 0; dx < 2; ++dx) {
                    int target = (2*y + dy) * outputWidth + (2*x + dx);
                    result[target] = ranks[2*dy + dx] < whites ? 255u : 0u;
                }
            }
        }
    }
}

// Keep the serpentine scan and boundary rule of the submitted implementation.
void floyd() {
    for (int i = 0; i < width * height; ++i) work[i].x = float(pixels[i]);
    const ivec2 offsets[4] = ivec2[4](ivec2(1,0), ivec2(-1,1), ivec2(0,1), ivec2(1,1));
    const float weights[4] = float[4](7,3,5,1);
    const uint maxLevel = 15u;
    const uint levelStep = 255u / maxLevel;
    for (int y = 0; y < height; ++y) for (int column = 0; column < width; ++column) {
        // Mirror both the scan and the diffusion kernel on odd rows.
        int direction = (y % 2 == 0) ? 1 : -1;
        int x = direction == 1 ? column : width - 1 - column;
        int p = pos(x,y);
        float value = work[p].x;
        uint level = uint(clamp(floor(value / float(levelStep) + 0.5), 0.0, float(maxLevel)));
        result[p] = level;
        // Positive error means the output was too dark; brighten future pixels.
        float error = value - float(level * levelStep);
        int count = 0;
        for (int k = 0; k < 4; ++k)
            if (inside(x+direction*offsets[k].x, y+offsets[k].y)) ++count;
        for (int k = 0; k < 4; ++k) {
            ivec2 q = ivec2(x + direction * offsets[k].x, y + offsets[k].y);
            if (inside(q.x,q.y)) {
                // Missing neighbours: divide equally, as required by the assignment.
                precise float share = error * (count == 4 ? weights[k]/16.0 : 1.0/float(count));
                precise float updated = work[pos(q.x,q.y)].x + share;
                work[pos(q.x,q.y)].x = updated;
            }
        }
    }
}

void gaussianBlur() {
    // Separable Gaussian: [1,2,1] horizontally, then vertically.
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        int sum = 2 * int(pixels[pos(x,y)]);
        if (x > 0) sum += int(pixels[pos(x-1,y)]);
        if (x+1 < width) sum += int(pixels[pos(x+1,y)]);
        work[pos(x,y)] = vec4(0, 0, 0, float(sum));
    }
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        float sum = 2.0 * work[pos(x,y)].w;
        if (y > 0) sum += work[pos(x,y-1)].w;
        if (y+1 < height) sum += work[pos(x,y+1)].w;
        // Normalize by the weights actually present. A constant border stays constant.
        int horizontalWeight = 2 + int(x > 0) + int(x+1 < width);
        int verticalWeight = 2 + int(y > 0) + int(y+1 < height);
        work[pos(x,y)].x = sum / float(horizontalWeight * verticalWeight);
    }
}

// Sobel approximates the horizontal and vertical brightness derivatives.
// work.x = blurred intensity, work.y = magnitude, work.z = angle in degrees.
void gradients() {
    for (int i = 0; i < width * height; ++i) work[i].w = 0.0;
    for (int y = 1; y < height-1; ++y) for (int x = 1; x < width-1; ++x) {
        float gx = -blur(x-1,y-1) + blur(x+1,y-1)
                   -2*blur(x-1,y) + 2*blur(x+1,y)
                   -blur(x-1,y+1) + blur(x+1,y+1);
        float gy = -blur(x-1,y-1) - 2*blur(x,y-1) - blur(x+1,y-1)
                   +blur(x-1,y+1) + 2*blur(x,y+1) + blur(x+1,y+1);
        // Opposite gradient directions share a comparison axis, so angles wrap at 180.
        float magnitude = length(vec2(gx,gy));
        float angle = gx == 0.0 ? 90.0 : mod(degrees(atan(gy,gx))+180.0,180.0);
        work[pos(x,y)].yz = vec2(magnitude, angle);
    }
}

// Retain local maxima along the gradient. Two border pixels stay zero.
// work.w is reused for the thinned magnitudes after the blur sums are consumed.
float suppressNonMaxima() {
    float peak = 0;
    for (int y = 2; y < height-2; ++y) for (int x = 2; x < width-2; ++x) {
        int p = pos(x,y);
        float a = work[p].z, current = work[p].y;
        ivec2 d;
        if (a < 22.5 || a >= 157.5) d = ivec2(1,0);
        else if (a < 67.5) d = ivec2(1,1);
        else if (a < 112.5) d = ivec2(0,1);
        else d = ivec2(1,-1);
        if (current >= work[pos(x+d.x,y+d.y)].y && current >= work[pos(x-d.x,y-d.y)].y) {
            work[p].w = current;
            peak = max(peak,current);
        }
    }
    return peak;
}

// State 0 = rejected, 1 = strong, 2 = weak. Only strong pixels enter the queue.
uint doubleThreshold(float peak) {
    uint tail = 0;
    for (int i = 0; i < width * height; ++i) {
        float strength = work[i].w;
        result[i] = 0u;
        if (strength > 0.0 && strength >= peak * 0.18) {
            result[i] = 1u;
            pending[tail++] = uint(i);
        } else if (strength > 0.0 && strength >= peak * 0.08) {
            result[i] = 2u;
        }
    }
    return tail;
}

// Breadth-first search through all 8 neighbours, starting at strong pixels.
// Mark a weak neighbour strong BEFORE queuing it: each pixel is queued once.
void hysteresis(uint tail) {
    for (uint head = 0; head < tail; ++head) {
        int p = int(pending[head]);
        int x = p % width, y = p / width;
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
            if (inside(x+dx,y+dy)) {
                int q = pos(x+dx,y+dy);
                if (result[q] == 2u) {
                    result[q] = 1u;
                    pending[tail++] = uint(q);
                }
            }
        }
    }
    for (int i = 0; i < width * height; ++i) if (result[i] == 2u) result[i] = 0u;
}

// Five named stages, executed in order by the same GPU invocation.
void canny() {
    gaussianBlur();
    gradients();
    float peak = suppressNonMaxima();
    uint tail = doubleThreshold(peak);
    hysteresis(tail);
}

void main() {
    if (mode == 0) grayscale();
    else if (mode == 1) halftone();
    else if (mode == 2) floyd();
    else canny();
}
