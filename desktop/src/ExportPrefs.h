#pragma once

#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

#include <memory>

#include "dfee/bridge_types.hpp"

class QSettings;

// Export destination, naming, format and finishing choices, remembered between launches
// in QSettings group "export" (the DFEE_UI_SETTINGS ini in tests). Paths are kept with
// '/' separators and compared case-insensitively (Windows).
//
// Presets cover format, quality, size, sharpening, colour space, metadata, the JPEG size
// limit and TIFF compression; destination, naming and DPI stay as they are.
class ExportPrefs : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    Q_PROPERTY(QString folderPath READ folderPath NOTIFY changed)
    Q_PROPERTY(bool nextToOriginal READ nextToOriginal NOTIFY changed)
    Q_PROPERTY(QString defaultFolder READ defaultFolder CONSTANT)
    Q_PROPERTY(QString nameTemplate READ nameTemplate WRITE setNameTemplate NOTIFY changed)
    Q_PROPERTY(QString collision READ collision WRITE setCollision NOTIFY changed)
    Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY changed)
    Q_PROPERTY(int jpegQuality READ jpegQuality WRITE setJpegQuality NOTIFY changed)
    Q_PROPERTY(int dpi READ dpi WRITE setDpi NOTIFY changed)
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY changed)
    Q_PROPERTY(QStringList recents READ recents NOTIFY changed)
    Q_PROPERTY(int sequence READ sequence NOTIFY changed)
    Q_PROPERTY(QString sizeMode READ sizeMode WRITE setSizeMode NOTIFY changed)
    Q_PROPERTY(double sizeWidth READ sizeWidth WRITE setSizeWidth NOTIFY changed)
    Q_PROPERTY(double sizeHeight READ sizeHeight WRITE setSizeHeight NOTIFY changed)
    Q_PROPERTY(double edgeLength READ edgeLength WRITE setEdgeLength NOTIFY changed)
    Q_PROPERTY(QString sizeUnit READ sizeUnit WRITE setSizeUnit NOTIFY changed)
    Q_PROPERTY(bool ratioLocked READ ratioLocked WRITE setRatioLocked NOTIFY changed)
    Q_PROPERTY(QString lockedSide READ lockedSide NOTIFY changed)
    Q_PROPERTY(double megapixels READ megapixels WRITE setMegapixels NOTIFY changed)
    Q_PROPERTY(double percent READ percent WRITE setPercent NOTIFY changed)
    Q_PROPERTY(bool dontEnlarge READ dontEnlarge WRITE setDontEnlarge NOTIFY changed)
    Q_PROPERTY(QString sharpenMedium READ sharpenMedium WRITE setSharpenMedium NOTIFY changed)
    Q_PROPERTY(QString sharpenAmount READ sharpenAmount WRITE setSharpenAmount NOTIFY changed)
    Q_PROPERTY(QString colorSpace READ colorSpace WRITE setColorSpace NOTIFY changed)
    Q_PROPERTY(bool copyMetadata READ copyMetadata WRITE setCopyMetadata NOTIFY changed)
    Q_PROPERTY(bool includeLocation READ includeLocation WRITE setIncludeLocation NOTIFY changed)
    Q_PROPERTY(bool stripMetadata READ stripMetadata WRITE setStripMetadata NOTIFY changed)
    Q_PROPERTY(QString artist READ artist WRITE setArtist NOTIFY changed)
    Q_PROPERTY(QString copyright READ copyright WRITE setCopyright NOTIFY changed)
    Q_PROPERTY(bool jpegLimitOn READ jpegLimitOn WRITE setJpegLimitOn NOTIFY changed)
    Q_PROPERTY(int jpegLimitKb READ jpegLimitKb WRITE setJpegLimitKb NOTIFY changed)
    Q_PROPERTY(QString tiffCompression READ tiffCompression WRITE setTiffCompression NOTIFY changed)
    Q_PROPERTY(QString preset READ preset NOTIFY changed)
    Q_PROPERTY(bool presetEdited READ presetEdited NOTIFY changed)
    Q_PROPERTY(bool wideGamutOffered READ wideGamutOffered CONSTANT)
