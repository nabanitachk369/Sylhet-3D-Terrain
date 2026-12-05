

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <vector>
#include <cmath>
#include <numeric>
#include <random>
#include <algorithm>

// Window settings
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Grid Terrain Settings
const int GRID_SIZE = 150;     // 150x150 grid
const float GRID_SPACING = 0.5f;

// Camera
glm::vec3 cameraPos   = glm::vec3(0.0f, 20.0f, 52.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, -0.32f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);

float yaw   = -90.0f;
float pitch = -20.0f;
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// Timing
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Interactive Toggles and Parameters
bool wireframe = false;
bool sylhetMode = false;
bool fogEnabled = true;
bool etherealMode = true;
unsigned int seed = 42;

float heightScale = 12.0f;
float frequency = 0.02f;
int octaves = 5;

// Global Buffers
GLuint terrainVAO, terrainVBO, terrainEBO;
GLuint waterVAO, waterVBO, waterEBO;
GLuint skyVAO, skyVBO;
GLuint fireflyVAO, fireflyVBO;
GLuint birdVAO, birdVBO;
int terrainIndexCount = 0;
int waterIndexCount = 0;
std::vector<float> terrainHeights;
const int BIRD_COUNT = 12;

// ----------------------------------------------------------------------------
// Custom Perlin Noise Implementation (No external noise library used)
// ----------------------------------------------------------------------------
class PerlinNoise {
private:
    std::vector<int> p;
    
    float fade(float t) {
        return t * t * t * (t * (t * 6 - 15) + 10);
    }
    
    float lerp(float t, float a, float b) {
        return a + t * (b - a);
    }
    
    float grad(int hash, float x, float y) {
        int h = hash & 7;
        float u = h < 4 ? x : y;
        float v = h < 4 ? y : x;
        return ((h & 1) ? -u : u) + ((h & 2) ? -2.0f * v : 2.0f * v);
    }

public:
    PerlinNoise(unsigned int seedVal = 0) {
        reseed(seedVal);
    }

    void reseed(unsigned int seedVal) {
        p.resize(256);
        std::iota(p.begin(), p.end(), 0);
        std::default_random_engine engine(seedVal);
        std::shuffle(p.begin(), p.end(), engine);
        const std::vector<int> permutation = p;
        p.insert(p.end(), permutation.begin(), permutation.end());
    }

    float noise(float x, float y) {
        int X = (int)floor(x) & 255;
        int Y = (int)floor(y) & 255;

        x -= floor(x);
        y -= floor(y);

        float u = fade(x);
        float v = fade(y);

        int A = p[X] + Y;
        int B = p[X + 1] + Y;

        return lerp(v, lerp(u, grad(p[A], x, y),
                               grad(p[B], x - 1, y)),
                       lerp(u, grad(p[A + 1], x, y - 1),
                               grad(p[B + 1], x - 1, y - 1)));
    }

    float octaveNoise(float x, float y, int octs, float persistence) {
        float total = 0.0f;
        float freq = 1.0f;
        float amp = 1.0f;
        float maxValue = 0.0f;
        for (int i = 0; i < octs; i++) {
            total += noise(x * freq, y * freq) * amp;
            maxValue += amp;
            amp *= persistence;
            freq *= 2.0f;
        }
        return total / maxValue;
    }

    float ridgedNoise(float x, float y, int octs, float persistence) {
        float total = 0.0f;
        float amplitude = 1.0f;
        float frequency = 1.0f;
        float maxValue = 0.0f;
        for (int i = 0; i < octs; ++i) {
            float ridge = 1.0f - std::abs(noise(x * frequency, y * frequency));
            ridge *= ridge;
            total += ridge * amplitude;
            maxValue += amplitude;
            amplitude *= persistence;
            frequency *= 2.0f;
        }
        return total / maxValue;
    }
};

PerlinNoise perlin(seed);

// ----------------------------------------------------------------------------
// Shader Source Codes (GLSL)
// ----------------------------------------------------------------------------
const char* terrainVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;
out float Height;
out vec2 TerrainUV;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    Height = aPos.y;
    TerrainUV = aPos.xz;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* terrainFragmentShader = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in float Height;
in vec2 TerrainUV;

uniform vec3 lightDir;
uniform vec3 lightColor;
uniform vec3 fogColor;
uniform vec3 viewPos;
uniform bool isSylhetMode;
uniform bool fogEnabled;
uniform bool ethereal;
uniform float time;
uniform float daylight;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
               mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0)), f.x), f.y);
}

