#pragma once
// #include "D:/opencv/opencv-4.10.0/build/Desktop_Qt_6_9_3_MSVC2022_64bit-RelWithDebInfo/install/include/opencv2/opencv.hpp"
#include <opencv2/opencv.hpp>
#include <vector>
#include <cmath>
#include <numeric>
#include <iostream>
#include <random>

// -----------------------------------------------------------
// 结果结构体
// -----------------------------------------------------------

/// 圆拟合结果
struct CircleResult {
    float x;            ///< 圆心 x 坐标
    float y;            ///< 圆心 y 坐标
    float r;            ///< 半径
    bool found;         ///< 是否成功找到圆

    std::vector<cv::Point2f> detectedPoints;  ///< 检测到的边缘点集
};

/// 直线拟合结果
struct LineResult {
    // 直线方程: Ax + By + C = 0
    float A;            ///< 直线方程系数 A
    float B;            ///< 直线方程系数 B
    float C;            ///< 直线方程系数 C
    bool found;         ///< 是否成功找到直线

    // 用于绘制直线的辅助端点
    cv::Point2f start_point;  ///< 直线起点（内点投影范围的最小端）
    cv::Point2f end_point;    ///< 直线终点（内点投影范围的最大端）

    std::vector<cv::Point2f> detectedPoints;  ///< 检测到的边缘点集
};

/// 边缘极性枚举
enum class Polarity {
    POSITIVE, ///< 正极性：暗→亮 的边缘过渡
    NEGATIVE, ///< 负极性：亮→暗 的边缘过渡
    ALL       ///< 所有极性，不区分边缘方向
};

// -----------------------------------------------------------
// 基类
// -----------------------------------------------------------

/**
 * @brief 卡尺检测基类
 *
 * 提供边缘检测的核心功能：在指定位置沿指定方向提取 ROI、
 * 投影降维、计算梯度、寻找最强边缘响应。
 * 圆卡尺（CircleCaliper）和线卡尺（LineCaliper）均继承自此基类。
 */
class CaliperBase {
public:

    /// 卡尺参数配置
    struct Params {
        int num_calipers = 40;        ///< 搜索区域数量（卡尺数量）
        int side_width = 5;           ///< 搜索矩形的宽度（投影宽度，像素）
        int search_len = 30;          ///< 搜索矩形的长度（搜索方向，像素）
        double threshold = 10.0;      ///< 边缘响应阈值（梯度强度阈值）
        Polarity polarity = Polarity::ALL; ///< 边缘极性：正/负/双向
    };

    CaliperBase(Params params) : params_(params) {}
    virtual ~CaliperBase() = default;

    /// 获取上一次运行检测到的所有边缘点
    std::vector<cv::Point2f> getDetectedPoints() const {
        return detected_points_;
    }

    /// 更新卡尺参数
    void setParams(const Params& params) {
        params_ = params;
    }

protected:
    Params params_;                            ///< 卡尺参数
    std::vector<cv::Point2f> detected_points_; ///< 检测到的边缘点集

    /**
     * @brief 核心边缘检测函数：提取 ROI → 投影 → 找边 → 映射回原图坐标
     * @param angle_deg 搜索方向角度（如圆卡尺的径向方向或线卡尺的法线方向）
     */
    bool detectSingleEdge(const cv::Mat& gray_image, cv::Point2f center, double angle_deg, std::vector<cv::Point2f>& out_points, cv::Mat& visualize);

    /// 辅助函数：提取旋转矩形 ROI
    cv::Mat extractRotatedRoiOptimized(const cv::Mat& image, cv::Point2f center, cv::Size size, double angle);
};

// -----------------------------------------------------------
// Circle Caliper 圆卡尺
// -----------------------------------------------------------

/**
 * @brief 圆卡尺类
 *
 * 在指定圆上等角度间隔布置多个卡尺，沿径向方向检测边缘，
 * 使用 RANSAC 算法稳健地拟合圆，得到圆心坐标和半径。
 */
class CircleCaliper : public CaliperBase {
public:
    /**
     * @param center_x 圆心 x 坐标（先验估计值）
     * @param center_y 圆心 y 坐标（先验估计值）
     * @param radius   半径（先验估计值）
     * @param params   卡尺参数
     */
    CircleCaliper(float center_x, float center_y, float radius, Params params = Params())
        : CaliperBase(params), center_x_(center_x), center_y_(center_y), radius_(radius) {
    }

    /**
     * @brief 运行圆卡尺检测
     * @param image     输入图像（彩色或灰度）
     * @param visualize 可视化图像（可传入空 Mat）
     * @return CircleResult 拟合结果
     */
    CircleResult run(const cv::Mat& image, cv::Mat visualize = cv::Mat());

    // 静态拟合辅助函数

    /**
     * @brief Kasa 圆拟合法（代数最小二乘法，通过 SVD 求解）
     * @param points 输入点集（至少 3 个点）
     * @return CircleResult 拟合结果
     */
    static CircleResult fitCircleKasa(const std::vector<cv::Point2f>& points);

    /**
     * @brief RANSAC 圆拟合法
     * @param points            输入点集
     * @param max_iters         RANSAC 最大迭代次数（默认 100）
     * @param distance_threshold 内点距离阈值（默认 2.0 像素）
     * @return CircleResult 拟合结果
     */
    static CircleResult fitCircleRansac(const std::vector<cv::Point2f>& points, int max_iters = 100, float distance_threshold = 2.0f);

private:
    float center_x_, center_y_, radius_; ///< 先验的圆心坐标和半径
};

// -----------------------------------------------------------
// Line Caliper 线卡尺
// -----------------------------------------------------------

/**
 * @brief 线卡尺类
 *
 * 在指定线段上等间隔布置多个卡尺，沿线段的法线方向检测边缘，
 * 使用 RANSAC 算法稳健地拟合直线，得到直线方程和端点。
 */
class LineCaliper : public CaliperBase {
public:
    /**
     * @param start  线段起点
     * @param end    线段终点
     * @param params 卡尺参数
     */
    LineCaliper(cv::Point2f start, cv::Point2f end, Params params = Params())
        : CaliperBase(params), start_(start), end_(end) {
    }

    /**
     * @brief 运行线卡尺检测
     * @param image     输入图像（彩色或灰度）
     * @param visualize 可视化图像（可传入空 Mat）
     * @return LineResult 拟合结果
     */
    LineResult run(const cv::Mat& image, cv::Mat visualize = cv::Mat());

    // 静态拟合辅助函数

    /**
     * @brief RANSAC 直线拟合法
     * @param points         输入点集
     * @param max_iters      RANSAC 最大迭代次数（默认 100）
     * @param dist_threshold 内点距离阈值（默认 2.0 像素）
     * @return LineResult 拟合结果
     */
    static LineResult fitLineRansac(const std::vector<cv::Point2f>& points, int max_iters = 100, double dist_threshold = 2.0);

private:
    cv::Point2f start_; ///< 线段起点
    cv::Point2f end_;   ///< 线段终点
};