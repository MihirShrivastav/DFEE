// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone upstream-kernel research harness. Never link this target to dfee_core.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <fcntl.h>
#include <io.h>
#include <stdexcept>
#include <vector>

using gboolean = int;
using dt_hash_t = std::uint64_t;
using dt_aligned_pixel_t = float[4];
constexpr int TRUE = 1, FALSE = 0;
constexpr int DT_DEV_PIXELPIPE_FULL = 1;
constexpr int DT_IOP_HIGHLIGHTS_OPPOSED = 5;
struct dt_iop_roi_t { int x, y, width, height; };
struct dt_dev_chroma_t { int late_correction; float D65coeffs[4], as_shot[4]; };
struct ResearchDevelop { dt_dev_chroma_t chroma; };
struct dt_iop_module_t { ResearchDevelop* dev; };
struct dt_iop_highlights_data_t { float clip; };
struct dt_iop_buffer_dsc_t { struct { int enabled; float coeffs[4]; } temperature; };
struct ResearchPipe { dt_iop_buffer_dsc_t dsc; int type; };
struct dt_dev_pixelpipe_iop_t {
    dt_iop_highlights_data_t* data;
    dt_iop_module_t* module;
    ResearchPipe* pipe;
    uint8_t xtrans[6][6];
    uint32_t filters;
};

// Only allocation, CFA lookup and inactive framework/debug/cache services are shimmed.
// Each invocation runs exactly one full-frame operation in a fresh process.
#define DT_OMP_FOR(...)
#define for_three_channels(c) for(int c=0;c<3;++c)
#define for_each_channel(c) for(int c=0;c<4;++c)
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define dt_calloc_align_type(type,n) static_cast<type*>(std::calloc((n),sizeof(type)))
#define dt_print_pipe(...) ((void)0)
static float fcube(float x) { return x*x*x; }
static size_t dt_round_size(size_t n,size_t alignment) { return (n+alignment-1)/alignment*alignment; }
static dt_hash_t dt_dev_pixelpipe_piece_hash(dt_dev_pixelpipe_iop_t*,void*,int) { return 1; }
static dt_hash_t dt_hash(dt_hash_t h,const void*,size_t) { return h; }
static void dt_free_align(void* p) { std::free(p); }
static float* dt_alloc_align_float(size_t n) { return static_cast<float*>(std::malloc(n*sizeof(float))); }
static void dt_iop_copy_image_roi(float* out,const float* in,int,const dt_iop_roi_t* a,const dt_iop_roi_t* b) {
    if(a->x || a->y || b->x || b->y || a->width!=b->width || a->height!=b->height)
        throw std::runtime_error("only equal full-image ROIs supported");
    std::memcpy(out,in,size_t(a->width)*a->height*sizeof(float));
}
static int fcol(int row,int col,uint32_t filters,const uint8_t (*)[6]) {
    if(filters!=0x94949494u) throw std::runtime_error("only authored RGGB is qualified");
    return (filters >> (((row&7)*2+(col&1))*2))&3;
}
static dt_aligned_pixel_t img_oppchroma{};
static gboolean img_oppclipped = TRUE;
static dt_hash_t img_opphash = ULLONG_MAX;
#include "pinned_opposed.inc"

static int integer(const char* value) {
    char* end=nullptr;
    const auto result=std::strtol(value,&end,10);
    if(!end || *end || result<36 || result>1024 || result%6)
        throw std::runtime_error("dimensions must be multiples of six in [36,1024]");
    return static_cast<int>(result);
}
static float positive(const char* value) {
    char* end=nullptr;
    const auto result=std::strtof(value,&end);
    if(!end || end==value || *end || !std::isfinite(result) || result<=0 || result>2)
        throw std::runtime_error("invalid threshold or WB gain");
    return result;
}
int main(int argc,char** argv) {
    try {
        if(argc!=7) throw std::runtime_error("usage: dfee_opposed_reference WIDTH HEIGHT THRESHOLD GAIN_R GAIN_G GAIN_B; binary float32 CFA stdin/stdout");
        dt_iop_roi_t roi{0,0,integer(argv[1]),integer(argv[2])};
        const float threshold=positive(argv[3]);
        ResearchDevelop dev{};
        dt_iop_module_t module{&dev};
        dt_iop_highlights_data_t settings{1};
        ResearchPipe pipe{};
        pipe.type=DT_DEV_PIXELPIPE_FULL;
        pipe.dsc.temperature.enabled=TRUE;
        for(int c=0;c<3;++c) pipe.dsc.temperature.coeffs[c]=positive(argv[4+c]);
        const float* gains=pipe.dsc.temperature.coeffs;
        if(*std::min_element(gains,gains+3)<.001F || *std::max_element(gains,gains+3)!=1.F)
            throw std::runtime_error("WB gains must be normalized, with minimum .001 and maximum one");
        dt_dev_pixelpipe_iop_t piece{&settings,&module,&pipe,{},0x94949494u};
        std::vector<float> input(size_t(roi.width)*roi.height), output(input.size());
        _setmode(_fileno(stdin),_O_BINARY);
        _setmode(_fileno(stdout),_O_BINARY);
        if(std::fread(input.data(),sizeof(float),input.size(),stdin)!=input.size() || std::fgetc(stdin)!=EOF)
            throw std::runtime_error("malformed float32 CFA payload");
        for(float v:input) if(!std::isfinite(v) || v<0) throw std::runtime_error("invalid CFA sample");
        const auto original=input;
        _process_opposed(&module,&piece,input.data(),output.data(),&roi,&roi,FALSE,TRUE,threshold);
        if(std::memcmp(input.data(),original.data(),input.size()*sizeof(float)))
            throw std::runtime_error("upstream changed input");
        for(float v:output) if(!std::isfinite(v)) throw std::runtime_error("nonfinite upstream output");
        std::fprintf(stderr,"upstream_chrominance %.9g %.9g %.9g; source_unchanged=true\n",
            img_oppchroma[0],img_oppchroma[1],img_oppchroma[2]);
        if(std::fwrite(output.data(),sizeof(float),output.size(),stdout)!=output.size() || std::fflush(stdout))
            throw std::runtime_error("output write failed");
        return 0;
    } catch(const std::exception& error) {
        std::fprintf(stderr,"opposed_reference: %s\n",error.what());
        return 1;
    }
}
