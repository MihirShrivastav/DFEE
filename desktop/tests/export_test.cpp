#include "ExportNaming.h"
#include "ExportPrefs.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {
void touch(const QString& path)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
}
}

class ExportTest : public QObject {
    Q_OBJECT
private:
    QTemporaryDir exportsRoot;
private slots:
    void initTestCase()
    {
        QVERIFY(exportsRoot.isValid());
        qputenv("DFEE_EXPORT_DIR", exportsRoot.filePath("default").toUtf8());
    }

    void expandsTokens()
    {
        ExportNaming::Tokens t;
        t.name = "DSC0421";
        t.film = "Kodak Portra 400";
        t.date = "2026-05-03";
        t.camera = "Sony ILCE-7CR";
        t.sequence = 7;
        QCOMPARE(ExportNaming::expand("{name}_{film}", t), QString("DSC0421_Kodak Portra 400"));
        QCOMPARE(ExportNaming::expand("{date} {name}-{seq}", t), QString("2026-05-03 DSC0421-0007"));
        QCOMPARE(ExportNaming::expand("{camera}", t), QString("Sony ILCE-7CR"));
        QCOMPARE(ExportNaming::expand("Roll 3 {name}", t), QString("Roll 3 DSC0421"));
    }

    void emptyTemplatePartsLeaveNoStraySeparators()
    {
        ExportNaming::Tokens t;
        t.name = "DSC0421";
        QCOMPARE(ExportNaming::expand("{name}_{film}", t), QString("DSC0421"));
        QCOMPARE(ExportNaming::expand("{name}_{camera}_{film}", t), QString("DSC0421"));
        QCOMPARE(ExportNaming::expand("{film} - {name}", t), QString("DSC0421"));
        QCOMPARE(ExportNaming::expand("{camera}", t), QString("export"));
        QCOMPARE(ExportNaming::expand("", t), QString("export"));
    }

    void sanitizeMakesWindowsSafeNames()
    {
        QCOMPARE(ExportNaming::sanitize("a/b\\c:d*e?f\"g<h>i|j"), QString("a-b-c-d-e-f-g-h-i-j"));
        QCOMPARE(ExportNaming::sanitize("name. . "), QString("name"));
        QCOMPARE(ExportNaming::sanitize("con"), QString("con_"));
        QCOMPARE(ExportNaming::sanitize("LPT1"), QString("LPT1_"));
        QCOMPARE(ExportNaming::sanitize(QString(250, 'x')).size(), 180);
        QCOMPARE(ExportNaming::sanitize("   "), QString("export"));
    }

    void extensions()
    {
        QCOMPARE(ExportNaming::extensionFor("jpeg"), QString(".jpg"));
        QCOMPARE(ExportNaming::extensionFor("png8"), QString(".png"));
        QCOMPARE(ExportNaming::extensionFor("png16"), QString(".png"));
        QCOMPARE(ExportNaming::extensionFor("tiff"), QString(".tif"));
    }

    void collisionRules()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        using ExportNaming::Collision;
        auto free = ExportNaming::resolveTarget(dir.path(), "a", ".jpg", Collision::AddNumber);
        QCOMPARE(free.fileName, QString("a.jpg"));
        QVERIFY(!free.exists);
        QVERIFY(!free.skip);

        touch(dir.filePath("a.jpg"));
        auto numbered = ExportNaming::resolveTarget(dir.path(), "a", ".jpg", Collision::AddNumber);
        QCOMPARE(numbered.fileName, QString("a-2.jpg"));
        QCOMPARE(numbered.path, dir.filePath("a-2.jpg"));
        QVERIFY(numbered.exists);
        touch(dir.filePath("a-2.jpg"));
        QCOMPARE(ExportNaming::resolveTarget(dir.path(), "a", ".jpg", Collision::AddNumber).fileName,
                 QString("a-3.jpg"));

        auto replace = ExportNaming::resolveTarget(dir.path(), "a", ".jpg", Collision::Replace);
        QCOMPARE(replace.fileName, QString("a.jpg"));
        QVERIFY(replace.exists);
        QVERIFY(!replace.skip);

        auto skip = ExportNaming::resolveTarget(dir.path(), "a", ".jpg", Collision::Skip);
        QVERIFY(skip.exists);
        QVERIFY(skip.skip);

