#include "ExportPrefs.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {
const QString kDefaultTemplate = QStringLiteral("{name}_{film}");
const QStringList kFormats{QStringLiteral("jpeg"), QStringLiteral("png8"), QStringLiteral("png16"), QStringLiteral("tiff"),
                           QStringLiteral("tiff8")};
const QStringList kSizeModes{QStringLiteral("original"), QStringLiteral("dimensions"), QStringLiteral("long"),
                             QStringLiteral("short"),    QStringLiteral("megapixels"), QStringLiteral("percent")};
const QStringList kMedia{QStringLiteral("none"), QStringLiteral("screen"), QStringLiteral("matte"), QStringLiteral("glossy")};
const QStringList kAmounts{QStringLiteral("standard"), QStringLiteral("low"), QStringLiteral("high")};
const QStringList kUnits{QStringLiteral("px"), QStringLiteral("in"), QStringLiteral("cm")};
const QStringList kSides{QStringLiteral("width"), QStringLiteral("height")};
const QStringList kCompressions{QStringLiteral("none"), QStringLiteral("lzw"), QStringLiteral("zip")};

QString oneOf(const QStringList& allowed, const QString& value)
{
    return allowed.contains(value) ? value : allowed.first();
}

// Built-in presets (docs/superpowers/specs/2026-12-09-export-settings-design.md).
QList<QPair<QString, ExportPrefs::Look>> builtInPresets()
{
    ExportPrefs::Look instagram;
    instagram.format = QStringLiteral("jpeg");
    instagram.jpegQuality = 90;
    instagram.sizeMode = QStringLiteral("dimensions");
    instagram.sizeWidth = 1080.0;
    instagram.sizeHeight = 720.0;
    instagram.sharpenMedium = QStringLiteral("screen");

    ExportPrefs::Look web = instagram;
    web.jpegQuality = 85;
    web.sizeMode = QStringLiteral("long");
    web.edgeLength = 2048.0;

    ExportPrefs::Look print;
    print.format = QStringLiteral("tiff");
    print.tiffCompression = QStringLiteral("zip");
    print.sizeMode = QStringLiteral("original");
    print.sharpenMedium = QStringLiteral("none");
    print.colorSpace = ExportPrefs::kWideGamutOffered ? QStringLiteral("adobe_rgb") : QStringLiteral("srgb");

    return {{QStringLiteral("Instagram"), instagram}, {QStringLiteral("Web 2048"), web},
            {QStringLiteral("Print full size"), print}};
}
const QStringList kCollisions{QStringLiteral("number"), QStringLiteral("replace"), QStringLiteral("skip")};

QString normalized(const QString& path)
{
    if (path.trimmed().isEmpty()) return {};
    QString p = QDir::cleanPath(QDir::fromNativeSeparators(path.trimmed()));
    if (p.size() > 3 && p.endsWith(QLatin1Char('/'))) p.chop(1);
    return p;
}

bool samePath(const QString& a, const QString& b)
{
    return normalized(a).compare(normalized(b), Qt::CaseInsensitive) == 0;
}

int indexOfPath(const QStringList& list, const QString& path)
{
    for (int i = 0; i < list.size(); ++i)
        if (samePath(list.at(i), path)) return i;
    return -1;
}
}  // namespace

