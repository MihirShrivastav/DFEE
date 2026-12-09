#include "dfee/export_exif.hpp"

#include "dfee/bridge_types.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace dfee {

namespace {

enum : std::uint16_t { kByte = 1, kAscii = 2, kShort = 3, kLong = 4, kRational = 5, kUndefined = 7 };

struct Entry {
    std::uint16_t tag = 0;
    std::uint16_t type = 0;
    std::uint32_t count = 0;
    std::vector<std::uint8_t> data;
};

void le16(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}

void le32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    le16(out, v & 0xFFFF);
    le16(out, v >> 16);
}

void add_ascii(std::vector<Entry>& ifd, std::uint16_t tag, const std::string& text) {
    if (text.empty()) return;
    Entry e{tag, kAscii, static_cast<std::uint32_t>(text.size() + 1), {}};
    e.data.assign(text.begin(), text.end());
    e.data.push_back(0);
    ifd.push_back(std::move(e));
}

void add_short(std::vector<Entry>& ifd, std::uint16_t tag, std::uint32_t value) {
    Entry e{tag, kShort, 1, {}};
    le16(e.data, value);
    ifd.push_back(std::move(e));
}

void add_rationals(std::vector<Entry>& ifd, std::uint16_t tag, const std::vector<std::pair<std::uint32_t, std::uint32_t>>& values) {
    Entry e{tag, kRational, static_cast<std::uint32_t>(values.size()), {}};
    for (const auto& [num, den] : values) {
        le32(e.data, num);
        le32(e.data, den);
    }
    ifd.push_back(std::move(e));
}

std::pair<std::uint32_t, std::uint32_t> tenths(double v) {
    return {static_cast<std::uint32_t>(std::lround(std::max(v, 0.0) * 10.0)), 10u};
}

std::pair<std::uint32_t, std::uint32_t> exposure_rational(double seconds) {
    // 1/N only when the time really is a whole fraction (1/125, 1/3); otherwise
    // thousandths, so 0.8 s stays 0.8 s rather than 1/1.
    if (seconds < 1.0) {
        const double inverse = 1.0 / seconds;
        const long n = std::max(1L, std::lround(inverse));
        if (std::fabs(inverse - static_cast<double>(n)) / inverse < 0.01) return {1u, static_cast<std::uint32_t>(n)};
        return {static_cast<std::uint32_t>(std::lround(seconds * 1000.0)), 1000u};
    }
    return tenths(seconds);
}

std::vector<std::pair<std::uint32_t, std::uint32_t>> degrees_minutes_seconds(double value) {
    // Work in whole thousandths of a second so rounding carries into minutes and degrees.
    const long long total = std::llround(std::fabs(value) * 3600.0 * 1000.0);
    const long long degrees = total / 3600000LL;
    const long long minutes = (total / 60000LL) % 60LL;
    const long long milliseconds = total % 60000LL;
    return {{static_cast<std::uint32_t>(degrees), 1u},
            {static_cast<std::uint32_t>(minutes), 1u},
            {static_cast<std::uint32_t>(milliseconds), 1000u}};
}

std::uint32_t ifd_size(const std::vector<Entry>& ifd) {
    std::uint32_t size = 2 + 12 * static_cast<std::uint32_t>(ifd.size()) + 4;
    for (const auto& e : ifd) {
        if (e.data.size() > 4) size += static_cast<std::uint32_t>((e.data.size() + 1) & ~std::size_t{1});
    }
    return size;
}

