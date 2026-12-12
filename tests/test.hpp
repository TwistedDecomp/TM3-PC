#pragma once
#include <stdexcept>
inline void expect(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
void testDrive();
void testAim();
void testCombat();
void testCommands();
void testActions();
void testArcs();
void testBeams();
void testRings();
void testProjectileContact();
void testProjectileRender();
void testRain();
void testStandard();
void testSpecials();
void testStreams();
void testMatch();
void testInventory();
void testSuspension();
void testCamera();
void testTurbo();
void testInput();
void testMalformed();
void testSound();
