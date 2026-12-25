#include "language.h"

#include <QTemporaryDir>
#include <QtTest>

class LanguageTest : public QObject
{
    Q_OBJECT
private slots:
    void systemAndOverride_data()
    {
        QTest::addColumn<QString>("locale");
        QTest::addColumn<bool>("english");
        QTest::newRow("simplified") << QString("zh_CN") << false;
        QTest::newRow("traditional") << QString("zh_TW") << false;
        QTest::newRow("hong-kong") << QString("zh_HK") << false;
        QTest::newRow("english") << QString("en_US") << true;
        QTest::newRow("japanese") << QString("ja_JP") << true;
        QTest::newRow("french") << QString("fr_FR") << true;
        QTest::newRow("neutral") << QString("C") << true;
    }

    void systemAndOverride()
    {
        QFETCH(QString, locale);
        QFETCH(bool, english);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath("desktop.ini"), QSettings::IniFormat);
        const QLocale initial(locale);
        const QLocale other(english ? "zh_CN" : "de_DE");
        {
            Language language(dir.path(), initial);
            QVERIFY(language.followsSystem());
            QCOMPARE(Language::english(), english);
            QVERIFY(!settings.contains("language"));
        }
        {
            Language language(dir.path(), other);
            QCOMPARE(Language::english(), !english);
            QSignalSpy changed(&language, &Language::changed);
            QVERIFY(language.select(!english));
            QVERIFY(!language.followsSystem());
            QCOMPARE(changed.size(), 0);
            QCOMPARE(settings.value("language").toString(), english ? "zh_CN" : "en");
        }
        {
            Language language(dir.path(), initial);
            QVERIFY(!language.followsSystem());
            QCOMPARE(Language::english(), !english);
            QVERIFY(language.followSystem());
            QVERIFY(language.followsSystem());
            QCOMPARE(Language::english(), english);
            QVERIFY(!settings.contains("language"));
            QVERIFY(language.select(!english));
            QCOMPARE(Language::english(), !english);
        }
        {
            Language language(dir.path(), initial);
            QCOMPARE(Language::english(), !english);
            QCOMPARE(Language::tr("日序"), english ? "日序" : "Daymark");
        }
    }

    void invalidPreference()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath("desktop.ini"), QSettings::IniFormat);
        settings.setValue("language", "unknown");
        settings.sync();
        Language language(dir.path(), QLocale("fr_FR"));
        QVERIFY(language.followsSystem() && Language::english());
    }
};

QTEST_GUILESS_MAIN(LanguageTest)
#include "language_test.moc"
