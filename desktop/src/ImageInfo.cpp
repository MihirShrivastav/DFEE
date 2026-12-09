#include "ImageInfo.h"

#include <QDateTime>
#include <QString>

#include <cmath>

QVariantMap imageInfoFromMetadata(const dfee::NativeRawMetadata& md)
{
    QVariantMap m;
    const QString kind = QString::fromStdString(md.input_kind);
    m["inputKind"] = kind;
    // As the photo is oriented: a camera held upright decodes image_height wide.
    const int width = md.axes_swapped ? md.image_height : md.image_width;
    const int height = md.axes_swapped ? md.image_width : md.image_height;
    if (width > 0) m["width"] = width;
    if (height > 0) m["height"] = height;
    if (!md.developer_profile.empty()) m["developerProfile"] = QString::fromStdString(md.developer_profile);
    // Shooting light from the RAW's recorded white balance (drives Scene light).
    if (kind == QLatin1String("developed_raw") && md.scene_cct_k > 0.0F) {
        m["sceneLightKelvin"] = static_cast<int>(std::lround(md.scene_cct_k));
        m["sceneLightTint"] = static_cast<double>(md.scene_tint);
    }
    if (kind == QLatin1String("rendered")) return m;

    const QString make = QString::fromStdString(md.camera_make).trimmed();
    const QString model = QString::fromStdString(md.camera_model).trimmed();
    const QString camera = model.startsWith(make, Qt::CaseInsensitive) ? model
                                                                      : (make + ' ' + model).trimmed();
    if (!camera.isEmpty()) m["camera"] = camera;
    if (!md.lens_model.empty()) m["lens"] = QString::fromStdString(md.lens_model);
    if (md.iso > 0) m["iso"] = md.iso;
    if (!md.shutter_speed_str.empty()) m["shutter"] = QString::fromStdString(md.shutter_speed_str);
    if (md.aperture > 0.0) m["aperture"] = QStringLiteral("f/") + QString::number(md.aperture, 'g', 3);
    if (md.focal_length > 0.0) m["focal"] = QString::number(std::lround(md.focal_length)) + QStringLiteral(" mm");
    if (md.capture_timestamp > 0)
        m["date"] = QDateTime::fromSecsSinceEpoch(md.capture_timestamp).toString(QStringLiteral("yyyy-MM-dd"));
    return m;
}