void write_ifd(std::vector<std::uint8_t>& out, std::vector<Entry> ifd) {
    std::sort(ifd.begin(), ifd.end(), [](const Entry& a, const Entry& b) { return a.tag < b.tag; });
    const auto start = static_cast<std::uint32_t>(out.size());
    std::uint32_t overflow = start + 2 + 12 * static_cast<std::uint32_t>(ifd.size()) + 4;
    le16(out, static_cast<std::uint32_t>(ifd.size()));
    std::vector<std::uint8_t> data_area;
    for (const auto& e : ifd) {
        le16(out, e.tag);
        le16(out, e.type);
        le32(out, e.count);
        if (e.data.size() <= 4) {
            std::vector<std::uint8_t> inline_value = e.data;
            inline_value.resize(4, 0);
            out.insert(out.end(), inline_value.begin(), inline_value.end());
        } else {
            le32(out, overflow + static_cast<std::uint32_t>(data_area.size()));
            data_area.insert(data_area.end(), e.data.begin(), e.data.end());
            if (data_area.size() % 2 != 0) data_area.push_back(0);
        }
    }
    le32(out, 0);  // no next IFD
    out.insert(out.end(), data_area.begin(), data_area.end());
}

std::string exif_date(std::int64_t timestamp) {
    if (timestamp <= 0) return {};
    // LibRaw stores the camera's local wall-clock time through mktime; localtime restores it.
    const std::time_t t = static_cast<std::time_t>(timestamp);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &t) != 0) return {};
#else
    if (localtime_r(&t, &local) == nullptr) return {};
#endif
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y:%m:%d %H:%M:%S", &local) == 0) return {};
    return buffer;
}

}  // namespace

void apply_raw_capture_facts(NativeRawMetadata& m, const RawCaptureFacts& f) {
    m.iso_known = f.iso > 0.0F;
    if (m.iso_known) m.iso = static_cast<int>(std::lround(f.iso));
    m.shutter_known = f.shutter > 0.0F;
    if (m.shutter_known) m.shutter_speed = f.shutter;
    m.aperture_known = f.aperture > 0.0F;
    if (m.aperture_known) m.aperture = f.aperture;
    m.focal_known = f.focal_length > 0.0F;
    if (m.focal_known) m.focal_length = f.focal_length;

    const auto decimal = [](const std::array<float, 3>& dms) {
        return static_cast<double>(dms[0]) + static_cast<double>(dms[1]) / 60.0 + static_cast<double>(dms[2]) / 3600.0;
    };
    const double latitude = decimal(f.latitude);
    const double longitude = decimal(f.longitude);
    // An all-zero position is how files without a fix usually read; treat it as missing.
    m.has_gps = f.gps_parsed && (latitude != 0.0 || longitude != 0.0);
    if (!m.has_gps) return;
    m.gps_latitude = (f.latitude_ref == 'S' || f.latitude_ref == 's') ? -latitude : latitude;
    m.gps_longitude = (f.longitude_ref == 'W' || f.longitude_ref == 'w') ? -longitude : longitude;
    m.gps_altitude = f.altitude_ref == 1 ? -static_cast<double>(f.altitude) : static_cast<double>(f.altitude);
}

ExportExifFields exif_fields_for(const NativeRawMetadata& source, const ExportMetadataSettings& settings,
                                 const std::string& film_name, const std::string& software, const int dpi) {
    ExportExifFields f;
    f.dpi = dpi;
    if (settings.strip_all) return f;
    f.software = software;
    f.description = film_name;
    f.artist = settings.artist;
    f.copyright = settings.copyright;
    if (settings.copy_capture) {
        // A rendered (TIFF/PNG) source has no camera; its "Rendered"/"TIFF" labels are not one.
        if (source.input_kind != "rendered") {
            f.make = source.camera_make;
            f.model = source.camera_model;
        }
        f.lens = source.lens_model;
        f.date_time_original = exif_date(source.capture_timestamp);
        if (source.shutter_known && source.shutter_speed > 0.0) f.exposure_time = source.shutter_speed;
        if (source.aperture_known && source.aperture > 0.0) f.f_number = source.aperture;
        if (source.focal_known && source.focal_length > 0.0) f.focal_length = source.focal_length;
        if (source.iso_known && source.iso > 0) f.iso = source.iso;
    }
    if (settings.include_location && source.has_gps) {
        f.gps_lat = source.gps_latitude;
        f.gps_lon = source.gps_longitude;
        if (source.gps_altitude != 0.0) f.gps_alt = source.gps_altitude;
    }
    return f;
}