ExportPrefs::ExportPrefs(const QString& iniPath, QObject* parent)
    : QObject(parent),
      settings_(iniPath.isEmpty() ? std::make_unique<QSettings>()
                                  : std::make_unique<QSettings>(iniPath, QSettings::IniFormat)),
      defaultFolder_(defaultFolderPath())
{
    QSettings& s = *settings_;
    s.beginGroup(QStringLiteral("export"));
    folder_ = normalized(s.value(QStringLiteral("folder")).toString());
    nextToOriginal_ = s.value(QStringLiteral("nextToOriginal"), false).toBool();
    nameTemplate_ = s.value(QStringLiteral("nameTemplate"), kDefaultTemplate).toString();
    const QString collision = s.value(QStringLiteral("collision")).toString();
    collision_ = kCollisions.contains(collision) ? collision : kCollisions.first();
    Look look;
    look.format = s.value(QStringLiteral("format")).toString();
    look.jpegQuality = s.value(QStringLiteral("jpegQuality"), 92).toInt();
    const QJsonObject stored = QJsonDocument::fromJson(s.value(QStringLiteral("look")).toByteArray()).object();
    if (!stored.isEmpty()) {
        look = Look::fromJson(stored);
        look.format = s.value(QStringLiteral("format"), look.format).toString();
        look.jpegQuality = s.value(QStringLiteral("jpegQuality"), look.jpegQuality).toInt();
    }
    look_ = sanitized(look);
    preset_ = s.value(QStringLiteral("preset")).toString();
    presetEdited_ = s.value(QStringLiteral("presetEdited"), false).toBool();
    for (const QJsonValue& v : QJsonDocument::fromJson(s.value(QStringLiteral("presets")).toByteArray()).array()) {
        const QJsonObject o = v.toObject();
        const QString name = o.value(QStringLiteral("name")).toString().trimmed();
        if (!name.isEmpty() && !isBuiltIn(name)) userPresets_.append({name, sanitized(Look::fromJson(o.value(QStringLiteral("look")).toObject()))});
    }
    dpi_ = std::clamp(s.value(QStringLiteral("dpi"), 300).toInt(), 1, 65535);
    for (const QString& f : s.value(QStringLiteral("favorites")).toStringList()) favorites_ << normalized(f);
    for (const QString& r : s.value(QStringLiteral("recents")).toStringList())
        if (QFileInfo(r).isDir()) recents_ << normalized(r);     // drop folders that are gone
    sequence_ = std::max(1, s.value(QStringLiteral("sequence"), 1).toInt());
    s.endGroup();
}

ExportPrefs::~ExportPrefs() = default;

QString ExportPrefs::defaultFolderPath()
{
    const QString overridePath = qEnvironmentVariable("DFEE_EXPORT_DIR");
    if (!overridePath.isEmpty()) return normalized(overridePath);
    return normalized(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) +
                      QStringLiteral("/Film Lab Exports"));
}

void ExportPrefs::save()
{
    QSettings& s = *settings_;
    s.beginGroup(QStringLiteral("export"));
    s.setValue(QStringLiteral("folder"), folder_);
    s.setValue(QStringLiteral("nextToOriginal"), nextToOriginal_);
    s.setValue(QStringLiteral("nameTemplate"), nameTemplate_);
    s.setValue(QStringLiteral("collision"), collision_);
    s.setValue(QStringLiteral("format"), look_.format);
    s.setValue(QStringLiteral("jpegQuality"), look_.jpegQuality);
    s.setValue(QStringLiteral("look"), QJsonDocument(look_.toJson()).toJson(QJsonDocument::Compact));
    s.setValue(QStringLiteral("preset"), preset_);
    s.setValue(QStringLiteral("presetEdited"), presetEdited_);
    QJsonArray presets;
    for (const auto& [name, look] : userPresets_)
        presets.append(QJsonObject{{QStringLiteral("name"), name}, {QStringLiteral("look"), look.toJson()}});
    s.setValue(QStringLiteral("presets"), QJsonDocument(presets).toJson(QJsonDocument::Compact));
    s.setValue(QStringLiteral("dpi"), dpi_);
    s.setValue(QStringLiteral("favorites"), favorites_);
    s.setValue(QStringLiteral("recents"), recents_);
    s.setValue(QStringLiteral("sequence"), sequence_);
    s.endGroup();
    s.sync();
    emit changed();
}

void ExportPrefs::setNameTemplate(const QString& pattern)
{
    if (nameTemplate_ == pattern) return;
    nameTemplate_ = pattern;   // kept verbatim: clearing the field must not snap it back
    save();
}

QString ExportPrefs::effectiveNameTemplate() const
{
    return nameTemplate_.trimmed().isEmpty() ? kDefaultTemplate : nameTemplate_;
}

void ExportPrefs::setCollision(const QString& rule)
{
    const QString value = kCollisions.contains(rule) ? rule : kCollisions.first();
    if (collision_ == value) return;
    collision_ = value;
    save();
}

template <typename T>
void ExportPrefs::setLookValue(T Look::*field, const T& value)
{
    if (look_.*field == value) return;
    look_.*field = value;
    if (!preset_.isEmpty()) presetEdited_ = true;
    save();
}

