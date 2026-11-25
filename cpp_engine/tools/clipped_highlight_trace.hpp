// Offline diagnostics used only by dfee_exposure_audit's explicit trace flag.
namespace highlight_trace {

Json rgb(const cv::Vec3d& value) { return {value[0], value[1], value[2]}; }

cv::Vec3d transform(const dfee::dcp::Mat3& matrix, const cv::Vec3d& value) {
    cv::Vec3d result{};
    for (int c = 0; c < 3; ++c)
        for (int j = 0; j < 3; ++j) result[c] += matrix[c * 3 + j] * value[j];
    return result;
}

Json synthetic(const dfee::dcp::RawInput& input, const dfee::dcp::Profile& profile,
               const std::array<double, 3>& white, const dfee::dcp::Mat3& matrix) {
    // These are known authored camera exposures, NOT inferred lamp radiance.
    const std::array<double, 13> exposures{0, .18, .5, .999, 1, 1.01, 1.1, 1.5, 1.71, 1.86, 2, 4, 8};
    const std::array<cv::Vec3d, 4> colors{cv::Vec3d{1, 1, 1}, {.9, .18, .1}, {.1, .2, .9}, {.9, .1, .9}};
    auto authored = input;
    authored.camera = cv::Mat(1, int(exposures.size() * colors.size() * 2), CV_32FC3);
    Json rows = Json::array();
    int index = 0;
    for (int color = 0; color < int(colors.size()); ++color)
        for (double exposure : exposures) {
            cv::Vec3d known{}, clipped{};
            Json clipped_channels = Json::array();
            for (int c = 0; c < 3; ++c) {
                known[c] = exposure * white[c] * colors[color][c];
                clipped[c] = std::min(known[c], 1.0);
                if (known[c] > 1) clipped_channels.push_back(c);
            }
            authored.camera.at<cv::Vec3f>(0, index++) = cv::Vec3f(known);
            authored.camera.at<cv::Vec3f>(0, index++) = cv::Vec3f(clipped);
            rows.push_back({{"color_index", color}, {"exposure", exposure}, {"known_camera", rgb(known)},
                {"clipped_camera", rgb(clipped)}, {"clipped_channels", clipped_channels}});
        }
    const auto developed = dfee::dcp::develop_scene_linear(authored, profile);
    auto altered_profile = profile;
    altered_profile.tone_curve = {{0.F, 1.F}, {1.F, 0.F}};
    altered_profile.look = {};
    altered_profile.hue_sat1 = {}; altered_profile.hue_sat2 = {};
    altered_profile.baseline_exposure_offset = 5;
    const auto altered = dfee::dcp::develop_scene_linear(authored, altered_profile);
    require(cv::norm(developed.rgb, altered.rgb, cv::NORM_INF) == 0,
        "technical characterization unexpectedly uses tone/look/baseline");
    double matrix_error = 0, neutral_error = 0;
    int unchanged = 0, changed = 0;
    for (int i = 0; i < int(rows.size()); ++i) {
        const cv::Vec3d known(developed.rgb.at<cv::Vec3f>(0, i * 2));
        const cv::Vec3d clipped(developed.rgb.at<cv::Vec3f>(0, i * 2 + 1));
        const cv::Vec3d camera(authored.camera.at<cv::Vec3f>(0, i * 2));
        matrix_error = std::max(matrix_error, cv::norm(known - transform(matrix, camera)));
        rows[i]["known_prophoto"] = rgb(known);
        rows[i]["clipped_prophoto"] = rgb(clipped);
        rows[i]["prophoto_l2_difference"] = cv::norm(known - clipped);
        const cv::Vec3d clipped_camera(authored.camera.at<cv::Vec3f>(0, i * 2 + 1));
        const double sum = camera[0] + camera[1] + camera[2];
        const double clipped_sum = clipped_camera[0] + clipped_camera[1] + clipped_camera[2];
        rows[i]["camera_chromaticity_l1_difference"] = sum > 0 && clipped_sum > 0
            ? cv::norm(camera / sum - clipped_camera / clipped_sum, cv::NORM_L1) : 0;
        if (rows[i]["clipped_channels"].empty()) {
            require(cv::norm(known - clipped) == 0, "unclipped exposure changed");
            ++unchanged;
            if (rows[i]["color_index"] == 0) {
                const double e = rows[i]["exposure"];
                neutral_error = std::max(neutral_error, cv::norm(known - cv::Vec3d(e, e, e), cv::NORM_INF));
            }
        } else ++changed;
    }
    require(matrix_error < 2e-6 && neutral_error < 1e-3 && unchanged && changed,
        "synthetic characterization or neutral check failed");
    return {{"interpretation", "authored camera exposures; hard channel ceiling one; no demosaic or view"},
        {"color_factors_relative_to_camera_neutral", {{1,1,1}, {.9,.18,.1}, {.1,.2,.9}, {.9,.1,.9}}},
        {"neutral_channel_clip_onsets_exposure", {1 / white[0], 1 / white[1], 1 / white[2]}},
        {"matrix_max_l2_error", matrix_error}, {"unclipped_neutral_max_abs_error", neutral_error},
        {"unclipped_pairs_exact", unchanged}, {"clipped_pairs", changed},
        {"tone_look_baseline_independence_exact", true}, {"samples", rows}};
}

Json select_points(const cv::Mat& camera, const Json& regions) {
    Json points = Json::array();
    const auto select = [&](const std::string& label, const std::string& region, int category) {
        require(regions.contains(region), "trace requires named lamp and control regions");
        const auto rect = region_rect(regions.at(region).get<Bounds>(), camera.cols, camera.rows);
        const cv::Point centre(rect.x + rect.width / 2, rect.y + rect.height / 2);
        double best = std::numeric_limits<double>::infinity();
        cv::Point chosen(-1, -1);
        for (int y = rect.y; y < rect.y + rect.height; ++y)
            for (int x = rect.x; x < rect.x + rect.width; ++x) {
                const auto p = camera.at<cv::Vec3f>(y, x);
                const int ceilings = int(p[0] == 1) + int(p[1] == 1) + int(p[2] == 1);
                if ((category == 3 && ceilings != 3) ||
                    (category == 1 && (ceilings == 0 || ceilings == 3)) ||
                    (category == 0 && (*std::max_element(p.val, p.val + 3) >= .98F))) continue;
                const double distance = double(x - centre.x) * (x - centre.x) + double(y - centre.y) * (y - centre.y);
                if (distance < best) { best = distance; chosen = {x, y}; }
            }
        require(chosen.x >= 0, "no sample meets requested trace category");
        points.push_back({{"label", label}, {"region", region}, {"output_xy", {chosen.x, chosen.y}},
            {"selection", "nearest ROI centre; row-major tie break; decoded ceiling class, not hue"},
            {"camera_rgb", rgb(cv::Vec3d(camera.at<cv::Vec3f>(chosen.y, chosen.x)))}});
    };
    select("lamp_core_all_ceiling", "lamp_core", 3);
    select("lamp_boundary_partial_ceiling", "lamp_core", 1);
    select("lamp_light_unclipped", "lamp_surround", 0);
    select("red_signal_control", "red_signal", 0);
    select("red_sign_control", "no_entry_sign", 0);
    select("blue_sky_control", "blue_sky", 0);
    return points;
}

struct Observer {
    LibRaw* decoder;
    Json* points;
    Json stages = Json::object();
    static int observe(void* context, LibRaw_progress stage, int iteration, int) {
        auto& self = *static_cast<Observer*>(context);
        if (iteration != 0 || (stage != LIBRAW_PROGRESS_SCALE_COLORS &&
            stage != LIBRAW_PROGRESS_PRE_INTERPOLATE && stage != LIBRAW_PROGRESS_CONVERT_RGB)) return 0;
        try {
            const auto& d = self.decoder->imgdata;
            const std::string name = stage == LIBRAW_PROGRESS_SCALE_COLORS ? "before_scale_colors"
                : stage == LIBRAW_PROGRESS_PRE_INTERPOLATE ? "scaled_before_demosaic" : "after_demosaic";
            Json values = Json::array(), footprints = Json::array();
            std::array<unsigned, 4> maxima{};
            for (std::size_t i = 0; i < std::size_t(d.sizes.iwidth) * d.sizes.iheight; ++i)
                for (int c = 0; c < 4; ++c) maxima[c] = std::max(maxima[c], unsigned(d.image[i][c]));
            for (const auto& point : *self.points) {
                const int x = point.at("output_xy")[0], y = point.at("output_xy")[1];
                const auto* p = d.image[std::size_t(y) * d.sizes.iwidth + x];
                values.push_back({p[0], p[1], p[2], p[3]});
                Json codes = Json::array();
                for (const auto& site : point.at("raw_footprint")) {
                    const int sx = site["output_xy"][0], sy = site["output_xy"][1], c = site["channel"];
                    const auto code = d.image[std::size_t(sy) * d.sizes.iwidth + sx][c];
                    if (stage == LIBRAW_PROGRESS_SCALE_COLORS)
                        require(code == site.at("black_corrected_code"), "standalone black trace differs from real decode");
                    codes.push_back(code);
                }
                footprints.push_back(codes);
            }
            self.stages[name] = {{"point_integer_channels", values}, {"actual_integer_channel_maxima", maxima},
                {"footprint_site_codes", footprints},
                {"black", d.color.black}, {"scale_maximum", d.color.maximum},
                {"pre_mul", {d.color.pre_mul[0], d.color.pre_mul[1], d.color.pre_mul[2], d.color.pre_mul[3]}}};
            return 0;
        } catch (...) { return 1; }
    }
};

Json trace_sensor(const fs::path& path, const cv::Mat& camera, Json& points) {
    auto proc = std::make_unique<LibRaw>();
    require(proc->open_file(path.string().c_str()) == LIBRAW_SUCCESS && proc->unpack() == LIBRAW_SUCCESS,
        "trace RAW open/unpack failed");
    auto& d = proc->imgdata;
    const auto original_sizes = d.sizes;
    const auto& inset = original_sizes.raw_inset_crops[0];
    require(d.idata.filters == 9 && original_sizes.flip == 0 && d.rawdata.raw_image,
        "exact trace currently qualifies only unrotated integer X-Trans input");
    require(inset.cwidth && inset.cheight, "trace requires explicit default crop");
    const int left = std::clamp(int(inset.cleft) - int(original_sizes.left_margin), 0, int(original_sizes.width) - 1);
    const int top = std::clamp(int(inset.ctop) - int(original_sizes.top_margin), 0, int(original_sizes.height) - 1);
    auto& p = d.params;
    p.cropbox[0] = left; p.cropbox[1] = top;
    p.cropbox[2] = std::min(int(inset.cwidth), int(original_sizes.width) - left);
    p.cropbox[3] = std::min(int(inset.cheight), int(original_sizes.height) - top);
    p.no_auto_bright = 1; p.use_camera_wb = p.use_auto_wb = 0;
    for (float& mul : p.user_mul) mul = 1;
    p.output_color = 0; p.output_bps = 16; p.gamm[0] = p.gamm[1] = 1; p.highlight = 0;
    Json result{{"libraw_version", LibRaw::version()}, {"metadata_white", d.color.maximum},
        {"channel_descriptor", d.idata.cdesc},
        {"metadata_linear_max", {d.color.linear_max[0], d.color.linear_max[1], d.color.linear_max[2], d.color.linear_max[3]}},
        {"unpack_black", d.color.black},
        {"unpack_cblack", {d.color.cblack[0], d.color.cblack[1], d.color.cblack[2], d.color.cblack[3], d.color.cblack[4], d.color.cblack[5]}},
        {"sensor_saturation_verified", false}, {"source_wb_already_applied", d.color.as_shot_wb_applied != 0}};
    require(std::string(d.idata.cdesc).substr(0, 3) == "RGB", "unexpected camera RGB channel order");
    std::array<std::array<int, 6>, 6> original_phase{};
    for (int y = 0; y < 6; ++y) for (int x = 0; x < 6; ++x)
        original_phase[y][x] = proc->COLOR(y + top / 6 * 6, x + left / 6 * 6);
    require(proc->raw2image_ex(0) == LIBRAW_SUCCESS, "trace raw2image failed");
    require(d.sizes.iwidth == camera.cols && d.sizes.iheight == camera.rows,
        "trace crop differs from decoded geometry");
    const unsigned stride = d.sizes.raw_pitch / sizeof(ushort);
    const int actual_left = d.sizes.left_margin, actual_top = d.sizes.top_margin;
    std::uint64_t mismatches = 0, phase_mismatches = 0;
    for (int y = 0; y < camera.rows; ++y) for (int x = 0; x < camera.cols; ++x) {
        const int c = proc->COLOR(y, x);
        phase_mismatches += c != original_phase[y % 6][x % 6];
        const auto raw = d.rawdata.raw_image[std::size_t(y + actual_top) * stride + x + actual_left];
        mismatches += raw != d.image[std::size_t(y) * camera.cols + x][c];
    }
    require(mismatches == 0 && phase_mismatches == 0, "CFA raw-to-crop registration failed");
    result["geometry"] = {{"output_extent", {camera.cols, camera.rows}}, {"raw_stride_codes", stride},
        {"output_to_raw_offset_xy", {actual_left, actual_top}}, {"requested_crop_visible_xy", {left, top}},
        {"checked_sites", std::uint64_t(camera.total())}, {"code_mismatches", mismatches},
        {"phase_mismatches", phase_mismatches}, {"xtrans_phase_rgb_indices", original_phase},
        {"method", "raw2image_ex(0) full cropped CFA equality; flip zero; no shrink"}};
    for (auto& point : points) {
        const int px = point["output_xy"][0], py = point["output_xy"][1];
        point["raw_xy"] = {px + actual_left, py + actual_top};
        point["raw_footprint"] = Json::array();
        // A local CFA neighborhood, not a claim that three channels were measured at one site.
        for (int y = std::max(0, py - 3); y < std::min(camera.rows, py + 3); ++y)
            for (int x = std::max(0, px - 3); x < std::min(camera.cols, px + 3); ++x) {
                const int c = proc->COLOR(y, x);
                point["raw_footprint"].push_back({{"output_xy", {x,y}}, {"channel", c},
                    {"raw_code", d.rawdata.raw_image[std::size_t(y + actual_top) * stride + x + actual_left]}});
            }
    }
    require(proc->subtract_black() == LIBRAW_SUCCESS, "trace black subtraction failed");
    for (auto& point : points) for (auto& site : point["raw_footprint"]) {
        const int x = site["output_xy"][0], y = site["output_xy"][1], c = site["channel"];
        site["black_corrected_code"] = d.image[std::size_t(y) * camera.cols + x][c];
    }
    Observer observer{proc.get(), &points};
    proc->set_progress_handler(Observer::observe, &observer);
    require(proc->dcraw_process() == LIBRAW_SUCCESS, "trace decode replay failed");
    int error = 0;
    auto* image = proc->dcraw_make_mem_image(&error);
    require(image && image->bits == 16 && image->colors == 3 && image->width == camera.cols &&
        image->height == camera.rows, "trace replay output layout failed");
    std::uint64_t changed = 0;
    for (int y = 0; y < camera.rows; ++y) for (int x = 0; x < camera.cols; ++x)
        for (int c = 0; c < 3; ++c) {
            const auto code = reinterpret_cast<const ushort*>(image->data)[(std::size_t(y) * camera.cols + x) * 3 + c];
            changed += camera.at<cv::Vec3f>(y,x)[c] != static_cast<float>(code * (1.0 / 65535.0));
        }
    LibRaw::dcraw_clear_mem(image);
    require(changed == 0, "instrumented replay differs from existing decoder");
    require(observer.stages.size() == 3, "missing trace stage observations");
    std::uint64_t lut_mismatches = 0;
    for (unsigned i = 0; i < 65536; ++i) lut_mismatches += d.color.curve[i] != i;
    require(lut_mismatches == 0 && !d.color.as_shot_wb_applied, "unexpected output LUT or prior WB");
    result["output_lut_mismatches"] = lut_mismatches;
    result["replay_changed_camera_channels"] = changed;
    result["stages"] = observer.stages;
    result["output_integer_ceiling_rgb"] = {65535,65535,65535};
    result["output_integer_to_camera_scale"] = 1.0 / 65535;
    return result;
}

void write_crop(const fs::path& output, const std::string& filename, const cv::Mat& image) {
    dfee::research::check_storage(output, image.total() * image.elemSize() + 4096);
    cv::Mat bgr;
    cv::cvtColor(image, bgr, cv::COLOR_RGB2BGR);
    require(cv::imwrite((output / filename).string(), bgr), "trace crop write failed");
    const auto restored = cv::imread((output / filename).string(), cv::IMREAD_UNCHANGED);
    require(restored.size() == bgr.size() && restored.type() == bgr.type() &&
        cv::norm(restored, bgr, cv::NORM_INF) == 0, "trace crop round trip failed");
}

Json run(const fs::path& raw_path, const dfee::dcp::RawInput& camera, const dfee::dcp::Profile& profile,
         const dfee::dcp::SceneLinearRaw& technical, const Json& regions, const fs::path& output) {
    const auto context = Json::parse(technical.context_json);
    const auto white = context.at("camera_white_applied").get<std::array<double, 3>>();
    const auto matrix = technical.camera_to_working;
    Json result{{"schema", "dfee.clipped-highlight-trace.v1"}, {"status", "running"},
        {"technical_context", context}, {"correction_applied", false}, {"crops", Json::object()}};
    result["points"] = select_points(camera.camera, regions);
    result["sensor_trace"] = trace_sensor(raw_path, camera.camera, result["points"]);
    for (auto& point : result["points"]) {
        const int x = point["output_xy"][0], y = point["output_xy"][1];
        const cv::Vec3d p(camera.camera.at<cv::Vec3f>(y,x));
        cv::Vec3d wb{}, capped{};
        for (int c = 0; c < 3; ++c) { wb[c] = p[c] / white[c]; capped[c] = std::min(p[c], white[c]); }
        point["wb_only_camera_rgb"] = rgb(wb);
        point["technical_prophoto"] = rgb(cv::Vec3d(technical.rgb.at<cv::Vec3f>(y,x)));
        point["camera_white_cap_prophoto_diagnostic_only"] = rgb(transform(matrix, capped));
    }
    result["synthetic"] = synthetic(camera, profile, white, matrix);
    result["matrix_times_camera_white"] = rgb(transform(matrix, {white[0],white[1],white[2]}));
    result["matrix_times_equal_ceiling"] = rgb(transform(matrix, {1,1,1}));
    for (const auto& point : result["points"]) {
        const std::string label = point["label"];
        const int x = point["output_xy"][0], y = point["output_xy"][1];
        const cv::Rect rect(std::clamp(x - 192, 0, camera.camera.cols - 384),
            std::clamp(y - 192, 0, camera.camera.rows - 384), 384, 384);
        const auto crop = camera.camera(rect);
        cv::Mat cap = crop.clone();
        std::uint64_t changed = 0, unclipped_changed = 0;
        for (int row = 0; row < cap.rows; ++row) for (int col = 0; col < cap.cols; ++col) {
            auto& p = cap.at<cv::Vec3f>(row,col);
            const bool unclipped = p[0] < 1 && p[1] < 1 && p[2] < 1;
            cv::Vec3d q{};
            for (int c = 0; c < 3; ++c) { changed += p[c] > white[c]; unclipped_changed += unclipped && p[c] > white[c];
                q[c] = std::min(double(p[c]), white[c]); }
            p = cv::Vec3f(transform(matrix, q));
        }
        const std::string camera_file = label + "_camera.pfm", technical_file = label + "_technical.pfm",
            cap_file = label + "_cap_only.pfm";
        write_crop(output, camera_file, crop);
        write_crop(output, technical_file, technical.rgb(rect));
        write_crop(output, cap_file, cap);
        result["crops"][label] = {{"output_rect_xywh", {rect.x,rect.y,rect.width,rect.height}},
            {"camera", camera_file}, {"technical", technical_file}, {"cap_only", cap_file},
            {"cap_changed_channels", changed}, {"cap_changed_channels_in_unclipped_pixels", unclipped_changed}};
    }
    result["status"] = "complete";
    return result;
}

} // namespace highlight_trace
