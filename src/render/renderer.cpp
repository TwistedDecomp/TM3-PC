#include "render/renderer.hpp"
#include "render/hud.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <epoxy/gl.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>

namespace tm3 {
namespace {
const char* vertexShader = R"glsl(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec2 localUV;
layout(location=2) in vec3 shade;
layout(location=3) in uint material;
uniform mat4 transform;
uniform mat4 groundToCar;
uniform float carLight;
uniform bool ground;
out vec3 shadowPosition;
out vec2 uv;
out vec3 color;
flat out uint key;
void main() {
    gl_Position=transform*vec4(position,1);
    uv=localUV;
    color=shade*carLight;
    shadowPosition=ground ? (groundToCar*vec4(position,1)).xyz : vec3(3);
    key=material;
}
)glsl";

// Keep the original 1024x512 VRAM words on the GPU. A page selects
// packed indices or direct color, and a CLUT selects the palette row.
const char* fragmentShader = R"glsl(#version 330 core
uniform usampler2D vram;
in vec2 uv;
in vec3 color;
in vec3 shadowPosition;
flat in uint key;
out vec4 pixel;
uint word(int x,int y) {
    return texelFetch(vram,ivec2(x&1023,y&511),0).r;
}
void main() {
    if(key==0xffffffffu) {
        pixel=vec4(color,1);
        return;
    }
    int page=int(key&65535u), clut=int(key>>16u);
    int depth=min(2,(page>>7)&3);
    int u=int(uv.x+0.5)&255, v=int(uv.y+0.5)&255;
    int scale=2-depth;
    uint texel=word(64*(page&15)+(u>>scale),16*(page&16)+v);
    if(depth<2) {
        int bits=4<<depth;
        int shift=(u*bits)&15;
        int index=(int(texel)>>shift)&((1<<bits)-1);
        texel=word(16*(clut&63)+index,clut>>6);
    }
    if(texel==0u) discard;
    vec3 rgb=vec3(texel&31u,(texel>>5u)&31u,(texel>>10u)&31u);
    vec3 dist=abs(shadowPosition);
    float shadow=1.0-smoothstep(0.72,1.12,max(max(dist.x,dist.z),dist.y));
    pixel=vec4((1.0-0.52*shadow)*color*rgb/31.0,1);
}
)glsl";

GLuint compile(GLenum type, const char* source) {
    auto id = glCreateShader(type);
    glShaderSource(id, 1, &source, nullptr);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048]{};
        glGetShaderInfoLog(id, sizeof(log), nullptr, log);
        glDeleteShader(id);
        throw std::runtime_error(log);
    }
    return id;
}
void configureMesh(GLuint& vao, GLuint& vbo) {
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (int i = 0; i < 4; i++)
        glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(Vertex), (void*)offsetof(Vertex, texture));
}
} // namespace

