#include "testCaliper.h"
#include <QPen>
#include <QDebug>
/**
 * @brief 测试直线卡尺（LineCaliper）的完整使用流程
 *
 * 本函数演示如何使用直线卡尺工具在图像中检测直线边缘：
 * 1. 生成测试图像 —— 在灰色背景上绘制一条白色直线，并添加高斯噪声
 * 2. 配置直线卡尺参数（卡尺数量、投影宽度、搜索长度、边缘阈值、极性模式）
 * 3. 在指定 ROI 区域内创建直线卡尺对象
 * 4. 执行边缘检测并获取拟合结果（直线方程 A/B/C 系数、起止点坐标）
 * 5. 使用 OpenCV 可视化显示检测到的边缘点和拟合直线
 */
void TestCaliper::testLineCaliper(cv::Mat img,cv::Point caliperStartPoint,cv::Point caliperEndPoint) {
    // 1. 生成测试图像（灰色背景上画白色线条作为检测目标）
    // cv::Mat img(600, 800, CV_8UC1, cv::Scalar(128));
    // cv::Mat imgread;
    // imgread = cv::imread("H:\\BaiduNetdiskDownload\\Caliper_tool\\cst_2.bmp");
    // cv::resize(imgread,imgread,cv::Size(800, 600));
    // cv::Mat img;
    if(img.empty()) {
        qDebug()<<"检测图像空";
        return;
    }
    if(img.channels()==3) {
        qDebug()<<"cvtColor....";
        qDebug()<<img.size().width<<img.size().height;
        cv::cvtColor(img, img, cv::COLOR_BGR2GRAY);
        qDebug()<<"OK...cvtColor";

    }



    // 添加高斯噪声模拟真实场景
    // std::cout<< startp  <<  endp << std::endl;

    // cv::Mat noise(img.size(), CV_8UC1);
    // cv::randn(noise, 0, 15);
    // img += noise;

    // 2. 设置参数
 
    LineCaliper::Params params;
    params.num_calipers = 30;       // 卡尺数量（沿直线方向等距分布的采样点数）
    params.side_width = 7;          // 投影宽度（每个卡尺在垂直方向上的投影范围，像素）
    params.search_len = 40;         // 搜索长度（卡尺沿垂直方向搜索边缘的范围，像素）
    params.threshold = 20.0;        // 边缘强度阈值（梯度幅值超过此值才认为是有效边缘）
    params.polarity = Polarity::ALL; // 设为ALL或者不设置 // Polarity::POSITIVE; // 极性检测模式（黑→白为正极性，白→黑为负极性）

    // 3. 创建直线卡尺（覆盖图像中可能出现直线的区域）
    // cv::Point2f start(150, 220), end(680, 220);


    LineCaliper caliper(caliperStartPoint, caliperEndPoint, params);

    // 4. 执行检测（若传入可视化图像则会在其上绘制结果）
    lineResult = caliper.run(img);

    // 5. 获取检测到的边缘点
    lineResult.detectedPoints = caliper.getDetectedPoints();
    auto &detectedPoints = lineResult.detectedPoints;

    // 6. 可视化
    cv::Mat viz;
    cv::cvtColor(img, viz, cv::COLOR_GRAY2BGR);

    cv::drawMarker(viz, caliperStartPoint, cv::Scalar(150, 0, 105), cv::MARKER_CROSS, 7, 2);
    cv::drawMarker(viz, caliperEndPoint, cv::Scalar(150, 0, 105), cv::MARKER_CROSS, 7, 2);
    cv::line(viz, caliperStartPoint, caliperEndPoint, cv::Scalar(148,0, 176), 3, cv::LINE_8);

    // 绘制检测点（红色十字）
    for (auto& pt : detectedPoints) {
        cv::drawMarker(viz, pt, cv::Scalar(0, 0, 255), cv::MARKER_CROSS, 10, 1);
    }

    // 绘制拟合直线（绿色）
    if (lineResult.found) {
        cv::line(viz, lineResult.start_point, lineResult.end_point, cv::Scalar(0, 255, 0), 2, cv::LINE_AA);
        qDebug() << "直线检测成功";
        std::cout << "直线检测成功！\n";
        std::cout << "直线方程: A=" << lineResult.A << ", B=" << lineResult.B << ", C=" << lineResult.C << "\n";
        std::cout << "起点: " << lineResult.start_point << ", 终点: " << lineResult.end_point << "\n";
    }
    else {
        std::cout << "直线检测失败！\n";
    }

    // cv::imshow("Line Caliper Result", viz);
    // cv::waitKey(0);
}

