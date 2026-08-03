#ifndef IMAGEWIDGET_H
#define IMAGEWIDGET_H
#include <QBuffer>
#include <QByteArray>
#include <QDateTime>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPixmap>
#include <QWidget>

#include <opencv.hpp>

#include "xe_qtcvutils.h"
#include "caliper/testCaliper.h"

namespace Ui {
class ImageWidget;
}


class ImageWidget : public QWidget {
    Q_OBJECT


public:
    struct PosPoint {
        // QPoint widgetPoint;
        QPointF imagePoint;

        int imageWidth;
        int imageheight;
    };


    ImageWidget(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        QWidget::setAcceptDrops(true);
    }

    void updatePix(QImage dispImage)
    {
        // m_pixmap = QPixmap::fromImage(dispImage).scaled(size().width(), size().height(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_pixmap = QPixmap::fromImage(dispImage); // 转换为 QPixmap
        update(); // 触发控件重绘
    }
    void updatePix(QPixmap dispPix)
    {
        m_pixmap = dispPix.copy();
        update();
    }
    QPixmap getPixmap()
    {
        return m_pixmap;
    }

    QPointF  imgPoint2wgtPoint(QPainter& painter,PosPoint imgP) {
        QPointF  wgtPoint;

        int wgt_w = painter.device()->width();
        int wgt_h = painter.device()->height();

        float scale_w = (float)wgt_w/imgP.imageWidth;
        float scale_h = (float)wgt_h/imgP.imageheight;

        // 合起来写也可以，这里分开写也一样的字数
        if(scale_w <= scale_h) {
            int offset_h = (wgt_h - scale_w * imgP.imageheight)/2;

            wgtPoint.setX(scale_w * imgP.imagePoint.x() + 0);
            wgtPoint.setY(scale_w * imgP.imagePoint.y() + offset_h);

        } else if (scale_w > scale_h) {
            int offset_w = (wgt_w - scale_h * imgP.imageWidth)/2;

            wgtPoint.setX(scale_h * imgP.imagePoint.x() + offset_w);
            wgtPoint.setY(scale_h * imgP.imagePoint.y() + 0);
        }
        return wgtPoint;

    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QPainter painter(this);
        if (!m_pixmap.isNull()) {
            const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
            const int x = (width() - targetSize.width()) / 2;
            const int y = (height() - targetSize.height()) / 2;

            painter.drawPixmap(x, y, m_pixmap.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        drawLine(painter);
        drawCircle(painter);




    }

    void  mousePressEvent(QMouseEvent* event) override
    {
        if (m_pixmap.isNull()) return;

        // 图片在 widget 中的显示区域（居中、保持宽高比）
        const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
        const int offsetX = (width() - targetSize.width()) / 2;
        const int offsetY = (height() - targetSize.height()) / 2;

        // 鼠标在 widget 中的坐标
        QPoint widgetPos = event->pos();

        // 判断鼠标是否在图片显示区域内
        if (widgetPos.x() < offsetX || widgetPos.x() >= offsetX + targetSize.width() ||
            widgetPos.y() < offsetY || widgetPos.y() >= offsetY + targetSize.height()) {
            return; // 点击在图片区域外
        }

        // 转换为图片显示区域的坐标（相对于图片左上角）
        int displayX = widgetPos.x() - offsetX;
        int displayY = widgetPos.y() - offsetY;

        // 缩放到原始 m_pixmap 的坐标
        double scaleX = (double)m_pixmap.width() / targetSize.width();
        double scaleY = (double)m_pixmap.height() / targetSize.height();
        int pixmapX = (int)(displayX * scaleX);
        int pixmapY = (int)(displayY * scaleY);

        // 钳位边界，防止浮点误差
        pixmapX = qBound(0, pixmapX, m_pixmap.width() - 1);
        pixmapY = qBound(0, pixmapY, m_pixmap.height() - 1);

        // 此时 (pixmapX, pixmapY) 即为鼠标在 m_pixmap 上的坐标
        if(firstPoint.imagePoint == QPoint()) {
            firstPoint.imageWidth = m_pixmap.size().width() ;
            firstPoint.imageheight = m_pixmap.size().height() ;
            firstPoint.imagePoint = QPoint(pixmapX,pixmapY) ;
            secPoint  = PosPoint() ;
            currentPoint = PosPoint() ;
            setMouseTracking(true);
        } else if(secPoint.imagePoint == QPoint()) {
            secPoint.imageWidth = m_pixmap.size().width() ;
            secPoint.imageheight = m_pixmap.size().height() ;
            secPoint.imagePoint = QPoint(pixmapX,pixmapY) ;
            setMouseTracking(false);
        } else {


            firstPoint = secPoint = PosPoint();
            setMouseTracking(false);
        }
        updatePoint(firstPoint,secPoint);
        update();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (m_pixmap.isNull()) return;

        // 图片在 widget 中的显示区域（居中、保持宽高比）
        const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
        const int offsetX = (width() - targetSize.width()) / 2;
        const int offsetY = (height() - targetSize.height()) / 2;

        // 鼠标在 widget 中的坐标
        QPoint widgetPos = event->pos();

        // 判断鼠标是否在图片显示区域内
        if (widgetPos.x() < offsetX || widgetPos.x() >= offsetX + targetSize.width() ||
            widgetPos.y() < offsetY || widgetPos.y() >= offsetY + targetSize.height()) {
            return; // 点击在图片区域外
        }

        // 转换为图片显示区域的坐标（相对于图片左上角）
        int displayX = widgetPos.x() - offsetX;
        int displayY = widgetPos.y() - offsetY;

        // 缩放到原始 m_pixmap 的坐标
        double scaleX = (double)m_pixmap.width() / targetSize.width();
        double scaleY = (double)m_pixmap.height() / targetSize.height();
        int pixmapX = (int)(displayX * scaleX);
        int pixmapY = (int)(displayY * scaleY);

        // 钳位边界，防止浮点误差
        pixmapX = qBound(0, pixmapX, m_pixmap.width() - 1);
        pixmapY = qBound(0, pixmapY, m_pixmap.height() - 1);

        currentPoint.imageWidth = m_pixmap.size().width() ;
        currentPoint.imageheight = m_pixmap.size().height() ;
        currentPoint.imagePoint = QPoint(pixmapX,pixmapY);

        updateCurrentPoint(currentPoint);
        update();
    }

    void resizeEvent(QResizeEvent* event) override
    {
        // 根据firstPoint、secPoint、currentPoint的imagePoint重新计算widgetPoint
        auto updateWidgetPoint = [this](PosPoint& point) {
            if (point.imagePoint != QPoint()) {
                const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
                const int offsetX = (width() - targetSize.width()) / 2;
                const int offsetY = (height() - targetSize.height()) / 2;

                double scaleX = (double)targetSize.width() / m_pixmap.width();
                double scaleY = (double)targetSize.height() / m_pixmap.height();

                int widgetX = static_cast<int>(point.imagePoint.x() * scaleX) + offsetX;
                int widgetY = static_cast<int>(point.imagePoint.y() * scaleY) + offsetY;

                // point.widgetPoint = QPoint(widgetX, widgetY);
            }
        };
        updateWidgetPoint(firstPoint);
        updateWidgetPoint(secPoint);
        updateWidgetPoint(currentPoint);
        


        QWidget::resizeEvent(event);
        update(); // 触发控件重绘

    }
signals:
    void updatePoint(PosPoint, PosPoint);
    void updateCurrentPoint(PosPoint);
public:
    auto readPoints()
    {
        return std::make_pair(firstPoint, secPoint);
    }
private:
    QPixmap m_pixmap; // 存储显示的图像
    PosPoint firstPoint;
    PosPoint secPoint;

    PosPoint currentPoint;

    TestCaliper testCaliper;

    void drawLine(QPainter &painter){

        if(firstPoint.imagePoint != QPoint()) {
            if(secPoint.imagePoint != QPoint()) {
                // qDebug()<<"画线？";
                // QPoint startPoint = firstPoint;
                // QPoint endPoint = secPoint;
                QPen pen(Qt::red,2);
                painter.setPen(pen);

                auto startP= imgPoint2wgtPoint(painter,firstPoint);
                auto endP = imgPoint2wgtPoint(painter,secPoint);
                painter.drawLine(startP,
                                 endP);
                qDebug()<<"画线:"<<startP<<endP;
                cv::Mat cvMat;
                QImage image = m_pixmap.toImage();
                Xe_QtCVUtils::qImgToMat(image,cvMat);
                testCaliper.testLineCaliper(cvMat,
                                            cv::Point(firstPoint.imagePoint.x(),firstPoint.imagePoint.y()),
                                            cv::Point(secPoint.imagePoint.x(),secPoint.imagePoint.y()));
                paintLineCaliperWithQt(painter,testCaliper.result);
            } else if(currentPoint.imagePoint != QPoint()) {
                QPen pen(Qt::red,2);
                painter.setPen(pen);
                painter.drawLine(imgPoint2wgtPoint(painter,firstPoint),
                                 imgPoint2wgtPoint(painter,currentPoint));
            }
        }
    }
    void drawCircle(QPainter &painter){

        if(firstPoint.imagePoint != QPoint()) {
            if(secPoint.imagePoint != QPoint()) {
                 // qDebug()<<"画线？";
                // QPoint startPoint = firstPoint;
                // QPoint endPoint = secPoint;
                QPen pen(Qt::red,2);
                painter.setPen(pen);
                int radius =  QLineF(imgPoint2wgtPoint(painter,firstPoint),
                                    imgPoint2wgtPoint(painter,secPoint)).length();

                painter.drawEllipse(imgPoint2wgtPoint(painter,firstPoint),radius,radius);



            } else if(currentPoint.imagePoint != QPoint()) {
                QPen pen(Qt::red,2);
                painter.setPen(pen);
                int radius =  QLineF(imgPoint2wgtPoint(painter,firstPoint),
                                    imgPoint2wgtPoint(painter,currentPoint)).length();

                painter.drawEllipse(imgPoint2wgtPoint(painter,firstPoint),radius,radius);



            }
        }


    }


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


    void paintLineCaliperWithQt(QPainter & painter,LineResult &result)
    {
        // 5. 获取检测到的边缘点
        auto &detectedPoints = result.detectedPoints;
        QPen pen(Qt::red);
        pen.setWidth(1);

        painter.setPen(pen);


        // 绘制检测点（红色十字）
        qDebug() << "检测点数量:"<<detectedPoints.size();



        for (auto& pt : detectedPoints) {
            QPointF pf = QPointF(pt.x,pt.y);

            drawCross(
                painter,
                imgPoint2wgtPoint(painter,PosPoint{pf,
                                                    m_pixmap.size().width(),
                                                    m_pixmap.size().height()}),
                10
                );
        }

        // 绘制拟合直线（绿色）
        if (result.found) {

            QPen pen(Qt::green);
            pen.setWidth(2);
            // pen.setRenderHint(QPainter::Antialiasing);

            painter.setPen(pen);


            painter.drawLine(
                imgPoint2wgtPoint(painter,PosPoint{QPointF(result.start_point.x,result.start_point.y),
                                                    m_pixmap.size().width(),
                                                    m_pixmap.size().height()}),
                imgPoint2wgtPoint(painter,PosPoint{QPointF(result.end_point.x,result.end_point.y),
                                                    m_pixmap.size().width(),
                                                    m_pixmap.size().height()})
                );

            qDebug() << "直线检测成功";

            qDebug() << "直线方程: A=" << result.A << ", B=" << result.B << ", C=" << result.C ;
            // qDebug() << "起点:" << QPoint(result.start_point.x,result.start_point.y)
            //          << ", 终点: " << QPoint(result.end_point.x,result.end_point.y);
        }
        else {
            qDebug() << "直线检测失败！\n";
        }

    }
};

#endif // IMAGEWIDGET_H
