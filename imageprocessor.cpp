#include "imageprocessor.h"
#include "xe_qtcvutils.h"
#include <iostream>
#include <utility>

cv::Mat ImageProcessor::process(cv::Mat src, const ImageProcessParams& p)
{
    // 双缓冲轮换的前提：进入轮换池的缓冲必须独占。
    // 若调用方仍持有引用（未 std::move 传入），或 src 是用户自分配数据（u==nullptr），
    // 克隆一份，避免轮换时把调用方的缓冲当写入目标。
    if (!src.u || src.u->refcount > 1)
        src = src.clone();

    cv::Mat cur = src;

    if (p.blurEnabled) {
        Xe_QtCVUtils::filterAveraging(cur, m_scratch, p.blurKernel);
        std::swap(cur, m_scratch);
    }

    if (p.gaussianEnabled) {
        Xe_QtCVUtils::filterGaussian(cur, m_scratch, p.gaussianKernel, p.gaussianSigma);
        std::swap(cur, m_scratch);
    }

    if (p.bilateralEnabled) {
        Xe_QtCVUtils::filterBilateral(cur, m_scratch, p.bilateralD, p.bilateralSigmaColor, p.bilateralSigmaSpace);
        std::swap(cur, m_scratch);
    }

    if (p.sobelEnabled) {
        Xe_QtCVUtils::edgeSobel(cur, m_scratch, 5);
        std::swap(cur, m_scratch);
    }

    if (p.laplacianEnabled) {
        Xe_QtCVUtils::edgeLaplacian(cur, m_scratch, 5);
        std::swap(cur, m_scratch);
    }

    // 灰度图/直方图
    if (p.grayEnabled) {
        cv::cvtColor(cur, m_scratch, cv::COLOR_BGR2GRAY);
        std::swap(cur, m_scratch);
        if (p.histEnabled)
            Xe_QtCVUtils::hist(cur, p.thresholdLow, p.thresholdHigh);
    }

    if (p.thresholdStretchEnabled) {
        Xe_QtCVUtils::histogramStretching(cur, m_scratch, p.thresholdLow, p.thresholdHigh);
        std::swap(cur, m_scratch);
    }

    // canny分割
    if (p.cannyEnabled) {
        Xe_QtCVUtils::edgeCanny(cur, m_scratch, p.cannyThreshold1, p.cannyThreshold2);
        std::swap(cur, m_scratch);
        if (cur.empty())
            std::cerr << "canny fail";
    }

    if (p.invertEnabled) {
        cv::bitwise_not(cur, m_scratch);
        std::swap(cur, m_scratch);
    }

    return cur;
}
