// TEX-01A: enabled after explicit user acceptance of the documented timing miss.
// Included inside namespace dfee in renderer.cpp to reuse existing private math.
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
#include "grain_structure_candidate.inc"
#endif
GrainFieldInfo GrainField::info() const {
    if (!data_) throw std::invalid_argument("empty grain field");
    auto result = data_->info;
    result.cache_hit = cache_hit_;
    return result;
}

bool GrainField::shares_storage_with(const GrainField& other) const noexcept {
    return data_ && data_ == other.data_;
}

std::array<float, 3> GrainField::sample(const int source_x, const int source_y) const {
    if (!data_ || source_x < 0 || source_y < 0 || source_x >= data_->info.full_width ||
        source_y >= data_->info.full_height)
        throw std::invalid_argument("grain sample is outside the full-frame field");
    const auto& data = *data_;
    const auto read = [&](const cv::Mat& a, const cv::Mat& b) {
        const float value = a.ptr<float>(source_y % a.rows)[source_x % a.cols];
        return data.info.tiled
            ? (value + b.ptr<float>(source_y % b.rows)[source_x % b.cols]) * 0.70710678F
            : value;
    };
    return {read(data.noise_r, data.noise_r2), read(data.noise_g, data.noise_g2),
        read(data.noise_b, data.noise_b2)};
}

float GrainField::sample_coarse(const float source_x, const float source_y) const {
    if (!data_ || data_->coarse.empty()) return 0.0F;
    const cv::Mat& plane = data_->coarse;
    // Texel i covers source pixels [4i, 4i + 4); its centre is at 4i + 1.5.
    const float u = (source_x - 1.5F) * 0.25F;
    const float v = (source_y - 1.5F) * 0.25F;
    const float fu = std::floor(u), fv = std::floor(v);
    const float tx = u - fu, ty = v - fv;
    const auto index = [&](int i, int n) {
        if (data_->coarse_wrap) return ((i % n) + n) % n;
        return std::clamp(i, 0, n - 1);
    };
    const int x0 = index(static_cast<int>(fu), plane.cols), x1 = index(static_cast<int>(fu) + 1, plane.cols);
    const int y0 = index(static_cast<int>(fv), plane.rows), y1 = index(static_cast<int>(fv) + 1, plane.rows);
    const float* r0 = plane.ptr<float>(y0);
    const float* r1 = plane.ptr<float>(y1);
    return (1.0F - ty) * ((1.0F - tx) * r0[x0] + tx * r0[x1]) + ty * ((1.0F - tx) * r1[x0] + tx * r1[x1]);
}

Image FilmRenderer::apply_filmic_grain(
    const Image& rgb_linear,
    const SpatialMasks& spatial_masks,
    const MaterialEffectsPlan& effects) const {
    if (rgb_linear.channels != 3) {
        throw std::invalid_argument("apply_filmic_grain expects a 3-channel RGB image");
    }
    // Grain is coordinate-addressable (Phase 3); it no longer reads the receptivity mask.
    (void)spatial_masks;
    if (effects.grain_strength == 0.0F) {
        return rgb_linear;
    }

    const auto seed = effects.grain_seed != 0U ? effects.grain_seed : compute_grain_seed(rgb_linear);
    const auto field = prepare_filmic_grain_field(rgb_linear.width, rgb_linear.height,
        {GrainIdentityPolicy::Legacy, seed, 0}, effects);
    return apply_filmic_grain_region(rgb_linear, field, 0, 0, effects);
}