void ExportPrefs::setFormat(const QString& format) { setLookValue(&Look::format, oneOf(kFormats, format)); }
void ExportPrefs::setJpegQuality(int quality) { setLookValue(&Look::jpegQuality, std::clamp(quality, 1, 100)); }
void ExportPrefs::setSizeMode(const QString& mode) { setLookValue(&Look::sizeMode, oneOf(kSizeModes, mode)); }
void ExportPrefs::setSizeWidth(double width)
{
    // Typing a side makes it the one a locked ratio follows.
    const double value = std::clamp(width, 0.01, 65000.0);
    if (look_.sizeWidth == value && look_.lockedSide == QLatin1String("width")) return;
    look_.sizeWidth = value;
    look_.lockedSide = QStringLiteral("width");
    if (!preset_.isEmpty()) presetEdited_ = true;
    save();
}
void ExportPrefs::setSizeHeight(double height)
{
    // Typing a side makes it the one a locked ratio follows.
    const double value = std::clamp(height, 0.01, 65000.0);
    if (look_.sizeHeight == value && look_.lockedSide == QLatin1String("height")) return;
    look_.sizeHeight = value;
    look_.lockedSide = QStringLiteral("height");
    if (!preset_.isEmpty()) presetEdited_ = true;
    save();
}
void ExportPrefs::setEdgeLength(double length) { setLookValue(&Look::edgeLength, std::clamp(length, 0.01, 65000.0)); }
void ExportPrefs::setSizeUnit(const QString& unit) { setLookValue(&Look::sizeUnit, oneOf(kUnits, unit)); }
void ExportPrefs::setRatioLocked(bool on) { setLookValue(&Look::ratioLocked, on); }
void ExportPrefs::setMegapixels(double megapixels) { setLookValue(&Look::megapixels, std::clamp(megapixels, 0.1, 400.0)); }
void ExportPrefs::setPercent(double percent) { setLookValue(&Look::percent, std::clamp(percent, 1.0, 400.0)); }
void ExportPrefs::setDontEnlarge(bool on) { setLookValue(&Look::dontEnlarge, on); }
void ExportPrefs::setSharpenMedium(const QString& medium) { setLookValue(&Look::sharpenMedium, oneOf(kMedia, medium)); }
void ExportPrefs::setSharpenAmount(const QString& amount) { setLookValue(&Look::sharpenAmount, oneOf(kAmounts, amount)); }
void ExportPrefs::setColorSpace(const QString& space)
{
    // Only sRGB is offered while the pipeline is bounded to sRGB.
    setLookValue(&Look::colorSpace, kWideGamutOffered ? space : QStringLiteral("srgb"));
}
void ExportPrefs::setCopyMetadata(bool on) { setLookValue(&Look::copyMetadata, on); }
void ExportPrefs::setIncludeLocation(bool on) { setLookValue(&Look::includeLocation, on); }
void ExportPrefs::setStripMetadata(bool on) { setLookValue(&Look::stripMetadata, on); }
void ExportPrefs::setArtist(const QString& artist) { setLookValue(&Look::artist, artist); }
void ExportPrefs::setCopyright(const QString& copyright) { setLookValue(&Look::copyright, copyright); }
void ExportPrefs::setJpegLimitOn(bool on) { setLookValue(&Look::jpegLimitOn, on); }
void ExportPrefs::setJpegLimitKb(int kb) { setLookValue(&Look::jpegLimitKb, std::clamp(kb, 20, 100000)); }
void ExportPrefs::setTiffCompression(const QString& compression)
{
    setLookValue(&Look::tiffCompression, oneOf(kCompressions, compression));
}

ExportPrefs::Look ExportPrefs::sanitized(Look l)
{
    l.format = oneOf(kFormats, l.format);
    l.jpegQuality = std::clamp(l.jpegQuality, 1, 100);
    l.sizeMode = oneOf(kSizeModes, l.sizeMode);
    l.sizeWidth = std::clamp(l.sizeWidth, 0.01, 65000.0);
    l.sizeHeight = std::clamp(l.sizeHeight, 0.01, 65000.0);
    l.lockedSide = oneOf(kSides, l.lockedSide);
    l.edgeLength = std::clamp(l.edgeLength, 0.01, 65000.0);
    l.sizeUnit = oneOf(kUnits, l.sizeUnit);
    l.megapixels = std::clamp(l.megapixels, 0.1, 400.0);
    l.percent = std::clamp(l.percent, 1.0, 400.0);
    l.sharpenMedium = oneOf(kMedia, l.sharpenMedium);
    l.sharpenAmount = oneOf(kAmounts, l.sharpenAmount);
    if (!kWideGamutOffered) l.colorSpace = QStringLiteral("srgb");
    l.jpegLimitKb = std::clamp(l.jpegLimitKb, 20, 100000);
    l.tiffCompression = oneOf(kCompressions, l.tiffCompression);
    return l;
}

