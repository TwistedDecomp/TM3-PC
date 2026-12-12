#include "assets/mesh.hpp"
#include <algorithm>
namespace tm3 {
void loadCar(CarModel& s, const Bytes& bytes, const std::string& name) {
    File f{bytes};
    size_t settings = f.u32(0), high = f.u32(4), medium = f.u32(8);
    s.name = name;
    // prepareCarAsset replaces the on-disc firstSoundSample byte with
    // the index of the bank appended from CAR_SOUND_BANK at load time.
    size_t bank = f.u32(20);
    f.check(bank, 32);
    s.specialSound = decodeSample(Bytes(bytes.begin() + bank, bytes.end()), 0);
    if (name == "AUGER" || name == "GRIMM")
        s.specialLimit = 3;
    if (name == "FIRE" || name == "HAMMER" || name == "THUMPER")
        s.specialLimit = 4;
    if (name == "AUGER" || name == "FIRE" || name == "OUTLAW" || name == "RDKILL" || name == "SPECTRE")
        s.regenSeconds = 45;
    if (name == "CLUBKID")
        s.regenSeconds = 50;
    if (name == "HAMMER")
        s.regenSeconds = 35;
    if (name == "FPOWER" || name == "MINION")
        s.regenSeconds = 30;
    s.radarColor = f.rgb(settings) / 255.f;
    auto& drive = s.vehicle;
    drive.actionInterval = f.i16(settings + 114);
    drive.damageTargetThreshold = f.i16(settings + 134);
    for (size_t i = 0; i < 4; ++i)
        drive.targetAngles[i] = f.i16(settings + 120 + i * 2);
    for (size_t i = 0; i < 3; ++i)
        drive.targetDistances[i] = f.i16(settings + 128 + i * 2);
    for (size_t i = 0; i < 3; ++i)
        drive.proximity[i] = {f.i16(settings + 380 + 4 * i), f.i16(settings + 382 + 4 * i)};
    for (size_t i = 0; i < 12; ++i) {
        drive.weights[i] = int32_t(f.u32(settings + 140 + i * 20));
        for (size_t j = 0; j < 16; ++j)
            drive.actions[i][j] = f.u8(settings + 144 + i * 20 + j);
    }
    drive.radii.fill(0);
    drive.throttle = f.u8(settings + 84);
    drive.reverseThrottle = f.u8(settings + 85);
    drive.pathSpeed = f.i16(settings + 86);
    drive.prediction = f.i16(settings + 88);
    drive.targetRadius = f.i16(settings + 92);
    drive.nearDistance = f.i16(settings + 104);
    drive.farDistance = f.i16(settings + 106);
    // Normal difficulty, modes 1 (player) and 2 (computer).
    drive.playerHealth = f.i16(settings + 66 + 2 * 4);
    drive.computerHealth = f.i16(settings + 66 + 2 * 7);
    require(drive.playerHealth > 0 && drive.computerHealth > 0, "Invalid CAR health");
    drive.impactDealt = f.i16(settings + 60);
    drive.impactReceived = f.i16(settings + 62);
    drive.bodyMass = f.u16(settings + 4);
    drive.wheelMass = f.u16(settings + 6);
    require(drive.bodyMass && drive.wheelMass, "Invalid contact mass");
    vec3 minimum(65536), maximum(-65536);
    drive.baseTorque = int32_t(f.u32(settings + 20));
    drive.initialTorque = int32_t(f.u32(settings + 24));
    drive.wheelScale = int32_t(f.u32(settings + 28));
    drive.turboScale = f.i16(settings + 0x1a6);
    for (size_t i = 0; i < drive.ratios.size(); i++)
        drive.ratios[i] = f.i16(settings + 8 + 2 * i);
    drive.sound = {f.u8(settings + 54), f.u16(settings + 50), f.i16(settings + 52), f.u16(settings + 56),
                   f.i16(settings + 58)};
    require(drive.initialTorque > 0 && drive.wheelScale > 0 && drive.wheelScale <= 0x100000 &&
                drive.turboScale > 0,
            "Invalid CAR drive settings");
    upload(s, f, f.u32(16));
    size_t list = high + f.u32(high), parts = list + 36;
    for (size_t i = 0; i < s.mounts.size(); ++i)
        s.mounts[i] = f.point(list + 12 + i * 8);
    size_t np = f.u32(list), nf = f.u32(list + 4), nv = f.u32(list + 8);
    size_t faces = parts + np * 24, points = faces + nf * 20;
    require(points + nv * 8 <= medium && medium <= bytes.size(), "Invalid CAR model");
    for (int damage : {0, 1}) {
        for (size_t i = 0; i < np; i++) {
            size_t p = parts + 24 * i;
            int kind = int8_t(f.u8(p + 23));
            vec3 origin = f.point(p + 16);
            vec3 pivot = f.u8(p + 22) ? origin : vec3(0);
            p += damage * 8;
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
                    // CAR parts use uniform lighting. Keep the per-corner ice
                    // colors here until emit splits quads into triangles.
                    static constexpr vec3 triangle[] = {{1, 1, 1}, {0, 1, 1}, {0, 0, 1}};
                    static constexpr vec3 quad[] = {{0, 1, 1}, {0, 0, 1}, {0, 1, 1}, {1, 1, 1}};
                    v[k].color = code == 0x24 ? triangle[k] : quad[k];
                }
                emit(s.car, v, code == 0x2c);
            }
            // computePartModelBounds scans all original high-detail vertices,
            // including points that aren't used by a rendered polygon.
            if (!damage) {
                for (size_t j = 0; j < n; j++) {
                    auto point = f.point(points + 8 * (start + j));
                    minimum = glm::min(minimum, point + pivot);
                    maximum = glm::max(maximum, point + pivot);
                    if (kind >= 0 && kind < 4)
                        drive.radii[kind] =
                            std::max({drive.radii[kind], std::abs(point.y), std::abs(point.z)});
                }
            }
            if ((name == "MINION" || name == "DARKSIDE") && kind >= 4)
                kind = kind == 4 ? 3 : 2;
            auto& ranges = damage ? s.damagedParts : s.parts;
            ranges.push_back({begin, s.car.size() - begin, pivot, kind, origin});
        }
    }
    // Missing wheel parts borrow the other wheel on the axle, then the
    // other axle. Axel, for example, supplies only parts 2 and 3.
    for (int i = 0; i < 4; i++)
        if (!drive.radii[i])
            drive.radii[i] = drive.radii[i ^ 1];
    for (int i = 0; i < 4; i++)
        if (!drive.radii[i])
            drive.radii[i] = drive.radii[i ^ 2] ? drive.radii[i ^ 2] : 22;
    require(!s.car.empty(), "Empty CAR model");
    s.bounds = {minimum, maximum};
    s.extent = glm::max(glm::abs(minimum), glm::abs(maximum));
    // setupVehicleContacts applies the CAR width and length adjustments
    // to the box corners, including on vehicles with fewer visible wheels.
    auto span = maximum - minimum;
    drive.lowerBoundScale = f.i16(settings + 44);
    drive.widthAdjustment = f.i16(settings + 46);
    drive.lengthAdjustment = f.i16(settings + 48);
    drive.halfTrack = span.x * (4096 + drive.widthAdjustment) / 16384.f;
    drive.halfLength = span.z * (4096 + drive.lengthAdjustment) / 16384.f;
    require(drive.halfTrack > 0 && drive.halfLength > 0, "Invalid contact bounds");
}

} // namespace tm3
