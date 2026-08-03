#include "Caliper.h"
#include <QDebug>
// -----------------------------------------------------------
// CaliperBase 基类实现
// -----------------------------------------------------------

/**
 * @brief 提取旋转后的 ROI（感兴趣区域）
 *
 * 从图像中提取以 center 为中心、指定大小和角度的矩形区域，
 * 并将该区域旋转变换为正向（便于后续投影分析）。
 * 主要用于在任意方向上提取一个"搜索条"形状的区域进行边缘检测。
 *
 * @param image   输入图像（灰度图）
 * @param center  ROI 的中心点坐标（原图坐标系）
 * @param size    ROI 的尺寸（宽 = side_width, 高 = search_len）
 * @param angle   旋转角度（度），决定 ROI 的朝向
 * @return cv::Mat 旋转校正后的 ROI 图像块，失败时返回空 Mat
 */
cv::Mat CaliperBase::extractRotatedRoiOptimized(const cv::Mat& image, cv::Point2f center, cv::Size size, double angle) {
    if (image.empty() || size.width <= 0 || size.height <= 1) return cv::Mat();

    // 1. 计算旋转矩阵
    cv::Mat M = cv::getRotationMatrix2D(center, angle, 1.0);

    // 2. 调整平移量，使 ROI 居中于输出图像
    M.at<double>(0, 2) += (size.width / 2.0 - center.x);
    M.at<double>(1, 2) += (size.height / 2.0 - center.y);

    // qDebug()<<"size"<<size.width<<size.height;


    // 3. 仿射变换。使用线性插值可获得比最近邻更平滑的投影/梯度。
    // 也包括了裁剪的功能。旋转变换并裁剪到->size(7×40)的区域
    cv::Mat dst;
    cv::warpAffine(image, dst, M, size, cv::INTER_LINEAR, cv::BORDER_REPLICATE);


    return dst;
}

/**
 * @brief 在指定位置和方向上检测单个边缘点
 *
 * 核心检测流程：在图像中沿指定方向提取一个矩形条状 ROI →
 * 对该 ROI 做行方向投影（降维为一列）→ 高斯平滑 →
 * 计算相邻行之间的灰度差值（梯度）→ 根据极性筛选最强响应 →
 * 将边缘坐标映射回原图坐标系。
 * 每条卡尺只保留一个最强响应，避免多个噪点响应干扰后续 RANSAC 拟合。
 *
 * @param gray_image 输入灰度图
 * @param center     ROI 中心点坐标（原图坐标系）
 * @param angle_deg  搜索方向角度（度），例如圆卡尺的径向方向或线卡尺的法线方向
 * @param out_points 输出容器，存储检测到的边缘点（原图坐标系）
 * @param visualize  可视化图像（可传入空 Mat 跳过可视化）
 * @return true      检测到有效边缘
 * @return false     未检测到边缘或参数无效
 */
