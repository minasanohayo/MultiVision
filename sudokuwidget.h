#ifndef SUDOKUWIDGET_H
#define SUDOKUWIDGET_H

#include "qpainter.h"
#include "xe_qtcvutils.h"
#include <QImage>
#include <QWidget>
#include <opencv.hpp>

namespace Ui {
class SudokuWidget;
}

class SudokuWidget : public QWidget {
    Q_OBJECT

public:
    SudokuWidget(QWidget* parent = nullptr); // explicit
    SudokuWidget(QImage img, QWidget* parent = nullptr);
    SudokuWidget(cv::Mat img, QWidget* parent = nullptr);

    int updateSrc(QImage img);
    int updateSrc(cv::Mat img);

    int updateEdge(cv::Mat img);

    ~SudokuWidget();

private:
    Ui::SudokuWidget* ui;
    cv::Mat src_img;
    cv::Mat edge_img;
    // cv:: //透射变换
    // 边缘提取
    std::vector<std::vector<char>> sudoku;

    QPixmap pix1;
    QPixmap* pix2;
    QPixmap* pix3;
    QPixmap* pix4;

    QPixmap matToPixmap(const cv::Mat& mat);

protected:
private slots:
    void on_pushButton_3_clicked();
    void on_pushButton_clicked();
};

#endif // SUDOKUWIDGET_H
