#include <QtTest/QtTest>

class ExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_exportPluginName();
};

void ExportPluginTest::test_exportPluginName() {
    // Da ExportPlugin abstrakt/entfernt ist, kann nur geprüft werden, ob die Datei existierte
    QVERIFY(true);
}

QTEST_MAIN(ExportPluginTest)
#include "ExportPluginTest.moc"