public:
    static constexpr int kMaxRecents = 6;
    // The film pipeline bounds its output to sRGB, so wide-gamut export is not offered
    // (docs/film-look-development/export-measurements.md).
    static constexpr bool kWideGamutOffered = false;

    // Everything a preset stores.
    struct Look {
        QString format = QStringLiteral("jpeg");
        int jpegQuality = 92;
        // original | dimensions | long | short | megapixels | percent
        QString sizeMode = QStringLiteral("original");
        double sizeWidth = 2048.0;    // dimensions, in sizeUnit
        double sizeHeight = 1365.0;
        bool ratioLocked = true;      // locked: the side typed last drives, the other follows the photo
        QString lockedSide = QStringLiteral("width");
        double edgeLength = 2048.0;   // long / short edge, in sizeUnit
        QString sizeUnit = QStringLiteral("px");   // px | in | cm (in and cm at the export ppi)
        double megapixels = 12.0;
        double percent = 50.0;
        bool dontEnlarge = true;
        QString sharpenMedium = QStringLiteral("none");
        QString sharpenAmount = QStringLiteral("standard");
        QString colorSpace = QStringLiteral("srgb");
        bool copyMetadata = true;
        bool includeLocation = false;
        bool stripMetadata = false;
        QString artist;
        QString copyright;
        bool jpegLimitOn = false;
        int jpegLimitKb = 1024;
        QString tiffCompression = QStringLiteral("none");

        QJsonObject toJson() const;
        static Look fromJson(const QJsonObject& json);
    };

    // iniPath empty: the app's QSettings; otherwise that ini file.
    explicit ExportPrefs(const QString& iniPath = {}, QObject* parent = nullptr);
    ~ExportPrefs() override;

    static QString defaultFolderPath();

    QString folder() const { return folder_; }
    QString folderPath() const { return folder_.isEmpty() ? defaultFolder_ : folder_; }
    bool nextToOriginal() const { return nextToOriginal_; }
    QString defaultFolder() const { return defaultFolder_; }
    QString nameTemplate() const { return nameTemplate_; }
    void setNameTemplate(const QString& pattern);
    QString effectiveNameTemplate() const;
    QString collision() const { return collision_; }
    void setCollision(const QString& rule);
    int dpi() const { return dpi_; }
    void setDpi(int dpi);
    QStringList favorites() const { return favorites_; }
    QStringList recents() const { return recents_; }
    int sequence() const { return sequence_; }

    const Look& look() const { return look_; }
    QString format() const { return look_.format; }
    void setFormat(const QString& format);
    int jpegQuality() const { return look_.jpegQuality; }
    void setJpegQuality(int quality);
    QString sizeMode() const { return look_.sizeMode; }
    void setSizeMode(const QString& mode);
    double sizeWidth() const { return look_.sizeWidth; }
    void setSizeWidth(double width);
    double sizeHeight() const { return look_.sizeHeight; }
    void setSizeHeight(double height);
    double edgeLength() const { return look_.edgeLength; }
    void setEdgeLength(double length);
    QString sizeUnit() const { return look_.sizeUnit; }
    void setSizeUnit(const QString& unit);
    bool ratioLocked() const { return look_.ratioLocked; }
    void setRatioLocked(bool on);
    QString lockedSide() const { return look_.lockedSide; }
    double megapixels() const { return look_.megapixels; }
    void setMegapixels(double megapixels);
    double percent() const { return look_.percent; }
    void setPercent(double percent);
    bool dontEnlarge() const { return look_.dontEnlarge; }
    void setDontEnlarge(bool on);
    QString sharpenMedium() const { return look_.sharpenMedium; }
    void setSharpenMedium(const QString& medium);
    QString sharpenAmount() const { return look_.sharpenAmount; }
    void setSharpenAmount(const QString& amount);
    QString colorSpace() const { return look_.colorSpace; }
    void setColorSpace(const QString& space);
    bool copyMetadata() const { return look_.copyMetadata; }
    void setCopyMetadata(bool on);
    bool includeLocation() const { return look_.includeLocation; }
    void setIncludeLocation(bool on);
    bool stripMetadata() const { return look_.stripMetadata; }
    void setStripMetadata(bool on);
    QString artist() const { return look_.artist; }
    void setArtist(const QString& artist);
    QString copyright() const { return look_.copyright; }
    void setCopyright(const QString& copyright);
    bool jpegLimitOn() const { return look_.jpegLimitOn; }
    void setJpegLimitOn(bool on);
    int jpegLimitKb() const { return look_.jpegLimitKb; }
    void setJpegLimitKb(int kb);
    QString tiffCompression() const { return look_.tiffCompression; }
    void setTiffCompression(const QString& compression);
    QString preset() const { return preset_; }
    bool presetEdited() const { return presetEdited_; }
    bool wideGamutOffered() const { return kWideGamutOffered; }

    // [{name, builtIn}], built-ins first.
    Q_INVOKABLE QVariantList presets() const;
    Q_INVOKABLE void applyPreset(const QString& name);
    // False for an empty name or a built-in's name.
    Q_INVOKABLE bool savePreset(const QString& name);
    Q_INVOKABLE bool renamePreset(const QString& from, const QString& to);
    // Built-ins are ignored.
    Q_INVOKABLE void deletePreset(const QString& name);

    Q_INVOKABLE void useFolder(const QString& path);
    Q_INVOKABLE void useFolderUrl(const QUrl& url);
    Q_INVOKABLE void useDefaultFolder();
    Q_INVOKABLE void useNextToOriginal();
    Q_INVOKABLE void toggleFavorite(const QString& path);
    Q_INVOKABLE bool isFavorite(const QString& path) const;

    // Where an export of sourcePath goes.
    QString targetFolder(const QString& sourcePath) const;
    // After a successful export: its folder becomes the most recent, {seq} advances.
    void noteExported(const QString& outputPath);

signals:
    void changed();

private:
    void save();
    // Applies a change to a preset-covered value: marks the preset edited and saves.
    template <typename T>
    void setLookValue(T Look::*field, const T& value);
    static bool isBuiltIn(const QString& name);
    static Look sanitized(Look look);

    std::unique_ptr<QSettings> settings_;
    QString defaultFolder_;
    QString folder_;
    bool nextToOriginal_ = false;
    QString nameTemplate_;
    QString collision_;
    int dpi_ = 300;
    QStringList favorites_;
    QStringList recents_;
    int sequence_ = 1;
    Look look_;
    QString preset_;
    bool presetEdited_ = false;
    QList<QPair<QString, Look>> userPresets_;
};

// The export request fields the preferences control (format, size, sharpening, colour,
// metadata, size limit, TIFF compression and DPI); everything else is left as given.
dfee::NativeExportRequest applyExportPrefs(dfee::NativeExportRequest request, const ExportPrefs& prefs);
