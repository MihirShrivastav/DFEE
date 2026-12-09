#pragma once

// Export metadata: which capture details travel with the photo, and the EXIF block
// (a little-endian TIFF structure) that JPEG, PNG and TIFF outputs carry.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dfee {

struct NativeRawMetadata;

struct ExportMetadataSettings {
    bool copy_capture = true;       // camera, lens, exposure and date from the source
    bool include_location = false;  // GPS, only when the source has it
    bool strip_all = false;         // keep only resolution and the colour profile
    std::string artist;
    std::string copyright;
};

struct ExportExifFields {
    std::string make, model, lens, software, description, artist, copyright;
    std::string date_time_original;  // "YYYY:MM:DD HH:MM:SS", empty when unknown
    std::optional<double> exposure_time, f_number, focal_length;
    std::optional<int> iso;
    std::optional<double> gps_lat, gps_lon, gps_alt;  // signed decimal degrees, metres
    int dpi = 300;
};

// Capture values as LibRaw reports them (zero when the file did not record one).
struct RawCaptureFacts {
    float iso = 0.0F;
    float shutter = 0.0F;
    float aperture = 0.0F;
    float focal_length = 0.0F;
    bool gps_parsed = false;
    std::array<float, 3> latitude{};   // degrees, minutes, seconds
    std::array<float, 3> longitude{};
    char latitude_ref = 'N';
    char longitude_ref = 'E';
    float altitude = 0.0F;
    int altitude_ref = 0;  // 1 = below sea level
};

// Sets the capture values and their *_known flags, and the signed GPS position.
// Values the file did not record keep their defaults and stay unknown.
void apply_raw_capture_facts(NativeRawMetadata& metadata, const RawCaptureFacts& facts);

// Only values the source really recorded are filled; nothing is invented.
ExportExifFields exif_fields_for(const NativeRawMetadata& source, const ExportMetadataSettings& settings,
                                 const std::string& film_name, const std::string& software, int dpi);

// "II*\0", IFD0, then the Exif IFD and GPS IFD when they have entries.
std::vector<std::uint8_t> build_exif_tiff(const ExportExifFields& fields);

}  // namespace dfee
