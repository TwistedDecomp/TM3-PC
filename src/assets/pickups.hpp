#pragma once
#include "assets/reader.hpp"
#include "assets/scene.hpp"

namespace tm3 {
void loadPickups(Scene&, File, size_t begin, size_t end, size_t count);
}
