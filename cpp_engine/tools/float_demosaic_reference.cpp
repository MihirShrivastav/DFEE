// SPDX-License-Identifier: GPL-3.0-or-later
// Isolated research worker. No dfee_core, shipping library or image-file
// dependency.
#include <array>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <io.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <malloc.h>
#include <stdexcept>
#include <string>
#include <vector>
#include "research_xtrans_tile.hpp"

extern "C" int research_rcd(float *, const float *, int, int, std::uint32_t, float, int, int);
#ifdef DFEE_XTRANS_REFERENCE
extern "C" int research_xtrans(float *,const float *,int,int,const std::uint8_t *,int,int);
constexpr const char *kProtocol = "dfee.float-xtrans.v1";
#else
constexpr const char *kProtocol = "dfee.float-demosaic.v1";
#endif

namespace {
void require(bool condition, const std::string &message) {
    if (!condition)
        throw std::runtime_error(message);
}
int integer(const char *input, int minimum, int maximum) {
    char *end = nullptr;
    errno = 0;
    const auto result = std::strtol(input, &end, 10);
    require(end != input && !*end && !errno && result >= minimum && result <= maximum, "invalid integer control");
    return static_cast<int>(result);
}
float scale_value(const char *input) {
    char *end = nullptr;
    errno = 0;
    const auto value = std::strtof(input, &end);
    require(end != input && !*end && !errno && std::isfinite(value) && value >= .125F && value <= 8,
            "scale must be finite in [.125,8]");
    return value;
}
std::uint32_t filters(const std::string &phase) {
    if (phase == "RGGB")
        return 0x94949494u;
    if (phase == "GRBG")
        return 0x61616161u;
    if (phase == "GBRG")
        return 0x49494949u;
    if (phase == "BGGR")
        return 0x16161616u;
    throw std::runtime_error("unsupported CFA; only four Bayer phases accepted");
}
std::uint64_t fingerprint(const float *data, std::size_t count) {
    auto *bytes = reinterpret_cast<const unsigned char *>(data);
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::size_t i = 0; i < count * sizeof(float); ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}
class GuardedFloats {
  public:
    explicit GuardedFloats(std::size_t count) : count_(count) {
        base_ = static_cast<unsigned char *>(_aligned_malloc(count * sizeof(float) + 128, 64));
        if (!base_)
            throw std::bad_alloc();
        std::memset(base_, 0xa5, 64);
        std::memset(base_ + 64 + count * sizeof(float), 0xa5, 64);
        for (std::size_t i = 0; i < count; ++i)
            data()[i] = std::numeric_limits<float>::quiet_NaN();
    }
    ~GuardedFloats() { _aligned_free(base_); }
    GuardedFloats(const GuardedFloats &) = delete;
    GuardedFloats &operator=(const GuardedFloats &) = delete;
    float *data() { return reinterpret_cast<float *>(base_ + 64); }
    void check() const {
        for (std::size_t i = 0; i < 64; ++i)
            require(base_[i] == 0xa5 && base_[64 + count_ * sizeof(float) + i] == 0xa5,
                    "upstream CFA or RGB buffer overrun");
    }

  private:
    std::size_t count_;
    unsigned char *base_;
};
} // namespace

int main(int argc, char **argv) {
    try {
        static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
        static_assert(std::endian::native == std::endian::little);
        const bool full_frame = argc == 9 && std::string(argv[8]) == "full-frame-v1";
        require((argc == 8 || full_frame) && std::string(argv[1]) == kProtocol,
                "usage: dfee_float_demosaic_reference dfee.float-demosaic.v1 WIDTH "
                "HEIGHT PHASE SCALE POISON "
                "FAIL_ALLOCATION; float32 CFA stdin / RGB stdout");
        const int maximum = full_frame ? 16384 : 2048;
        const int width = integer(argv[2], 32, maximum), height = integer(argv[3], 32, maximum);
        const std::string phase = argv[4];
        const float scale = scale_value(argv[5]);
#ifdef DFEE_XTRANS_REFERENCE
        const auto tile = research_xtrans_tile(phase);
        require(scale==1 && width>=36 && height>=36,"X-Trans requires fixed scale one and at least 36x36");
#else
        const auto cfa = filters(phase);
#endif
        const int poison = integer(argv[6], 0, 1), failure = integer(argv[7], 0, 32);
        const std::size_t pixels = std::size_t(width) * height;
        require(pixels <= 64000000, "full-frame research limit is 64 million sites");
        GuardedFloats input(pixels), output(pixels * 4);
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
        require(std::fread(input.data(), sizeof(float), pixels, stdin) == pixels && std::fgetc(stdin) == EOF,
                "malformed float32 CFA payload");
        for (std::size_t i = 0; i < pixels; ++i)
            require(std::isfinite(input.data()[i]) && input.data()[i] >= 0 && input.data()[i] <= 64,
                    "CFA sample outside finite nonnegative research domain [0,64]");
        const std::vector<float> original(input.data(), input.data() + pixels);
        const auto hash = fingerprint(input.data(), pixels);
#ifdef DFEE_XTRANS_REFERENCE
        const int allocations = research_xtrans(output.data(),input.data(),width,height,tile.data(),poison,failure);
#else
        const int allocations = research_rcd(output.data(), input.data(), width, height, cfa, scale, poison, failure);
#endif
        input.check();
        output.check();
        require(!std::memcmp(original.data(), input.data(), pixels * sizeof(float)), "upstream modified source CFA");
        std::vector<float> rgb(std::size_t(width) * 3);
        for (std::size_t i = 0; i < pixels; ++i)
            for (int c = 0; c < 3; ++c) {
                const float value = output.data()[i * 4 + c];
                require(std::isfinite(value) && value >= 0, "upstream returned nonfinite, unwritten or negative RGB");
            }
        std::cerr << "{\"protocol\":\"" << kProtocol << "\",\"width\":" << width << ",\"height\":" << height
                  << ",\"phase\":\"" << phase << "\",\"scale\":" << std::setprecision(9) << scale
                  << ",\"scratch_poison\":" << (poison ? "true" : "false") << ",\"scratch_allocations\":" << allocations
                  << ",\"source_unchanged\":true,\"buffer_guards_intact\":true"
                  << ",\"compiler_msc_full_ver\":" << _MSC_FULL_VER << ",\"source_fnv1a64\":\"" << std::hex
                  << std::setfill('0') << std::setw(16) << hash << "\"}\n";
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x)
                for (int c = 0; c < 3; ++c)
                    rgb[std::size_t(x) * 3 + c] = output.data()[(std::size_t(y) * width + x) * 4 + c];
            require(std::fwrite(rgb.data(), sizeof(float), rgb.size(), stdout) == rgb.size(), "RGB row write failed");
        }
        require(!std::fflush(stdout), "RGB protocol flush failed");
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "float_demosaic_reference: " << error.what() << '\n';
        return 1;
    }
}
