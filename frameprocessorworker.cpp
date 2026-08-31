#include "frameprocessorworker.h"
#include "xe_qtcvutils.h"
#include <QDebug>
FrameProcessorWorker::FrameProcessorWorker(QObject* parent)
    : QObject(parent)
    , m_onnx("D:/openCV/onnx_model/face_detection_yunet_2023mar.onnx")
    , m_templatePath("C:\\Users\\xecommander\\Desktop\\QQ20260320-022100.png")
{
    m_cv.template_sift_init(cv::imread(m_templatePath.toStdString(), cv::IMREAD_COLOR));
}

void FrameProcessorWorker::onParamsChanged(const FrameProcessParams& params)
{
    // 只由工作线程访问(队列连接投递), 无需加锁
    m_params = params;
}

void FrameProcessorWorker::onFrameReady(cv::Mat frame)
{
    const FrameProcessParams p = m_params;
    qDebug()<<"onFrameReady";
    // 打包检测终端：输出直接回传显示
    if (p.packageDetectEnabled) {
        cv::Mat dst;
        m_cv.packageDetect(frame, dst,
            p.chain.cannyThreshold1,
            p.chain.cannyThreshold2,
            3);
        QImage disp;
        Xe_QtCVUtils::matToQImg(dst, disp);
        emit packageDetectReady(disp);
        return;
    }

    cv::Mat out = m_processor.process(frame, p.chain);

    // ASCII 画终端：只回传文本
    if (p.asciiEnabled) {
        emit asciiTextReady(Xe_QtCVUtils::generateAsciiQString(out, p.asciiFontW, p.asciiFontH));
        return;
    }

    // 人脸检测（DNN，最重的算子，必须在工作线程）
    if (p.faceDetectEnabled) {
        // 模型尺寸与输入图像不一致时重新初始化
        if (m_detect.getInputSize().width() != out.size().width || m_detect.getInputSize().height() != out.size().height) {
            QSize detectSize(out.size().width, out.size().height);
            m_detect.initialization(m_onnx, detectSize, 0.8);
        }

        cv::Mat face;
        m_detect.faceDetect(out, face);
        m_detect.visualize(out, face, 2);
    }

    // SIFT 匹配
    if (p.siftEnabled)
        m_cv.sift_detect(out, out);

    // 最后一步：Mat -> QImage（数据自持），回传显示
    QImage display;
    Xe_QtCVUtils::matToQImg(out, display);
    emit frameProcessed(display, out);
}
