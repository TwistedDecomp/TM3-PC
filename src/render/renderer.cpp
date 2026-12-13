#include "render/renderer.hpp"
#include "render/effects.hpp"
#include "render/hud.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <epoxy/gl.h>
#include <glm/gtc/constants.hpp>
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
uniform vec2 billboardProjection;
uniform float carLight;
uniform bool ground;
uniform int layer;
uniform bool frozen;
out vec3 ice;
out vec3 shadowPosition;
out vec2 uv;
out vec3 color;
flat out uint key;
void main() {
    gl_Position=transform*vec4(position,1);
    if (billboardProjection.x > 0.0) {
        // InitGeom sets ZSF4 to 256, so a camera-facing quad occupies
        // bucket floor(depth / 4). drawBillboardQuad skips buckets 0..8
        // and subtracts 96 from the rest. Change depth only, preserving size.
        float depth=gl_Position.w;
        float bucket=floor(depth*0.25);
        float biased=max(1.0, 4.0*(bucket-96.0));
        float ndc=billboardProjection.x + billboardProjection.y/biased;
        gl_Position.z=depth*(bucket<9.0 ? -2.0 : max(-1.0, ndc));
    }
    uv=localUV;
    color=(layer>0 ? vec3(1) : shade)*carLight;
    ice=frozen ? shade*min(carLight,127.0/128.0) : vec3(0);
    shadowPosition=ground ? (groundToCar*vec4(position,1)).xyz : vec3(3);
    key=material;
}
)glsl";

// Keep the original 1024x512 VRAM words on the GPU. A page selects
// packed indices or direct color, and a CLUT selects the palette row.
const char* fragmentShader = R"glsl(#version 330 core
uniform usampler2DArray vram;
uniform int layer;
in vec2 uv;
in vec3 color;
in vec3 ice;
uniform bool frozen;
in vec3 shadowPosition;
flat in uint key;
out vec4 pixel;
uint word(int x,int y) {
    return texelFetch(vram,ivec3(x&1023,y&511,layer),0).r;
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
    vec3 lit=(1.0-0.52*shadow)*color*rgb/31.0;
    pixel=vec4(frozen ? mix(lit,ice,0.5) : lit,1);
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
    layer = glGetUniformLocation(program, "layer");
    billboardProjection = glGetUniformLocation(program, "billboardProjection");
    transform = glGetUniformLocation(program, "transform");
    groundMatrix = glGetUniformLocation(program, "groundToCar");
    ground = glGetUniformLocation(program, "ground");
    frozen = glGetUniformLocation(program, "frozen");
    light = glGetUniformLocation(program, "carLight");
    configureMesh(dynamicVao, dynamicVbo);
    configureMesh(vao, vbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

Renderer::~Renderer() {
    glDeleteBuffers(1, &dynamicVbo);
    glDeleteVertexArrays(1, &dynamicVao);
    glDeleteTextures(1, &texture);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
}

void Renderer::upload(const Scene& scene) {
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R16UI, 1024, 512, 1 + scene.models.size(), 0, GL_RED_INTEGER,
                 GL_UNSIGNED_SHORT, nullptr);
    auto image = [](int index, const std::vector<uint16_t>& pixels) {
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, index, 1024, 512, 1, GL_RED_INTEGER,
                        GL_UNSIGNED_SHORT, pixels.data());
    };
    image(0, scene.vram);
    size_t total = scene.sky.size() + scene.terrain.size() + scene.pickupModels.size();
    starts.clear();
    for (auto& m : scene.models) {
        starts.push_back(total);
        image(starts.size(), m.vram);
        total += m.car.size();
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, total * sizeof(Vertex), nullptr, GL_STATIC_DRAW);
    size_t offset = 0;
    auto append = [&](const Mesh& mesh) {
        size_t n = mesh.size() * sizeof(Vertex);
        if (n)
            glBufferSubData(GL_ARRAY_BUFFER, offset, n, mesh.data());
        offset += n;
    };
    append(scene.sky);
    append(scene.terrain);
    append(scene.pickupModels);
    for (auto& model : scene.models)
        append(model.car);
}

