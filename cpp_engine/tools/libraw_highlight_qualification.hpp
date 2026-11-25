// Offline qualification of actual decoder ordering; no reconstruction algorithm here.
namespace highlight_qualification {
using dfee::dcp::HighlightReference;

Json difference(const cv::Mat& candidate, const cv::Mat& control, const cv::Mat& observed) {
    require(candidate.type() == CV_32FC3 && candidate.size() == control.size()
        && observed.size() == control.size(), "qualification geometry mismatch");
    std::array<std::uint64_t, 4> changed{}, pixels{};
    double sum = 0, maximum = 0, non_ceiling_maximum = 0;
    cv::Point worst;
    for (int y = 0; y < control.rows; ++y) {
        for (int x = 0; x < control.cols; ++x) {
            const auto a = candidate.at<cv::Vec3f>(y,x), b = control.at<cv::Vec3f>(y,x);
            const auto source = observed.at<cv::Vec3f>(y,x);
            const int category = (source[0] >= 1) + (source[1] >= 1) + (source[2] >= 1);
            ++pixels[category];
            for (int c = 0; c < 3; ++c) {
                const double error = std::abs(double(a[c]) - b[c]);
                require(std::isfinite(error), "nonfinite qualification result");
                changed[category] += error > 0;
                sum += error;
                maximum = std::max(maximum, error);
                if (!category && error > non_ceiling_maximum) {
                    non_ceiling_maximum = error;
                    worst = {x,y};
                }
            }
        }
    }
    return {{"changed_channels_by_observed_ceiling_count", changed}, {"pixels_by_observed_ceiling_count", pixels},
        {"mean_abs_camera_delta", sum / (3 * control.total())}, {"max_abs_camera_delta", maximum},
        {"non_ceiling_max_abs_camera_delta", non_ceiling_maximum}, {"worst_non_ceiling_xy", {worst.x,worst.y}},
        {"decoded_non_ceiling_is_sensor_reliability_proof", false}};
}

Json synthetic() {
    Json report{{"schema", "dfee.highlight-qualification-synthetic.v1"}, {"status", "complete"},
        {"authored_not_measured", true}, {"cases", Json::array()}};
    constexpr int size = 192;
    constexpr unsigned black = 256, range = 4095;
    const cv::Rect interior(16,16,size-32,size-32);
    const std::array<cv::Vec3d, 7> colors{cv::Vec3d(.7,.05,.7), {.99,.05,.99}, {.99,.99,.99},
        {.05,.2,.99}, {.99,.25,.05}, {.55,.35,.22}, {0,0,0}};
    const std::array<const char*, 7> labels{"moderate_magenta", "near_ceiling_magenta", "near_ceiling_equal_codes",
        "near_ceiling_blue", "near_ceiling_red", "authored_skin_like", "black"};
    for (const auto white : {std::array<double,3>{.5,1,.6}, std::array<double,3>{.85,1,.35}}) {
        for (int k = 0; k < int(colors.size()) + 4; ++k) {
            const bool boundary = k >= int(colors.size());
            const int phase = boundary ? k - int(colors.size()) : 0;
            std::vector<std::uint16_t> codes(size * size);
            for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
                const auto value = boundary ? (x < size/2 + phase ? cv::Vec3d(.99,.05,.99)
                    : cv::Vec3d(1.4,2.8,1.68)) : colors[k];
                const int c = y % 2 ? (x % 2 ? 2 : 1) : (x % 2 ? 1 : 0);
                codes[y * size + x] = static_cast<std::uint16_t>(black + std::lround(std::min(value[c],1.) * range));
            }
            const auto unchanged = codes;
            std::string error;
            auto control = dfee::dcp::decode_bayer_highlight_reference(codes,size,size,black+range,black,
                HighlightReference{white,false},error);
            require(control.has_value(), error);
            auto rebuild = dfee::dcp::decode_bayer_highlight_reference(codes,size,size,black+range,black,
                HighlightReference{white,true},error);
            require(rebuild.has_value(), error);
            require(codes == unchanged, "decoder changed authored CFA input");
            const auto control_meta = Json::parse(control->decode_context_json);
            const auto rebuild_meta = Json::parse(rebuild->decode_context_json);
            require(control_meta["postprocess_maximum"] == range && rebuild_meta["postprocess_maximum"] == range,
                "authored black-corrected denominator changed");
            auto metrics = difference(rebuild->camera,control->camera,control->camera);
            metrics["label"] = boundary ? "clipped_neutral_next_to_valid_magenta" : labels[k];
            metrics["edge_phase"] = phase;
            metrics["camera_white"] = white;
            const auto control_mean = cv::mean(control->camera(interior));
            const auto rebuild_mean = cv::mean(rebuild->camera(interior));
            metrics["control_mean_interior"] = {control_mean[0],control_mean[1],control_mean[2]};
            metrics["rebuild_mean_interior"] = {rebuild_mean[0],rebuild_mean[1],rebuild_mean[2]};
            if (!boundary) {
                double truth_error = 0;
                const auto mean = cv::mean(control->camera(interior));
                for (int c = 0; c < 3; ++c) truth_error = std::max(truth_error,std::abs(mean[c]-colors[k][c]));
                require(truth_error < .001, "control lost valid authored color or scaling");
                metrics["control_max_mean_error_against_known_unclipped_truth"] = truth_error;
                const auto actual_gains = control_meta["postprocess_pre_mul"].get<std::array<double,4>>();
                const double tolerance = 2 / (65535 * *std::min_element(actual_gains.begin(),actual_gains.end()));
                const double alteration = cv::norm(rebuild->camera(interior),control->camera(interior),cv::NORM_INF);
                metrics["two_staged_code_tolerance"] = tolerance;
                metrics["valid_color_preservation_pass"] = alteration <= tolerance;
                metrics["valid_color_max_abs_alteration"] = alteration;
                if (k == 6) require(cv::norm(rebuild->camera,cv::NORM_INF) == 0, "rebuild changed exact black");
            } else {
                const cv::Rect valid_side(16,16,size/2-32,size-32);
                metrics["valid_side_max_abs_alteration"] = cv::norm(rebuild->camera(valid_side),
                    control->camera(valid_side),cv::NORM_INF);
                metrics["edge_profiles"] = Json::array();
                for (int offset = -12; offset <= 12; ++offset) {
                    const cv::Rect column(size/2+phase+offset,16,1,size-32);
                    const auto a = cv::mean(control->camera(column)), b = cv::mean(rebuild->camera(column));
                    metrics["edge_profiles"].push_back({{"offset",offset},
                        {"control",{a[0],a[1],a[2]}},{"rebuild",{b[0],b[1],b[2]}}});
                }
            }
            report["cases"].push_back(metrics);
        }
    }
    int failures = 0;
    for (const auto& item : report["cases"])
        if (item.contains("valid_color_preservation_pass") && !item["valid_color_preservation_pass"].get<bool>()) ++failures;
    report["failed_valid_color_controls"] = failures;
    report["automatic_policy_decision"] = failures ? "reject_unmasked_rebuild" : "hold_pending_real_review";
    return report;
}

