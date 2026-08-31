#include "frameprocessorworker.h"
#include "mainwindow.h"

#include <QApplication>
#include <opencv.hpp>

int main(int argc, char* argv[])
{
    QApplication a(argc, argv);
    // 队列连接跨线程传递自定义类型必须注册元类型
    qRegisterMetaType<cv::Mat>("cv::Mat");
    qRegisterMetaType<FrameProcessParams>("FrameProcessParams");

    

    MainWindow w;
    w.show();
    return a.exec();
}
