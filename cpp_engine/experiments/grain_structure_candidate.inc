// Authored TEX-01C approximation, not a calibrated particle or negative-density model.
// Fine minus coarse retains small structure; a bounded coarse term prevents a
// hard high-pass appearance. Combine the terms before filtering to avoid extra planes.
[[nodiscard]] static cv::Mat grain_structure_kernel(float size, float scale, float roughness) {
    const float bounded_size = std::clamp(size, 0.05F, 2.0F);
    const float root_size = std::sqrt(bounded_size);
    // Preserve authored stock sizes; reserve the upper slider for clearly
    // coarser structure without introducing a separate low-frequency noise layer.
    const float upper_size = std::max(0.0F, bounded_size - 0.65F);
    // Retain more stock-sized structure after area reduction, without reversing
    // the size slider's monotonic scale response.
    constexpr float default_scale = 0.14F;
    const float fine_sigma = std::clamp(
        (0.24F + default_scale + 0.16F * root_size + 0.35F * upper_size * upper_size) *
            std::max(scale, 0.35F), 0.30F, 1.80F + 2.0F * upper_size);
    const float coarse_sigma = std::min(fine_sigma * (1.60F + 0.35F * root_size),
        3.20F + 3.5F * upper_size);
    const int radius = static_cast<int>(std::ceil(3.0F * coarse_sigma));
    cv::Mat fine(2 * radius + 1, 2 * radius + 1, CV_32F);
    cv::Mat coarse(fine.size(), CV_32F);
    for (int y = -radius; y <= radius; ++y) {
        for (int x = -radius; x <= radius; ++x) {
            const float squared_distance = static_cast<float>(x * x + y * y);
            fine.at<float>(y + radius, x + radius) = std::exp(-squared_distance / (2.0F * fine_sigma * fine_sigma));
            coarse.at<float>(y + radius, x + radius) = std::exp(-squared_distance / (2.0F * coarse_sigma * coarse_sigma));
        }
    }
    fine /= cv::sum(fine)[0];
    coarse /= cv::sum(coarse)[0];
    const float detail_weight = std::clamp(
        0.82F + 0.08F * std::clamp(roughness, 0.0F, 1.0F) - 0.04F * root_size / std::sqrt(2.0F),
        0.75F, 0.92F);
    cv::Mat kernel = detail_weight * fine + (1.0F - 2.0F * detail_weight) * coarse;
    kernel /= cv::norm(kernel, cv::NORM_L2);
    return kernel;
}

// Research-only positive correlated-noise kernel; coefficients are authored,
// not a calibrated grain-size distribution.
[[nodiscard]] static cv::Mat grain_correlated_research_kernel(float size, float scale) {
    const float bounded_size = std::clamp(size, 0.05F, 2.0F);
    const float upper_size = std::max(0.0F, bounded_size - 0.65F);
    const float sigma = std::clamp((0.35F + 0.35F * std::sqrt(bounded_size) + 0.5F * upper_size * upper_size) *
        std::max(scale, 0.35F), 0.35F, 2.5F);
    const float broad = sigma * 1.8F;
    const int radius = static_cast<int>(std::ceil(3.0F * broad));
    cv::Mat fine(2 * radius + 1, 2 * radius + 1, CV_32F);
    cv::Mat coarse(fine.size(), CV_32F);
    for (int y = -radius; y <= radius; ++y) for (int x = -radius; x <= radius; ++x) {
        const float d = static_cast<float>(x * x + y * y);
        fine.at<float>(y + radius, x + radius) = std::exp(-d / (2.0F * sigma * sigma));
        coarse.at<float>(y + radius, x + radius) = std::exp(-d / (2.0F * broad * broad));
    }
    fine /= cv::sum(fine)[0];
    coarse /= cv::sum(coarse)[0];
    cv::Mat kernel = 0.8F * fine + 0.2F * coarse;
    kernel /= cv::norm(kernel, cv::NORM_L2);
    return kernel;
}