std::vector<std::uint8_t> build_exif_tiff(const ExportExifFields& f) {
    std::vector<Entry> ifd0;
    std::vector<Entry> exif;
    std::vector<Entry> gps;
    const auto dpi = static_cast<std::uint32_t>(std::clamp(f.dpi, 1, 65535));
    add_ascii(ifd0, 0x010E, f.description);
    add_ascii(ifd0, 0x010F, f.make);
    add_ascii(ifd0, 0x0110, f.model);
    add_rationals(ifd0, 0x011A, {{dpi, 1u}});
    add_rationals(ifd0, 0x011B, {{dpi, 1u}});
    add_short(ifd0, 0x0128, 2);
    add_ascii(ifd0, 0x0131, f.software);
    add_ascii(ifd0, 0x013B, f.artist);
    add_ascii(ifd0, 0x8298, f.copyright);

    if (f.exposure_time) add_rationals(exif, 0x829A, {exposure_rational(*f.exposure_time)});
    if (f.f_number) add_rationals(exif, 0x829D, {tenths(*f.f_number)});
    if (f.iso) add_short(exif, 0x8827, static_cast<std::uint32_t>(std::clamp(*f.iso, 1, 65535)));
    add_ascii(exif, 0x9003, f.date_time_original);
    if (f.focal_length) add_rationals(exif, 0x920A, {tenths(*f.focal_length)});
    add_ascii(exif, 0xA434, f.lens);
    if (!exif.empty()) exif.push_back({0x9000, kUndefined, 4, {'0', '2', '3', '2'}});

    if (f.gps_lat && f.gps_lon) {
        gps.push_back({0x0000, kByte, 4, {2, 3, 0, 0}});
        add_ascii(gps, 0x0001, *f.gps_lat >= 0.0 ? "N" : "S");
        add_rationals(gps, 0x0002, degrees_minutes_seconds(*f.gps_lat));
        add_ascii(gps, 0x0003, *f.gps_lon >= 0.0 ? "E" : "W");
        add_rationals(gps, 0x0004, degrees_minutes_seconds(*f.gps_lon));
        if (f.gps_alt) {
            gps.push_back({0x0005, kByte, 1, {static_cast<std::uint8_t>(*f.gps_alt < 0.0 ? 1 : 0)}});
            add_rationals(gps, 0x0006, {{static_cast<std::uint32_t>(std::lround(std::fabs(*f.gps_alt) * 100.0)), 100u}});
        }
    }

    // Pointer entries are inline LONGs, so every IFD's size is known before the offsets are.
    const std::uint32_t pointer_count = (exif.empty() ? 0u : 1u) + (gps.empty() ? 0u : 1u);
    const std::uint32_t ifd0_size = ifd_size(ifd0) + 12 * pointer_count;
    const std::uint32_t exif_offset = 8 + ifd0_size;
    const std::uint32_t gps_offset = exif_offset + (exif.empty() ? 0u : ifd_size(exif));
    if (!exif.empty()) {
        Entry e{0x8769, kLong, 1, {}};
        le32(e.data, exif_offset);
        ifd0.push_back(std::move(e));
    }
    if (!gps.empty()) {
        Entry e{0x8825, kLong, 1, {}};
        le32(e.data, gps_offset);
        ifd0.push_back(std::move(e));
    }

    std::vector<std::uint8_t> out = {'I', 'I', 42, 0};
    le32(out, 8);
    write_ifd(out, ifd0);
    if (!exif.empty()) write_ifd(out, exif);
    if (!gps.empty()) write_ifd(out, gps);
    return out;
}

}  // namespace dfee