void run(const fs::path& source, const fs::path& output) {
    require(fs::is_regular_file(source) && !fs::exists(output), "source missing or output exists");
    dfee::research::check_storage(output,40ULL * 1024 * 1024);
    require(fs::create_directory(output), "cannot create qualification output");
    std::string error;
    auto observed = dfee::dcp::decode_raw(source,false,error,true);
    require(observed.has_value(), error);
    const auto path = dfee::dcp::find_adobe_standard(observed->unique_camera_model,observed->make,observed->model,nullptr,"v2");
    auto profile = path ? dfee::dcp::load_dcp(*path) : observed->fallback_profile;
    if (!profile) profile = observed->fallback_profile;
    require(profile.has_value(), "no qualification camera profile");
    auto baseline = dfee::dcp::develop_scene_linear(*observed,*profile);
    const auto context = Json::parse(baseline.context_json);
    const auto white = context.at("camera_white_applied").get<std::array<double,3>>();
    const auto matrix = baseline.camera_to_working;
    baseline.rgb.release();
    std::clog << "highlight_qualification:early_control\n";
    auto control = dfee::dcp::decode_raw_highlight_reference(source,HighlightReference{white,false},error);
    require(control.has_value(), error);
    std::clog << "highlight_qualification:early_rebuild\n";
    auto rebuild = dfee::dcp::decode_raw_highlight_reference(source,HighlightReference{white,true},error);
    require(rebuild.has_value(), error);
    auto delta = difference(rebuild->camera,control->camera,observed->camera);
    const auto point = select(observed->camera).points.front();
    const auto worst = delta["worst_non_ceiling_xy"].get<std::array<int,2>>();
    const auto crop = [&](cv::Point p) {
        return cv::Rect(std::clamp(p.x-192,0,observed->camera.cols-384),
                        std::clamp(p.y-192,0,observed->camera.rows-384),384,384);
    };
    const std::array<cv::Rect,2> rects{crop(point),crop({worst[0],worst[1]})};
    Json report{{"schema", "dfee.highlight-qualification-input.v1"}, {"status", "running"},
        {"context", context}, {"methods", Json::object()}, {"point_xy", {point.x,point.y}},
        {"rects", {{rects[0].x,rects[0].y,384,384},{rects[1].x,rects[1].y,384,384}}},
        {"rebuild_minus_early_control", delta},
        {"early_control_minus_observed", difference(control->camera,observed->camera,observed->camera)},
        {"control_decode", Json::parse(control->decode_context_json)},
        {"rebuild_decode", Json::parse(rebuild->decode_context_json)}, {"app_changed", false}, {"scene_ev", 0}};
    const auto emit = [&](const std::string& name, const cv::Mat& scene) {
        Json artifacts;
        for (int i = 0; i < 2; ++i) {
            const auto role = i == 0 ? "highlight" : "changed_non_ceiling";
            const auto filename = name + "_" + role + ".pfm";
            write(output,filename,scene(rects[i]));
            artifacts[role] = filename;
        }
        cv::Mat overview;
        const double scale = std::min(1.,768. / std::max(scene.rows,scene.cols));
        cv::resize(scene,overview,{},scale,scale,cv::INTER_AREA);
        write(output,name + "_overview.pfm",overview);
        artifacts["overview"] = name + "_overview.pfm";
        report["methods"][name] = {{"artifacts", artifacts}, {"point_prophoto", rgb(scene.at<cv::Vec3f>(point))}};
    };
    for (const auto& entry : {std::pair{"early_control",&*control}, std::pair{"early_rebuild",&*rebuild}}) {
        auto scene = dfee::dcp::develop_scene_linear(*entry.second,*profile);
        require(scene.camera_to_working == matrix, "characterization changed between methods");
        emit(entry.first,scene.rgb);
    }
    control.reset(); rebuild.reset();
    baseline = dfee::dcp::develop_scene_linear(*observed,*profile);
    emit("technical_control",baseline.rgb);
    baseline.rgb.release();
    Json staging;
    const auto gain = method_eval::gains(white);
    const auto codes = method_eval::pack(observed->camera,gain,staging);
    method_eval::Kernel kernel(observed->camera.size(),codes,gain);
    kernel.apply(5);
    const auto late = method_eval::working(kernel,gain,matrix);
    emit("late_rebuild",late);
    report["late_staging"] = staging;
    report["status"] = "complete";
    method_eval::save(output/"report.json",report);
}
} // namespace highlight_qualification