bool CaliperBase::detectSingleEdge(const cv::Mat& gray_image, cv::Point2f center, double angle_deg, std::vector<cv::Point2f>& out_points, cv::Mat& visualize) {
    if (gray_image.empty() || params_.side_width <= 0 || params_.search_len <= 1) return false;

    double angle_rad = angle_deg * CV_PI / 180.0;

    // ROI 需要旋转，使得 search_len（高）与搜索方向对齐。
    // extractRotatedRoiOptimized 中 0 度表示图像"正立"方向。
    // 我们需要图像块的"高"与 angle_deg 方向对齐。
    // 在图像坐标系中，0 度指向右方，-90 度指向上方。
    // 旋转 (angle_deg - 90) 度可使图像块的 Y 轴与 angle_deg 方向矢量对齐。
    cv::Size patch_size(params_.side_width, params_.search_len);
    // qDebug()<<gray_image.size().width<<gray_image.size().height;
    cv::Mat patch = extractRotatedRoiOptimized(gray_image, center, patch_size, angle_deg - 90.0);

    // cv::imshow("extractRotatedRoiOptimized", patch);
    // cv::waitKey(0);
    if (patch.empty()) return false;

    // 投影：将 2D 图像块降维为单列（每行取平均灰度值）
    // 把 ROI区域7×40 (patch:仿射旋转后) 压成1×40 (profile_mat)
    cv::Mat profile_mat;
    cv::reduce(patch, profile_mat, 1, cv::REDUCE_AVG, CV_32F);

    // 高斯平滑投影曲线，减少噪声对梯度的干扰
    cv::GaussianBlur(profile_mat, profile_mat, cv::Size(1, 5), 0.0);

    // 关键步骤
    // 计算梯度：相邻行之间的灰度差分
    std::vector<float> diff(params_.search_len - 1);
    for (int k = 0; k < params_.search_len - 1; ++k) {
        diff[k] = profile_mat.at<float>(k + 1, 0) - profile_mat.at<float>(k, 0);
    }

    // 每条卡尺只保留一个最强响应。
    // 如果返回所有超过阈值的点，同一个边缘厚度或噪声会引入大量冗余点，降低 RANSAC 的效果。
    float best_score = static_cast<float>(params_.threshold);
    int edge_idx = -1;
    for (int k = 0; k < static_cast<int>(diff.size()); ++k) {
        float score = 0.0f;
        // 根据极性选择正/负/双向梯度响应
        if (params_.polarity == Polarity::POSITIVE)
            score = diff[k];       // 暗→亮 边缘
        else if (params_.polarity == Polarity::NEGATIVE)
            score = -diff[k];      // 亮→暗 边缘
        else
            score = std::abs(diff[k]); // 双向边缘，取梯度绝对值

        if (score > best_score) {
            best_score = score;
            edge_idx = k;
        }
    }

    // 将 ROI 内的边缘索引映射回原图坐标
    if (edge_idx >= 0) {
        // offset: 边缘相对于 ROI 中心的偏移量（像素），取像素中心（+0.5）再减去一半搜索长度
        float offset = (edge_idx + 0.5f) - (params_.search_len / 2.0f);
        cv::Point2f out_point(
            center.x + offset * std::cos(angle_rad),
            center.y + offset * std::sin(angle_rad));
        out_points.emplace_back(out_point);
    }

    // 可视化：绘制搜索矩形框和检测到的边缘点
    if (!visualize.empty()) {
        // 绘制搜索区域矩形（蓝色旋转矩形框）
        cv::RotatedRect rc(center, cv::Size2f(params_.search_len, params_.side_width), angle_deg);
        cv::Point2f pts[4];
        rc.points(pts);
        for (int n = 0; n < 4; ++n) {
            cv::line(visualize, pts[n], pts[(n + 1) % 4], cv::Scalar(255, 0, 0), 1, cv::LINE_AA);
        }
        // 绘制检测到的边缘点（红色十字标记）
        for (const auto& out_point : out_points)
        {
            cv::line(visualize, cv::Point2f(out_point.x - 3, out_point.y - 3), cv::Point2f(out_point.x + 3, out_point.y + 3), cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
            cv::line(visualize, cv::Point2f(out_point.x - 3, out_point.y + 3), cv::Point2f(out_point.x + 3, out_point.y - 3), cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
        }
    }

    return !out_points.empty();
}

// -----------------------------------------------------------
// CircleCaliper 圆卡尺实现
// -----------------------------------------------------------

/**
 * @brief 运行圆卡尺检测
 *
 * 在指定圆上等角度间隔布置多个卡尺（num_calipers 个），
 * 每个卡尺沿径向方向检测边缘点，然后使用 RANSAC 算法
 * 对所有检测到的边缘点进行圆拟合，得到最终的圆心和半径。
 *
 * 处理流程：
 * 1. 彩色图转灰度图
 * 2. 在圆周上均匀采样 num_calipers 个位置
 * 3. 在每个位置沿径向方向调用 detectSingleEdge 检测边缘
 * 4. 收集所有边缘点，用 RANSAC 拟合圆
 * 5. 可视化拟合结果（绿色圆环）
 *
 * @param image     输入图像（彩色或灰度）
 * @param visualize 可视化图像（可传入空 Mat）
 * @return CircleResult 拟合结果，包含圆心坐标 (x,y)、半径 r 和成功标志 found
 */
CircleResult CircleCaliper::run(const cv::Mat& image, cv::Mat visualize) {

    qDebug()<<"run:";
    if (params_.num_calipers <= 0) return { 0, 0, 0, false };

    cv::Mat gray;
    if (image.empty()) return { 0, 0, 0, false };
    if (image.channels() == 3) cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    else gray = image;

    detected_points_.clear();
    double angle_step = 360.0 / params_.num_calipers;

    qDebug()<<"num_calipers:"<<params_.num_calipers;

    // 在圆周等角度位置布置卡尺，沿径向方向搜索边缘
    for (int i = 0; i < params_.num_calipers; ++i) {
        double angle_deg = i * angle_step;       // 当前卡尺的角度位置
        double angle_rad = angle_deg * CV_PI / 180.0;

        // 计算当前卡尺在圆周上的位置（从圆心沿径向投射到圆周上）
        float cx = center_x_ + radius_ * std::cos(angle_rad);
        float cy = center_y_ + radius_ * std::sin(angle_rad);

        std::vector<cv::Point2f> out_points;
        // 沿径向方向（从圆心指向圆周的方向）检测边缘
        if (detectSingleEdge(gray, cv::Point2f(cx, cy), angle_deg, out_points, visualize)) {
            for (auto& detected_pt : out_points)
                detected_points_.push_back(detected_pt);
        }
    }

    // 至少需要 3 个点才能拟合圆
    if (detected_points_.size() < 3) return { 0, 0, 0, false };

    // 使用 RANSAC 拟合圆（200 次迭代，距离阈值 2.0 像素）
    auto circle_result = fitCircleRansac(detected_points_, 200, 2.0f);

    // 绘制拟合结果的圆（绿色）
    if (!visualize.empty() && circle_result.found)
        cv::circle(visualize, cv::Point(std::round(circle_result.x), std::round(circle_result.y)),
            std::round(circle_result.r), cv::Scalar(0, 255, 0), 1, cv::LINE_AA);

    return circle_result;
}

/**
 * @brief Kasa 圆拟合法（代数最小二乘法）
 *
 * 将圆拟合问题转化为线性最小二乘问题 Ax = B，通过 SVD 求解。
 * 数学模型：圆方程 (x² + y²) + Dx + Ey + F = 0
 * 构建线性系统：
 *   [x  y  1] * [D  E  F]^T = -(x² + y²)
 * 解出 D, E, F 后，圆心为 (-D/2, -E/2)，半径 r = sqrt(D²/4 + E²/4 - F)
 *
 * 注意：Kasa 方法对噪声敏感，尤其对圆弧较小或点分布不均匀的情况偏差较大，
 * 通常作为 RANSAC 迭代中的快速子模型拟合器使用。
 *
 * @param points 输入点集（至少 3 个点）
 * @return CircleResult 拟合结果
 */
CircleResult CircleCaliper::fitCircleKasa(const std::vector<cv::Point2f>& points) {
    size_t n = points.size();
    if (n < 3) return { 0, 0, 0, false };

    // 构建线性方程组：A * [D, E, F]^T = B
    // 其中 A = [[x, y, 1] ...], B = [-(x² + y²) ...]
    cv::Mat A(n, 3, CV_32F);
    cv::Mat B(n, 1, CV_32F);

    for (size_t i = 0; i < n; ++i) {
        float x = points[i].x;
        float y = points[i].y;
        A.at<float>(i, 0) = x;
        A.at<float>(i, 1) = y;
        A.at<float>(i, 2) = 1.0f;
        B.at<float>(i, 0) = -(x * x + y * y);
    }

    // 使用 SVD 求解，数值稳定性好
    cv::Mat X;
    bool solved = cv::solve(A, B, X, cv::DECOMP_SVD);
    if (!solved) return { 0, 0, 0, false };

    float D = X.at<float>(0, 0);
    float E = X.at<float>(1, 0);
    float F = X.at<float>(2, 0);

    // 从 D, E, F 计算圆心和半径
    float cx = -D / 2.0f;
    float cy = -E / 2.0f;
    float r2 = cx * cx + cy * cy - F;
    // 检查半径合法性：必须为正且有限
    if (r2 <= 0.0f || !std::isfinite(r2)) return { 0, 0, 0, false };

    return { cx, cy, std::sqrt(r2), true };
}

/**
 * @brief RANSAC 圆拟合法
 *
 * 使用 RANSAC（随机采样一致性）算法从包含离群点的边缘点集中稳健地拟合圆。
 * 迭代流程：
 * 1. 每次迭代随机抽取 3 个点，用 Kasa 方法拟合圆
 * 2. 计算所有点到该圆边界的距离，统计内点数量
 * 3. 保留内点最多的模型
 * 4. 用所有内点重新拟合圆，提高精度
 *
 * 当点数 <= 5 时直接使用 Kasa 方法（点数太少，RANSAC 无统计学意义）。
 *
 * @param points            输入点集
 * @param max_iters         RANSAC 最大迭代次数
 * @param distance_threshold 判断内点的距离阈值（像素）
 * @return CircleResult 拟合结果
 */
CircleResult CircleCaliper::fitCircleRansac(const std::vector<cv::Point2f>& points, int max_iters, float distance_threshold) {
    int n = points.size();
    if (n < 3) return { 0, 0, 0, false };
    if (n <= 5) return fitCircleKasa(points);   // 点数过少时直接用最小二乘法

    std::vector<cv::Point2f> best_inliers;
    CircleResult best_circle = { 0, 0, 0, false };
    int max_inliers_count = -1;

    // 随机数生成器，用于随机采样
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(0, n - 1);

    for (int iter = 0; iter < max_iters; ++iter) {
        // 随机选取 3 个不重复的点
        std::vector<cv::Point2f> sample;
        int idx1 = dist(rng);
        int idx2 = dist(rng);
        int idx3 = dist(rng);
        if (idx1 == idx2 || idx1 == idx3 || idx2 == idx3) continue;

        sample.push_back(points[idx1]);
        sample.push_back(points[idx2]);
        sample.push_back(points[idx3]);

        // 用 3 个采样点拟合圆模型
        CircleResult model = fitCircleKasa(sample);
        if (!model.found) continue;

        // 统计内点：点到圆边界的距离小于阈值
        int current_inliers_count = 0;
        std::vector<cv::Point2f> current_inliers;
        current_inliers.reserve(n);

        for (const auto& pt : points) {
            float d = std::sqrt(std::pow(pt.x - model.x, 2) + std::pow(pt.y - model.y, 2));
            if (std::abs(d - model.r) < distance_threshold) {
                current_inliers_count++;
                current_inliers.push_back(pt);
            }
        }

        // 保留内点最多的模型
        if (current_inliers_count > max_inliers_count) {
            max_inliers_count = current_inliers_count;
            best_inliers = current_inliers;
            best_circle = model;
        }
    }

    // 如果最佳模型的内点仍不足 3 个，返回当前最佳结果（可能已失败）
    if (best_inliers.size() < 3) return best_circle;

    // 用所有内点重新拟合圆，提高精度
    CircleResult final_circle = fitCircleKasa(best_inliers);
    return final_circle.found ? final_circle : best_circle;
}

// -----------------------------------------------------------
// LineCaliper 线卡尺实现
// -----------------------------------------------------------

/**
 * @brief 运行线卡尺检测
 *
 * 在指定线段上等间隔布置多个卡尺（num_calipers 个），
 * 每个卡尺沿线段的法线方向检测边缘点，然后使用 RANSAC 算法
 * 对所有检测到的边缘点进行直线拟合。
 *
 * 处理流程：
 * 1. 彩色图转灰度图
 * 2. 计算线段参数（长度、角度、法线方向）
 * 3. 沿线均匀采样 num_calipers 个位置
 * 4. 在每个位置沿法线方向调用 detectSingleEdge 检测边缘
 * 5. 收集所有边缘点，用 RANSAC 拟合直线
 * 6. 可视化拟合结果（绿色线段）
 *
 * @param image     输入图像（彩色或灰度）
 * @param visualize 可视化图像（可传入空 Mat）
 * @return LineResult 拟合结果，包含直线方程系数 A、B、C 和端点坐标
 */
LineResult LineCaliper::run(const cv::Mat& image, cv::Mat visualize) {
    if (params_.num_calipers <= 0) return { 0, 0, 0, false, {}, {} };

    cv::Mat gray;
    if (image.empty()) return { 0, 0, 0, false, {}, {} };
    if (image.channels() == 3) cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    else gray = image;

    detected_points_.clear();

    // 计算线段的属性参数
    float dx = end_.x - start_.x;
    float dy = end_.y - start_.y;
    float length = std::sqrt(dx * dx + dy * dy);
    double line_angle_rad = std::atan2(dy, dx);
    double line_angle_deg = line_angle_rad * 180.0 / CV_PI;

    // 搜索方向为线段的法线方向（线段角度 + 90 度）
    double search_angle_deg = line_angle_deg + 90.0;

    // 卡尺不能太短
    if (length < 1.0) return { 0,0,0,false, {}, {} };

    // 沿线段等间隔布置卡尺
    for (int i = 1; i <= params_.num_calipers; ++i) {
        // 线性插值系数 t，将卡尺均匀分布在线段上

        float t = (float)i / (float)(params_.num_calipers + 1);
        // float t = (float)i / (float)(params_.num_calipers - 1);
        // if (params_.num_calipers == 1) t = 0.5f;

        // 计算当前卡尺在线段上的位置
        float cx = start_.x + t * dx;
        float cy = start_.y + t * dy;

        std::vector<cv::Point2f> out_points;
        // 沿线段的法线方向检测边缘
        if (detectSingleEdge(gray, cv::Point2f(cx, cy), search_angle_deg, out_points, visualize)) {
            for (auto& detected_pt : out_points)
                detected_points_.push_back(detected_pt);
        }
    }

    // 至少需要 2 个点才能拟合直线
    if (detected_points_.size() < 2) return { 0, 0, 0, false, {}, {} };

    // 使用 RANSAC 拟合直线
    auto lineResult = fitLineRansac(detected_points_);

    // 绘制拟合结果的线段（绿色）
    if (lineResult.found && !visualize.empty()) {
        cv::line(visualize, cv::Point(cvRound(lineResult.start_point.x), cvRound(lineResult.start_point.y)),
            cv::Point(cvRound(lineResult.end_point.x), cvRound(lineResult.end_point.y)),
            cv::Scalar(0, 255, 0), 1, cv::LINE_AA);
    }

    return lineResult;
}

/**
 * @brief RANSAC 直线拟合法
 *
 * 使用 RANSAC 算法从包含离群点的边缘点集中稳健地拟合直线。
 * 迭代流程：
 * 1. 每次迭代随机抽取 2 个点，计算直线模型（Ax + By + C = 0）
 * 2. 计算所有点到该直线的距离，统计内点数量
 * 3. 保留内点最多的直线模型
 * 4. 用所有内点通过 OpenCV 的 fitLine 重新拟合，得到最优直线
 * 5. 将内点投影到直线上，计算起点和终点用于绘制
 *
 * @param points            输入点集
 * @param max_iters         RANSAC 最大迭代次数
 * @param dist_threshold    判断内点的距离阈值（像素）
 * @return LineResult 拟合结果
 */
LineResult LineCaliper::fitLineRansac(const std::vector<cv::Point2f>& points, int max_iters, double dist_threshold) {
    int n = static_cast<int>(points.size());
    if (n < 2) return { 0, 0, 0, false, {}, {} };

    // 随机数生成器，用于随机采样
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(0, n - 1);

    int best_inliers_count = 0;
    std::vector<cv::Point2f> best_inliers;

    for (int iter = 0; iter < max_iters; ++iter) {
        // 随机选取 2 个不重复的点
        int idx1 = dist(rng);
        int idx2 = dist(rng);
        if (idx1 == idx2) continue;

        cv::Point2f p1 = points[idx1];
        cv::Point2f p2 = points[idx2];

        // 计算直线方程 Ax + By + C = 0 的系数
        float A = p1.y - p2.y;
        float B = p2.x - p1.x;
        float C = -A * p1.x - B * p1.y;

        // 归一化，使点到直线的距离计算一致
        float norm = std::sqrt(A * A + B * B);
        if (norm < 1e-6f) continue;
        A /= norm; B /= norm; C /= norm;

        // 统计内点：点到直线的距离小于阈值
        std::vector<cv::Point2f> current_inliers;
        current_inliers.reserve(n);
        for (const auto& pt : points) {
            float error = std::abs(A * pt.x + B * pt.y + C);
            if (error < dist_threshold) {
                current_inliers.push_back(pt);
            }
        }

        // 保留内点最多的模型
        if (static_cast<int>(current_inliers.size()) > best_inliers_count) {
            best_inliers_count = static_cast<int>(current_inliers.size());
            best_inliers = current_inliers;
        }
    }

    // 如果最佳模型的内点不足 2 个，返回失败
    if (best_inliers.size() < 2) return { 0, 0, 0, false, {}, {} };

    // 用所有内点通过 OpenCV 的 fitLine 重新拟合直线
    // 返回方向向量 (vx, vy) 和直线上一点 (x0, y0)
    cv::Vec4f fitted;
    cv::fitLine(best_inliers, fitted, cv::DIST_L2, 0, 0.01, 0.01);
    cv::Point2f dir(fitted[0], fitted[1]);   // 直线方向单位向量
    cv::Point2f p0(fitted[2], fitted[3]);    // 直线上一点

    // 计算归一化的直线方程系数
    float A = -dir.y;
    float B = dir.x;
    float C = -(A * p0.x + B * p0.y);
    float norm = std::sqrt(A * A + B * B);
    if (norm < 1e-6f) return { 0, 0, 0, false, {}, {} };
    A /= norm; B /= norm; C /= norm;

    // 将所有内点投影到直线上，计算起点和终点的参数 t
    float min_t = std::numeric_limits<float>::max();
    float max_t = std::numeric_limits<float>::lowest();
    for (const auto& pt : best_inliers) {
        float t = (pt.x - p0.x) * dir.x + (pt.y - p0.y) * dir.y;
        min_t = std::min(min_t, t);
        max_t = std::max(max_t, t);
    }

    // 组装结果
    LineResult res;
    res.A = A;
    res.B = B;
    res.C = C;
    res.found = true;
    res.start_point = p0 + min_t * dir;
    res.end_point = p0 + max_t * dir;

    return res;
}