Renderer::Renderer() {
    SDL_Log("OpenGL %s on %s", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    program = glCreateProgram();
    for (auto shader :
         {compile(GL_VERTEX_SHADER, vertexShader), compile(GL_FRAGMENT_SHADER, fragmentShader)}) {
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        throw std::runtime_error(log);
    }
    glUseProgram(program);
    transform = glGetUniformLocation(program, "transform");
    groundMatrix = glGetUniformLocation(program, "groundToCar");
    ground = glGetUniformLocation(program, "ground");
    light = glGetUniformLocation(program, "carLight");
    configureMesh(hudVao, hudVbo);
    configureMesh(vao, vbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

Renderer::~Renderer() {
    glDeleteBuffers(1, &hudVbo);
    glDeleteVertexArrays(1, &hudVao);
    glDeleteTextures(1, &texture);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
}

void Renderer::upload(const Scene& scene) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, 1024, 512, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT,
                 scene.vram.data());
    glBufferData(
        GL_ARRAY_BUFFER,
        (scene.sky.size() + scene.terrain.size() + scene.car.size() + scene.pickupModels.size()) *
            sizeof(Vertex),
        nullptr, GL_STATIC_DRAW);
    size_t offset = 0;
    for (auto mesh : {&scene.sky, &scene.terrain, &scene.car, &scene.pickupModels}) {
        size_t n = mesh->size() * sizeof(Vertex);
        if (n)
            glBufferSubData(GL_ARRAY_BUFFER, offset, n, mesh->data());
        offset += n;
    }
}

void Renderer::draw(const Scene& s, const Driver& driver, const Camera& camera, const Pickups& pickups,
                    int width, int height) {
    glViewport(0, 0, width, height);
    auto clear = s.horizon / 255.f;
    glClearColor(clear.r, clear.g, clear.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    auto projection = glm::perspective(glm::radians(58.f), float(width) / height, 8.f, 70000.f);
    const vec3 vertical(0, 1, 0);
    auto f = driver.forward();
    auto right = glm::normalize(glm::cross(f, driver.up));
    auto heading = glm::cross(driver.up, right);
    auto view = glm::lookAt(camera.eye, camera.eye + camera.forward, camera.up);
    auto vp = projection * view;
    auto drawRange = [&](const glm::mat4& matrix, size_t first, size_t count) {
        glUniformMatrix4fv(transform, 1, GL_FALSE, glm::value_ptr(matrix));
        glDrawArrays(GL_TRIANGLES, first, count);
    };
    glm::mat4 model(glm::vec4(right, 0), glm::vec4(driver.up, 0), glm::vec4(-heading, 0),
                    glm::vec4(driver.position, 1));
    auto groundToCar = glm::inverse(glm::scale(model, glm::max(s.extent, vec3(1))));
    glUniformMatrix4fv(groundMatrix, 1, GL_FALSE, glm::value_ptr(groundToCar));
    glUniform1f(light, 1);
    glDisable(GL_DEPTH_TEST);
    drawRange(projection * glm::mat4(glm::mat3(view)), 0, s.sky.size());
    glEnable(GL_DEPTH_TEST);
    glUniform1i(ground, camera.view != View::InCar && driver.vitals.alive());
    drawRange(vp, s.sky.size(), s.terrain.size());
    glUniform1i(ground, 0);
    for (const auto& pickup : pickups.items()) {
        if (pickup.remaining)
            continue;
        auto world = glm::rotate(glm::translate(glm::mat4(1), pickup.position), pickup.angle, vertical);
        auto range = s.pickupRanges[pickup.kind];
        drawRange(vp * world, s.sky.size() + s.terrain.size() + s.car.size() + range.first, range.count);
    }
    if (camera.view != View::InCar && driver.vitals.alive()) {
        // Average four contact shades, then apply the health-dependent Q12 adjustment.
        int sum = 0;
        for (int x : {-1, 1})
            for (int z : {-1, 1})
                sum += s.shadeAt(driver.position + right * (x * s.extent.x * 0.75f) +
                                 heading * (z * s.extent.z * 0.7f));
        int base = (sum * 255 / 60 + 1) / 2;
        int progress = driver.vitals.health * 4096 / driver.vitals.maximum;
        int adjustment = 2 * (std::clamp(progress, 1024, 3072) - 1024);
        int shade = std::clamp(base + ((adjustment * base + 2048) >> 12), 32, 140);
        glUniform1f(light, shade / 128.f);
        for (auto& part : driver.vitals.damaged() ? s.damagedParts : s.parts) {
            auto local = glm::translate(model, part.pivot);
            if (part.kind >= 0 && part.kind < 4) {
                local = glm::translate(local, vertical * driver.suspension.offset[part.kind]);
                if (part.kind < 2)
                    local = glm::rotate(local, -driver.steering, vertical);
                local = glm::rotate(local, driver.spin[part.kind], vec3(1, 0, 0));
            }
            drawRange(vp * local, s.sky.size() + s.terrain.size() + part.first, part.count);
        }
    }
    float scale = std::min(width / 320.f, height / 240.f);
    buildHud(hud, s, driver, glm::vec2(width, height) / scale);
    glUniform1f(light, 1);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(hudVao);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo);
    glBufferData(GL_ARRAY_BUFFER, hud.size() * sizeof(Vertex), hud.data(), GL_STREAM_DRAW);
    drawRange(glm::ortho(0.f, width / scale, height / scale, 0.f), 0, hud.size());
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
}

void Renderer::checkFrame(int width, int height) {
    // Exclude the HUD, which could otherwise mask a blank world.
    height = std::max(1, height * 3 / 4);
    std::vector<uint32_t> pixels(size_t(width) * height);
    glReadPixels(0, height / 3, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if (glGetError() != GL_NO_ERROR ||
        std::all_of(pixels.begin(), pixels.end(), [&](auto p) { return p == pixels[0]; }))
        throw std::runtime_error("OpenGL smoke test failed");
}
} // namespace tm3
