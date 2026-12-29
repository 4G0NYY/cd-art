#pragma once
#include "cdpreview.h"
#include "disc.h"
#include <QFutureWatcher>
#include <QtWidgets>

class MainWindow : public QWidget {
public:
    MainWindow();

private:
    QWidget *toolbar = new QWidget;
    CDPreview *preview = new CDPreview;
    QTabWidget *tabs = new QTabWidget;
    QComboBox *drive = new QComboBox, *profiles = new QComboBox;
    QDoubleSpinBox *first = new QDoubleSpinBox, *delta = new QDoubleSpinBox,
                   *radius = new QDoubleSpinBox;
    QSpinBox *speed = new QSpinBox, *readSpeed = new QSpinBox, *minutes = new QSpinBox;
    QCheckBox *noise = new QCheckBox("Random dithering");
    QLabel *status = new QLabel("Ready"), *details = new QLabel;
    QPushButton *cancel = new QPushButton("Cancel");
    QProgressBar *bar = new QProgressBar;
    QPlainTextEdit *log = new QPlainTextEdit;
    QFutureWatcher<QString> render;
    AngleCurve curve;
    QTemporaryDir work;
    QString probe, results;
    QByteArray report;
    void artworkTab();
    void calibrationTab();
    void writeTab();
    Geometry geometry() const;
    void setGeometry(Geometry g, int profile = -1);
    void refresh();
    int sectors() const;
    void start(QString text);
    void finish(QString text);
    void run(QString program, QStringList args, std::function<void(QString)> done);
    void inspect(bool burn = false, bool data = false);
    void confirmWrite(int capacity, bool data);
    void scanGeometry(bool timing);
    void exportTrack(bool burn);
    void prepareDisc();
    void measure(bool timing);
    void importFit(QString file);
    void closeEvent(QCloseEvent *event) override;
};
