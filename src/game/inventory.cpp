#include "game/inventory.hpp"
#include <algorithm>
namespace tm3 {
void Inventory::cycle(int direction) {
    for (int i = 0; i < SlotCount; ++i) {
        selected = (selected + SlotCount + direction) % SlotCount;
        if (ammo[selected])
            break;
    }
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
    if (std::none_of(ammo.begin(), ammo.end(), [](int n) { return n != 0; })) {
        selected = slot;
        cooldown = 0;
    }
    ammo[slot] = std::min(limit, ammo[slot] + amount);
    return true;
}
} // namespace tm3