GrainField FilmRenderer::prepare_filmic_grain_field(
    const int full_width, const int full_height,
    const GrainFieldIdentity& identity, const MaterialEffectsPlan& effects) const {
    if (full_width <= 0 || full_height <= 0)
        throw std::invalid_argument("grain field dimensions must be positive");
    if (identity.policy != GrainIdentityPolicy::Legacy && identity.policy != GrainIdentityPolicy::Material)
        throw std::invalid_argument("unknown grain identity policy");
    if (identity.policy == GrainIdentityPolicy::Material && (identity.seed == 0 || identity.source_id == 0))
        throw std::invalid_argument("material grain requires explicit nonzero source identity and seed");
    for (float value : {effects.grain_size, effects.grain_roughness, effects.grain_chroma_strength,
                       effects.grain_clumpiness, effects.grain_micro_grit, effects.grain_layer_correlation})
        if (!std::isfinite(value) || std::fabs(value) > 1.0e6F)
            throw std::invalid_argument("grain shape parameters must be finite and quantizable");
    const int h = full_height;
    const int w = full_width;
    const float scale_factor = static_cast<float>(w) / 2048.0F;
    const bool is_mono = effects.grain_chroma_strength <= 0.0F;
    // Both color octaves retain at most ~82.17 MiB; mono aliases ~27.39 MiB.
    // No full-frame noise copy is made.
    constexpr int kGrainTileMax = 2048;
    constexpr int kGrainTileMaxB = 1728;  // coprime-ish 2nd octave (gcd 64 -> lcm 55296 >> any image)
    const bool grain_tiled = (w > kGrainTileMax || h > kGrainTileMax);
    const int gen_w = grain_tiled ? std::min(w, kGrainTileMax) : w;
    const int gen_h = grain_tiled ? std::min(h, kGrainTileMax) : h;
    // 2nd-octave canvas: only shrink on axes that are actually tiled (period < image), so a
    // non-tiled axis keeps its full-width period and never gains repetition from detiling.
    const int gen_w2 = (w > kGrainTileMax) ? kGrainTileMaxB : gen_w;
    const int gen_h2 = (h > kGrainTileMax) ? kGrainTileMaxB : gen_h;
    std::uint32_t grain_seed = identity.seed;
    if (identity.policy == GrainIdentityPolicy::Material) {
        grain_seed = 2166136261U;
        const auto mix = [&](std::uint64_t value, int bytes) {
            for (int i = 0; i < bytes; ++i) {
                grain_seed = (grain_seed ^ static_cast<std::uint8_t>(value & 0xffU)) * 16777619U;
                value >>= 8;
            }
        };
        mix(identity.source_id, 8);
        mix(identity.seed, 4);
        if (grain_seed == 0) grain_seed = 1;
    }
    const GrainNoiseCacheKey cache_key{
        .width = w,
        .height = h,
        .seed = grain_seed ^ 0x9E3779B9U,
        .grain_size_q = quantize_grain_param(effects.grain_size),
        .grain_roughness_q = quantize_grain_param(effects.grain_roughness),
        .grain_chroma_q = quantize_grain_param(effects.grain_chroma_strength),
        .grain_clumpiness_q = quantize_grain_param(effects.grain_clumpiness),
        .grain_micro_grit_q = quantize_grain_param(effects.grain_micro_grit),
        .grain_layer_correlation_q = quantize_grain_param(effects.grain_layer_correlation),
    };
    struct CacheEntry {
        GrainNoiseCacheKey key;
        GrainFieldIdentity identity;
        std::shared_ptr<const GrainFieldData> field;
        bool correlated_research;
        bool on_negative;
    };
    const char* research_env = std::getenv("DFEE_RESEARCH_CORRELATED_GRAIN");
    const bool correlated_research = effects.grain_correlated || (research_env && std::string(research_env) == "1");
    static thread_local std::optional<CacheEntry> filmic_grain_noise_cache;

    cv::Mat noise_r;
    cv::Mat noise_g;
    cv::Mat noise_b;
    cv::Mat noise_r2;  // 2nd octave (tiled path only)
    cv::Mat noise_g2;
    cv::Mat noise_b2;

    if (filmic_grain_noise_cache && filmic_grain_noise_cache->key.matches(cache_key) &&
        filmic_grain_noise_cache->identity.policy == identity.policy &&
        filmic_grain_noise_cache->identity.seed == identity.seed &&
        filmic_grain_noise_cache->identity.source_id == identity.source_id &&
        filmic_grain_noise_cache->correlated_research == correlated_research &&
        filmic_grain_noise_cache->on_negative == effects.grain_on_negative) {
        GrainField field;
        field.data_ = filmic_grain_noise_cache->field;
        field.cache_hit_ = true;
        return field;
    } else {
        std::mt19937_64 rng(static_cast<std::uint64_t>(grain_seed) ^ 0xD1B54A32D192ED03ULL);
        // Fine, resolution-scaled grain: grain_size drives a small blur setting the physical
        // grain cell; roughness shapes particle hardness. No sparse-impulse clumps (those
        // produced the "blurred oil-blotch" look).
        // The structure path anchors authored sizes and expands only the upper range.
        const float roughness = std::clamp(effects.grain_roughness, 0.0F, 1.0F);
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
        const cv::Mat disc_kernel = correlated_research
            ? grain_correlated_research_kernel(effects.grain_size, scale_factor)
            : grain_structure_kernel(effects.grain_size, scale_factor, roughness);
        const int grain_kr = disc_kernel.rows / 2;
#else
        const float grain_cell = std::clamp(effects.grain_size, 0.05F, 2.0F) * std::max(scale_factor, 0.35F);
        // Newson locally-Gaussian grain: correlate the noise with the grain's DISC
        // autocorrelation (white noise convolved with a filled disc of radius = grain
        // size), NOT a Gaussian blur. A Gaussian over-smooths -> soft, structureless
        // "digital" noise; the disc kernel has crisp finite support (2r), giving real
        // grain-cell texture. Radius is frame-referred (scales with resolution).
        constexpr float kGrainRadiusScale = 2.4F;
        const float grain_radius = std::clamp(grain_cell * kGrainRadiusScale, 0.5F, 8.0F);
        const int grain_kr = std::max(1, static_cast<int>(std::ceil(grain_radius)));
        cv::Mat disc_kernel(2 * grain_kr + 1, 2 * grain_kr + 1, CV_32F, cv::Scalar(0.0F));
        {
            int cnt = 0;
            for (int ky = -grain_kr; ky <= grain_kr; ++ky) {
                for (int kx = -grain_kr; kx <= grain_kr; ++kx) {
                    if (static_cast<float>(kx * kx + ky * ky) <= grain_radius * grain_radius) {
                        disc_kernel.at<float>(ky + grain_kr, kx + grain_kr) = 1.0F; ++cnt;
                    }
                }
            }
            disc_kernel /= std::sqrt(static_cast<float>(std::max(1, cnt)));  // unit-variance output
        }
#endif

        // Generate one grain tile: white noise convolved with the disc kernel. On the tiled
        // path the convolution is wrap-padded so the tile stays periodic; otherwise it runs
        // across the whole frame. Roughness then sharpens the particle edges further.
        // Shapes a drawn white-noise tile in place; reads only shared constants, so
        // distinct tiles can be shaped concurrently.
        const auto shape_tile = [&](cv::Mat& m) {
            const int tw = m.cols, th = m.rows;
            if (grain_tiled) {
                // Wrap-pad by the kernel radius so the tile stays periodic; filter2D does
                // NOT support BORDER_WRAP (it asserts), but the padded margin already holds
                // the wrapped neighbours and is cropped away, so filter2D's own border type
                // never affects the valid region; REFLECT101 is safe here.
                cv::Mat padded;
                cv::copyMakeBorder(m, padded, grain_kr, grain_kr, grain_kr, grain_kr, cv::BORDER_WRAP);
                cv::filter2D(padded, padded, -1, disc_kernel, cv::Point(-1, -1), 0.0, cv::BORDER_REFLECT101);
                m = padded(cv::Rect(grain_kr, grain_kr, tw, th)).clone();
            } else {
                cv::filter2D(m, m, -1, disc_kernel, cv::Point(-1, -1), 0.0, cv::BORDER_REFLECT101);
            }
            normalize_zero_mean_unit_variance(m);
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
            // Keep the stock-default band unchanged. Outside it, reshape the
            // distribution rather than conflating roughness with size/amplitude.
            const float texture_shape = roughness < 0.35F ? (roughness - 0.35F) / 0.35F
                : roughness > 0.65F ? (roughness - 0.65F) / 0.35F : 0.0F;
            if (texture_shape != 0.0F) {
                for (int yy = 0; yy < m.rows; ++yy) {
                    float* row = m.ptr<float>(yy);
                    for (int xx = 0; xx < m.cols; ++xx) {
                        const float v = row[xx];
                        const float energy = v * v;
                        row[xx] = v * (1.0F + 0.9F * texture_shape *
                            (energy / (1.0F + energy) - 0.5F));
                    }
                }
                normalize_zero_mean_unit_variance(m);
            }
#else
            if (roughness > 0.0F) {
                const float p = 1.0F / (0.70F + roughness * 0.55F);
                for (int yy = 0; yy < m.rows; ++yy) {
                    float* row = m.ptr<float>(yy);
                    for (int xx = 0; xx < m.cols; ++xx) {
                        const float v = row[xx];
                        row[xx] = std::copysign(std::pow(std::fabs(v), p), v);
                    }
                }
                normalize_zero_mean_unit_variance(m);
            }
#endif
        };

        // Most colour-grain structure is shared between dye layers. Independent
        // variation remains restrained so it does not turn into RGB speckle.
        const float base_chroma = clampf(effects.grain_chroma_strength * 1.35F, 0.0F, 0.42F);
        const float layer_correlation = std::clamp(effects.grain_layer_correlation, 0.0F, 1.0F);
        const float chroma_mix = base_chroma * std::clamp(0.12F + (1.0F - layer_correlation) * 0.35F, 0.12F, 0.47F);

        // Assemble the R/G/B noise for one octave from its mono + independent chroma tiles.
        const auto assemble = [&](cv::Mat& out_r, cv::Mat& out_g, cv::Mat& out_b,
                                  const cv::Mat& mono, const cv::Mat& ind_r, const cv::Mat& ind_b) {
            if (is_mono) {
                out_r = mono;
                out_g = mono;
                out_b = mono;
            } else {
                out_g = mono;
                out_r = (1.0F - chroma_mix) * mono + chroma_mix * ind_r;
                out_b = (1.0F - chroma_mix) * mono + chroma_mix * ind_b;
                normalize_zero_mean_unit_variance(out_r);
                normalize_zero_mean_unit_variance(out_b);
            }
        };

        // Draw every tile's white noise first, in the original stream order: octave A
        // (mono, ind_r, ind_b), then octave B (detiling, tiled path only, coprime period).
        // The draws are one serial RNG stream; the shaping is independent per tile and
        // was the larger cost (one single-threaded filter2D each, ~0.7 of ~1.2 s at
        // 61 MP), so it runs in parallel. Every tile gets the same arithmetic as before,
        // so the field is bit-identical (test_grain_field_fingerprint).
        const int per_octave = is_mono ? 1 : 3;
        std::vector<cv::Mat> tiles;
        for (int i = 0; i < per_octave; ++i) tiles.push_back(make_standard_normal_mat(gen_h, gen_w, rng));
        if (grain_tiled)
            for (int i = 0; i < per_octave; ++i) tiles.push_back(make_standard_normal_mat(gen_h2, gen_w2, rng));
        parallel_for_index(static_cast<std::ptrdiff_t>(tiles.size()),
            [&](const std::ptrdiff_t i) { shape_tile(tiles[static_cast<std::size_t>(i)]); });
        const auto tile = [&](const int octave, const int index) {
            return index < per_octave ? tiles[static_cast<std::size_t>(octave * per_octave + index)] : cv::Mat();
        };
        assemble(noise_r, noise_g, noise_b, tile(0, 0), tile(0, 1), tile(0, 2));
        if (grain_tiled) assemble(noise_r2, noise_g2, noise_b2, tile(1, 0), tile(1, 1), tile(1, 2));

        // filmic_v5 coarse plane: drawn last so the fine planes keep their draws. Quarter
        // resolution, a kernel at 3x the grain size, unit variance; periodic on the tiled path.
        cv::Mat coarse;
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
        if (effects.grain_on_negative) {
            const int cw = (gen_w + 3) / 4, ch = (gen_h + 3) / 4;
            const cv::Mat coarse_kernel = grain_correlated_research_kernel(effects.grain_size * 3.0F, scale_factor * 0.25F);
            const int ckr = coarse_kernel.rows / 2;
            coarse = make_standard_normal_mat(ch, cw, rng);
            if (grain_tiled) {
                cv::Mat padded;
                cv::copyMakeBorder(coarse, padded, ckr, ckr, ckr, ckr, cv::BORDER_WRAP);
                cv::filter2D(padded, padded, -1, coarse_kernel, cv::Point(-1, -1), 0.0, cv::BORDER_REFLECT101);
                coarse = padded(cv::Rect(ckr, ckr, cw, ch)).clone();
            } else {
                cv::filter2D(coarse, coarse, -1, coarse_kernel, cv::Point(-1, -1), 0.0, cv::BORDER_REFLECT101);
            }
            normalize_zero_mean_unit_variance(coarse);
        }
#endif

        auto data = std::make_shared<GrainFieldData>();
        data->info = {w, h, identity, grain_seed, 0, grain_tiled, false};
        data->correlated = correlated_research;
        data->shape = {cache_key.grain_size_q, cache_key.grain_roughness_q,
            cache_key.grain_chroma_q, cache_key.grain_clumpiness_q,
            cache_key.grain_micro_grit_q, cache_key.grain_layer_correlation_q};
        data->noise_r = noise_r;
        data->noise_g = noise_g;
        data->noise_b = noise_b;
        data->noise_r2 = noise_r2;
        data->noise_g2 = noise_g2;
        data->noise_b2 = noise_b2;
        data->coarse = coarse;
        data->coarse_wrap = grain_tiled;
        const std::array<const cv::Mat*, 7> planes{&noise_r, &noise_g, &noise_b, &noise_r2, &noise_g2, &noise_b2, &coarse};
        for (std::size_t i = 0; i < planes.size(); ++i) {
            bool unique = !planes[i]->empty();
            for (std::size_t j = 0; j < i; ++j)
                if (planes[i]->datastart == planes[j]->datastart) unique = false;
            if (unique) data->info.unique_storage_bytes += planes[i]->total() * planes[i]->elemSize();
        }
        filmic_grain_noise_cache = CacheEntry{cache_key, identity, std::move(data), correlated_research,
            effects.grain_on_negative};
    }
    GrainField field;
    field.data_ = filmic_grain_noise_cache->field;
    return field;
}

