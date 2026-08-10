#include "imageprocessor.h"
#include "xe_qtcvutils.h"
#include <iostream>

cv::Mat ImageProcessor::process(cv::Mat src, const ImageProcessParams& p)
{
    if (p.blurEnabled)
        Xe_QtCVUtils::filterAveraging(src, src, p.blurKernel);

    if (p.gaussianEnabled)
        Xe_QtCVUtils::filterGaussian(src, src, p.gaussianKernel, static_cast<float>(p.gaussianSigma));

    if (p.bilateralEnabled) {
        // 双边滤波器不允许原地修改，且必须深拷贝(tmp=src 只是浅拷贝，会共享数据)
        cv::Mat tmp = src.clone();
        Xe_QtCVUtils::filterBilateral(tmp, src, p.bilateralD, p.bilateralSigmaColor, p.bilateralSigmaSpace);
    }

    if (p.sobelEnabled) {
        cv::Mat tmp = src;
        Xe_QtCVUtils::edgeSobel(tmp, src, 5);
    }

    if (p.laplacianEnabled) {
        cv::Mat tmp = src;
        Xe_QtCVUtils::edgeLaplacian(tmp, src, 5);
    }

    // 灰度图/阈值分割
    if (p.grayEnabled) {
        cv::cvtColor(src, src, cv::COLOR_BGR2GRAY);
        if (p.histEnabled)
            Xe_QtCVUtils::hist(src, p.thresholdLow, p.thresholdHigh);
    }

    if (p.thresholdStretchEnabled)
        Xe_QtCVUtils::histogramStretching(src, src, p.thresholdLow, p.thresholdHigh);

    // canny分割
    if (p.cannyEnabled) {
        cv::Mat tmp = src;
        Xe_QtCVUtils::edgeCanny(tmp, src, p.cannyThreshold1, p.cannyThreshold2);
        if (src.empty())
            std::cerr << "canny fail";
    }

    if (p.invertEnabled)
        cv::bitwise_not(src, src);

    return src;
}
