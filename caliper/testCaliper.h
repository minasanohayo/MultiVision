#ifndef TESTCALIPER_H
#define TESTCALIPER_H

#include "Caliper.h"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/imgproc.hpp"
#include <opencv2/opencv.hpp>
#include <iostream>

#include <QPainter>
class TestCaliper {
public:
    void drawCross(QPainter& painter, QPointF pt, int size)
    {
        painter.drawLine(
            pt.x()-size,
            pt.y(),
            pt.x()+size,
            pt.y()
            );

        painter.drawLine(
            pt.x(),
            pt.y()-size,
            pt.x(),
            pt.y()+size
            );
    }



    void testLineCaliper(cv::Mat img,cv::Point caliperStartPoint,cv::Point caliperEndPoint);
    void testCircleCaliper(cv::Mat img,cv::Point center,int radius );



    LineResult lineResult;
    CircleResult circleResult;


};
#endif // TESTCALIPER_H