void Renderer::draw(const Scene& s, const Match& match, const Camera& camera, int width, int height) {
    glUniform1i(layer, 0);
    const auto& player = match.drivers.front();
    glViewport(0, 0, width, height);
    auto clear = s.horizon / 255.f;
    glClearColor(clear.r, clear.g, clear.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    auto projection =
        glm::perspective(glm::radians(Camera::verticalFov), float(width) / height, 8.f, 70000.f);
    const vec3 vertical(0, 1, 0);
    auto matrix = [](const Driver& driver) {
        auto model = glm::mat4(driver.bodyBasis());
        model[3] = glm::vec4(driver.bodyOrigin(), 1);
        return model;
    };
    auto view = glm::lookAt(camera.eye, camera.eye + camera.forward, camera.up);
    auto vp = projection * view;
    auto drawRange = [&](const glm::mat4& matrix, size_t first, size_t count) {
        glUniformMatrix4fv(transform, 1, GL_FALSE, glm::value_ptr(matrix));
        glDrawArrays(GL_TRIANGLES, first, count);
    };
    auto groundToCar =
        glm::inverse(glm::scale(matrix(player), glm::max(s.models.front().extent, vec3(1))));
    glUniformMatrix4fv(groundMatrix, 1, GL_FALSE, glm::value_ptr(groundToCar));
    glUniform1f(light, 1);
    glDisable(GL_DEPTH_TEST);
    drawRange(projection * glm::mat4(glm::mat3(view)), 0, s.sky.size());
    glEnable(GL_DEPTH_TEST);
    glUniform1i(ground, camera.view != View::InCar && player.vitals.alive());
    drawRange(vp, s.sky.size(), s.fixedVertices);
    for (auto& obj : s.objects) {
        auto range = obj.current().range;
        if (range.count)
            drawRange(vp, s.sky.size() + range.first, range.count);
    }
    glUniform1i(ground, 0);
    for (const auto& pickup : match.pickups.items()) {
        if (pickup.remaining)
            continue;
        auto world = glm::rotate(glm::translate(glm::mat4(1), pickup.position), pickup.angle, vertical);
        auto range = s.pickupRanges[pickup.kind];
        drawRange(vp * world, s.sky.size() + s.terrain.size() + range.first, range.count);
    }
    for (auto& driver : match.drivers) {
        if (!driver.vitals.alive() || (!driver.model && camera.view == View::InCar))
            continue;
        if (driver.model && driver.invisible && !driver.frozen)
            continue;
        const auto& car = s.models[driver.model];
        auto model = matrix(driver);
        vec3 right = model[0], heading = -model[2];
        glUniform1i(layer, driver.model + 1);
        // Average four contact shades, then apply the health-dependent Q12 adjustment.
        int sum = 0;
        for (int x : {-1, 1})
            for (int z : {-1, 1})
                sum += s.shadeAt(driver.position + right * (x * car.extent.x * 0.75f) +
                                 heading * (z * car.extent.z * 0.7f));
        int base = (sum * 255 / 60 + 1) / 2;
        int progress = driver.vitals.health * 4096 / driver.vitals.maximum;
        int adjustment = 2 * (std::clamp(progress, 1024, 3072) - 1024);
        int shade = std::clamp(base + ((adjustment * base + 2048) >> 12), 32, 140);
        glUniform1f(light, shade / 128.f);
        glUniform1i(frozen, driver.frozen > 0);
        if (driver.invisible) {
            glEnable(GL_BLEND);
            glBlendColor(0, 0, 0, .5f);
            glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
        }
        for (auto& part : driver.vitals.damaged() ? car.damagedParts : car.parts) {
            if (part.kind >= 4 && (car.name == "SWEET" || car.name == "OUTLAW") &&
                part.kind != driver.parts.selection())
                continue;
            auto local = glm::translate(model, part.pivot);
            if (part.kind >= 0 && part.kind < 4) {
                float travel =
                    driver.suspension.offset[part.kind] + driver.response.wheelTravel(part.kind);
                local = glm::translate(local, vertical * std::clamp(travel, -12.f, 12.f));
                if (part.kind < 2)
                    local = glm::rotate(local, -driver.steering, vertical);
                local = glm::rotate(local, driver.spin[part.kind], vec3(1, 0, 0));
            } else if (part.kind >= 4) {
                constexpr float unit = glm::two_pi<float>() / 4096;
                if (car.name == "SWEET") {
                    unsigned angle = ((driver.parts.frames / 2) * 17) & 4095;
                    local = glm::rotate(local, -float(angle) * unit, vertical);
                } else if (car.name == "AUGER")
                    local = glm::rotate(local, driver.parts.drillAngle * unit, vec3(0, 0, -1));
                else if (car.name == "AXEL" || car.name == "FIRE" || car.name == "GRIMM")
                    local = glm::rotate(local, -driver.steering * (car.name == "AXEL" ? 1.f : 2.f),
                                        vertical);
            }
            drawRange(vp * local, starts[driver.model] + part.first, part.count);
        }
        if (driver.invisible)
            glDisable(GL_BLEND);
    }
    glUniform1i(frozen, 0);
    // Sweet Tooth launches part 4 from the high-detail CAR model.
    for (auto& shot : match.combat.shots) {
        if (shot.variant != 16)
            continue;
        auto& parts = s.models[shot.owner].parts;
        auto part = std::find_if(parts.begin(), parts.end(), [](auto& p) { return p.kind == 4; });
        if (part == parts.end())
            continue;
        auto basis = shot.frame.worldBasis();
        auto world = glm::translate(glm::mat4(1), shot.position) * glm::mat4(basis);
        glUniform1i(layer, shot.owner + 1);
        glUniform1f(light, 1);
        drawRange(vp * world, starts[shot.owner] + part->first, part->count);
    }
    glUniform1f(light, .875f);
    for (const auto& piece : match.combat.debris) {
        glUniform1i(layer, piece.model + 1);
        auto world = glm::translate(glm::mat4(1), piece.position) * glm::mat4(piece.basis);
        world = glm::rotate(world, piece.age * Driver::dt * piece.spin, piece.axis);
        drawRange(vp * glm::translate(world, piece.offset), starts[piece.model] + piece.range.first,
                  piece.range.count);
    }
    float scale = std::min(width / 320.f, height / 240.f);
    glUniform1i(layer, 0);
    glUniform1f(light, 1);
    glBindVertexArray(dynamicVao);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVbo);
    auto uploadDynamic = [&] {
        glBufferData(GL_ARRAY_BUFFER, dynamicMesh.size() * sizeof(Vertex), dynamicMesh.data(),
                     GL_STREAM_DRAW);
    };
    auto [opaque, shadowEnd, billboardStart] = buildEffects(dynamicMesh, s, match, camera);
    if (!dynamicMesh.empty()) {
        uploadDynamic();
        drawRange(vp, 0, opaque);
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        if (shadowEnd > opaque) {
            // drawFlatQuad blend 4 selects the half-background, half-foreground mode.
            glBlendColor(0, 0, 0, .5f);
            glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
            drawRange(vp, opaque, shadowEnd - opaque);
        }
        glBlendFunc(GL_ONE, GL_ONE);
        drawRange(vp, shadowEnd, billboardStart - shadowEnd);
        if (billboardStart < dynamicMesh.size()) {
            glUniform2f(billboardProjection, -projection[2][2], projection[3][2]);
            drawRange(vp, billboardStart, dynamicMesh.size() - billboardStart);
            glUniform2f(billboardProjection, 0, 0);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glDisable(GL_DEPTH_TEST);
    auto tint = match.combat.arcFlash ? vec3(1) : match.combat.beamTint / 255.f;
    if (tint != vec3(0)) {
        // Approximate the shared map effect overlay with a low-opacity tint.
        dynamicMesh.clear();
        for (int k : {0, 1, 2, 2, 1, 3})
            dynamicMesh.push_back({vec3((k & 1) ? 1 : -1, (k & 2) ? 1 : -1, 0), {}, tint, ~0u});
        uploadDynamic();
        glEnable(GL_BLEND);
        glBlendColor(0, 0, 0, .15f);
        glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
        drawRange(glm::mat4(1), 0, 6);
        glDisable(GL_BLEND);
    }
    buildHud(dynamicMesh, s, match, glm::vec2(width, height) / scale);
    uploadDynamic();
    drawRange(glm::ortho(0.f, width / scale, height / scale, 0.f), 0, dynamicMesh.size());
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
