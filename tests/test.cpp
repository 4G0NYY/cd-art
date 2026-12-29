#include "../src/converter.h"
#include "../src/mainwindow.h"
#include <QtConcurrentRun>
#include <QtTest>

class Tests : public QObject {
    Q_OBJECT
    const QByteArray blank = "Mounted media type:       CD-R\ndisk status:              "
                             "empty\nRemaining writable size:            359849\n";
private slots:
    void builtInProfile() {
        QStandardPaths::setTestModeEnabled(true);
        MainWindow window;
        auto profiles = window.findChild<QComboBox *>("profiles");
        QVERIFY(profiles);
        int index = profiles->findText("imation CD-R");
        QVERIFY(index >= 0);
        profiles->setCurrentIndex(index);
        profiles->activated(index);
        auto data = profiles->currentData().toList();
        QCOMPARE(data.size(), 4);
        QVERIFY(data[0].toDouble() == 23152.436277595534 + 0.133);
        QCOMPARE(data[1].toDouble(), 1.3820185700273255);
        QCOMPARE(data[2].toDouble(), 25.066086399020534);
        auto curve = AngleCurve::parse(QJsonDocument::fromJson(data[3].toByteArray()).object());
        QVERIFY(curve);
        QVERIFY(qAbs(curve->degrees(32) - 19.3171880436) < 1e-8);
        QVERIFY(qAbs(curve->degrees(42) + 9.1709440128) < 1e-8);
        QVERIFY(qAbs(curve->degrees(54) - 3.5747405304) < 1e-8);
        auto preview = window.findChild<CDPreview *>();
        QVERIFY(preview);
        QCOMPARE(preview->inner, data[2].toDouble());
        int measured = profiles->findText("CD-R 97-17-06 (measured)");
        QVERIFY(measured >= 0);
        auto original = profiles->itemData(measured).toList();
        QCOMPARE(original[0].toDouble(), 23152.436277595534);
        QCOMPARE(original.mid(1), data.mid(1));
    }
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
    void angleCorrection() {
        const QByteArray summary = R"({"fit":{"media":"cd","completion_status":"target_reached",
            "u":90937,"v":5.7,"r0_mm_at_bit":25.25,"varying_pitch":true,
            "correction_file":"correction.json","correction_validation":{"independent_checks":14}}})";
        const QByteArray curve = R"({"kind":"angle-correction","geo_fit":{"u":90937,"v":5.7},
            "radius_valid_mm":[26,56],"validation":{"independent_checks":14},
            "spline":{"k":3,"t":[26,26,26,26,56,56,56,56],"c":[90,100,110,120,0,0,0,0]}})";
        QVERIFY(!measurement(summary));
        QVERIFY(!measurement(summary, QByteArray(curve).replace("90937", "90938")));
        QVERIFY(!measurement(summary, QByteArray(curve).replace("14", "0")));
        QVERIFY(!measurement(summary, QByteArray(curve).replace("26,26", "26,57")));
        QVERIFY(!measurement(QByteArray(summary).replace("target_reached", "correction_unvalidated"),
                             curve));
        auto g = measurement(summary, curve);
        QVERIFY(g);
        QCOMPARE(g->curve.degrees(25), 90.);
        QCOMPARE(g->curve.degrees(41), 105.);
        QCOMPARE(g->curve.degrees(57), 120.);
        auto restored = AngleCurve::parse(g->curve.json());
        QVERIFY(restored);
        QCOMPARE(restored->degrees(36), 100.);
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QImage split(3000, 3000, QImage::Format_Grayscale8);
        split.fill(0);
        memset(split.bits(), 255, 1500 * split.bytesPerLine());
        auto path = tmp.filePath("corrected.raw");
        auto job = QtConcurrent::run(renderTrack, split, *g, 2, false, path, QSysInfo::BigEndian);
        QCOMPARE(job.result(), QString());
        QFile file(path);
        QVERIFY(file.open(QFile::ReadOnly));
        QCOMPARE(file.readAll().right(1500), QByteArray(1500, '\xaa'));
    }

    void splineSpans() {
        auto curve = AngleCurve::parse({{"k", 3},
                                        {"t", QJsonArray{25, 25, 25, 25, 32, 47, 58, 58, 58, 58}},
                                        {"c", QJsonArray{17, 12, 3, -2, -28, 9}}});
        QVERIFY(curve);
        QVERIFY(qAbs(curve->degrees(27) - 13.20102964) < 1e-7);
        QVERIFY(qAbs(curve->degrees(32) - 6.84641873) < 1e-7);
        QVERIFY(qAbs(curve->degrees(42) + 2.41136893) < 1e-7);
        QVERIFY(qAbs(curve->degrees(47) + 9.94871795) < 1e-7);
        QVERIFY(qAbs(curve->degrees(53) + 16.58120942) < 1e-7);
    }

    void track() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QImage white(3000, 3000, QImage::Format_Grayscale8);
        white.fill(255);
        Geometry g{23347.02, 1.3899902, 25.2766};
        auto path = tmp.filePath("test.raw");
        auto job = QtConcurrent::run(renderTrack, white, g, 4, false, path, QSysInfo::BigEndian);
        QCOMPARE(job.result(), QString());
        QFile file(path);
        QVERIFY(file.open(QFile::ReadOnly));
        auto bytes = file.readAll();
        QCOMPARE(bytes.size(), 4 * 2352);
        QCOMPARE(bytes.right(2352), QByteArray(2352, '\xaa'));
        file.close();
        auto canceled =
            QtConcurrent::run(renderTrack, white, g, 355500, true, path, QSysInfo::BigEndian);
        canceled.cancel();
        canceled.waitForFinished();
        QVERIFY(file.open(QFile::ReadOnly));
        QCOMPARE(file.readAll(), bytes);
        auto failure =
            QtConcurrent::run(renderTrack, white, g, 4, false, tmp.path(), QSysInfo::BigEndian);
        QVERIFY(!failure.result().isEmpty());
    }
    void measurementMedia() {
        QByteArray cd =
            R"({"configuration":{"parsed":{"current_profile_name":"CD-R"}},"toc":{"parsed":{"tracks":[{"track":1,"data":true},{"track":170}]}}})";
        QVERIFY(isDataCd(cd));
        QVERIFY(!isDataCd(QByteArray(cd).replace("true", "false")));
        QVERIFY(!isDataCd(QByteArray(cd).replace("CD-R", "DVD-R")));
        QVERIFY(!isDataCd(QByteArray(cd).replace("\"track\":1,", "\"track\":170,")));
        QVERIFY(!isDataCd("{}"));
    }
    void sampleOrder() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage art(3000, 3000, QImage::Format_Grayscale8);
        art.fill(127);
        Geometry g{23347.02, 1.3899902, 25.2766};
        QByteArray audio[2];
        for (auto order : {QSysInfo::BigEndian, QSysInfo::LittleEndian}) {
            auto path = dir.filePath("track");
            auto job = QtConcurrent::run(renderTrack, art, g, 32, true, path, order);
            QCOMPARE(job.result(), QString());
            QFile file(path);
            QVERIFY(file.open(QFile::ReadOnly));
            audio[order] = file.readAll();
        }
        QVERIFY(audio[0] != audio[1]);
        for (int i = 0; i < audio[0].size(); i += 2)
            std::swap(audio[0][i], audio[0][i + 1]);
        QCOMPARE(audio[0], audio[1]);
    }
#ifndef Q_OS_WIN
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
#endif
};
QTEST_MAIN(Tests)
#include "test.moc"
