#include "converter.h"
#include "mainwindow.h"
#include <QtConcurrentRun>
#ifdef Q_OS_WIN
#include "windowsrecorder.h"
#endif

void MainWindow::start(QString text) {
    tabs->setEnabled(false);
    toolbar->setEnabled(false);
    preview->setEnabled(false);
    status->setText(text);
    log->appendPlainText(text);
    bar->setRange(0, 0);
}
void MainWindow::finish(QString text) {
    tabs->setEnabled(true);
    toolbar->setEnabled(true);
    preview->setEnabled(true);
    cancel->hide();
    status->setText(text);
    log->appendPlainText(text);
    bar->setRange(0, 100);
    bar->setValue(0);
}

void MainWindow::run(QString program, QStringList args, std::function<void(QString)> done) {
    auto process = new QProcess(this);
    report.clear();
    log->appendPlainText(program + " " + args.join(" "));
    if (program == probe) {
        if (program != "disc-probe") {
            QStringList options{"-I", "-u", "-X", "utf8"};
            if (args.first() == "geo") {
                QFile script(":/src/measure.py");
                if (!script.open(QIODevice::ReadOnly)) {
                    process->deleteLater();
                    finish("Cannot load the measurement script.");
                    return;
                }
                options << "-c" << QString::fromUtf8(script.readAll());
            } else {
                options << "-m" << "discprobe";
            }
            args = options + args;
        }
        cancel->show();
#ifdef Q_OS_WIN
        connect(cancel, &QPushButton::clicked, process, &QProcess::kill);
#else
        connect(cancel, &QPushButton::clicked, process, &QProcess::terminate);
#endif
    }
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    env.insert("PYTHONUNBUFFERED", "1");
    env.insert("PYTHONUTF8", "1");
    process->setProcessEnvironment(env);
    process->setWorkingDirectory(results);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::readyRead, this, [this, process] {
        auto chunk = process->readAll();
        if (report.size() < 1024 * 1024)
            report.append(chunk);
        log->moveCursor(QTextCursor::End);
        log->insertPlainText(QString::fromUtf8(chunk).replace('\r', '\n'));
        log->ensureCursorVisible();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        log->show();
        log->appendPlainText(process->errorString());
        finish("Cannot start " + QFileInfo(process->program()).fileName() + ". Check installation.");
        process->deleteLater();
    });
    connect(process, &QProcess::finished, this,
            [this, process, done](int code, QProcess::ExitStatus exit) {
                process->deleteLater();
                if (code || exit != QProcess::NormalExit) {
                    log->show();
                    finish(QFileInfo(process->program()).fileName() + " failed. See Activity.");
                    return;
                }
                cancel->hide();
                done(QString::fromUtf8(report));
            });
    process->start(program, args);
}

void MainWindow::inspect(bool burn, bool data) {
    if (drive->currentText().isEmpty()) {
        finish("Connect a recorder and click Refresh.");
        return;
    }
    start("Checking disc…");
#ifdef Q_OS_WIN
    auto watcher = new QFutureWatcher<WindowsDisc>(this);
    connect(watcher, &QFutureWatcher<WindowsDisc>::finished, this, [=, this] {
        auto disc = watcher->result();
        watcher->deleteLater();
        if (!burn || disc.capacity <= 0) {
            finish(disc.message);
            return;
        }
        confirmWrite(disc.capacity, data);
    });
    watcher->setFuture(QtConcurrent::run(inspectWindowsDisc, drive->currentText()));
#else
    auto dev = "dev=" + drive->currentText();
    run("cdrecord", {"-v", dev, "-minfo"}, [=, this](QString report) {
        int capacity = blankCapacity(report);
        if (!burn) {
            log->show();
            finish(capacity ? QString("Blank CD • %1 writable sectors").arg(capacity)
                            : "See Activity for media details.");
            return;
        }
        confirmWrite(capacity, data);
    });
#endif
}

void MainWindow::confirmWrite(int capacity, bool data) {
    int needed = data ? 355500 : sectors();
    QString path = work.filePath(data ? "measure.iso" : "art.raw");
    if (capacity < needed || QFileInfo(path).size() != needed * (data ? 2048 : 2352)) {
        log->show();
        finish("Write blocked. Check image size and insert a blank CD with sufficient capacity.");
        return;
    }
    QString prompt =
        QString("Write %1 to %2 at %3×?\n\n%4 sectors available, %5 needed. This "
                "consumes the blank disc.%6")
            .arg(data ? "a random-data measurement disc" : "the current artwork", drive->currentText())
            .arg(speed->value())
            .arg(capacity)
            .arg(needed)
            .arg(data ? "" : "\nNever play this audio track. It contains loud noise.");
    if (QMessageBox::warning(this, "Confirm disc write", prompt, QMessageBox::Yes | QMessageBox::Cancel,
                             QMessageBox::Cancel) != QMessageBox::Yes) {
        finish("Write canceled.");
        return;
    }
    start("Writing disc. Keep the drive connected.");
    log->show();
    auto completed = [this, data](QString error) {
        if (!error.isEmpty()) {
            finish(error);
            return;
        }
        finish(data ? "Measurement disc written. Reinsert it and check timing."
                    : "Artwork written. Do not play the disc.");
    };
#ifdef Q_OS_WIN
    auto writer = new QFutureWatcher<QString>(this);
    connect(writer, &QFutureWatcher<QString>::finished, this, [writer, completed] {
        writer->deleteLater();
        completed(writer->result());
    });
    writer->setFuture(
        QtConcurrent::run(writeWindowsDisc, drive->currentText(), path, needed, speed->value(), data));
#else
    run("cdrecord",
        {"-v", "dev=" + drive->currentText(), "speed=" + QString::number(speed->value()), "-dao",
         data ? "-xa" : "-audio", path},
        [completed](QString) { completed({}); });
#endif
}