void main() {
    vec3 norm = normalize(Normal);
    vec3 lDir = normalize(-lightDir);
    float diff = max(dot(norm, lDir), 0.0);
    float wrapLight = max((dot(norm, lDir) + 0.28) / 1.28, 0.0);
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 24.0);

    float broadDetail = valueNoise(TerrainUV * 0.11);
    float fineDetail = valueNoise(TerrainUV * 0.72);
    float height = Height + (broadDetail - 0.5) * 0.8;
    vec3 lowColor;
    vec3 meadowColor;
    vec3 rockColor;
    vec3 peakColor;
    if (isSylhetMode) {
        lowColor = vec3(0.44, 0.38, 0.20);
        meadowColor = vec3(0.08, 0.46, 0.13);
        rockColor = vec3(0.30, 0.27, 0.21);
        peakColor = vec3(0.52, 0.44, 0.30);
    } else {
        lowColor = vec3(0.72, 0.62, 0.40);
        meadowColor = vec3(0.24, 0.48, 0.20);
        rockColor = vec3(0.43, 0.38, 0.32);
        peakColor = vec3(0.88, 0.90, 0.88);
    }

    float grassBlend = smoothstep(isSylhetMode ? 0.1 : 0.2, isSylhetMode ? 0.9 : 1.35, height);
    float rockBlend = smoothstep(isSylhetMode ? 2.0 : 4.2, isSylhetMode ? 3.5 : 6.4, height);
    float peakBlend = smoothstep(isSylhetMode ? 4.0 : 8.0, isSylhetMode ? 5.0 : 10.0, height);
    vec3 baseColor = mix(lowColor, meadowColor, grassBlend);
    baseColor = mix(baseColor, rockColor, rockBlend);
    baseColor = mix(baseColor, peakColor, peakBlend);

    float slope = 1.0 - max(norm.y, 0.0);
    float exposedRock = smoothstep(0.30, 0.78, slope) * smoothstep(0.8, 3.2, height);
    baseColor = mix(baseColor, rockColor, exposedRock * 0.72);
    baseColor *= 0.88 + fineDetail * 0.24;

    if (isSylhetMode) {
        float contour = abs(sin(height * 3.8 + valueNoise(TerrainUV * 0.035) * 1.8));
        float teaStripe = smoothstep(0.86, 0.96, contour);
        float warmLeaf = smoothstep(0.52, 0.88, fineDetail);
        baseColor = mix(baseColor, baseColor * vec3(0.62, 1.12, 0.48),
                        teaStripe * grassBlend * 0.36);
        baseColor = mix(baseColor, vec3(0.34, 0.58, 0.18),
                        warmLeaf * grassBlend * 0.14);

        float shoreline = 1.0 - smoothstep(0.15, 0.95, abs(height - 0.8));
        baseColor = mix(baseColor, vec3(0.16, 0.38, 0.28),
                        shoreline * (ethereal ? 0.18 : 0.10));
    }

    float wetness = (1.0 - smoothstep(0.35, 2.2, abs(height - 0.8))) *
                    (1.0 - smoothstep(0.0, 0.55, slope));
    spec *= 1.0 + wetness * 0.42;

    vec3 ambient = vec3(0.34, 0.38, 0.35) * lightColor;
    vec3 diffuse = (0.26 + 0.74 * wrapLight) * lightColor;
    vec3 result = (ambient + diffuse) * baseColor + spec * 0.12 * lightColor;

    if (fogEnabled) {
        float distance = length(viewPos - FragPos);
        float fogFactor = smoothstep(65.0, 150.0, distance);
        result = mix(result, fogColor, fogFactor);
    }

    float luminance = dot(result, vec3(0.2126, 0.7152, 0.0722));
    result = mix(vec3(luminance), result, 1.22);
    result = (result * (2.51 * result + 0.03)) /
             (result * (2.43 * result + 0.59) + 0.14);
    result = pow(clamp(result, 0.0, 1.0), vec3(0.92));
    FragColor = vec4(result, 1.0);
}
)";

const char* waterVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;

out vec3 FragPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float time;

