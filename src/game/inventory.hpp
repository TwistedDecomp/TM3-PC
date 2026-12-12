#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace tm3 {
// Slot order follows weapon_definitions.c. Pickup IDs have a different order.
enum Slot {
    Fire,
    Homing,
    Power,
    Freeze,
    Napalm,
    Remote,
    Ricochet,
    Speed,
    Rain,
    Mortar,
    Radar,
    Eye,
    Ship,
    Lightning,
    Dummy,
    Special,
    SlotCount
};
struct ItemDefinition {
    std::string_view name;
    int capacity;
    uint8_t model;
};
inline constexpr std::array<ItemDefinition, SlotCount> definitions{{{"FIRE", 10, 1},
                                                                    {"HOMING", 10, 3},
                                                                    {"POWER", 5, 2},
                                                                    {"FREEZE", 10, 2},
                                                                    {"NAPALM", 10, 6},
                                                                    {"REMOTE", 5, 7},
                                                                    {"RICOCHET", 3, 4},
                                                                    {"SPEED", 30, 8},
                                                                    {"RAIN", 10, 9},
                                                                    {"MORTAR", 10, 10},
                                                                    {"RADAR", 10, 11},
                                                                    {"EYE", 10, 12},
                                                                    {"SHIP", 10, 13},
                                                                    {"LIGHTNING", 10, 5},
                                                                    {"DUMMY", 10, 13},
                                                                    {"SPECIAL", 5, 16}}};
struct Inventory {
    std::array<int, SlotCount> ammo{2, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2};
    int selected = Special;
    std::array<int, SlotCount> cooldowns{};
    int regenTicks = 0;
    int& cooldown() { return cooldowns[selected]; }
    int cooldown() const { return cooldowns[selected]; }
    void regenerate(int seconds, int limit);
    void selectIfEmpty(int slot);
    void cycle(int direction);
    bool collect(uint8_t kind, int amount);
};
} // namespace tm3
