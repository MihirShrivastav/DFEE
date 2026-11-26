// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by isolated research workers only.
#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

inline std::array<std::uint8_t, 36> research_xtrans_tile(const std::string &phase) {
    constexpr int tile[6][6] = {{1, 0, 1, 1, 2, 1}, {2, 1, 2, 0, 1, 0}, {1, 0, 1, 1, 2, 1},
                                {1, 2, 1, 1, 0, 1}, {0, 1, 0, 2, 1, 2}, {1, 2, 1, 1, 0, 1}};
    if (phase.size() != 38 || phase.substr(0, 2) != "XT")
        throw std::runtime_error("Expected XT and 36 exact CFA channel digits");
    std::array<std::uint8_t, 36> result{};
    for (int i = 0; i < 36; ++i) {
        if (phase[i + 2] < '0' || phase[i + 2] > '2')
            throw std::runtime_error("Invalid X-Trans channel digit");
        result[i] = static_cast<std::uint8_t>(phase[i + 2] - '0');
    }
    for (int dy = 0; dy < 6; ++dy)
        for (int dx = 0; dx < 6; ++dx) {
            bool matches = true;
            for (int y = 0; y < 6; ++y)
                for (int x = 0; x < 6; ++x)
                    matches &= result[y * 6 + x] == tile[(y + dy) % 6][(x + dx) % 6];
            if (matches)
                return result;
        }
    throw std::runtime_error("Unsupported X-Trans layout, not a qualified 6x6 phase");
}