void main() {
    vec3 pos = aPos;
    pos.y += sin(pos.x * 0.32 + time * 1.2) * 0.16
           + cos(pos.z * 0.27 - time * 0.9) * 0.13
           + sin((pos.x + pos.z) * 0.18 + time * 0.65) * 0.09;
    
    FragPos = vec3(model * vec4(pos, 1.0));
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* waterFragmentShader = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;

uniform vec3 viewPos;
uniform bool isSylhetMode;
uniform bool ethereal;
uniform float time;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    float rippleA = sin(FragPos.x * 0.75 + FragPos.z * 0.45 + time * 1.25);
    float rippleB = sin(FragPos.x * 1.35 - FragPos.z * 0.62 - time * 0.82);
    float shimmer = smoothstep(0.46, 0.92, rippleA * 0.58 + rippleB * 0.42);
    vec3 deepWater = isSylhetMode ? vec3(0.018, 0.18, 0.19) : vec3(0.018, 0.20, 0.43);
    vec3 surfaceTint = isSylhetMode ? vec3(0.12, 0.48, 0.46) : vec3(0.12, 0.50, 0.72);
    vec3 waterColor = mix(deepWater, surfaceTint, 0.58);
    float flowPattern = rippleA * 0.55 + rippleB * 0.45;
    waterColor *= 0.92 + flowPattern * 0.08;
    float crest = smoothstep(0.72, 0.98, 0.5 + 0.5 * (rippleA + rippleB));
    waterColor += vec3(0.14, 0.24, 0.25) * crest * 0.28;
    waterColor += shimmer * vec3(0.20, 0.28, 0.30) * 0.22;

    if (isSylhetMode && ethereal) {
        vec2 lilyCell = floor(FragPos.xz * 0.38);
        vec2 lilyLocal = fract(FragPos.xz * 0.38) - 0.5;
        float lilySeed = hash21(lilyCell);
        float lily = 1.0 - smoothstep(0.10, 0.18, length(lilyLocal));
        lily *= step(0.965, lilySeed);
        vec3 lilyGreen = vec3(0.08, 0.38, 0.16);
        waterColor = mix(waterColor, lilyGreen, lily * 0.92);

        float flower = lily * step(0.994, hash21(lilyCell + 13.7));
        waterColor += vec3(1.0, 0.34, 0.58) * flower *
                      (0.7 + 0.3 * sin(time * 1.5 + lilySeed * 6.28));

    }

    float distance = length(viewPos - FragPos);
    float haze = smoothstep(90.0, 170.0, distance);
    FragColor = vec4(waterColor, mix(0.82, 0.58, haze));
}
)";

const char* skyVertexShader = R"(
#version 330 core
const vec2 vertices[3] = vec2[3](
    vec2(-1.0, -1.0),
    vec2( 3.0, -1.0),
    vec2(-1.0,  3.0)
);
out vec2 uv;
void main() {
    uv = vertices[gl_VertexID] * 0.5 + 0.5;
    gl_Position = vec4(vertices[gl_VertexID], 0.0, 1.0);
}
)";

const char* skyFragmentShader = R"(
#version 330 core
out vec4 FragColor;
in vec2 uv;
uniform float time;
uniform float daylight;
uniform bool ethereal;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float cloudNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
               mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0)), f.x), f.y);
}

