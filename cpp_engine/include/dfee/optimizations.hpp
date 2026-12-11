#pragma once

#include <cstdlib>
#include <cstring>

namespace dfee {

// Interactive-rendering optimizations are on by default. Each keeps its original
// research variable as a kill switch: set it to "0" to fall back to the plain path.
inline bool optimization_enabled(const char* variable) {
    const char* value = std::getenv(variable);
    return !(value && std::strcmp(value, "0") == 0);
}

}  // namespace dfee