QJsonObject ExportPrefs::Look::toJson() const
{
    return QJsonObject{
        {QStringLiteral("format"), format},           {QStringLiteral("jpegQuality"), jpegQuality},
        {QStringLiteral("sizeMode"), sizeMode},       {QStringLiteral("sizeWidth"), sizeWidth},
        {QStringLiteral("sizeHeight"), sizeHeight},   {QStringLiteral("ratioLocked"), ratioLocked},
        {QStringLiteral("lockedSide"), lockedSide},   {QStringLiteral("edgeLength"), edgeLength},
        {QStringLiteral("sizeUnit"), sizeUnit},
        {QStringLiteral("megapixels"), megapixels},   {QStringLiteral("percent"), percent},
        {QStringLiteral("dontEnlarge"), dontEnlarge},
        {QStringLiteral("sharpenMedium"), sharpenMedium}, {QStringLiteral("sharpenAmount"), sharpenAmount},
        {QStringLiteral("colorSpace"), colorSpace},   {QStringLiteral("copyMetadata"), copyMetadata},
        {QStringLiteral("includeLocation"), includeLocation}, {QStringLiteral("stripMetadata"), stripMetadata},
        {QStringLiteral("artist"), artist},           {QStringLiteral("copyright"), copyright},
        {QStringLiteral("jpegLimitOn"), jpegLimitOn}, {QStringLiteral("jpegLimitKb"), jpegLimitKb},
        {QStringLiteral("tiffCompression"), tiffCompression},
    };
}

ExportPrefs::Look ExportPrefs::Look::fromJson(const QJsonObject& j)
{
    Look l;
    l.format = j.value(QStringLiteral("format")).toString(l.format);
    l.jpegQuality = j.value(QStringLiteral("jpegQuality")).toInt(l.jpegQuality);
    l.sizeMode = j.value(QStringLiteral("sizeMode")).toString(l.sizeMode);
    l.sizeWidth = j.value(QStringLiteral("sizeWidth")).toDouble(l.sizeWidth);
    l.sizeHeight = j.value(QStringLiteral("sizeHeight")).toDouble(l.sizeHeight);
    l.ratioLocked = j.value(QStringLiteral("ratioLocked")).toBool(l.ratioLocked);
    l.lockedSide = j.value(QStringLiteral("lockedSide")).toString(l.lockedSide);
    l.edgeLength = j.value(QStringLiteral("edgeLength")).toDouble(l.edgeLength);
    l.sizeUnit = j.value(QStringLiteral("sizeUnit")).toString(l.sizeUnit);
    l.megapixels = j.value(QStringLiteral("megapixels")).toDouble(l.megapixels);
    l.percent = j.value(QStringLiteral("percent")).toDouble(l.percent);
    // Settings saved before width x height: width / height / fit / print become dimensions.
    const double pixels = j.value(QStringLiteral("sizePixels")).toDouble(0.0);
    if (pixels > 0.0 && (l.sizeMode == QLatin1String("long") || l.sizeMode == QLatin1String("short"))
        && !j.contains(QStringLiteral("edgeLength"))) {
        l.edgeLength = pixels;
    }
    if (l.sizeMode == QLatin1String("width") || l.sizeMode == QLatin1String("height")) {
        l.lockedSide = l.sizeMode;
        (l.sizeMode == QLatin1String("width") ? l.sizeWidth : l.sizeHeight) = pixels > 0.0 ? pixels : 2048.0;
        l.sizeMode = QStringLiteral("dimensions");
    } else if (l.sizeMode == QLatin1String("fit")) {
        l.sizeWidth = j.value(QStringLiteral("fitWidth")).toDouble(2048.0);
        l.sizeHeight = j.value(QStringLiteral("fitHeight")).toDouble(2048.0);
        l.sizeMode = QStringLiteral("dimensions");
    } else if (l.sizeMode == QLatin1String("print")) {
        l.sizeWidth = j.value(QStringLiteral("printWidth")).toDouble(8.0);
        l.sizeHeight = j.value(QStringLiteral("printHeight")).toDouble(10.0);
        l.sizeUnit = j.value(QStringLiteral("printUnit")).toString(QStringLiteral("in"));
        l.sizeMode = QStringLiteral("dimensions");
    }
    l.dontEnlarge = j.value(QStringLiteral("dontEnlarge")).toBool(l.dontEnlarge);
    l.sharpenMedium = j.value(QStringLiteral("sharpenMedium")).toString(l.sharpenMedium);
    l.sharpenAmount = j.value(QStringLiteral("sharpenAmount")).toString(l.sharpenAmount);
    l.colorSpace = j.value(QStringLiteral("colorSpace")).toString(l.colorSpace);
    l.copyMetadata = j.value(QStringLiteral("copyMetadata")).toBool(l.copyMetadata);
    l.includeLocation = j.value(QStringLiteral("includeLocation")).toBool(l.includeLocation);
    l.stripMetadata = j.value(QStringLiteral("stripMetadata")).toBool(l.stripMetadata);
    l.artist = j.value(QStringLiteral("artist")).toString(l.artist);
    l.copyright = j.value(QStringLiteral("copyright")).toString(l.copyright);
    l.jpegLimitOn = j.value(QStringLiteral("jpegLimitOn")).toBool(l.jpegLimitOn);
    l.jpegLimitKb = j.value(QStringLiteral("jpegLimitKb")).toInt(l.jpegLimitKb);
    l.tiffCompression = j.value(QStringLiteral("tiffCompression")).toString(l.tiffCompression);
    return l;
}