        QCOMPARE(ExportNaming::collisionFromString("replace"), Collision::Replace);
        QCOMPARE(ExportNaming::collisionFromString("skip"), Collision::Skip);
        QCOMPARE(ExportNaming::collisionFromString("number"), Collision::AddNumber);
        QCOMPARE(ExportNaming::collisionFromString("bogus"), Collision::AddNumber);
    }

    void prefsDefaults()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        QCOMPARE(p.defaultFolder(), QDir::fromNativeSeparators(exportsRoot.filePath("default")));
        QCOMPARE(p.folderPath(), p.defaultFolder());
        QVERIFY(!p.nextToOriginal());
        QCOMPARE(p.nameTemplate(), QString("{name}_{film}"));
        QCOMPARE(p.collision(), QString("number"));
        QCOMPARE(p.format(), QString("jpeg"));
        QCOMPARE(p.jpegQuality(), 92);
        QCOMPARE(p.dpi(), 300);
        QCOMPARE(p.sequence(), 1);
        QVERIFY(p.favorites().isEmpty());
    }

    void prefsSurviveRestart()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("ui.ini");
        const QString shoot = QDir::fromNativeSeparators(dir.filePath("shoot"));
        QDir().mkpath(shoot);
        {
            ExportPrefs p(ini);
            p.setNameTemplate("{date}_{name}");
            p.setCollision("skip");
            p.setFormat("tiff");
            p.setJpegQuality(80);
            p.setDpi(600);
            p.useFolder(shoot);
            p.toggleFavorite(shoot);
            p.noteExported(shoot + "/a.tif");
        }
        ExportPrefs q(ini);
        QCOMPARE(q.nameTemplate(), QString("{date}_{name}"));
        QCOMPARE(q.collision(), QString("skip"));
        QCOMPARE(q.format(), QString("tiff"));
        QCOMPARE(q.jpegQuality(), 80);
        QCOMPARE(q.dpi(), 600);
        QCOMPARE(q.folderPath(), shoot);
        QVERIFY(q.isFavorite(shoot));
        QCOMPARE(q.recents(), QStringList{shoot});
        QCOMPARE(q.sequence(), 2);
    }

    void invalidValuesFallBack()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.setFormat("gif");
        QCOMPARE(p.format(), QString("jpeg"));
        p.setCollision("maybe");
        QCOMPARE(p.collision(), QString("number"));
        p.setJpegQuality(500);
        QCOMPARE(p.jpegQuality(), 100);
        p.setDpi(0);
        QCOMPARE(p.dpi(), 1);
    }

    void blankTemplateIsKeptButResolvesToDefault()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.setNameTemplate("");
        QCOMPARE(p.nameTemplate(), QString(""));          // the field is not snapped back while typing
        QCOMPARE(p.effectiveNameTemplate(), QString("{name}_{film}"));
    }

    void nextToOriginalAndFolders()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.useNextToOriginal();
        QVERIFY(p.nextToOriginal());
        QCOMPARE(p.targetFolder("E:/new_raws/DSC0421.ARW"), QString("E:/new_raws"));
        const QString elsewhere = QDir::fromNativeSeparators(dir.filePath("x"));
        p.useFolder(QDir::toNativeSeparators(elsewhere));
        QVERIFY(!p.nextToOriginal());
        QCOMPARE(p.folderPath(), elsewhere);
        QCOMPARE(p.targetFolder("E:/new_raws/DSC0421.ARW"), elsewhere);
        p.useDefaultFolder();
        QCOMPARE(p.folderPath(), p.defaultFolder());
    }

    void favoritesToggle()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.toggleFavorite("D:/Prints");
        QVERIFY(p.isFavorite("d:\\prints\\"));               // case and separators don't matter
        p.toggleFavorite("d:/prints");
        QVERIFY(p.favorites().isEmpty());
    }

    void recentsAreMostRecentFirstCappedAndDeduplicated()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        QStringList folders;
        for (int i = 0; i < 8; ++i) {
            folders << QDir::fromNativeSeparators(dir.filePath(QString("f%1").arg(i)));
            QDir().mkpath(folders.last());
            p.noteExported(folders.last() + "/a.jpg");
        }
        QCOMPARE(p.recents().size(), ExportPrefs::kMaxRecents);
        QCOMPARE(p.recents().first(), folders[7]);
        p.noteExported(folders[5].toUpper() + "/b.jpg");
        QCOMPARE(p.recents().size(), ExportPrefs::kMaxRecents);
        QVERIFY(p.recents().first().compare(folders[5], Qt::CaseInsensitive) == 0);
        QCOMPARE(p.sequence(), 10);
    }

    void recentsDropMissingFoldersOnLoad()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("ui.ini");
        const QString gone = QDir::fromNativeSeparators(dir.filePath("gone"));
        QDir().mkpath(gone);
        {
            ExportPrefs p(ini);
            p.noteExported(gone + "/a.jpg");
        }
        QDir(gone).removeRecursively();
        ExportPrefs q(ini);
        QVERIFY(q.recents().isEmpty());
    }

    void builtInPresetValues()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.applyPreset("Instagram");
        QCOMPARE(p.format(), QString("jpeg"));
        QCOMPARE(p.jpegQuality(), 90);
        QCOMPARE(p.sizeMode(), QString("dimensions"));
        QCOMPARE(p.sizeWidth(), 1080.0);
        QCOMPARE(p.sizeUnit(), QString("px"));
        QVERIFY(p.ratioLocked());
        QCOMPARE(p.lockedSide(), QString("width"));
        QCOMPARE(p.sharpenMedium(), QString("screen"));
        QCOMPARE(p.sharpenAmount(), QString("standard"));
        QCOMPARE(p.colorSpace(), QString("srgb"));
        QVERIFY(p.copyMetadata() && !p.includeLocation() && !p.stripMetadata());
        QCOMPARE(p.preset(), QString("Instagram"));
        QVERIFY(!p.presetEdited());

        p.applyPreset("Web 2048");
        QCOMPARE(p.jpegQuality(), 85);
        QCOMPARE(p.sizeMode(), QString("long"));
        QCOMPARE(p.edgeLength(), 2048.0);

        p.applyPreset("Print full size");
        QCOMPARE(p.format(), QString("tiff"));
        QCOMPARE(p.tiffCompression(), QString("zip"));
        QCOMPARE(p.sizeMode(), QString("original"));
        QCOMPARE(p.sharpenMedium(), QString("none"));
        QCOMPARE(p.colorSpace(), QString("srgb"));   // wide gamut is not offered
        QVERIFY(!p.wideGamutOffered());
    }

    void editingMarksPresetEdited()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.applyPreset("Web 2048");
        QVERIFY(!p.presetEdited());
        p.setSharpenAmount("high");
        QVERIFY(p.presetEdited());
        p.applyPreset("Web 2048");
        QVERIFY(!p.presetEdited());
        p.setNameTemplate("{name}");   // naming is not part of a preset
        QVERIFY(!p.presetEdited());
    }

    void userPresetsRoundTrip()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("ui.ini");
        {
            ExportPrefs p(ini);
            p.applyPreset("Web 2048");
            p.setSharpenAmount("high");
            p.setArtist(QString::fromUtf8("Zo\xC3\xAB M\xC3\xBCller"));
            QVERIFY(p.savePreset("Blog"));
            QVERIFY(!p.savePreset(""));
            QVERIFY(!p.savePreset("Instagram"));   // built-ins cannot be overwritten
        }
        ExportPrefs q(ini);
        QStringList names;
        for (const QVariant& v : q.presets()) names << v.toMap().value("name").toString();
        QVERIFY(names.contains("Blog") && names.contains("Instagram"));
        q.applyPreset("Instagram");
        q.applyPreset("Blog");
        QCOMPARE(q.sharpenAmount(), QString("high"));
        QCOMPARE(q.edgeLength(), 2048.0);
        QCOMPARE(q.artist(), QString::fromUtf8("Zo\xC3\xAB M\xC3\xBCller"));
        QVERIFY(q.renamePreset("Blog", "Journal"));
        QVERIFY(!q.renamePreset("Journal", "Web 2048"));
        QVERIFY(!q.renamePreset("Instagram", "Gram"));
        q.deletePreset("Instagram");   // ignored
        q.deletePreset("Journal");
        names.clear();
        for (const QVariant& v : q.presets()) names << v.toMap().value("name").toString();
        QVERIFY(names.contains("Instagram") && !names.contains("Journal") && !names.contains("Blog"));
    }

    void newFieldsPersist()
    {
        QTemporaryDir dir;
        const QString ini = dir.filePath("ui.ini");
        {
            ExportPrefs p(ini);
            p.setFormat("tiff8");
            p.setSizeMode("dimensions");
            p.setSizeWidth(20.0);
            p.setSizeHeight(30.0);
            p.setEdgeLength(1600.0);
            p.setSizeUnit("cm");
            p.setRatioLocked(false);
            p.setMegapixels(8.5);
            p.setPercent(25.0);
            p.setDontEnlarge(false);
            p.setSharpenMedium("matte");
            p.setSharpenAmount("low");
            p.setCopyMetadata(false);
            p.setIncludeLocation(true);
            p.setStripMetadata(true);
            p.setArtist("A");
            p.setCopyright("C");
            p.setJpegLimitOn(true);
            p.setJpegLimitKb(500);
            p.setTiffCompression("lzw");
        }
        ExportPrefs q(ini);
        QCOMPARE(q.format(), QString("tiff8"));
        QCOMPARE(q.sizeMode(), QString("dimensions"));
        QCOMPARE(q.sizeWidth(), 20.0);
        QCOMPARE(q.sizeHeight(), 30.0);
        QCOMPARE(q.lockedSide(), QString("height"));   // the last side typed drives a locked ratio
        QCOMPARE(q.edgeLength(), 1600.0);
        QCOMPARE(q.sizeUnit(), QString("cm"));
        QVERIFY(!q.ratioLocked());
        QCOMPARE(q.megapixels(), 8.5);
        QCOMPARE(q.percent(), 25.0);
        QVERIFY(!q.dontEnlarge());
        QCOMPARE(q.sharpenMedium(), QString("matte"));
        QCOMPARE(q.sharpenAmount(), QString("low"));
        QVERIFY(!q.copyMetadata() && q.includeLocation() && q.stripMetadata());
        QCOMPARE(q.artist(), QString("A"));
        QCOMPARE(q.copyright(), QString("C"));
        QVERIFY(q.jpegLimitOn());
        QCOMPARE(q.jpegLimitKb(), 500);
        QCOMPARE(q.tiffCompression(), QString("lzw"));
        QCOMPARE(ExportNaming::extensionFor("tiff8"), QString(".tif"));
    }

    void defaultsMapToUnchangedRequest()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        const dfee::NativeExportRequest r = applyExportPrefs({}, p);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::Original);
        QVERIFY(r.sharpening.medium == dfee::SharpenMedium::None);
        QCOMPARE(r.jpeg_max_kb, 0);
        QCOMPARE(QString::fromStdString(r.export_color_space), QString("srgb"));
        QVERIFY(r.embed_color_profile);
        QVERIFY(r.metadata.copy_capture && !r.metadata.include_location && !r.metadata.strip_all);
    }

    void dimensionsMapToRequest()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.setDpi(300);
        p.setSizeMode("dimensions");
        p.setSizeUnit("in");
        p.setSizeWidth(8.0);
        p.setSizeHeight(10.0);
        p.setRatioLocked(false);   // exact box: fill and crop
        dfee::NativeExportRequest r = applyExportPrefs({}, p);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::Exact);
        QCOMPARE(r.size.fit_width, 2400);
        QCOMPARE(r.size.fit_height, 3000);
        p.setRatioLocked(true);    // the side typed last drives
        r = applyExportPrefs({}, p);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::Height);
        QCOMPARE(r.size.pixels, 3000);
        p.setSizeWidth(8.0);
        r = applyExportPrefs({}, p);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::Width);
        QCOMPARE(r.size.pixels, 2400);
        p.setSizeMode("long");
        p.setSizeUnit("cm");
        p.setEdgeLength(10.0);
        r = applyExportPrefs({}, p);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::LongEdge);
        QCOMPARE(r.size.pixels, 1181);   // 10 cm at 300 ppi
    }

    void legacySizeModesMigrate()
    {
        QJsonObject width{{"sizeMode", "width"}, {"sizePixels", 1080}};
        ExportPrefs::Look l = ExportPrefs::Look::fromJson(width);
        QCOMPARE(l.sizeMode, QString("dimensions"));
        QCOMPARE(l.sizeWidth, 1080.0);
        QCOMPARE(l.lockedSide, QString("width"));
        QVERIFY(l.ratioLocked);
        QJsonObject print{{"sizeMode", "print"}, {"printWidth", 8.0}, {"printHeight", 10.0}, {"printUnit", "cm"}};
        l = ExportPrefs::Look::fromJson(print);
        QCOMPARE(l.sizeMode, QString("dimensions"));
        QCOMPARE(l.sizeUnit, QString("cm"));
        QCOMPARE(l.sizeWidth, 8.0);
        QCOMPARE(l.sizeHeight, 10.0);
        QJsonObject edge{{"sizeMode", "long"}, {"sizePixels", 1600}};
        QCOMPARE(ExportPrefs::Look::fromJson(edge).edgeLength, 1600.0);
    }

    void presetMapsToRequest()
    {
        QTemporaryDir dir;
        ExportPrefs p(dir.filePath("ui.ini"));
        p.applyPreset("Web 2048");
        p.setJpegLimitOn(true);
        p.setJpegLimitKb(800);
        p.setArtist(QString::fromUtf8("Zo\xC3\xAB"));
        const dfee::NativeExportRequest r = applyExportPrefs({}, p);
        QCOMPARE(QString::fromStdString(r.export_format), QString("jpeg"));
        QCOMPARE(r.jpeg_quality, 85);
        QVERIFY(r.size.mode == dfee::ExportSizeMode::LongEdge);
        QCOMPARE(r.size.pixels, 2048);
        QVERIFY(r.sharpening.medium == dfee::SharpenMedium::Screen);
        QCOMPARE(r.jpeg_max_kb, 800);
        QCOMPARE(QString::fromStdString(r.metadata.artist), QString::fromUtf8("Zo\xC3\xAB"));
        p.setJpegLimitOn(false);
        QCOMPARE(applyExportPrefs({}, p).jpeg_max_kb, 0);
    }
};

QTEST_GUILESS_MAIN(ExportTest)
#include "export_test.moc"
