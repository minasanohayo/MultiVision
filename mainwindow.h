#ifndef USB_RECEIVER_H
#define USB_RECEIVER_H
#include "detectprocess.h"
#include "frameprocessorworker.h"
#include "imageprocessor.h"
#include "mcv.h"
#include "player/player.h"
#include "serialframeparser.h"
#include "sudokuwidget.h"
#include "xe_qtcvutils.h"
#include "xeimage.h"
#include <QDateTime>
#include <QElapsedTimer>
#include <QList>
#include <QMainWindow>
#include <QScrollBar>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <list>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget* parent = nullptr);
    ~MainWindow();
    void processes(cv::Mat& mat);

public slots:
    void processes(); // with m_image

signals:
    void frameReady(cv::Mat frame);
    void workerParamsChanged(const FrameProcessParams& params);

private slots:
    void onFrameProcessed(QImage display, cv::Mat result);
    void onAsciiTextReady(const QString& text);
    void onPackageDetectReady(QImage display);

    void on_refreshPortsButton_clicked();

    void on_connectButton_clicked();
    void onPortReadyRead();

    void onError(QSerialPort::SerialPortError error);

    void on_pushClear_clicked();
    void on_tickTimeout();
    void on_uvcTimeout();

    void on_detectButton_clicked();

    void on_blurButton_clicked();
    void on_blurKernelBox_valueChanged(int arg1);

    void on_gaussianButton_clicked();
    void on_gaussianKernelSpinBox_valueChanged(int arg1);
    void on_gaussianScrollBar_valueChanged(int value);

    void on_switchInputButton_clicked();

    void on_uvcButton_clicked();

    void on_bilateralDScrollBar_valueChanged(int value);

    void on_bilateralSCScrollBar_valueChanged(int value);

    void on_bilateralSSScrollBar_valueChanged(int value);

    void on_bilateralButton_clicked();

    void on_sobelButton_clicked();

    void on_cannyButton_clicked();

    void on_cannyThreshold1ScrollBar_valueChanged(int value);

    void on_cannyThreshold2ScrollBar_valueChanged(int value);

    void on_actionsave_triggered();

    void on_bilateralSSScrollBar_sliderReleased();

    void on_bilateralSCScrollBar_sliderReleased();

    void on_bilateralDScrollBar_sliderReleased();

    void on_grayButton_clicked();

    void on_histButton_clicked();

    void on_thresholdScrollBar_sliderReleased();

    void on_thresholdScrollBar_2_sliderReleased();

    void on_thresholdButton_clicked();

    void on_asciiArtButton_clicked();

    void on_fontComboBox_currentFontChanged(const QFont& f);

    void on_fontSizeSpinBox_valueChanged(int arg1);

    void on_font_w_valueChanged(int arg1);

    void on_font_h_valueChanged(int arg1);

    void on_pushButton_clicked();

    void on_pushButton_4_clicked();

    void on_openImageButton_clicked();

    void on_openVideoButton_clicked();

    void on_playButton_clicked();

    void on_pauseButton_clicked();

    void on_packageDetect_clicked();

    void on_SIFT_BUTTON_clicked();

    void on_sudokuButton_clicked();

    void on_pushButton_5_clicked();


    void on_LaplacianButton_clicked();

private:
    Ui::MainWindow* ui;
    void updatePortList(); // 更新com口列表
    void updateCurrentPortInfo(QString description, QString manufacturer);
    void initFontsList();
    QSerialPort* serialPort;
    SerialFrameParser m_frameParser; // 串口 JPEG 流拆包

    void updateImage(QImage& img);
    QDateTime currentDateTime = QDateTime::currentDateTime();

    QTimer* tickTimer;
    QTimer* uvcTimer;
    QElapsedTimer jpegFrameTime;
    std::list<uint32_t> bytesList;
    unsigned long bytesSum;
    unsigned int tickTimeout;
    unsigned int uvcTimeout;

    // Xe_QtCVUtils QtCVUtils;
    // QImage m_image;
    XeImage* xm_image;
    Player m_player;
    cv::VideoCapture uvcCap; // uvc class
    mCv m_cv;
    SudokuWidget* m_sudokuWidget = nullptr;

    QThread m_workerThread;              // 帧处理工作线程
    FrameProcessorWorker m_worker;
    void updateWorkerParams();           // 读 UI 控件状态 -> 发给 worker

    QSettings m_settings{"ssetting.ini", QSettings::IniFormat};

    cv::Mat m_templ;
    cv::Mat m_templ_gray;

    cv::Mat mat_processBegin;
    cv::Mat mat_processEnd;

protected:
    void dropEvent(QDropEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
};

#endif // USB_RECEIVER_H