bool ExportPrefs::isBuiltIn(const QString& name)
{
    for (const auto& preset : builtInPresets())
        if (preset.first.compare(name.trimmed(), Qt::CaseInsensitive) == 0) return true;
    return false;
}

QVariantList ExportPrefs::presets() const
{
    QVariantList list;
    for (const auto& preset : builtInPresets())
        list.append(QVariantMap{{QStringLiteral("name"), preset.first}, {QStringLiteral("builtIn"), true}});
    for (const auto& preset : userPresets_)
        list.append(QVariantMap{{QStringLiteral("name"), preset.first}, {QStringLiteral("builtIn"), false}});
    return list;
}

void ExportPrefs::applyPreset(const QString& name)
{
    // Artist and copyright travel with user presets; a built-in keeps the current ones.
    for (const auto& [presetName, look] : builtInPresets()) {
        if (presetName != name) continue;
        Look next = look;
        next.artist = look_.artist;
        next.copyright = look_.copyright;
        look_ = sanitized(next);
        preset_ = presetName;
        presetEdited_ = false;
        save();
        return;
    }
    for (const auto& [presetName, look] : userPresets_) {
        if (presetName != name) continue;
        look_ = sanitized(look);
        preset_ = presetName;
        presetEdited_ = false;
        save();
        return;
    }
}

bool ExportPrefs::savePreset(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || isBuiltIn(trimmed)) return false;
    bool replaced = false;
    for (auto& preset : userPresets_) {
        if (preset.first.compare(trimmed, Qt::CaseInsensitive) == 0) {
            preset = {trimmed, look_};
            replaced = true;
        }
    }
    if (!replaced) userPresets_.append({trimmed, look_});
    preset_ = trimmed;
    presetEdited_ = false;
    save();
    return true;
}

bool ExportPrefs::renamePreset(const QString& from, const QString& to)
{
    const QString target = to.trimmed();
    if (target.isEmpty() || isBuiltIn(from) || isBuiltIn(target)) return false;
    for (const auto& preset : userPresets_)
        if (preset.first.compare(target, Qt::CaseInsensitive) == 0 && preset.first != from) return false;
    for (auto& preset : userPresets_) {
        if (preset.first != from) continue;
        preset.first = target;
        if (preset_ == from) preset_ = target;
        save();
        return true;
    }
    return false;
}

void ExportPrefs::deletePreset(const QString& name)
{
    if (isBuiltIn(name)) return;
    const auto before = userPresets_.size();
    userPresets_.erase(std::remove_if(userPresets_.begin(), userPresets_.end(),
                                      [&](const auto& preset) { return preset.first == name; }),
                       userPresets_.end());
    if (userPresets_.size() == before) return;
    if (preset_ == name) {
        preset_.clear();
        presetEdited_ = false;
    }
    save();
}

