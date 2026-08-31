#ifndef FRAMEPROCESSORWORKER_H
#define FRAMEPROCESSORWORKER_H

#include <QImage>
#include <QObject>
#include <QString>
#include <opencv.hpp>

#include "detectprocess.h"
#include "imageprocessor.h"
#include "mcv.h"

/*
 * 帧处理工作线程（moveToThread 到 QThread 中运行）
 *
 * 只做计算，不碰任何 UI：
 *   变换链(ImageProcessor) → 终端(打包检测/ASCII画/人脸检测/SIFT) → matToQImg
 * 结果通过信号发回主线程。
 *
 * 主线程投递:  frameReady(帧) + workerParamsChanged(参数)
 * 工作线程发回: frameProcessed(QImage, Mat) / asciiTextReady(QString) / packageDetectReady(QImage)
 */
struct FrameProcessParams {
    ImageProcessParams chain;          // 变换链参数

    bool asciiEnabled = false;
    int asciiFontW = 10;
    int asciiFontH = 16;

    bool faceDetectEnabled = false;
    bool siftEnabled = false;
    bool packageDetectEnabled = false;
};

Q_DECLARE_METATYPE(FrameProcessParams)
Q_DECLARE_METATYPE(cv::Mat) // 队列连接跨线程传 cv::Mat 需要

class FrameProcessorWorker : public QObject {
    Q_OBJECT
public:
    explicit FrameProcessorWorker(QObject* parent = nullptr);

public slots:
    void onFrameReady(cv::Mat frame);
    void onParamsChanged(const FrameProcessParams& params);

signals:
    // 变换链 + 人脸/SIFT 之后的结果；display 为 matToQImg 产物(数据自持)
    void frameProcessed(QImage display, cv::Mat result);
    // ASCII 画终端：只回传文本，不回图像
    void asciiTextReady(const QString& text);
    // 打包检测终端：只回传显示图像
    void packageDetectReady(QImage display);

private:
    ImageProcessor m_processor;
    DetectProcess m_detect;
    mCv m_cv;
    FrameProcessParams m_params;
    QString m_onnx;
    QString m_templatePath;
};

#endif // FRAMEPROCESSORWORKER_H
