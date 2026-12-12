#include "assets/mesh.hpp"
namespace tm3 {
void loadCar(Scene& s, const Bytes& bytes, const std::string& name) {
    File f{bytes};
    size_t settings = f.u32(0), high = f.u32(4), medium = f.u32(8);
    s.baseTorque = int32_t(f.u32(settings + 20));
    s.initialTorque = int32_t(f.u32(settings + 24));
    upload(s, f, f.u32(16));
    size_t list = high + f.u32(high), parts = list + 36;
    size_t np = f.u32(list), nf = f.u32(list + 4), nv = f.u32(list + 8);
    size_t faces = parts + np * 24, points = faces + nf * 20;
    require(points + nv * 8 <= medium && medium <= bytes.size(), "Invalid CAR model");
    for (size_t i = 0; i < np; i++) {
        size_t p = parts + 24 * i;
        int kind = int8_t(f.u8(p + 23));
        if (kind == 5 && (name == "SWEET" || name == "OUTLAW"))
            continue;
        vec3 pivot = f.u8(p + 22) ? f.point(p + 16) : vec3(0);
        size_t first = f.u16(p), count = f.u16(p + 2), start = f.u16(p + 4), n = f.u16(p + 6);
        require(first + count <= nf && start + n <= nv, "Invalid CAR part");
        size_t begin = s.car.size();
        for (size_t j = first; j < first + count; j++) {
            size_t face = faces + j * 20;
            unsigned code = f.u8(face + 3) & 0x7f;
            if (code != 0x24 && code != 0x2c)
                continue;
            Polygon v{};
            for (int k = 0; k < (code == 0x24 ? 3 : 4); k++) {
                size_t local = f.u8(face + 16 + k);
                require(local < n, "Invalid CAR vertex");
                auto pos = f.point(points + (start + local) * 8);
                v[k] = textured(f, pos, face, face + 4, k);
                v[k].color = vec3(1);
                s.extent = glm::max(s.extent, glm::abs(pos + pivot));
            }
            emit(s.car, v, code == 0x2c);
        }
        if (kind == 0 && pivot.y > 0)
            s.wheelRadius = pivot.y;
        if ((name == "MINION" || name == "DARKSIDE") && kind >= 4)
            kind = 2;
        s.parts.push_back({begin, s.car.size() - begin, pivot, kind});
    }
    require(!s.car.empty(), "Empty CAR model");
}

} // namespace tm3
