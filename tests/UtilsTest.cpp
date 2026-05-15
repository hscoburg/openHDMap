#include <QtTest/QtTest>
#include "../src/utils/Bridge.h"
#include "../src/utils/DownloadDialog.h"
#include "../src/utils/SettingsDialog.h"
#include "../src/utils/ExportDialog.h"

class UtilsTest : public QObject {
    Q_OBJECT
private slots:
    void test_bridgeCtor();
    void test_downloadDialogCtor();
    void test_settingsDialogCtor();
    void test_exportDialogCtor();
    void test_downloadDialogMethods();
    void test_settingsDialogMethods();
    void test_exportDialogMethods();
};

void UtilsTest::test_bridgeCtor() {
    Bridge b;
    b.setWorkingDir("/tmp");
    QVERIFY(true);
}

void UtilsTest::test_downloadDialogCtor() {
    DownloadDialog d;
    QVERIFY(!d.isCancelled());
}

void UtilsTest::test_settingsDialogCtor() {
    SettingsDialog s;
    s.setWorkingDir("/tmp");
    QCOMPARE(s.getWorkingDir(), QString("/tmp"));
}

void UtilsTest::test_exportDialogCtor() {
    ExportDialog e;
    QVERIFY(true);
}

void UtilsTest::test_downloadDialogMethods() {
    DownloadDialog d;
    d.addFile("test.txt");
    d.setProgress(1, 10);
    d.enableClose();
    QVERIFY(!d.isCancelled());
}

void UtilsTest::test_settingsDialogMethods() {
    SettingsDialog s;
    s.setWorkingDir("/tmp");
    s.getExportType();
    s.getExportFormat();
    s.getVoxelSize();
    QVERIFY(true);
}

void UtilsTest::test_exportDialogMethods() {
    ExportDialog e;
    e.setCellNames({"cell1", "cell2"});
    QCOMPARE(e.getCellNames().size(), 2);
    QVERIFY(true);
}

QTEST_MAIN(UtilsTest)
#include "UtilsTest.moc"