void main() {
    vec3 nightTop = vec3(0.018, 0.026, 0.095);
    vec3 nightHorizon = vec3(0.11, 0.13, 0.24);
    vec3 dayTop = vec3(0.20, 0.48, 0.78);
    vec3 dayHorizon = vec3(0.78, 0.73, 0.62);
    vec3 top = mix(nightTop, dayTop, daylight);
    vec3 horizon = mix(nightHorizon, dayHorizon, daylight);
    vec3 color = mix(horizon, top, smoothstep(0.05, 0.95, uv.y));

    float sunset = pow(1.0 - abs(daylight - 0.38), 10.0);
    color += vec3(1.0, 0.25, 0.08) * sunset * (1.0 - uv.y) * 0.32;

    vec2 cloudUV = uv * vec2(5.0, 2.2) + vec2(time * 0.006, 0.0);
    float cloud = cloudNoise(cloudUV);
    cloud = smoothstep(0.56, 0.78, cloud + cloudNoise(cloudUV * 2.1) * 0.32);
    cloud *= smoothstep(0.12, 0.58, uv.y) * (1.0 - smoothstep(0.82, 1.0, uv.y));
    color = mix(color, vec3(0.96, 0.92, 0.82), cloud * 0.48);

    vec2 sunPos = vec2(0.72 + 0.08 * sin(time * 0.015), 0.69);
    float sunDisc = 1.0 - smoothstep(0.025, 0.038, length(uv - sunPos));
    float sunGlow = exp(-12.0 * length(uv - sunPos));
    float dayMode = step(0.5, daylight);
    float sunVisible = dayMode;
    vec3 sunColor = mix(vec3(1.0, 0.48, 0.18), vec3(1.0, 0.76, 0.34), daylight);
    color = mix(color, sunColor, sunDisc * sunVisible);
    color += vec3(1.0, 0.48, 0.18) * sunGlow * 0.16 * sunVisible;

    vec2 moonPos = vec2(0.26 - 0.06 * sin(time * 0.015), 0.76);
    float moonDistance = length(uv - moonPos);
    float moonDisc = 1.0 - smoothstep(0.025, 0.032, moonDistance);
    float moonGlow = exp(-18.0 * moonDistance);
    float moonVisible = 1.0 - dayMode;
    float moonShadow = 1.0 - smoothstep(0.024, 0.029, length(uv - moonPos - vec2(0.014, 0.0)));
    float crescent = moonDisc * (1.0 - moonShadow);
    color = mix(color, vec3(0.72, 0.79, 0.91), crescent * moonVisible);
    color += vec3(0.30, 0.42, 0.68) * moonGlow * 0.10 * moonVisible;

    if (ethereal) {
        float stars = step(0.994, hash21(floor(uv * 280.0)));
        stars *= (1.0 - daylight) * smoothstep(0.18, 0.85, uv.y);
        stars *= 0.7 + 0.3 * sin(time * 2.0 + hash21(floor(uv * 280.0)) * 6.28);
        color += vec3(0.72, 0.82, 1.0) * stars;

        vec2 ribbon = uv * vec2(8.0, 3.0) + vec2(time * 0.018, 0.0);
        float aurora = sin(ribbon.x + sin(ribbon.y * 3.0) * 1.4);
        aurora *= cloudNoise(ribbon * 0.7);
        aurora = smoothstep(0.72, 0.95, aurora) * (1.0 - daylight);
        aurora *= exp(-4.0 * abs(uv.y - 0.78));
        color += vec3(0.12, 0.90, 0.64) * aurora * 0.42;
    }

    float vignette = 1.0 - 0.16 * dot(uv - 0.5, uv - 0.5);
    FragColor = vec4(color * vignette, 1.0);
}
)";

const char* fireflyVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform bool ethereal;
out float glow;
void main() {
    vec3 pos = aPos;
    pos.x += sin(time * 0.35 + aPos.z * 0.9) * 0.8;
    pos.y += sin(time * 0.72 + aPos.x * 1.1) * 0.18;
    pos.z += cos(time * 0.28 + aPos.x * 0.7) * 0.7;
    gl_Position = projection * view * vec4(pos, 1.0);
    gl_PointSize = ethereal ? 6.0 : 3.0;
    glow = 0.55 + 0.45 * sin(time * 2.4 + aPos.x * 3.7);
}
)";

const char* fireflyFragmentShader = R"(
#version 330 core
out vec4 FragColor;
in float glow;
void main() {
    vec2 p = gl_PointCoord - 0.5;
    float d = length(p);
    if (d > 0.5) discard;
    float core = 1.0 - smoothstep(0.08, 0.24, d);
    float halo = 1.0 - smoothstep(0.0, 0.5, d);
    FragColor = vec4(0.72, 1.0, 0.34, (core + halo * 0.25) * glow);
}
)";

const char* birdVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)";

const char* birdFragmentShader = R"(
#version 330 core
out vec4 FragColor;
uniform float daylight;
void main() {
    vec3 birdColor = mix(vec3(0.48, 0.58, 0.72), vec3(0.14, 0.12, 0.10), daylight);
    FragColor = vec4(birdColor, 0.95);
}
)";

// ----------------------------------------------------------------------------
// Utility Functions
// ----------------------------------------------------------------------------
GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cout << "ERROR::SHADER::COMPILATION_FAILED\n" << infoLog << std::endl;
    }
    return shader;
}

GLuint createShaderProgram(const char* vertSrc, const char* fragSrc) {
    GLuint vert = compileShader(GL_VERTEX_SHADER, vertSrc);
    GLuint frag = compileShader(GL_FRAGMENT_SHADER, fragSrc);
    GLuint program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);
    glDeleteShader(vert);
    glDeleteShader(frag);
    return program;
}

