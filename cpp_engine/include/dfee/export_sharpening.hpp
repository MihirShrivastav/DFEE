#pragma once

// Output sharpening choices for export (kept free of OpenCV so bridge_types stays light).
namespace dfee {

enum class SharpenMedium { None, Screen, Matte, Glossy };
enum class SharpenAmount { Low, Standard, High };

struct OutputSharpening {
    SharpenMedium medium = SharpenMedium::None;
    SharpenAmount amount = SharpenAmount::Standard;
};

}  // namespace dfee
