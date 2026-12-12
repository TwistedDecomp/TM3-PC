#include "game/inventory.hpp"
#include <algorithm>
namespace tm3 {
void Inventory::cycle(int direction) {
    // cycleSelectedWeapon transfers the delay. Direct CPU selection does not.
    int delay = cooldown();
    for (int i = 0; i < SlotCount; ++i) {
        selected = (selected + SlotCount + direction) % SlotCount;
        if (ammo[selected])
            break;
    }
    cooldown() = delay;
}
void Inventory::selectIfEmpty(int slot) {
    if (std::none_of(ammo.begin(), ammo.end(), [](int n) { return n != 0; })) {
        selected = slot;
        cooldown() = 0;
    }
}
void Inventory::regenerate(int seconds, int limit) {
    // updateSpecialWeaponRegen checks the counter before incrementing it.
    if (ammo[Special] >= limit)
        return;
    if (regenTicks < seconds * 30) {
        ++regenTicks;
        return;
    }
    regenTicks = 0;
    selectIfEmpty(Special);
    ++ammo[Special];
}
bool Inventory::collect(uint8_t kind, int amount) {
    constexpr Slot slots[]{Fire,  Power, Homing, Ricochet, Lightning, Napalm, Remote,
                           Speed, Rain,  Mortar, Radar,    Eye,       Ship};
    if (!kind || kind > std::size(slots))
        return false;
    auto slot = slots[kind - 1];
    int limit = definitions[slot].capacity;
    if (ammo[slot] >= limit)
        return false;
    selectIfEmpty(slot);
    ammo[slot] = std::min(limit, ammo[slot] + amount);
    return true;
}
} // namespace tm3