// ----------------------------------------------------------------------------
// Mesh Generation Logic
// ----------------------------------------------------------------------------
void generateTerrainMesh() {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    terrainHeights.resize(GRID_SIZE * GRID_SIZE);

    float halfSize = (GRID_SIZE * GRID_SPACING) / 2.0f;

    // Generate Vertices (Positions & Height)
    for (int z = 0; z < GRID_SIZE; ++z) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            float worldX = x * GRID_SPACING - halfSize;
            float worldZ = z * GRID_SPACING - halfSize;

            float nx = x * frequency;
            float nz = z * frequency;
            float warpX = perlin.noise(nx * 0.42f + 19.1f, nz * 0.42f + 7.7f) * 1.15f;
            float warpZ = perlin.noise(nx * 0.42f + 3.4f, nz * 0.42f + 27.2f) * 1.15f;
            float continental = perlin.octaveNoise(
                nx * 0.55f + warpX, nz * 0.55f + warpZ, 4, 0.55f);
            float mountainMass = glm::smoothstep(-0.16f, 0.30f, continental);
            float worldY;

            if (sylhetMode) {
                float rollingHills = perlin.octaveNoise(
                    nx * 0.78f + warpX * 0.7f, nz * 0.78f + warpZ * 0.7f, 5, 0.52f);
                float broadHills = glm::smoothstep(-0.48f, 0.42f, rollingHills);
                float fineRelief = perlin.octaveNoise(nx * 3.2f, nz * 3.2f, 3, 0.48f);
                worldY = (broadHills * 0.82f + fineRelief * 0.10f) * heightScale * 0.45f;
            } else {
                float ridges = perlin.ridgedNoise(
                    nx * 0.92f + warpX, nz * 0.92f + warpZ, octaves, 0.52f);
                float fineRelief = perlin.octaveNoise(nx * 3.0f, nz * 3.0f, 4, 0.48f);
                worldY = mountainMass * (0.30f + 0.78f * std::pow(ridges, 1.25f)) * heightScale
                       + fineRelief * 0.30f * mountainMass;
            }
            terrainHeights[z * GRID_SIZE + x] = worldY;

            // Pos
            vertices.push_back(worldX);
            vertices.push_back(worldY);
            vertices.push_back(worldZ);

            // Normals are accumulated from adjacent faces below.
            vertices.push_back(0.0f);
            vertices.push_back(0.0f);
            vertices.push_back(0.0f);
        }
    }

    // Generate Indices
    for (int z = 0; z < GRID_SIZE - 1; ++z) {
        for (int x = 0; x < GRID_SIZE - 1; ++x) {
            int topLeft = z * GRID_SIZE + x;
            int topRight = topLeft + 1;
            int bottomLeft = (z + 1) * GRID_SIZE + x;
            int bottomRight = bottomLeft + 1;

            indices.push_back(topLeft);
            indices.push_back(bottomLeft);
            indices.push_back(topRight);

            indices.push_back(topRight);
            indices.push_back(bottomLeft);
            indices.push_back(bottomRight);
        }
    }

    // Smooth Vertex Normals Calculation
    for (size_t i = 0; i < indices.size(); i += 3) {
        unsigned int i0 = indices[i];
        unsigned int i1 = indices[i + 1];
        unsigned int i2 = indices[i + 2];

        glm::vec3 v0(vertices[i0 * 6], vertices[i0 * 6 + 1], vertices[i0 * 6 + 2]);
        glm::vec3 v1(vertices[i1 * 6], vertices[i1 * 6 + 1], vertices[i1 * 6 + 2]);
        glm::vec3 v2(vertices[i2 * 6], vertices[i2 * 6 + 1], vertices[i2 * 6 + 2]);

        glm::vec3 normal = glm::normalize(glm::cross(v1 - v0, v2 - v0));

        for (int idx : {i0, i1, i2}) {
            vertices[idx * 6 + 3] += normal.x;
            vertices[idx * 6 + 4] += normal.y;
            vertices[idx * 6 + 5] += normal.z;
        }
    }

    // Normalize
    for (int i = 0; i < GRID_SIZE * GRID_SIZE; ++i) {
        glm::vec3 norm(vertices[i * 6 + 3], vertices[i * 6 + 4], vertices[i * 6 + 5]);
        norm = glm::normalize(norm);
        vertices[i * 6 + 3] = norm.x;
        vertices[i * 6 + 4] = norm.y;
        vertices[i * 6 + 5] = norm.z;
    }

    terrainIndexCount = indices.size();

    // Bind Buffers
    if (terrainVAO == 0) {
        glGenVertexArrays(1, &terrainVAO);
        glGenBuffers(1, &terrainVBO);
        glGenBuffers(1, &terrainEBO);
    }

    glBindVertexArray(terrainVAO);

    glBindBuffer(GL_ARRAY_BUFFER, terrainVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrainEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Normal attribute
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

void generateWaterMesh() {
    float halfSize = (GRID_SIZE * GRID_SPACING) / 2.0f;
    float waterHeight = sylhetMode ? 1.2f : 0.8f;
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    vertices.reserve(GRID_SIZE * GRID_SIZE * 3);

    for (int z = 0; z < GRID_SIZE; ++z) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            vertices.push_back(x * GRID_SPACING - halfSize);
            vertices.push_back(0.0f);
            vertices.push_back(z * GRID_SPACING - halfSize);
        }
    }

    for (int z = 0; z < GRID_SIZE - 1; ++z) {
        for (int x = 0; x < GRID_SIZE - 1; ++x) {
            unsigned int topLeft = z * GRID_SIZE + x;
            unsigned int topRight = topLeft + 1;
            unsigned int bottomLeft = topLeft + GRID_SIZE;
            unsigned int bottomRight = bottomLeft + 1;
            if (terrainHeights[topLeft] < waterHeight - 0.25f
                && terrainHeights[topRight] < waterHeight - 0.25f
                && terrainHeights[bottomLeft] < waterHeight - 0.25f
                && terrainHeights[bottomRight] < waterHeight - 0.25f) {
                indices.insert(indices.end(), {
                    topLeft, bottomLeft, topRight,
                    topRight, bottomLeft, bottomRight
                });
            }
        }
    }

    waterIndexCount = static_cast<int>(indices.size());

    if (waterVAO == 0) {
        glGenVertexArrays(1, &waterVAO);
        glGenBuffers(1, &waterVBO);
        glGenBuffers(1, &waterEBO);
    }

    glBindVertexArray(waterVAO);

    glBindBuffer(GL_ARRAY_BUFFER, waterVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, waterEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
}