dfee::NativeExportRequest applyExportPrefs(dfee::NativeExportRequest request, const ExportPrefs& prefs)
{
    const ExportPrefs::Look& l = prefs.look();
    request.export_format = l.format.toStdString();
    request.jpeg_quality = l.jpegQuality;
    request.export_dpi = prefs.dpi();
    request.export_color_space = l.colorSpace.toStdString();
    request.tiff_compression = l.tiffCompression.toStdString();
    request.jpeg_max_kb = (l.format == QLatin1String("jpeg") && l.jpegLimitOn) ? l.jpegLimitKb : 0;

    using dfee::ExportSizeMode;
    const QString& m = l.sizeMode;
    // Lengths in inches or centimetres become pixels at the export ppi.
    const double ppi = prefs.dpi();
    const auto toPixels = [&](double v) {
        const double px = l.sizeUnit == QLatin1String("in")   ? v * ppi
                          : l.sizeUnit == QLatin1String("cm") ? v / 2.54 * ppi
                                                              : v;
        return std::max(1, static_cast<int>(std::lround(px)));
    };
    request.size.mode = m == QLatin1String("long")         ? ExportSizeMode::LongEdge
                        : m == QLatin1String("short")      ? ExportSizeMode::ShortEdge
                        : m == QLatin1String("megapixels") ? ExportSizeMode::Megapixels
                        : m == QLatin1String("percent")    ? ExportSizeMode::Percent
                                                           : ExportSizeMode::Original;
    if (m == QLatin1String("dimensions")) {
        if (!l.ratioLocked) {
            request.size.mode = ExportSizeMode::Exact;   // fill the box, crop the overflow
            request.size.fit_width = toPixels(l.sizeWidth);
            request.size.fit_height = toPixels(l.sizeHeight);
        } else if (l.lockedSide == QLatin1String("height")) {
            request.size.mode = ExportSizeMode::Height;
            request.size.pixels = toPixels(l.sizeHeight);
        } else {
            request.size.mode = ExportSizeMode::Width;
            request.size.pixels = toPixels(l.sizeWidth);
        }
    } else {
        request.size.pixels = toPixels(l.edgeLength);
    }
    request.size.megapixels = l.megapixels;
    request.size.percent = l.percent;
    request.size.dont_enlarge = l.dontEnlarge;
    request.size.dpi = prefs.dpi();

    request.sharpening.medium = l.sharpenMedium == QLatin1String("screen")   ? dfee::SharpenMedium::Screen
                                : l.sharpenMedium == QLatin1String("matte")  ? dfee::SharpenMedium::Matte
                                : l.sharpenMedium == QLatin1String("glossy") ? dfee::SharpenMedium::Glossy
                                                                             : dfee::SharpenMedium::None;
    request.sharpening.amount = l.sharpenAmount == QLatin1String("low")    ? dfee::SharpenAmount::Low
                                : l.sharpenAmount == QLatin1String("high") ? dfee::SharpenAmount::High
                                                                           : dfee::SharpenAmount::Standard;

    request.metadata.copy_capture = l.copyMetadata;
    request.metadata.include_location = l.includeLocation;
    request.metadata.strip_all = l.stripMetadata;
    request.metadata.artist = l.artist.toStdString();
    request.metadata.copyright = l.copyright.toStdString();
    return request;
}

void ExportPrefs::setDpi(int dpi)
{
    const int value = std::clamp(dpi, 1, 65535);
    if (dpi_ == value) return;
    dpi_ = value;
    save();
}

void ExportPrefs::useFolder(const QString& path)
{
    const QString p = normalized(path);
    if (p.isEmpty()) return;
    folder_ = samePath(p, defaultFolder_) ? QString() : p;
    nextToOriginal_ = false;
    save();
}

void ExportPrefs::useFolderUrl(const QUrl& url)
{
    useFolder(url.toLocalFile());
}

void ExportPrefs::useDefaultFolder()
{
    folder_.clear();
    nextToOriginal_ = false;
    save();
}

void ExportPrefs::useNextToOriginal()
{
    nextToOriginal_ = true;
    save();
}

void ExportPrefs::toggleFavorite(const QString& path)
{
    const QString p = normalized(path);
    if (p.isEmpty()) return;
    const int at = indexOfPath(favorites_, p);
    if (at >= 0) favorites_.removeAt(at);
    else favorites_ << p;
    save();
}

bool ExportPrefs::isFavorite(const QString& path) const
{
    return indexOfPath(favorites_, path) >= 0;
}

QString ExportPrefs::targetFolder(const QString& sourcePath) const
{
    return nextToOriginal_ ? normalized(QFileInfo(sourcePath).absolutePath()) : folderPath();
}

void ExportPrefs::noteExported(const QString& outputPath)
{
    const QString dir = normalized(QFileInfo(outputPath).absolutePath());
    const int at = indexOfPath(recents_, dir);
    if (at >= 0) recents_.removeAt(at);
    recents_.prepend(dir);
    while (recents_.size() > kMaxRecents) recents_.removeLast();
    ++sequence_;
    save();
}
