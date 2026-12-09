#pragma once

// Include after the LibRaw header. Maps LibRaw's capture values and parsed GPS onto
// RawCaptureFacts so every metadata reader marks recorded values the same way.
#include "dfee/export_exif.hpp"

namespace dfee {

inline RawCaptureFacts capture_facts_from_libraw(const libraw_imgother_t& other) {
    RawCaptureFacts facts;
    facts.iso = other.iso_speed;
    facts.shutter = other.shutter;
    facts.aperture = other.aperture;
    facts.focal_length = other.focal_len;
    const libraw_gps_info_t& gps = other.parsed_gps;
    facts.gps_parsed = gps.gpsparsed != 0;
    for (int i = 0; i < 3; ++i) {
        facts.latitude[i] = gps.latitude[i];
        facts.longitude[i] = gps.longitude[i];
    }
    facts.latitude_ref = gps.latref;
    facts.longitude_ref = gps.longref;
    facts.altitude = gps.altitude;
    facts.altitude_ref = gps.altref;
    return facts;
}

}  // namespace dfee