GrainField FilmRenderer::project_filmic_grain_field(
    const GrainField& source, const int view_width, const int view_height) const {
    if (!source.data_ || view_width <= 0 || view_height <= 0 ||
        view_width > source.data_->info.full_width || view_height > source.data_->info.full_height)
        throw std::invalid_argument("grain projection requires positive, non-enlarged dimensions");
    const auto& input = *source.data_;
    if (view_width == input.info.full_width && view_height == input.info.full_height) return source;
    struct ProjectionCache {
        std::weak_ptr<const GrainFieldData> source;
        std::shared_ptr<const GrainFieldData> view;
    };
    static thread_local ProjectionCache cache;
    if (cache.source.lock() == source.data_ && cache.view &&
        cache.view->info.full_width == view_width && cache.view->info.full_height == view_height) {
        GrainField result;
        result.data_ = cache.view;
        result.cache_hit_ = true;
        return result;
    }
    // Release the previous projection before allocating its replacement.
    cache = {};
    auto data = std::make_shared<GrainFieldData>();
    data->info = input.info;
    data->info.full_width = view_width;
    data->info.full_height = view_height;
    data->info.tiled = false;
    data->info.unique_storage_bytes = 0;
    data->shape = input.shape;
    data->correlated = input.correlated;
    const double sx = double(input.info.full_width) / view_width;
    const double sy = double(input.info.full_height) / view_height;
    const auto project_plane = [&](const cv::Mat& plane, cv::Mat& output, const bool add) {
        // One bounded tile integral at a time; never materialize a full-source plane.
        cv::Mat integral;
        cv::integral(plane, integral, CV_64F);
        const auto primitive = [&](double x, double y) {
            const double periods_x = std::floor(x / plane.cols);
            const double periods_y = std::floor(y / plane.rows);
            x -= periods_x * plane.cols;
            y -= periods_y * plane.rows;
            const int ix = std::min(int(x), plane.cols - 1);
            const int iy = std::min(int(y), plane.rows - 1);
            const double fx = x - ix, fy = y - iy;
            const auto interpolate = [&](int col, int row, double dx, double dy) {
                return (1-dy) * ((1-dx)*integral.at<double>(row, col) + dx*integral.at<double>(row, col+1)) +
                    dy * ((1-dx)*integral.at<double>(row+1, col) + dx*integral.at<double>(row+1, col+1));
            };
            const double total = integral.at<double>(plane.rows, plane.cols);
            const double row_strip = (1-fx)*integral.at<double>(plane.rows, ix) + fx*integral.at<double>(plane.rows, ix+1);
            const double col_strip = (1-fy)*integral.at<double>(iy, plane.cols) + fy*integral.at<double>(iy+1, plane.cols);
            return periods_x*periods_y*total + periods_y*row_strip + periods_x*col_strip + interpolate(ix, iy, fx, fy);
        };
        if (!add) output.create(view_height, view_width, CV_32F);
        parallel_for_rows(view_height, [&](int y) {
            float* row = output.ptr<float>(y);
            const double top = y*sy, bottom = (y+1)*sy;
            for (int x = 0; x < view_width; ++x) {
                const double left = x*sx, right = (x+1)*sx;
                const float value = float((primitive(right, bottom) - primitive(left, bottom) -
                    primitive(right, top) + primitive(left, top)) / (sx*sy));
                row[x] = add ? (row[x]+value)*0.70710678F : value;
            }
        });
    };
    const std::array<const cv::Mat*, 3> first{&input.noise_r, &input.noise_g, &input.noise_b};
    const std::array<const cv::Mat*, 3> second{&input.noise_r2, &input.noise_g2, &input.noise_b2};
    const std::array<cv::Mat*, 3> output{&data->noise_r, &data->noise_g, &data->noise_b};
    for (int c = 0; c < 3; ++c) {
        if (c > 0 && first[c]->data == first[0]->data && second[c]->data == second[0]->data) {
            *output[c] = *output[0];
            data->noise_variance[c] = data->noise_variance[0];
            continue;
        }
        project_plane(*first[c], *output[c], false);
        if (input.info.tiled) project_plane(*second[c], *output[c], true);
        cv::Scalar mean, deviation;
        cv::meanStdDev(*output[c], mean, deviation);
        data->noise_variance[c] = float(deviation[0]*deviation[0]);
        data->info.unique_storage_bytes += output[c]->total()*output[c]->elemSize();
    }
    if (!input.coarse.empty()) {
        // Quarter-resolution view plane covering the same frame. The box integral keeps its
        // natural variance (like the fine planes), so preview matches a downscaled export.
        const int cvw = (view_width + 3) / 4, cvh = (view_height + 3) / 4;
        const double csx = sx, csy = sy;
        cv::Mat integral;
        cv::integral(input.coarse, integral, CV_64F);
        const cv::Mat& plane = input.coarse;
        const bool wrap = input.coarse_wrap;
        const auto primitive = [&](double x, double y) {
            if (!wrap) {
                x = std::clamp(x, 0.0, double(plane.cols));
                y = std::clamp(y, 0.0, double(plane.rows));
            }
            const double periods_x = std::floor(x / plane.cols);
            const double periods_y = std::floor(y / plane.rows);
            x -= periods_x * plane.cols;
            y -= periods_y * plane.rows;
            const int ix = std::min(int(x), plane.cols - 1);
            const int iy = std::min(int(y), plane.rows - 1);
            const double fx = x - ix, fy = y - iy;
            const auto at = [&](int row, int col) { return integral.at<double>(row, col); };
            const double inner = (1-fy) * ((1-fx)*at(iy, ix) + fx*at(iy, ix+1)) + fy * ((1-fx)*at(iy+1, ix) + fx*at(iy+1, ix+1));
            const double total = at(plane.rows, plane.cols);
            const double row_strip = (1-fx)*at(plane.rows, ix) + fx*at(plane.rows, ix+1);
            const double col_strip = (1-fy)*at(iy, plane.cols) + fy*at(iy+1, plane.cols);
            return periods_x*periods_y*total + periods_y*row_strip + periods_x*col_strip + inner;
        };
        data->coarse.create(cvh, cvw, CV_32F);
        parallel_for_rows(cvh, [&](int y) {
            float* row = data->coarse.ptr<float>(y);
            const double top = y*csy, bottom = (y+1)*csy;
            for (int x = 0; x < cvw; ++x) {
                const double left = x*csx, right = (x+1)*csx;
                double area = (right-left) * (bottom-top);
                if (!wrap) {
                    const double cl = std::clamp(left, 0.0, double(plane.cols)), cr = std::clamp(right, 0.0, double(plane.cols));
                    const double ct = std::clamp(top, 0.0, double(plane.rows)), cb = std::clamp(bottom, 0.0, double(plane.rows));
                    area = std::max((cr-cl) * (cb-ct), 1e-12);
                }
                row[x] = float((primitive(right, bottom) - primitive(left, bottom) -
                    primitive(right, top) + primitive(left, top)) / area);
            }
        });
        data->coarse_wrap = false;
        data->info.unique_storage_bytes += data->coarse.total() * data->coarse.elemSize();
    }
    cache = {source.data_, data};
    GrainField result;
    result.data_ = std::move(data);
    return result;
}