void generateAtmosphereBuffers() {
    if (skyVAO == 0) {
        glGenVertexArrays(1, &skyVAO);
        glGenBuffers(1, &skyVBO);
    }
    glBindVertexArray(skyVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyVBO);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_STATIC_DRAW);

    std::vector<float> fireflies;
    unsigned int fireflySeed = seed * 0x9e3779b9u;
    for (int i = 0; i < 180; ++i) {
        fireflySeed = fireflySeed * 1664525u + 1013904223u;
        float x = (static_cast<float>(fireflySeed & 0xFFFF) / 65535.0f - 0.5f) * 74.0f;
        fireflySeed = fireflySeed * 1664525u + 1013904223u;
        float z = (static_cast<float>(fireflySeed & 0xFFFF) / 65535.0f - 0.5f) * 74.0f;
        fireflySeed = fireflySeed * 1664525u + 1013904223u;
        float y = 1.8f + static_cast<float>(fireflySeed & 0xFFFF) / 65535.0f * 8.0f;
        fireflies.push_back(x);
        fireflies.push_back(y);
        fireflies.push_back(z);
    }

    if (fireflyVAO == 0) {
        glGenVertexArrays(1, &fireflyVAO);
        glGenBuffers(1, &fireflyVBO);
    }
    glBindVertexArray(fireflyVAO);
    glBindBuffer(GL_ARRAY_BUFFER, fireflyVBO);
    glBufferData(GL_ARRAY_BUFFER, fireflies.size() * sizeof(float),
                 fireflies.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    if (birdVAO == 0) {
        glGenVertexArrays(1, &birdVAO);
        glGenBuffers(1, &birdVBO);
    }
    glBindVertexArray(birdVAO);
    glBindBuffer(GL_ARRAY_BUFFER, birdVBO);
    glBufferData(GL_ARRAY_BUFFER, BIRD_COUNT * 12 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

void updateBirds(float time) {
    std::vector<float> vertices;
    vertices.reserve(BIRD_COUNT * 12);
    for (int i = 0; i < BIRD_COUNT; ++i) {
        float phase = i * 0.73f;
        float speed = 2.6f + (i % 3) * 0.35f;
        float travel = std::fmod(time * speed + i * 7.0f, 64.0f);
        float centerX = travel - 32.0f;
        float centerY = 22.0f + (i % 4) * 0.35f + std::sin(time * 0.7f + phase) * 0.25f;
        float centerZ = -25.0f - (i % 4) * 6.0f;
        float flap = std::sin(time * 8.0f + phase) * 0.42f;
        float span = 0.75f + (i % 3) * 0.08f;

        vertices.insert(vertices.end(), {
            centerX, centerY, centerZ,
            centerX - span, centerY + flap, centerZ,
            centerX, centerY, centerZ,
            centerX + span, centerY + flap, centerZ
        });
    }

    glBindBuffer(GL_ARRAY_BUFFER, birdVBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float),
                 vertices.data(), GL_DYNAMIC_DRAW);
}

// ----------------------------------------------------------------------------
// Input Callbacks
// ----------------------------------------------------------------------------
void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float cameraSpeed = 15.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cameraPos += cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cameraPos -= cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cameraPos -= glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cameraPos += glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
}