void MainWindow::exportTrack(bool burn) {
    if (geometry().outer(sectors()) > 60) {
        finish("Track extends past the rim. Check geometry or reduce length.");
        return;
    }
    if (burn && (drive->currentText().isEmpty() || !work.isValid())) {
        finish("A recorder and writable temporary folder are required.");
        return;
    }
    QString path = burn ? work.filePath("art.raw")
                        : QFileDialog::getSaveFileName(this, "Export audio track", "art.raw",
                                                       "Raw CD audio (*.raw)");
    if (path.isEmpty())
        return;
    if (QStorageInfo(QFileInfo(path).absolutePath()).bytesAvailable() < qint64(sectors()) * 2352) {
        finish("Not enough space for the track.");
        return;
    }
    start("Rendering audio track…");
    bar->setRange(0, 100);
    bar->setValue(0);
    cancel->show();
    connect(
        &render, &QFutureWatcher<QString>::finished, this,
        [this, burn, path] {
            cancel->hide();
            if (render.isCanceled()) {
                finish("Render canceled.");
                return;
            }
            auto error = render.result();
            if (!error.isEmpty()) {
                finish("Export failed: " + error);
                return;
            }
            if (burn)
                inspect(true);
            else {
                log->appendPlainText(path);
                finish("Track exported. Do not play the audio.");
            }
        },
        Qt::SingleShotConnection);
    auto order = QSysInfo::BigEndian;
#ifdef Q_OS_WIN
    if (burn)
        order = QSysInfo::LittleEndian;
#endif
    render.setFuture(QtConcurrent::run(renderTrack, preview->artwork(3000), geometry(), sectors(),
                                       noise->isChecked(), path, order));
}

void MainWindow::prepareDisc() {
    if (!work.isValid() || drive->currentText().isEmpty()) {
        finish("A recorder and writable temporary folder are required.");
        return;
    }
    start("Preparing random data…");
    QString path = work.filePath("measure.iso");
    QFile::remove(path);
    run(probe, {"random", "--media", "cd", "--sectors", "355500", "--output", path},
        [this](QString) { inspect(true, true); });
}

void MainWindow::measure(bool timing) {
    auto device = drive->currentText();
    if (device.isEmpty()) {
        finish("Connect a recorder and click Refresh.");
        return;
    }
    start("Checking measurement disc…");
#ifdef Q_OS_WIN
    auto out = work.filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!work.isValid()) {
        finish("A writable temporary directory is required.");
        return;
    }
    run(probe, {"info", "--drive", device, "--out", out}, [=, this](QString) {
        QDirIterator files(out, {"info.json"}, QDir::Files, QDirIterator::Subdirectories);
        QFile info(files.hasNext() ? files.next() : QString());
        if (!info.open(QIODevice::ReadOnly) || !isDataCd(info.readAll())) {
            finish("Insert a random-data CD. Cannot verify a data-only track list.");
            return;
        }
        scanGeometry(timing);
    });
#else
    run("cdrecord", {"-v", "dev=" + device, "-minfo"}, [=, this](QString report) {
        if (!report.contains(QRegularExpression("Mounted media type:\\s+CD-RW?\\s")) ||
            !report.contains(QRegularExpression("\\d+\\s+\\d+\\s+Data\\s+")) ||
            report.contains(QRegularExpression("\\d+\\s+\\d+\\s+Audio\\s+"))) {
            finish("Insert a random-data CD. Audio and blank discs cannot be measured.");
            return;
        }
        scanGeometry(timing);
    });
#endif
}
void MainWindow::scanGeometry(bool timing) {
    auto device = drive->currentText();
    auto out = results + "/" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    start(timing ? "Checking drive timing…" : "Measuring geometry…");
    log->show();
    run(probe,
        {timing ? "timing" : "geo", "--media", "cd", "--drive", device, "--speed",
         QString::number(readSpeed->value()) + "x", "--out", out},
        [=, this](QString output) {
            if (timing) {
                finish(output.contains("Rotation: CAV")
                           ? "CAV rotation detected. Measure at the same speed."
                           : "CAV unconfirmed. Check Activity or try a different read speed.");
                return;
            }
            QDirIterator files(out, {"summary.json"}, QDir::Files, QDirIterator::Subdirectories);
            if (files.hasNext())
                importFit(files.next());
            else
                finish("No geometry summary found.");
        });
}
void MainWindow::importFit(QString path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        finish(file.errorString());
        return;
    }
    QFile correction(QFileInfo(path).dir().filePath("correction.json"));
    QByteArray curve;
    if (correction.open(QIODevice::ReadOnly))
        curve = correction.readAll();
    auto g = measurement(file.readAll(), curve);
    if (!g) {
        finish("Check the CD measurement and its matching correction.json. Incomplete fits cannot be "
               "used.");
        return;
    }
    setGeometry(*g);
    tabs->setCurrentIndex(2);
    finish("Measurement applied. Test spokes before saving the profile.");
}
