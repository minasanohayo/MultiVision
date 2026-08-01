#include "sudokuwidget.h"
#include "ui_sudokuwidget.h"
#include <stdio.h>
SudokuWidget::SudokuWidget(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::SudokuWidget)
{
    ui->setupUi(this);
}

SudokuWidget::SudokuWidget(QImage img, QWidget* parent)
{
}

SudokuWidget::SudokuWidget(cv::Mat img, QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::SudokuWidget)
{
    ui->setupUi(this);
    if (!img.empty()) {
        src_img = img.clone();
        ui->widget_1->updatePix(matToPixmap(img));
    }
}

int SudokuWidget::updateSrc(QImage img)
{
    return 1;
}

int SudokuWidget::updateSrc(cv::Mat img)
{

    if (!img.empty()) {

        QPixmap&& p = matToPixmap(img);
        src_img = img.clone();
        ui->widget_1->updatePix(p);
        return 0;
    }
    return 1;
}

int SudokuWidget::updateEdge(cv::Mat img)
{
    if (!img.empty()) {
        QPixmap&& p = matToPixmap(img);
        edge_img = img.clone();
        ui->widget_2->updatePix(p);
        return 0;
    }
    return 1;
}

SudokuWidget::~SudokuWidget()
{
    delete ui;
}

QPixmap SudokuWidget::matToPixmap(const cv::Mat& mat)
{
    if (mat.empty()) {
        return QPixmap(); // 返回空对象
    }

    switch (mat.type()) {
    // 灰度图（单通道）
    case CV_8UC1: {

        QImage qimg(mat.data, mat.cols, mat.rows,
            static_cast<int>(mat.step),
            QImage::Format_Grayscale8);

        return QPixmap::fromImage(qimg.copy()); // 深拷贝保证安全
    }

        // BGR三通道（OpenCV默认格式）
    case CV_8UC3: {

        cv::Mat rgbMat;
        cv::cvtColor(mat, rgbMat, cv::COLOR_BGR2RGB); // BGR转RGB
        QImage qimg(rgbMat.data, rgbMat.cols, rgbMat.rows,
            static_cast<int>(rgbMat.step),
            QImage::Format_RGB888);

        return QPixmap::fromImage(qimg.copy());
    }

        // BGRA四通道（带透明度）
    case CV_8UC4: {

        cv::Mat rgbaMat;
        cv::cvtColor(mat, rgbaMat, cv::COLOR_BGRA2RGBA); // BGRA转RGBA
        QImage qimg(rgbaMat.data, rgbaMat.cols, rgbaMat.rows,
            static_cast<int>(rgbaMat.step),
            QImage::Format_RGBA8888);
        return QPixmap::fromImage(qimg.copy());
    }
    }
    return QPixmap(); // 返回空对象
}

void SudokuWidget::on_pushButton_3_clicked()
{
    cv::Mat gray;

    if (src_img.type() == CV_8UC3) {
        qDebug() << "CV_8UC3";
        cv::cvtColor(src_img, gray, cv::COLOR_BGR2GRAY);
    } else if (src_img.type() == CV_8UC4) {
        qDebug() << "CV_8UC4";
        cv::cvtColor(src_img, gray, cv::COLOR_BGRA2GRAY);
    } else if (src_img.type() == CV_8UC1) {
        qDebug() << "CV_8UC1";
        gray = src_img.clone();
    } else {
        qDebug() << "no img";
        return;
    }
    cv::Mat canny;
    if (edge_img.empty() || edge_img.type() != CV_8UC1)
        cv::Canny(gray, canny, 10, 80);
    else
        canny = edge_img.clone();
    ui->widget_2->updatePix(matToPixmap(canny));

    int w = canny.size().width;
    int h = canny.size().height;
    int min_line = fmin(w, h) * 0.65;
    QString outstr;
    outstr = QString::asprintf("w=%d,h=%d,最短线长=%d", w, h, min_line);
    // printf("w=%d,h=%d,最短线长=%d", w, h, min_line);
    qDebug() << outstr;
    std::vector<cv::Vec2f> lines;

    cv::HoughLines(canny, lines,
        ui->rho->value(),
        CV_PI / ui->theta->value(), // CV_PI/180= 1度   CV_PI/360= 0.5度
        min_line);
    // 0, 0, // srn 和 stn（多尺度霍夫变换）
    // 0, CV_PI / 4); // （0~45度）

    cv::Mat dst;
    dst = src_img.clone();
    if (lines.empty())
        qDebug() << "没有检测到线";
    for (auto& line : lines) {
        float rho = line[0], theta = line[1];
        cv::Point pt1, pt2;

        // 极坐标转直角坐标
        double a = cos(theta), b = sin(theta);
        double x0 = a * rho, y0 = b * rho;

        // 计算直线的起点和终点（延长到图像边界）
        pt1.x = cvRound(x0 + 1000 * (-b)); // 延长1000像素
        pt1.y = cvRound(y0 + 1000 * (a));
        pt2.x = cvRound(x0 - 1000 * (-b));
        pt2.y = cvRound(y0 - 1000 * (a));

        // 在原始图像上绘制红色直线
        cv::line(dst, pt1, pt2, cv::Scalar(0, 0, 255), 2); // 注意：src 是原始彩色图像    }
    }

    ui->widget_3->updatePix(matToPixmap(dst));
}

void SudokuWidget::on_pushButton_clicked()
{

}