void glfwErrorCallback(int errorCode, const char* description) {
    std::cerr << "GLFW error " << errorCode << ": " << description << std::endl;
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_M) {
            wireframe = !wireframe;
            glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
        }
        if (key == GLFW_KEY_T) {
            sylhetMode = !sylhetMode;
            std::cout << "Mode Switched: " << (sylhetMode ? "Sylhet Mode (Low Green Tilas & Haors)" : "Standard Mode") << std::endl;
            generateTerrainMesh();
            generateWaterMesh();
        }
        if (key == GLFW_KEY_R) {
            seed++;
            perlin.reseed(seed);
            generateTerrainMesh();
            generateWaterMesh();
            std::cout << "Regenerated Terrain with Seed: " << seed << std::endl;
        }
        if (key == GLFW_KEY_F) {
            fogEnabled = !fogEnabled;
            std::cout << "Fog: " << (fogEnabled ? "ON" : "OFF") << std::endl;
        }
        if (key == GLFW_KEY_J) {
            etherealMode = !etherealMode;
            std::cout << "Ethereal Haor: " << (etherealMode ? "ON" : "OFF") << std::endl;
        }
    }
}

void mouseCallback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; 
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

// ----------------------------------------------------------------------------
// Main Function
// ----------------------------------------------------------------------------
int main() {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Beyond the Haor - Living Sylhet Terrain", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Build Shaders
    GLuint terrainShader = createShaderProgram(terrainVertexShader, terrainFragmentShader);
    GLuint waterShader   = createShaderProgram(waterVertexShader, waterFragmentShader);
    GLuint skyShader     = createShaderProgram(skyVertexShader, skyFragmentShader);
    GLuint fireflyShader = createShaderProgram(fireflyVertexShader, fireflyFragmentShader);
    GLuint birdShader    = createShaderProgram(birdVertexShader, birdFragmentShader);

    // Generate Meshes
    generateTerrainMesh();
    generateWaterMesh();
    generateAtmosphereBuffers();

    std::cout << "========================================================\n";
    std::cout << " INTERACTIVE PROCEDURAL TERRAIN GENERATOR (C++ / OpenGL)\n";
    std::cout << " Submitted by: Arpita Das Trisha & Nabanita Chakrabarty\n";
    std::cout << "========================================================\n";
    std::cout << " Controls:\n";
    std::cout << "  W, A, S, D : Move Camera\n";
    std::cout << "  Mouse      : Look Around\n";
    std::cout << "  M          : Toggle Wireframe / Solid Mode\n";
    std::cout << "  T          : Toggle Sylhet Mode (Tilas + Haors)\n";
    std::cout << "  R          : Regenerate Terrain (New Random Seed)\n";
    std::cout << "  F          : Toggle Depth Fog\n";
    std::cout << "  J          : Toggle Ethereal Haor / Fireflies\n";
    std::cout << "  ESC        : Exit Application\n";
    std::cout << "========================================================\n";

    // Main Render Loop
    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);

        // Dynamic Sun Orbiting Movement (Day-Night Cycle Simulation)
        float sunAngle = currentFrame * 0.2f;
        float sunHeight = sin(sunAngle + 0.7f);
        glm::vec3 lightDir = glm::normalize(glm::vec3(cos(sunAngle), -sunHeight, sin(sunAngle)));
        float daylight = 0.5f + 0.5f * sunHeight;
        float sunsetGlow = 1.0f - std::abs(daylight - 0.38f);
        sunsetGlow = glm::smoothstep(0.28f, 0.88f, sunsetGlow);
        glm::vec3 skyColor = glm::mix(glm::vec3(0.035f, 0.055f, 0.11f),
                                      glm::vec3(0.62f, 0.76f, 0.88f), daylight);
        skyColor = glm::mix(skyColor, glm::vec3(0.92f, 0.43f, 0.24f), sunsetGlow * 0.24f);
        glClearColor(skyColor.r, skyColor.g, skyColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Matrices
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 300.0f);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glm::mat4 model = glm::mat4(1.0f);

        glDisable(GL_DEPTH_TEST);
        glUseProgram(skyShader);
        glUniform1f(glGetUniformLocation(skyShader, "time"), currentFrame);
        glUniform1f(glGetUniformLocation(skyShader, "daylight"), daylight);
        glUniform1i(glGetUniformLocation(skyShader, "ethereal"), etherealMode);
        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);

        // --- Render Terrain ---
        glUseProgram(terrainShader);
        glUniformMatrix4fv(glGetUniformLocation(terrainShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(terrainShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(terrainShader, "model"), 1, GL_FALSE, glm::value_ptr(model));
        
        glUniform3fv(glGetUniformLocation(terrainShader, "lightDir"), 1, glm::value_ptr(lightDir));
        glm::vec3 lightColor = glm::mix(glm::vec3(0.32f, 0.40f, 0.66f),
                                        glm::vec3(1.0f, 0.91f, 0.78f), daylight);
        glUniform3fv(glGetUniformLocation(terrainShader, "lightColor"), 1, glm::value_ptr(lightColor));
        glUniform3fv(glGetUniformLocation(terrainShader, "fogColor"), 1, glm::value_ptr(skyColor));
        glUniform3fv(glGetUniformLocation(terrainShader, "viewPos"), 1, glm::value_ptr(cameraPos));
        glUniform1i(glGetUniformLocation(terrainShader, "isSylhetMode"), sylhetMode);
        glUniform1i(glGetUniformLocation(terrainShader, "fogEnabled"), fogEnabled);
        glUniform1i(glGetUniformLocation(terrainShader, "ethereal"), etherealMode);
        glUniform1f(glGetUniformLocation(terrainShader, "time"), currentFrame);
        glUniform1f(glGetUniformLocation(terrainShader, "daylight"), daylight);

        glBindVertexArray(terrainVAO);
        glDrawElements(GL_TRIANGLES, terrainIndexCount, GL_UNSIGNED_INT, 0);

        // --- Render Water Plane ---
        glUseProgram(waterShader);
        glUniformMatrix4fv(glGetUniformLocation(waterShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(waterShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        
        float waterHeight = sylhetMode ? 1.2f : 0.8f;
        glm::mat4 waterModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, waterHeight, 0.0f));
        glUniformMatrix4fv(glGetUniformLocation(waterShader, "model"), 1, GL_FALSE, glm::value_ptr(waterModel));
        
        glUniform1f(glGetUniformLocation(waterShader, "time"), currentFrame);
        glUniform3fv(glGetUniformLocation(waterShader, "viewPos"), 1, glm::value_ptr(cameraPos));
        glUniform1i(glGetUniformLocation(waterShader, "isSylhetMode"), sylhetMode);
        glUniform1i(glGetUniformLocation(waterShader, "ethereal"), etherealMode);

        glDepthMask(GL_FALSE);
        glBindVertexArray(waterVAO);
        glDrawElements(GL_TRIANGLES, waterIndexCount, GL_UNSIGNED_INT, 0);
        glDepthMask(GL_TRUE);

        updateBirds(currentFrame);
        glUseProgram(birdShader);
        glUniformMatrix4fv(glGetUniformLocation(birdShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(birdShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform1f(glGetUniformLocation(birdShader, "daylight"), daylight);
        glBindVertexArray(birdVAO);
        glLineWidth(2.0f);
        glDrawArrays(GL_LINES, 0, BIRD_COUNT * 4);
        glLineWidth(1.0f);

        if (etherealMode) {
            glUseProgram(fireflyShader);
            glUniformMatrix4fv(glGetUniformLocation(fireflyShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
            glUniformMatrix4fv(glGetUniformLocation(fireflyShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniform1f(glGetUniformLocation(fireflyShader, "time"), currentFrame);
            glUniform1i(glGetUniformLocation(fireflyShader, "ethereal"), 1);
            glEnable(GL_PROGRAM_POINT_SIZE);
            glDepthMask(GL_FALSE);
            glBindVertexArray(fireflyVAO);
            glDrawArrays(GL_POINTS, 0, 180);
            glDepthMask(GL_TRUE);
            glDisable(GL_PROGRAM_POINT_SIZE);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    glDeleteVertexArrays(1, &terrainVAO);
    glDeleteBuffers(1, &terrainVBO);
    glDeleteBuffers(1, &terrainEBO);
    glDeleteVertexArrays(1, &waterVAO);
    glDeleteBuffers(1, &waterVBO);
    glDeleteBuffers(1, &waterEBO);
    glDeleteVertexArrays(1, &skyVAO);
    glDeleteBuffers(1, &skyVBO);
    glDeleteVertexArrays(1, &fireflyVAO);
    glDeleteBuffers(1, &fireflyVBO);
    glDeleteVertexArrays(1, &birdVAO);
    glDeleteBuffers(1, &birdVBO);

    glfwTerminate();
    return 0;
}