/**
 * @brief 测试圆形卡尺（CircleCaliper）的完整使用流程
 *
 * 本函数演示如何使用圆形卡尺工具在图像中检测圆形边缘：
 * 1. 生成测试图像 —— 在灰色背景上绘制一个白色圆形，并添加高斯噪声
 * 2. 配置圆形卡尺参数（卡尺数量沿圆周均匀分布，设置搜索长度、阈值等）
 * 3. 在指定圆心和半径位置创建圆形卡尺对象
 * 4. 执行边缘检测并获取拟合结果（圆心坐标、半径）
 * 5. 使用 OpenCV 可视化显示检测到的边缘点和拟合圆
 */
void TestCaliper::testCircleCaliper(cv::Mat img,cv::Point center,int radius ) {
    // 1. 生成测试图像（灰色背景上画白色圆形作为检测目标）
    // cv::Mat img(500, 500, CV_8UC1, cv::Scalar(128));

    // cv::Mat imgread;
    // imgread = cv::imread("H:\\BaiduNetdiskDownload\\Caliper_tool\\glass_1.jpg");
    // cv::resize(imgread,imgread,cv::Size(800, 600));
    // cv::Mat img;

    if(img.channels()==3)
        cv::cvtColor(img, img, cv::COLOR_BGR2GRAY);



    // cv::circle(img, cv::Point(250, 250), 200, cv::Scalar(255), 3, cv::LINE_AA);
    // cv::Mat noise(img.size(), CV_8UC1);
    // cv::randn(noise, 0, 15);
    // img += noise;

    // 2. 设置参数
    CircleCaliper::Params params;
    params.num_calipers = 36;      // 卡尺数量（沿圆周均匀分布 36 个径向卡尺）
    params.side_width = 7;         // 投影宽度（沿径向方向投影范围）
    params.search_len = 30;        // 搜索长度（沿径向搜索边缘的范围）
    params.threshold = 20.0;       // 边缘强度阈值
    params.polarity = Polarity::ALL; // 极性检测模式

    // 3. 创建圆形卡尺（指定圆心和半径）
    // cv::Point center(430, 250);
    // int radius = 170;

    qDebug()<<"CircleCaliper:"<<center.x<<center.y<<radius;
    CircleCaliper caliper(center.x, center.y, radius, params);

    // 4. 执行检测
    circleResult = caliper.run(img);

    // 5. 获取结果
    circleResult.detectedPoints = caliper.getDetectedPoints();
    qDebug()<<"圆检测点数量:"<< circleResult.detectedPoints.size();

    return;
    // 6. 可视化
    cv::Mat viz;
    cv::cvtColor(img, viz, cv::COLOR_GRAY2BGR);

    // 绘制检测点（红色十字）
    for (auto& pt : lineResult.detectedPoints) {
        cv::drawMarker(viz, pt, cv::Scalar(0, 0, 255), cv::MARKER_CROSS, 5, 1);
    }

    cv::circle(viz, cv::Point2f(center.x, center.y), radius, cv::Scalar(255, 255, 0), 3);

    if (circleResult.found) {
        cv::circle(viz, cv::Point2f(circleResult.x, circleResult.y), circleResult.r, cv::Scalar(0, 255, 0), 2);
        std::cout << "圆形检测成功！\n";
        std::cout << "圆心: (" << circleResult.x << ", " << circleResult.y << "), 半径: " << circleResult.r << "\n";
    }
    else {
        std::cout << "圆形检测失败！\n";
    }

    // cv::imshow("Circle Caliper Result", viz);
    // cv::waitKey(0);
}




// int main() {
//     std::cout << "===== 测试直线卡尺 =====" << std::endl;
//     testLineCaliper();

//     std::cout << "\n===== 测试圆形卡尺 =====" << std::endl;
//     testCircleCaliper();

//     return 0;
// }