Image FilmRenderer::apply_filmic_grain_region(
    const Image& rgb_linear, const GrainField& field,
    const int origin_x, const int origin_y, const MaterialEffectsPlan& effects) const {
    if (!field.data_ || rgb_linear.channels != 3 || rgb_linear.width <= 0 || rgb_linear.height <= 0)
        throw std::invalid_argument("grain region requires a valid field and nonempty RGB image");
    const auto& data = *field.data_;
    const char* research_env = std::getenv("DFEE_RESEARCH_CORRELATED_GRAIN");
    if (data.correlated != (effects.grain_correlated || (research_env && std::string(research_env) == "1")))
        throw std::invalid_argument("grain model does not match its prepared field");
    if (origin_x < 0 || origin_y < 0 || rgb_linear.width > data.info.full_width ||
        rgb_linear.height > data.info.full_height || origin_x > data.info.full_width - rgb_linear.width ||
        origin_y > data.info.full_height - rgb_linear.height)
        throw std::invalid_argument("grain region is outside the full-frame field");
    const std::array<float, 6> values{effects.grain_size, effects.grain_roughness, effects.grain_chroma_strength,
        effects.grain_clumpiness, effects.grain_micro_grit, effects.grain_layer_correlation};
    for (std::size_t i = 0; i < values.size(); ++i)
        if (!std::isfinite(values[i]) || std::fabs(values[i]) > 1.0e6F ||
            quantize_grain_param(values[i]) != data.shape[i])
            throw std::invalid_argument("grain region shape does not match its prepared field");
    if (effects.grain_strength == 0.0F) return rgb_linear;
    const int h = rgb_linear.height;
    const int w = rgb_linear.width;
    const bool is_mono = effects.grain_chroma_strength <= 0.0F;
    const bool grain_tiled = data.info.tiled;
    const auto& noise_r = data.noise_r;
    const auto& noise_g = data.noise_g;
    const auto& noise_b = data.noise_b;
    const auto& noise_r2 = data.noise_r2;
    const auto& noise_g2 = data.noise_g2;
    const auto& noise_b2 = data.noise_b2;
    Image out(rgb_linear.width, rgb_linear.height, 3);
    // Per-dye-layer amplitude (blue layer slightly grainier) for colour grain only.
    // Monochrome grain must stay truly neutral across channels, so use uniform amplitude.
    constexpr std::array<float, 3> kColorAmpMults{0.97F, 1.00F, 1.05F};
    const std::array<float, 3> kAmpMults = is_mono ? std::array<float, 3>{1.0F, 1.0F, 1.0F} : kColorAmpMults;
    const float pgi_visibility = std::clamp(effects.grain_target_pgi / 40.0F, 0.55F, 1.55F);
    const float stock_visibility = pgi_visibility * std::clamp(0.82F + effects.grain_midtone_response * 0.18F, 0.65F, 1.25F);
    // Spatially uniform: no receptivity / texture-detail term (that spatial
    // gating caused the blotches). Modulated only by each pixel's smooth tone response.
    const float gs = std::max(0.0F, effects.grain_strength);
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
    // Preserve the authored range, then continue its slope instead of letting
    // the same fixed density ceiling erase the upper half of the slider.
    const float bounded_strength = std::min(gs, 2.0F);
    const float upper_strength = std::max(0.0F, bounded_strength - 0.6F);
    const float strength_shaped = bounded_strength <= 0.6F
        ? bounded_strength / (1.0F + 0.6F * bounded_strength)
        : 0.6F / 1.36F + upper_strength / (1.36F * 1.36F);
    const float max_sigma = kGrainMaxSigma + 0.13F * upper_strength;
#else
    const float strength_shaped = gs / (1.0F + 0.6F * gs);
    const float max_sigma = kGrainMaxSigma;
#endif
    const float sigma_base = strength_shaped * kGrainDensitySigma * stock_visibility;
    static const auto kGammaEncodeLut = build_power_lut(1.0F / 2.2F);
    static const auto kDensityFromLinearLut = build_density_from_linear_lut();
    static const auto kLinearFromDensityLut = build_linear_from_density_lut();

    // Stock response is constant for the frame. Keep string dispatch and clamps
    // out of the per-pixel loop, especially for full-resolution RAW exports.
    float shadow_zone_scale = 1.0F;
    float lower_mid_zone_scale = 1.0F;
    float midtone_zone_scale = 1.0F;
    float highlight_zone_scale = 1.0F;
    if (effects.grain_peak_zone == "midtones_heavy") {
        shadow_zone_scale = 0.76F;
        lower_mid_zone_scale = 0.78F;
        midtone_zone_scale = 1.24F;
        highlight_zone_scale = 0.72F;
    } else if (effects.grain_peak_zone == "midtones") {
        shadow_zone_scale = 0.84F;
        lower_mid_zone_scale = 0.90F;
        midtone_zone_scale = 1.12F;
        highlight_zone_scale = 0.76F;
    } else if (effects.grain_peak_zone == "highlights_light") {
        shadow_zone_scale = 0.82F;
        lower_mid_zone_scale = 0.90F;
        midtone_zone_scale = 0.96F;
        highlight_zone_scale = 0.48F;
    }
    const float shadow_response = std::clamp(
        (effects.grain_shadow_response + effects.grain_underexposure_coarsening * 0.20F) * shadow_zone_scale,
        0.0F, 1.5F);
    const float lower_mid_response = std::clamp(effects.grain_midtone_response * lower_mid_zone_scale, 0.0F, 1.5F);
    const float midtone_response = std::clamp(effects.grain_midtone_response * midtone_zone_scale, 0.0F, 1.5F);
    const float highlight_response = std::clamp(
        (effects.grain_highlight_response - effects.grain_overexposure_smoothing * 0.18F) * highlight_zone_scale,
        0.0F, 0.85F);

    const int noise_h = noise_g.rows;   // == h when not tiled -> wrapped indices are identity
    const int noise_w = noise_g.cols;
    const int noise_h2 = grain_tiled ? noise_g2.rows : 1;
    const int noise_w2 = grain_tiled ? noise_g2.cols : 1;
    constexpr float kInvSqrt2 = 0.70710678F;  // keeps unit variance when summing the 2 octaves
    parallel_for_rows(h, [&](const int y) {
        const float* noise_r_row = noise_r.ptr<float>((origin_y + y) % noise_h);
        const float* noise_g_row = noise_g.ptr<float>((origin_y + y) % noise_h);
        const float* noise_b_row = noise_b.ptr<float>((origin_y + y) % noise_h);
        const float* noise_r2_row = grain_tiled ? noise_r2.ptr<float>((origin_y + y) % noise_h2) : nullptr;
        const float* noise_g2_row = grain_tiled ? noise_g2.ptr<float>((origin_y + y) % noise_h2) : nullptr;
        const float* noise_b2_row = grain_tiled ? noise_b2.ptr<float>((origin_y + y) % noise_h2) : nullptr;
        for (int x = 0; x < w; ++x) {
            const int nx = (origin_x + x) % noise_w;
            float nr = noise_r_row[nx];
            float ng = noise_g_row[nx];
            float nb = noise_b_row[nx];
            if (grain_tiled) {
                const int nx2 = (origin_x + x) % noise_w2;
                nr = (nr + noise_r2_row[nx2]) * kInvSqrt2;
                ng = (ng + noise_g2_row[nx2]) * kInvSqrt2;
                nb = (nb + noise_b2_row[nx2]) * kInvSqrt2;
            }
            const std::size_t pixel_index = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
            const std::size_t base = pixel_index * 3U;

            const float input_r = clamp01(rgb_linear.pixels[base + 0]);
            const float input_g = clamp01(rgb_linear.pixels[base + 1]);
            const float input_b = clamp01(rgb_linear.pixels[base + 2]);
            const float luma_linear = 0.2126F * input_r + 0.7152F * input_g + 0.0722F * input_b;
            const float luma_density = sample_unit_lut(kDensityFromLinearLut, luma_linear);
            const float y_gamma = sample_unit_lut(kGammaEncodeLut, luma_linear);

            const float lifted_shadow = smoothstep01((0.42F - y_gamma) / 0.34F);
            const float lower_mid = smoothstep01((y_gamma - 0.16F) / 0.24F) * (1.0F - smoothstep01((y_gamma - 0.58F) / 0.24F));
            const float midtone = smoothstep01((y_gamma - 0.30F) / 0.22F) * (1.0F - smoothstep01((y_gamma - 0.72F) / 0.22F));
            const float highlight = smoothstep01((y_gamma - 0.70F) / 0.22F);
            const float density_mod =
                (0.35F + shadow_response * 0.55F * lifted_shadow + lower_mid_response * 0.95F * lower_mid + midtone_response * 0.55F * midtone) *
                (1.0F - (0.70F - highlight_response) * highlight);
            // Tonal (per-luminance) modulation only; smooth, cannot blotch. No spatial term.
            // Clear highlights and blocked shadows remain quiet. This envelope
            // is signal-dependent but never tied to neighbouring image detail.
            const float clear_highlight_taper = smoothstep01(0.16F, 0.60F, luma_density);
            const float blocked_shadow_taper = 1.0F - smoothstep01(3.00F, 5.00F, luma_density);
            const float sigma_luma = std::min(
                max_sigma,
                sigma_base * std::max(0.0F, density_mod) *
                    clear_highlight_taper * blocked_shadow_taper);

            const auto apply_density_grain = [&](const float input, const float noise, const float channel_multiplier, const float variance) {
                if (input <= kGrainDensityFloor || input >= 1.0F - kGrainDensityFloor) {
                    return input;
                }
                const float sigma = sigma_luma * channel_multiplier;
                // +0.5*sigma^2 compensates the log-normal inverse transform,
                // preventing a zero-mean field from visibly darkening a flat patch.
                const float adjusted_density = sample_unit_lut(kDensityFromLinearLut, input) + sigma * noise + 0.5F * sigma * sigma * variance;
                return clamp01(sample_density_lut(kLinearFromDensityLut, adjusted_density));
            };

            out.pixels[base + 0] = apply_density_grain(input_r, nr, kAmpMults[0], data.noise_variance[0]);
            out.pixels[base + 1] = apply_density_grain(input_g, ng, kAmpMults[1], data.noise_variance[1]);
            out.pixels[base + 2] = apply_density_grain(input_b, nb, kAmpMults[2], data.noise_variance[2]);
        }
    });

    return out;
}
