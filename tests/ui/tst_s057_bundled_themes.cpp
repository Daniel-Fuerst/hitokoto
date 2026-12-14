// SPDX-License-Identifier: GPL-3.0-or-later
// S057: the themes of themes/ are inside the program and written into the config folder when missing.
#include "theme_manager.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace hitokoto;

namespace {

QDir shippedThemes() {
    return QDir(QStringLiteral(HITOKOTO_SOURCE_DIR "/themes"));
}

QStringList tomlFiles(const QDir& dir) {
    return dir.entryList({QStringLiteral("*.toml")}, QDir::Files, QDir::Name);
}

QByteArray bytesOf(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<unreadable>");
}

}  // namespace

class tst_s057_bundled_themes : public QObject {
    Q_OBJECT
private slots:
    void theResourcesHoldEveryShippedThemeByteForByte() {
        const QStringList shipped = tomlFiles(shippedThemes());
        QVERIFY(!shipped.isEmpty());
        QCOMPARE(tomlFiles(QDir(QStringLiteral(":/themes"))), shipped);
        for (const QString& name : shipped) {
            QCOMPARE(bytesOf(QStringLiteral(":/themes/") + name), bytesOf(shippedThemes().filePath(name)));
        }
    }

    void firstStartWritesThemThePickerListsThem() {
        QTemporaryDir config;
        QVERIFY(config.isValid());
        const QStringList problems = ui::ThemeManager::installBundledThemes(config.path());
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));

        const QDir themes(QDir(config.path()).filePath(QStringLiteral("themes")));
        const QStringList shipped = tomlFiles(shippedThemes());
        QCOMPARE(tomlFiles(themes), shipped);
        for (const QString& name : shipped) {
            QCOMPARE(bytesOf(themes.filePath(name)), bytesOf(shippedThemes().filePath(name)));
        }

        QStringList listedPaths;
        for (const auto& entry : ui::ThemeManager::availableThemes(config.path())) {
            listedPaths << entry.path;
        }
        for (const QString& name : shipped) {
            QVERIFY2(listedPaths.contains(themes.absoluteFilePath(name)), qPrintable(name));
        }
    }

    void anEditedThemeStaysAndMissingOnesAreWritten() {
        QTemporaryDir config;
        QVERIFY(config.isValid());
        const QDir root(config.path());
        QVERIFY(root.mkdir(QStringLiteral("themes")));
        const QString edited = root.filePath(QStringLiteral("themes/gruvbox.toml"));
        {
            QFile file(edited);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("name = \"Mine\"\n");
        }
        QVERIFY(ui::ThemeManager::installBundledThemes(config.path()).isEmpty());
        QCOMPARE(bytesOf(edited), QByteArray("name = \"Mine\"\n"));
        QCOMPARE(tomlFiles(QDir(root.filePath(QStringLiteral("themes")))), tomlFiles(shippedThemes()));
    }

    void anUnwritableConfigFolderIsReportedPerTheme() {
        QTemporaryDir config;
        QVERIFY(config.isValid());
        {
            // A file where the themes folder should be.
            QFile file(QDir(config.path()).filePath(QStringLiteral("themes")));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        const QStringList problems = ui::ThemeManager::installBundledThemes(config.path());
        QCOMPARE(problems.size(), tomlFiles(shippedThemes()).size());
        QVERIFY(problems.first().contains(QStringLiteral(".toml")));
    }
};

QTEST_MAIN(tst_s057_bundled_themes)
#include "tst_s057_bundled_themes.moc"
