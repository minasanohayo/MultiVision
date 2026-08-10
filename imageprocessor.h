#ifndef IMAGEPROCESSOR_H
#define IMAGEPROCESSOR_H

#include <opencv.hpp>

/*
 * 图像变换链（纯逻辑类，不依赖 UI，可单测）
 * 输入 Mat，按参数依次应用：均值滤波 → 高斯滤波 → 双边滤波 → Sobel
 * → Laplacian → 灰度/直方图 → 阈值拉伸 → Canny → 反色
 * 注意：终端类算法（ASCII 画、人脸检测、SIFT、打包检测）不属于本类
 */
struct ImageProcessParams {
    // 滤波
    bool blurEnabled = false;
    int blurKernel = 5;

    bool gaussianEnabled = false;
    int gaussianKernel = 5;
    double gaussianSigma = 1.5;

    bool bilateralEnabled = false;
    int bilateralD = 8;
    double bilateralSigmaColor = 75.0;
    double bilateralSigmaSpace = 75.0;

    // 边缘
    bool sobelEnabled = false;
    bool laplacianEnabled = false;

    // 灰度/直方图/阈值
    bool grayEnabled = false;
    bool histEnabled = false;
    int thresholdLow = -1;
    int thresholdHigh = -1;
    bool thresholdStretchEnabled = false;

    // Canny
    bool cannyEnabled = false;
    int cannyThreshold1 = 50;
    int cannyThreshold2 = 100;

    // 反色
    bool invertEnabled = false;
};

class ImageProcessor {
public:
    // 契约：src 的缓冲归 process 所有，内部会覆盖/搬移，调用方传完就不再读它
    cv::Mat process(cv::Mat src, const ImageProcessParams& params);

private:
    cv::Mat m_scratch; // 双缓冲轮换的备用缓冲，跨帧复用，避免每帧分配
};

#endif // IMAGEPROCESSOR_H
