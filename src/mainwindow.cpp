// Based on CDImage by arduinocelentano, Copyright (C) 2008-2022
#include "mainwindow.h"
#include <cmath>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

static QLabel *hint(QString text) {
    auto label = new QLabel(text);
    label->setWordWrap(true);
    label->setObjectName("hint");
    return label;
}

static QPushButton *button(QString text, QLayout *layout, std::function<void()> action,
                           bool primary = false) {
    auto b = new QPushButton(text);
    if (primary)
        b->setObjectName("primary");
    b->setCursor(Qt::PointingHandCursor);
    QObject::connect(b, &QPushButton::clicked, b, action);
    layout->addWidget(b);
    return b;
}

MainWindow::MainWindow() {
    setWindowTitle("CD Art");
    resize(1080, 760);
    setStyleSheet(R"(
    QWidget { selection-background-color:#6352ac; background:#171821; color:#f2f1fa; font-size:14px }
    #brand { font-size:25px; font-weight:750 }
    #hint { color:#b1b4cb; line-height:1.4 }
    #stage, #stage QLabel { background:#101118; border-radius:16px }
    #title { font-size:19px; font-weight:bold }
    QPushButton,QComboBox,QAbstractSpinBox,QLineEdit { background:#292b3b; border:1px solid #3a3c4f; padding:6px; border-radius:7px }
    QAbstractSpinBox QLineEdit { background:transparent; border:none; padding:0 }
    QPushButton { font-weight:600; padding:8px 14px }
    QPushButton:hover,QAbstractSpinBox:focus,QComboBox:hover {border-color:#b5a0ff}
    QPushButton#primary { background:#bba7ff; border:none; color:#211933 }
    QPushButton#primary:hover {background:#d4c6ff}
    QWidget:disabled {color:#818194}
    QCheckBox::indicator {width:16px; height:16px; border:1px solid #777b98; border-radius:4px}
    QCheckBox::indicator:checked {background:#bba7ff; border:3px solid #574890}
    QTabWidget::pane {border:none}
    QScrollArea {border:none}
    QTabBar::tab {padding:12px 15px; color:#b1b4cb; border-bottom:2px solid #333543; font-weight:bold}
    QTabBar::tab:selected {color:#c7b7ff; border-bottom-color:#bba7ff}
    QProgressBar {background:#303141; border:none; border-radius:3px; max-height:6px}
    QProgressBar::chunk {background:#84e1ce}
    QPlainTextEdit {background:#101118; border:none; padding:8px; font-family:monospace; font-size:12px}
    )");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 20, 26, 18);
    layout->setSpacing(16);
    auto header = new QHBoxLayout(toolbar);
    header->setContentsMargins(0, 0, 0, 0);
    auto brand = new QLabel("<span style='color:#bba7ff'>◉</span>  CD Art");
    brand->setObjectName("brand");
    header->addWidget(brand);
    header->addStretch();
    header->addWidget(hint("Recorder  "));
    header->addWidget(drive);
    drive->setObjectName("recorder");
    auto scan = [this] {
        drive->clear();
#ifdef Q_OS_WIN
        for (const auto &root : QDir::drives()) {
            auto path = QDir::toNativeSeparators(root.absoluteFilePath());
            if (GetDriveTypeW(reinterpret_cast<LPCWSTR>(path.utf16())) == DRIVE_CDROM)
                drive->addItem(path.left(2));
        }
#else
        for (QString name : QDir("/dev").entryList({"sr[0-9]*"}, QDir::System))
            drive->addItem("/dev/" + name);
#endif
        if (!drive->count())
            drive->setPlaceholderText("No drive");
        else
            drive->setCurrentIndex(0);
    };
    scan();
    button("Refresh", header, scan);
    button("Disc info", header, [this] { inspect(); });
    layout->addWidget(toolbar);
    auto body = new QHBoxLayout;
    body->setSpacing(22);
    auto stage = new QWidget;
    stage->setObjectName("stage");
    auto canvas = new QVBoxLayout(stage);
    canvas->setContentsMargins(20, 18, 20, 18);
    canvas->addWidget(details);
    canvas->addWidget(preview, 1);
    auto controls = hint("Drag to move   •   Scroll to zoom   •   Double-click to center");
    controls->setAlignment(Qt::AlignCenter);
    canvas->addWidget(controls);
    body->addWidget(stage, 1);
    auto panel = new QScrollArea;
    panel->setFixedWidth(390);
    panel->setWidgetResizable(true);
    panel->setWidget(tabs);
    body->addWidget(panel);
    layout->addLayout(body, 1);
    layout->addWidget(bar);
    auto footer = new QHBoxLayout;
    footer->addWidget(status, 1);
    footer->addWidget(cancel);
    button("Activity", footer, [this] { log->setVisible(log->isHidden()); });
    layout->addLayout(footer);
    layout->addWidget(log);
    log->setMaximumHeight(120);
    log->setReadOnly(true);
    log->setMaximumBlockCount(3000);
    log->hide();
    cancel->hide();
    bar->setTextVisible(false);
    bar->setValue(0);
    connect(cancel, &QPushButton::clicked, this, [this] {
        if (render.isRunning())
            render.cancel();
    });
    connect(&render, &QFutureWatcher<QString>::progressValueChanged, bar, &QProgressBar::setValue);
#ifdef Q_OS_WIN
    probe = QCoreApplication::applicationDirPath() + "/probe/Scripts/python.exe";
#else
    probe = QCoreApplication::applicationDirPath() + "/probe/bin/python";
#endif
    if (!QFileInfo(probe).isExecutable())
        probe = "disc-probe";
    results = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(results);
    artworkTab();
    writeTab();
    calibrationTab();
    tabs->setMinimumHeight(565);
    for (auto spin : findChildren<QAbstractSpinBox *>())
        spin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
    refresh();
}

void MainWindow::artworkTab() {
    auto page = new QWidget;
    tabs->addTab(page, "Artwork");
    auto box = new QVBoxLayout(page);
    box->setSpacing(12);
    auto title = new QLabel("Midnight coast");
    title->setTextFormat(Qt::PlainText);
    title->setObjectName("title");
    box->addWidget(title);
    auto sources = new QComboBox;
    sources->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sources->addItems({"Midnight coast", "Calibration spokes", "Contrast rings"});
    auto zoom = new QSpinBox, contrast = new QSpinBox, rotation = new QSpinBox;
    auto invert = new QCheckBox("Invert tones");
    auto reset = [=, this] {
        zoom->setValue(100);
        contrast->setValue(100);
        rotation->setValue(0);
        invert->setChecked(false);
        preview->offset = {};
        preview->update();
    };
    button(
        "Open image…", box,
        [=, this] {
            auto path = QFileDialog::getOpenFileName(
                this, "Open artwork", {},
                "Images (*.png *.jpeg *.jpg *.webp *.bmp *.tif *.tiff *.svg);;All files (*)");
            if (path.isEmpty())
                return;
            QImageReader reader(path);
            reader.setAutoTransform(true);
            auto image = reader.read();
            if (image.isNull()) {
                QMessageBox::warning(this, "Image", reader.errorString());
                return;
            }
            if (sources->count() > 3)
                sources->removeItem(3);
            sources->addItem(QFileInfo(path).fileName(), image);
            sources->setCurrentIndex(3);
            title->setText(
                title->fontMetrics().elidedText(QFileInfo(path).fileName(), Qt::ElideMiddle, 320));
            preview->setArt(image);
            reset();
        },
        true);
    box->addWidget(hint("Or choose a built-in design"));
    box->addWidget(sources);
    connect(sources, &QComboBox::activated, this, [=, this](int i) {
        title->setText(title->fontMetrics().elidedText(sources->currentText(), Qt::ElideMiddle, 320));
        preview->setArt(i == 3 ? sources->currentData().value<QImage>() : pattern(i));
        reset();
    });
    auto form = new QFormLayout;
    form->setSpacing(12);
    box->addLayout(form);
    auto control = [&](QString name, QSpinBox *spin, int low, int high, int &value) {
        spin->setRange(low, high);
        spin->setSuffix(spin == rotation ? "°" : " %");
        spin->setValue(value);
        form->addRow(name, spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, &value](int n) {
            value = n;
            preview->update();
        });
    };
    control("Zoom", zoom, 10, 800, preview->zoom);
    control("Rotation", rotation, -180, 180, preview->rotation);
    control("Contrast", contrast, 0, 500, preview->contrast);
    connect(preview, &CDPreview::zoomRequested, zoom, &QSpinBox::setValue);
    connect(invert, &QCheckBox::toggled, this, [this](bool on) {
        preview->invert = on;
        preview->update();
    });
    box->addWidget(invert);
    box->addWidget(noise);
    button("Reset placement and tones", box, reset);
    box->addStretch();
    button("Continue to disc settings   →", box, [this] { tabs->setCurrentIndex(2); }, true);
}

Geometry MainWindow::geometry() const {
    // The editor rounds values for display. Use the full calibration until a field is edited.
    const auto values = profiles->currentData().toList();
    if (values.size() >= 3)
        return {values[0].toDouble(), values[1].toDouble(), values[2].toDouble(), curve};
    return {first->value(), delta->value(), radius->value(), curve};
}
int MainWindow::sectors() const { return minutes->value() * 4500; }
void MainWindow::setGeometry(Geometry g, int profile) {
    curve = g.curve;
    first->setValue(g.first);
    delta->setValue(g.delta);
    radius->setValue(g.radius);
    profiles->setCurrentIndex(profile);
    refresh();
}
void MainWindow::refresh() {
    auto g = geometry();
    preview->inner = g.radius;
    preview->outer = qMin(59., g.outer(sectors()));
    preview->update();
    details->setText(
        QString("<b style='color:#8ae1d0'>PREVIEW</b>&nbsp;&nbsp;&nbsp;%1 to %2 mm　 •　 %3 min")
            .arg(g.radius, 0, 'f', 1)
            .arg(g.outer(sectors()), 0, 'f', 1)
            .arg(minutes->value()) +
        (curve.empty() ? "" : "   •   Angle correction active"));
}

void MainWindow::writeTab() {
    auto page = new QWidget;
    tabs->addTab(page, "Write");
    auto box = new QVBoxLayout(page);
    box->setSpacing(8);
    box->addWidget(hint("Disc profile"));
    profiles->setObjectName("profiles");
    box->addWidget(profiles);
    auto add = [this](QString name, Geometry g) {
        QVariantList values{g.first, g.delta, g.radius};
        if (!g.curve.empty())
            values.append(QJsonDocument(g.curve.json()).toJson(QJsonDocument::Compact));
        profiles->addItem(name, values);
    };
    add("Verbatim CD-R 52× · CMC 97m26s66f", {23347.02, 1.3899902, 25.2766});
    add("Verbatim CD-RW 8–10× · SERL 1", {22951.52, 1.3865961, 24.5});
    add("Verbatim CD-RW 8–10× · SERL 2", {22951.07, 1.3865958, 24.5});
    add("eProformance CD-RW · Prodisc", {22936.085, 1.38314, 24.5});
    add("TDK CD-RW · High Speed", {23000.145, 1.38659775, 24.5});
    QFile preset(":/profiles/97-17-06.json");
    if (preset.open(QIODevice::ReadOnly)) {
        auto data = QJsonDocument::fromJson(preset.readAll()).object();
        auto correction = AngleCurve::parse(data["spline"].toObject());
        if (correction) {
            const double delta = data["delta"].toDouble();
            const double radius = data["radius"].toDouble();
            add(data["name"].toString(), {data["first"].toDouble(), delta, radius, *correction});
            add("CD-R 97-17-06 (measured)", {data["measuredFirst"].toDouble(), delta, radius, *correction});
        }
    }
    QSettings saved;
    saved.beginGroup("profiles");
    for (auto name : saved.childKeys()) {
        auto values = saved.value(name);
        int index = profiles->findText(name);
        if (index >= 0 && profiles->itemData(index) == values)
            continue;
        profiles->addItem(index < 0 ? name : name + " (saved)", values);
    }
    profiles->setPlaceholderText("Custom geometry");
    auto form = new QFormLayout;
    box->addLayout(form);
    auto field = [&](QString label, QDoubleSpinBox *spin, double lo, double hi, int digits) {
        spin->setDecimals(digits);
        spin->setRange(lo, hi);
        spin->setSingleStep(std::pow(10, 2 - digits));
        form->addRow(label, spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this] {
            profiles->setCurrentIndex(-1);
            refresh();
        });
    };
    field("First turn (bytes)", first, 18000, 30000, 6);
    field("Delta (bytes/turn)", delta, .8, 2, 10);
    field("Start radius (mm)", radius, 22, 28, 5);
    auto load = [this](int i) {
        auto v = profiles->itemData(i).toList();
        if (v.size() != 3 && v.size() != 4)
            return;
        Geometry g{v[0].toDouble(), v[1].toDouble(), v[2].toDouble()};
        if (v.size() == 4) {
            auto savedCurve = AngleCurve::parse(QJsonDocument::fromJson(v[3].toByteArray()).object());
            if (!savedCurve) {
                profiles->setCurrentIndex(-1);
                finish("Invalid saved correction curve. Profile was not loaded.");
                return;
            }
            g.curve = *savedCurve;
        }
        setGeometry(g, i);
    };
    connect(profiles, &QComboBox::activated, this, load);
    button("Save as new profile…", box, [=, this] {
        auto name = QInputDialog::getText(this, "Save profile", "Unique profile name").trimmed();
        if (name.isEmpty())
            return;
        if (name.contains('/') || name.contains('\\') || profiles->findText(name) >= 0) {
            QMessageBox::warning(this, "Profile", "Use a new name without slashes.");
            return;
        }
        add(name, geometry());
        profiles->setCurrentIndex(profiles->count() - 1);
        QSettings().setValue("profiles/" + name, profiles->currentData());
    });
    auto opts = new QFormLayout;
    minutes->setRange(4, 79);
    minutes->setValue(79);
    minutes->setSuffix(" min");
    speed->setRange(1, 52);
    speed->setValue(10);
    speed->setSuffix("×");
    opts->addRow("Track length", minutes);
    opts->addRow("Write speed", speed);
    box->addLayout(opts);
    connect(minutes, &QSpinBox::valueChanged, this, &MainWindow::refresh);
    load(0);
    box->addWidget(hint("Use a matching batch or calibrate first. This audio track contains loud noise. "
                        "Never play it."));
    box->addStretch();
    button("Export raw track…", box, [this] { exportTrack(false); });
    button("Render and burn…", box, [this] { exportTrack(true); }, true);
}

void MainWindow::calibrationTab() {
    auto page = new QWidget;
    tabs->insertTab(1, page, "Calibrate");
    auto box = new QVBoxLayout(page);
    box->setSpacing(8);
    box->addWidget(hint("1   Use a blank 80-minute CD from your batch. This step consumes one disc."));
    button("Create measurement disc…", box, [this] { prepareDisc(); });
    box->addWidget(hint("2   Reinsert the random-data disc. Never measure an audio disc. Check timing "
                        "for CAV rotation. Uneven pitch can take over an hour to measure."));
    auto form = new QFormLayout;
    readSpeed->setRange(1, 52);
    readSpeed->setValue(8);
    readSpeed->setSuffix("×");
    form->addRow("Read speed", readSpeed);
    box->addLayout(form);
    auto pair = new QHBoxLayout;
    box->addLayout(pair);
    button("Check timing", pair, [this] { measure(true); });
    button("Measure", pair, [this] { measure(false); }, true);
    button("Import disc-probe summary…", box, [this] {
        auto path = QFileDialog::getOpenFileName(this, "Open measurement", results, "JSON (*.json)");
        if (!path.isEmpty())
            importFit(path);
    });
    box->addWidget(hint("3   Burn the spokes design on another blank. Estimate signed twist from 27 to "
                        "55 mm. Reverse the sign if the error grows."));
    auto twist = new QDoubleSpinBox;
    twist->setRange(-720, 720);
    twist->setSuffix("°");
    box->addWidget(twist);
    button("Apply twist correction", box, [this, twist] {
        first->setValue(first->value() + twist->value() / 360 / .343);
        twist->setValue(0);
        tabs->setCurrentIndex(2);
    });
    box->addStretch();
}

void MainWindow::closeEvent(QCloseEvent *e) {
    if (!tabs->isEnabled()) {
        e->ignore();
        QMessageBox::information(this, "Job active",
                                 "Wait for the current job to finish before closing.");
    }
}
