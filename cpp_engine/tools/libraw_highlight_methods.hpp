// Experimental harness only: call the installed, unmodified LibRaw CPU kernels.
namespace method_eval {
using Codes = std::vector<std::array<ushort,4>>;
constexpr std::array<int,3> modes{1,2,5};
constexpr std::array<const char*,3> names{"quantized_control","libraw_blend_2","libraw_rebuild_5"};

void save(const fs::path& path, const Json& report) {
    std::ofstream stream(path);
    stream << report.dump(2) << '\n'; stream.close();
    require(bool(stream), "method report write failed");
}

std::array<float,4> gains(const std::array<double,3>& white) {
    std::array<float,4> result{};
    double maximum = 0;
    for (double w : white) { require(std::isfinite(w) && w > 0, "invalid camera neutral"); maximum = std::max(maximum,1/w); }
    for (int c=0;c<3;++c) result[c] = static_cast<float>(1/(white[c]*maximum));
    result[3] = result[1];
    return result;
}

Codes pack(const cv::Mat& camera, const std::array<float,4>& gain, Json& metrics) {
    require(camera.type()==CV_32FC3 && cv::checkRange(camera),"invalid camera buffer");
    double minimum=0, maximum=0;
    cv::minMaxLoc(camera.reshape(1),&minimum,&maximum);
    require(minimum>=0 && maximum<=1,
        "harness accepts bounded existing decoded RGB only; no implicit HDR clamp");
    Codes codes(camera.total());
    std::array<double,3> error{}, bound{};
    for(int c=0;c<3;++c) bound[c]=1/(65535.*gain[c]);
    for(int y=0;y<camera.rows;++y) for(int x=0;x<camera.cols;++x) {
        const auto p=camera.at<cv::Vec3f>(y,x);
        auto& code=codes[std::size_t(y)*camera.cols+x];
        for(int c=0;c<3;++c) {
            // Truncate like LibRaw's integer scaling, not nearest rounding at its clip boundary.
            code[c]=static_cast<ushort>(std::clamp(double(p[c])*gain[c]*65535.,0.,65535.));
            error[c]=std::max(error[c],std::abs(code[c]/(65535.*gain[c])-p[c]));
        }
    }
    for(int c=0;c<3;++c) require(error[c]<=bound[c]+1e-12,"WB staging round-trip exceeds one code unit");
    metrics={{"unbalanced_camera_roundtrip_max_abs_rgb",error},{"one_code_unit_rgb",bound},
        {"normalized_wb_gains",gain},{"rounding","nonnegative truncation"},
        {"measured_exposure_recovered",false}};
    return codes;
}

class Kernel : public LibRaw {
public:
    Kernel(cv::Size size, const Codes& input, const std::array<float,4>& gain) {
        require(std::string(LibRaw::version())=="0.22.1-Release","unqualified LibRaw version");
        require(size.width>0 && size.height>0 && size.width<=65535 && size.height<=65535 &&
            input.size()==std::size_t(size.area()),"invalid method buffer geometry");
        imgdata.sizes.width=imgdata.sizes.iwidth=static_cast<ushort>(size.width);
        imgdata.sizes.height=imgdata.sizes.iheight=static_cast<ushort>(size.height);
        imgdata.idata.colors=3;
        libraw_internal_data.internal_output_params.shrink=0;
        for(int c=0;c<4;++c) imgdata.color.pre_mul[c]=gain[c];
        imgdata.image=static_cast<ushort(*)[4]>(this->calloc(input.size(),sizeof(*imgdata.image)));
        require(imgdata.image!=nullptr,"method buffer allocation failed");
        std::memcpy(imgdata.image,input.data(),input.size()*sizeof(*imgdata.image));
    }
    void apply(int mode) {
        imgdata.params.highlight=mode;
        if(mode==2) blend_highlights();
        else if(mode==5) recover_highlights();
        else require(mode==1,"unsupported fixed evaluation method");
    }
};

cv::Vec3d unpack(const ushort* code, const std::array<float,4>& gain) {
    return {code[0]/(65535.*gain[0]),code[1]/(65535.*gain[1]),code[2]/(65535.*gain[2])};
}

Json delta(const Kernel& kernel, const Codes& control, const std::array<float,4>& gain,
           const std::vector<uchar>& ceiling_count) {
    std::array<std::uint64_t,4> changed{}, pixels{};
    double sum=0,maximum=0;
    std::uint64_t above_one=0;
    for(std::size_t i=0;i<control.size();++i) {
        const int category=ceiling_count[i]; ++pixels[category];
        const auto p=unpack(kernel.imgdata.image[i],gain);
        const auto before=unpack(control[i].data(),gain);
        for(int c=0;c<3;++c) {
            changed[category]+=kernel.imgdata.image[i][c]!=control[i][c];
            const double error=std::abs(p[c]-before[c]); sum+=error; maximum=std::max(maximum,error);
            above_one+=p[c]>1;
        }
    }
    return {{"changed_channels_by_original_decoded_ceiling_count_0_1_2_3",changed},
        {"pixels_by_original_decoded_ceiling_count_0_1_2_3",pixels},
        {"camera_mean_abs_delta_from_matched_control",sum/(3*control.size())},
        {"camera_max_abs_delta_from_matched_control",maximum},{"estimated_camera_channels_above_one",above_one},
        {"non_ceiling_is_sensor_reliability_proof",false}};
}

cv::Mat working(const Kernel& kernel, const std::array<float,4>& gain, const dfee::dcp::Mat3& matrix) {
    cv::Mat image(kernel.imgdata.sizes.height,kernel.imgdata.sizes.width,CV_32FC3);
    for(int y=0;y<image.rows;++y) for(int x=0;x<image.cols;++x) {
        const auto p=unpack(kernel.imgdata.image[std::size_t(y)*image.cols+x],gain);
        cv::Vec3d q{};
        for(int c=0;c<3;++c) for(int j=0;j<3;++j) q[c]+=matrix[3*c+j]*p[j];
        image.at<cv::Vec3f>(y,x)=cv::Vec3f(q);
    }
    require(cv::checkRange(image),"nonfinite kernel development");
    return image;
}

Json self_test() {
    const std::array<double,3> white{.5,1,.6};
    const auto gain=gains(white);
    const std::array<cv::Vec3d,11> known{cv::Vec3d{.09,.18,.108},{.45,.9,.54},{.75,1.5,.9},
        {1,2,1.2},{.7,.25,.05},{.05,.2,.8},{.7,.05,.7},{0,0,0},
        {1.4,.5,.1},{.1,.4,1.6},{1.4,.1,1.4}};
    const std::array<const char*,11> labels{"neutral_low","neutral_high","neutral_partial_clip",
        "neutral_full_ceiling","valid_red","valid_blue","valid_magenta","black",
        "clipped_red","clipped_blue","clipped_magenta"};
    cv::Mat input(96,96*int(known.size()),CV_32FC3);
    std::vector<uchar> category(input.total());
    for(int y=0;y<input.rows;++y) for(int x=0;x<input.cols;++x) {
        const auto p=known[x/96];
        auto& q=input.at<cv::Vec3f>(y,x);
        for(int c=0;c<3;++c) { q[c]=static_cast<float>(std::min(p[c],1.)); category[std::size_t(y)*input.cols+x]+=p[c]>=1; }
    }
    Json staging;
    const auto code=pack(input,gain,staging), unchanged=code;
    Json report{{"schema","dfee.libraw-highlight-kernel-synthetic.v1"},{"status","complete"},
        {"authored_not_measured",true},{"staging",staging},{"methods",Json::object()}};
    for(int i=0;i<3;++i) {
        Kernel kernel(input.size(),code,gain); kernel.apply(modes[i]);
        auto metrics=delta(kernel,code,gain,category);
        if(i==0) require(metrics["camera_max_abs_delta_from_matched_control"]==0,"control buffer changed");
        for(int k=0;k<int(known.size());++k) {
            cv::Vec3d mean{};
            double error=0;
            for(int y=12;y<84;++y) for(int x=k*96+12;x<k*96+84;++x) {
                const auto p=unpack(kernel.imgdata.image[std::size_t(y)*input.cols+x],gain);
                mean+=p; error+=cv::norm(p-known[k],cv::NORM_L1)/3;
            }
            mean/=72*72;
            if(k==7) require(mean==cv::Vec3d(0,0,0),"method changed exact black");
            metrics["patches"].push_back({{"patch",k},{"label",labels[k]},
                {"known_camera",{known[k][0],known[k][1],known[k][2]}},
                {"estimated_mean_camera",{mean[0],mean[1],mean[2]}},{"mean_abs_error_against_authored_truth",error/(72*72)}});
        }
        report["methods"][names[i]]=metrics;
    }
    require(code==unchanged,"kernel mutated retained common input");
    report["common_input_unchanged"]=true;
    return report;
}

void run(const fs::path& source, const fs::path& output) {
    require(fs::is_regular_file(source)&&!fs::exists(output),"source missing or output exists");
    dfee::research::check_storage(output,24ULL*1024*1024);
    require(fs::create_directory(output),"cannot create method output");
    std::string error;
    auto raw=dfee::dcp::decode_raw(source,false,error,true); require(raw.has_value(),error);
    const auto path=dfee::dcp::find_adobe_standard(raw->unique_camera_model,raw->make,raw->model,nullptr,"v2");
    auto profile=path?dfee::dcp::load_dcp(*path):raw->fallback_profile;
    if(!profile) profile=raw->fallback_profile;
    require(profile.has_value(),"no method-evaluation camera profile");
    auto technical=dfee::dcp::develop_scene_linear(*raw,*profile);
    const auto context=Json::parse(technical.context_json);
    const auto white=context.at("camera_white_applied").get<std::array<double,3>>();
    const auto gain=gains(white);
    const auto matrix=technical.camera_to_working;
    technical.rgb.release();
    const auto selection=select(raw->camera);
    const auto point=selection.points.front();
    const cv::Size size=raw->camera.size();
    const cv::Rect rect(std::clamp(point.x-192,0,size.width-384),std::clamp(point.y-192,0,size.height-384),384,384);
    std::vector<uchar> category(raw->camera.total());
    for(int y=0;y<size.height;++y) for(int x=0;x<size.width;++x) for(int c=0;c<3;++c)
        category[std::size_t(y)*size.width+x]+=raw->camera.at<cv::Vec3f>(y,x)[c]>=1;
    Json report{{"schema","dfee.libraw-highlight-kernel-input.v1"},{"status","running"},
        {"context",context},{"source",source.string()},{"libraw_version",LibRaw::version()},
        {"common_input","existing full decoded camera RGB; no changed decoder settings"},
        {"kernel_domain","WB-balanced 16-bit camera coordinates; undo gains before unchanged DCP matrix"},
        {"end_to_end_libraw_mode_comparison",false},{"method_parameters_fixed",true},
        {"point_xy",{point.x,point.y}},{"rect_xywh",{rect.x,rect.y,384,384}},
        {"scene_ev",0},{"app_changed",false},{"methods",Json::object()}};
    const auto codes=pack(raw->camera,gain,report["staging"]);
    raw.reset();
    const double scale=std::min(1.,768./std::max(size.width,size.height));
    for(int i=0;i<3;++i) {
        std::clog<<"highlight_methods:"<<names[i]<<":start\n";
        const auto start=std::chrono::steady_clock::now();
        Kernel kernel(size,codes,gain); kernel.apply(modes[i]);
        auto metrics=delta(kernel,codes,gain,category);
        metrics["kernel_and_staging_seconds"]=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        auto scene=working(kernel,gain,matrix);
        const std::string prefix(names[i]);
        write(output,prefix+"_crop.pfm",scene(rect));
        cv::Mat overview;
        cv::resize(scene,overview,{},scale,scale,cv::INTER_AREA);
        write(output,prefix+"_overview.pfm",overview);
        metrics["crop"]=prefix+"_crop.pfm"; metrics["overview"]=prefix+"_overview.pfm";
        metrics["point_prophoto"]=rgb(scene.at<cv::Vec3f>(point));
        report["methods"][prefix]=metrics;
        save(output/"report.json",report);
    }
    report["status"]="complete";
    save(output/"report.json",report);
}
} // namespace method_eval
