#include "assets/scene.hpp"
#include "test.hpp"
#include <SDL3/SDL.h>
#include <iostream>
using namespace tm3;
void testMalformed() {
    Scene s;
    for (bool car : {false, true}) {
        bool failed = false;
        try {
            if (car)
                loadCar(s.models[0], Bytes(32, 255), "TEST");
            else
                loadTerrain(s, Bytes(32, 255));
        } catch (const std::runtime_error&) {
            failed = true;
        }
        expect(failed, "reject malformed input");
    }
}
int main() {
    try {
        testDrive();
        testLauncher();
        testFlight();
        testBursts();
        testMapTrace();
        testResponse();
        testNavigation();
        testAim();
        testCombat();
        testCommands();
        testActions();
        testArcs();
        testBeams();
        testRings();
        testProjectileContact();
        testProjectileRender();
        testRumble();
        testRain();
        testFire();
        testStandard();
        testSpecials();
        testContactSpecials();
        testStreams();
        testMatch();
        testInventory();
        testSuspension();
        testMalformed();
        testCamera();
        testTurbo();
        testSound();
        testInput();
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << " " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
}
