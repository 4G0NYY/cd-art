#include "../src/converter.h"
#include "../src/mainwindow.h"
#include <QtConcurrentRun>
#include <QtTest>

class Tests : public QObject {
    Q_OBJECT
    const QByteArray blank = "Mounted media type:       CD-R\ndisk status:              "
                             "empty\nRemaining writable size:            359849\n";
private slots:
    void capacity() {
        QCOMPARE(blankCapacity(blank), 359849);
        QCOMPARE(blankCapacity(QByteArray(blank).replace("CD-R", "CD-RW")), 359849);
        QCOMPARE(blankCapacity(QByteArray(blank).replace("CD-R", "DVD-R")), 0);
        QCOMPARE(blankCapacity(QByteArray(blank).replace("empty", "complete")), 0);
        QCOMPARE(blankCapacity(blank.left(64)), 0);
    }
    void calibration() {
        QByteArray json =
            R"({"fit":{"media":"cd","completion_status":"target_reached","u":90937.896825,"v":5.70477453,"r0_mm_at_bit":25.25}})";
        auto g = measurement(json);
        QVERIFY(g);
        QVERIFY(qAbs(g->first - 23322.35017) < .00001);
        QVERIFY(qAbs(g->delta - 1.463) < .001);
        QVERIFY(!measurement(QByteArray(json).replace("target_reached", "interrupted")));
        QVERIFY(!measurement(QByteArray(json).replace("cd", "dvd")));
        QVERIFY(!measurement(QByteArray(json).replace("\"fit\"", "\"simulated\":true,\"fit\"")));
        QVERIFY(!measurement("{}"));
    }
    void track() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QImage white(3000, 3000, QImage::Format_Grayscale8);
        white.fill(255);
        Geometry g{23347.02, 1.3899902, 25.2766};
        auto path = tmp.filePath("test.raw");
        auto job = QtConcurrent::run(renderTrack, white, g, 4, false, path);
        QCOMPARE(job.result(), QString());
        QFile file(path);
        QVERIFY(file.open(QFile::ReadOnly));
        auto bytes = file.readAll();
        QCOMPARE(bytes.size(), 4 * 2352);
        QCOMPARE(bytes.right(2352), QByteArray(2352, '\xaa'));
        file.close();
        auto canceled = QtConcurrent::run(renderTrack, white, g, 355500, true, path);
        canceled.cancel();
        canceled.waitForFinished();
        QVERIFY(file.open(QFile::ReadOnly));
        QCOMPARE(file.readAll(), bytes);
        auto failure = QtConcurrent::run(renderTrack, white, g, 4, false, tmp.path());
        QVERIFY(!failure.result().isEmpty());
    }
    void recorder() {
        QTemporaryDir bin;
        QVERIFY(bin.isValid());
        QFile fake(bin.filePath("cdrecord"));
        QVERIFY(fake.open(QFile::WriteOnly));
        fake.write("#!/bin/sh\ncase \"$*\" in\n*-minfo*) echo '");
        fake.write(blank);
        fake.write("' ;;\n*) echo \"$@\" > \"$PATH/args\" ;;\nesac\n");
        fake.close();
        QVERIFY(fake.setPermissions(QFile::ExeOwner | QFile::ReadOwner));
        auto oldPath = qgetenv("PATH");
        qputenv("PATH", bin.path().toUtf8());
        QStandardPaths::setTestModeEnabled(true);
        MainWindow w;
        w.show();
        auto drive = w.findChild<QComboBox *>("recorder");
        QVERIFY(drive);
        drive->clear();
        drive->addItem("/dev/fake");
        drive->setCurrentIndex(0);
        auto tabs = w.findChild<QTabWidget *>();
        tabs->setCurrentIndex(2);
        if (!qEnvironmentVariableIsSet("FULL_RENDER"))
            for (auto spin : tabs->currentWidget()->findChildren<QSpinBox *>())
                if (spin->suffix() == " min")
                    spin->setValue(4);
        QTimer prompt;
        connect(&prompt, &QTimer::timeout, &w, [] {
            if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Yes)->click();
        });
        prompt.start(20);
        for (auto b : w.findChildren<QPushButton *>())
            if (b->text().startsWith("Render and burn"))
                b->click();
        QTRY_VERIFY_WITH_TIMEOUT(tabs->isEnabled(), 120000);
        qputenv("PATH", oldPath);
        QFile args(bin.filePath("args"));
        QVERIFY2(args.open(QFile::ReadOnly), qPrintable(w.findChild<QPlainTextEdit *>()->toPlainText()));
        QVERIFY(args.readAll().startsWith("-v dev=/dev/fake speed=10 -dao -audio /"));
    }
};
QTEST_MAIN(Tests)
#include "test.moc"
