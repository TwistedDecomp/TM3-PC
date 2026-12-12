#include "game/pickups.hpp"
#include "test.hpp"
using namespace tm3;

void testInventory() {
    Vitals v{7168};
    expect(v.health == 7168 && !v.damage(3584) && !v.damaged(), "normal mesh at half health");
    expect(!v.damage(1) && v.damaged(), "damaged body below half health");
    v.heal(50);
    expect(v.health == 7167 && !v.damaged(), "repair restores body");
    v.heal(100);
    expect(v.health == 7168, "repair cap");
    for (int i = 0; i < 2; ++i) {
        expect(v.damage(9000) && v.reserves == 1 - i && !v.eliminated(), "reserve consumed");
        v.heal(100);
        expect(!v.alive() && !v.damage(100), "destroyed vehicles ignore hits and repairs");
        for (int j = 1; j < 300; ++j)
            expect(!v.ready(), "respawn delay");
        expect(v.ready() && v.health == 7168, "respawn after five seconds");
    }
    expect(v.damage(7168) && v.eliminated() && !v.ready(), "last life lost");

    Inventory bag;
    expect(bag.ammo == std::array<int, SlotCount>{2, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2},
           "starting inventory");
    constexpr Slot pickupSlots[]{Fire,  Power, Homing, Ricochet, Lightning, Napalm, Remote,
                                 Speed, Rain,  Mortar, Radar,    Eye,       Ship};
    constexpr int capacities[]{10, 5, 10, 3, 10, 10, 5, 30, 10, 10, 10, 10, 10};
    for (size_t i = 0; i < std::size(pickupSlots); ++i) {
        Inventory empty;
        empty.ammo.fill(0);
        empty.cooldowns.fill(22);
        auto slot = pickupSlots[i];
        expect(empty.collect(i + 1, 2) && empty.selected == slot && !empty.cooldown() &&
                   empty.ammo[slot] == 2,
               "pickup selection and amount");
        expect(empty.collect(i + 1, 99) && empty.ammo[slot] == capacities[i] && !empty.collect(i + 1, 1),
               "pickup limit");
    }
    Inventory depleted;
    depleted.ammo.fill(0);
    depleted.cooldowns.fill(30);
    depleted.selected = Speed;
    for (int tick = 0; tick < 900; ++tick)
        depleted.regenerate(30, 3);
    expect(!depleted.ammo[Special] && depleted.regenTicks == 900, "recharge threshold");
    depleted.regenerate(30, 3);
    expect(depleted.ammo[Special] == 1 && depleted.selected == Special && !depleted.cooldown() &&
               !depleted.regenTicks,
           "recharge selects first available round and clears delay");
    depleted.ammo[Special] = 3;
    depleted.regenerate(30, 3);
    expect(depleted.ammo[Special] == 3 && !depleted.regenTicks, "recharge stops at capacity");
    expect(bag.selected == Special && bag.ammo[Special] == 2, "initial special");
    bag.cycle(1);
    expect(bag.selected == Fire && bag.ammo[Fire] == 2, "inventory wrap");
    bag.cycle(1);
    expect(bag.selected == Napalm, "skip empty slots");
    expect(bag.collect(2, 9) && bag.ammo[Power] == 5 && !bag.collect(2, 1),
           "ammo cap and pickup mapping");
    bag.ammo.fill(0);
    bag.cooldown() = 12;
    expect(bag.collect(3, 4) && bag.ammo[Homing] == 4 && bag.selected == Homing && bag.cooldown() == 0,
           "auto-select after empty inventory");
    Scene s;
    s.models[0].extent = {60, 120, 140};
    s.pickupSpawns = {{{0, 80, 0}, 1, 0, 50}, {{0, 80, 0}, 1, 1, 4}, {{0, 80, 0}, 1, 3, 4, 0}};
    Driver car;
    car.vitals.damage(3000);
    car.inventory.ammo[Fire] = 10;
    Pickups pickups(s);
    expect(pickups.collect(s, car, 3, 1) && car.vitals.health == 3144, "pickup health percent");
    expect(pickups.items()[1].remaining == 0 && !car.inventory.ammo[Homing],
           "full ammo and hidden pickup");
    car.inventory.ammo[Fire] = 8;
    expect(pickups.collect(s, car) && car.inventory.ammo[Fire] == 10, "collect remaining ammo");
    for (int i = 0; i < 5; ++i)
        pickups.advance();
    expect(pickups.items()[0].remaining > 0 && !pickups.items()[1].remaining,
           "health respawn scales with roster");
}
