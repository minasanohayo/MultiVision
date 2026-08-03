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

    enum class InteractionState {
        Idle,            // 未开始选点
        FirstPointSet,   // 已选第一个点，正在拖拽预览
        SecondPointSet   // 已选第二个点，显示最终结果
    };

    ImageWidget(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        QWidget::setAcceptDrops(true);
        setMouseTracking(true);
    }

    void updatePix(QImage dispImage)
    {
        // m_pixmap = QPixmap::fromImage(dispImage).scaled(size().width(), size().height(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_pixmap = QPixmap::fromImage(dispImage); // 转换为 QPixmap
        Xe_QtCVUtils::qImgToMat(dispImage, m_cvImage); // 缓存 OpenCV 图像，避免 paintEvent 中重复转换
        update(); // 触发控件重绘
    }
    void updatePix(QPixmap dispPix)
    {
        m_pixmap = dispPix.copy();
        QImage img = m_pixmap.toImage();
        Xe_QtCVUtils::qImgToMat(img, m_cvImage); // 缓存 OpenCV 图像
        update();
    }
    const QPixmap& getPixmap() const
    {
        return m_pixmap;
    }

    QPointF imgPoint2wgtPoint(const PosPoint& imgP) const
    {
        QPointF wgtPoint;

        int wgt_w = width();
        int wgt_h = height();

        float scale_w = (float)wgt_w / imgP.imageWidth;
        float scale_h = (float)wgt_h / imgP.imageheight;

        if (scale_w <= scale_h) {
            int offset_h = (wgt_h - scale_w * imgP.imageheight) / 2;
            wgtPoint.setX(scale_w * imgP.imagePoint.x());
            wgtPoint.setY(scale_w * imgP.imagePoint.y() + offset_h);
        } else {
            int offset_w = (wgt_w - scale_h * imgP.imageWidth) / 2;
            wgtPoint.setX(scale_h * imgP.imagePoint.x() + offset_w);
            wgtPoint.setY(scale_h * imgP.imagePoint.y());
        }
        return wgtPoint;
    }

    double imgLength2wgtLength(double imgLength) const
    {
        int wgt_w = width();
        int wgt_h = height();

        int img_w = m_pixmap.size().width();
        int img_h = m_pixmap.size().height();
        float scale_w = (float)wgt_w / img_w;
        float scale_h = (float)wgt_h / img_h;

        if (scale_w <= scale_h) {
            return scale_w * imgLength;
        } else {
            return scale_h * imgLength;
        }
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
        int pixmapX = qBound(0, (int)(displayX * scaleX), m_pixmap.width() - 1);
        int pixmapY = qBound(0, (int)(displayY * scaleY), m_pixmap.height() - 1);

        // 显式状态机：Idle → FirstPointSet → SecondPointSet → Idle
        switch (m_interactionState) {
        case InteractionState::Idle:
            firstPoint.imageWidth = m_pixmap.size().width();
            firstPoint.imageheight = m_pixmap.size().height();
            firstPoint.imagePoint = QPoint(pixmapX, pixmapY);
            secPoint = PosPoint();
            currentPoint = PosPoint();
            m_interactionState = InteractionState::FirstPointSet;
            break;

        case InteractionState::FirstPointSet:
            secPoint.imageWidth = m_pixmap.size().width();
            secPoint.imageheight = m_pixmap.size().height();
            secPoint.imagePoint = QPoint(pixmapX, pixmapY);
            currentPoint = PosPoint();
            m_interactionState = InteractionState::SecondPointSet;
            break;

        case InteractionState::SecondPointSet:
            firstPoint = PosPoint();
            secPoint = PosPoint();
            currentPoint = PosPoint();
            m_interactionState = InteractionState::Idle;
            break;
        }

        updatePoint(firstPoint, secPoint);
        update();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        // 只在 FirstPointSet 状态（正在拖拽选第二个点）时响应移动
        if (m_interactionState != InteractionState::FirstPointSet || m_pixmap.isNull()) return;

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
        int pixmapX = qBound(0, (int)(displayX * scaleX), m_pixmap.width() - 1);
        int pixmapY = qBound(0, (int)(displayY * scaleY), m_pixmap.height() - 1);

        currentPoint.imageWidth = m_pixmap.size().width();
        currentPoint.imageheight = m_pixmap.size().height();
        currentPoint.imagePoint = QPoint(pixmapX, pixmapY);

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
    auto readPoints() const
    {
        return std::make_pair(firstPoint, secPoint);
    }
private:
    QPixmap m_pixmap; // 存储显示的图像
    cv::Mat m_cvImage; // 缓存的 OpenCV 图像，跟随 m_pixmap 更新
    PosPoint firstPoint;
    PosPoint secPoint;

    PosPoint currentPoint;
    InteractionState m_interactionState = InteractionState::Idle;

    TestCaliper testCaliper;

    // widget（控件）坐标 → 原始图像像素坐标，返回 (-1,-1) 表示在图片区域外
    QPoint widgetPosToImagePos(QPoint widgetPos) const
    {
        const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
        const int offsetX = (width() - targetSize.width()) / 2;
        const int offsetY = (height() - targetSize.height()) / 2;

        if (widgetPos.x() < offsetX || widgetPos.x() >= offsetX + targetSize.width() ||
            widgetPos.y() < offsetY || widgetPos.y() >= offsetY + targetSize.height()) {
            return QPoint(-1, -1);
        }

        double scaleX = (double)m_pixmap.width() / targetSize.width();
        double scaleY = (double)m_pixmap.height() / targetSize.height();
        int px = qBound(0, (int)((widgetPos.x() - offsetX) * scaleX), m_pixmap.width() - 1);
        int py = qBound(0, (int)((widgetPos.y() - offsetY) * scaleY), m_pixmap.height() - 1);
        return QPoint(px, py);
    }

    // 原始图像像素坐标 → widget（控件）坐标
    QPointF imagePosToWidgetPos(QPointF imagePos) const
    {
        const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
        const int offsetX = (width() - targetSize.width()) / 2;
        const int offsetY = (height() - targetSize.height()) / 2;

        double scaleX = (double)targetSize.width() / m_pixmap.width();
        double scaleY = (double)targetSize.height() / m_pixmap.height();

        return QPointF(imagePos.x() * scaleX + offsetX,
                       imagePos.y() * scaleY + offsetY);
    }

    void drawLine(QPainter &painter)
    {
        if (m_interactionState == InteractionState::Idle) return;

        if (m_interactionState == InteractionState::SecondPointSet) {
            // 已选两个点 → 绘制最终线段 + 卡尺检测
            QPen pen(Qt::red, 2);
            painter.setPen(pen);

            auto startP = imgPoint2wgtPoint(firstPoint);
            auto endP = imgPoint2wgtPoint(secPoint);
            painter.drawLine(startP, endP);
            qDebug() << "画线:" << startP << endP;

            testCaliper.testLineCaliper(m_cvImage,
                                        cv::Point(firstPoint.imagePoint.x(), firstPoint.imagePoint.y()),
                                        cv::Point(secPoint.imagePoint.x(), secPoint.imagePoint.y()));

            paintLineCaliperWithQt(painter, testCaliper.lineResult);

        } else {
            // FirstPointSet → 绘制拖拽预览线
            QPen pen(Qt::red, 2);
            painter.setPen(pen);
            painter.drawLine(imgPoint2wgtPoint(firstPoint),
                             imgPoint2wgtPoint(currentPoint));
        }
    }
    void drawCircle(QPainter &painter)
    {
        if (m_interactionState == InteractionState::Idle) return;

        if (m_interactionState == InteractionState::SecondPointSet) {
            // 已选两个点 → 绘制最终圆 + 卡尺检测
            QPen pen(Qt::red, 2);
            painter.setPen(pen);

            int imgRadius = QLineF(firstPoint.imagePoint, secPoint.imagePoint).length();
            int wgtRadius = QLineF(imgPoint2wgtPoint(firstPoint),
                                   imgPoint2wgtPoint(secPoint)).length();
            painter.drawEllipse(imgPoint2wgtPoint(firstPoint), wgtRadius, wgtRadius);

            qDebug() << "卡尺圆心和半径：" << firstPoint.imagePoint.x() << firstPoint.imagePoint.y() << imgRadius;
            testCaliper.testCircleCaliper(m_cvImage,
                                          cv::Point(firstPoint.imagePoint.x(), firstPoint.imagePoint.y()),
                                          imgRadius);
            paintCircleCaliperWithQt(painter, testCaliper.circleResult);

        } else {
            // FirstPointSet → 绘制拖拽预览圆
            QPen pen(Qt::red, 2);
            painter.setPen(pen);
            int radius = QLineF(imgPoint2wgtPoint(firstPoint),
                                imgPoint2wgtPoint(currentPoint)).length();
            painter.drawEllipse(imgPoint2wgtPoint(firstPoint), radius, radius);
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
                imgPoint2wgtPoint(PosPoint{pf,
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
                imgPoint2wgtPoint(PosPoint{QPointF(result.start_point.x,result.start_point.y),
                                                    m_pixmap.size().width(),
                                                    m_pixmap.size().height()}),
                imgPoint2wgtPoint(PosPoint{QPointF(result.end_point.x,result.end_point.y),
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

    void paintCircleCaliperWithQt(QPainter & painter,CircleResult &result) {
        // 5. 获取结果
        auto &detectedPoints = result.detectedPoints;

        // 6. 可视化
        QPen pen(Qt::red);
        pen.setWidth(1);

        painter.setPen(pen);



        // 绘制检测点（红色十字）
        for (auto& pt : detectedPoints) {
            QPointF pf = QPointF(pt.x,pt.y);
            drawCross(
                painter,
                imgPoint2wgtPoint(PosPoint{pf,
                                                    m_pixmap.size().width(),
                                                    m_pixmap.size().height()}),
                10
                );
        }


        if (result.found) {
            painter.drawEllipse(imgPoint2wgtPoint(
                                                  PosPoint{QPointF(result.x, result.y),
                                                           m_pixmap.size().width(),
                                                           m_pixmap.size().height()}),
                                imgLength2wgtLength(result.r),
                                imgLength2wgtLength(result.r));
            qDebug() << "圆形检测成功！";
            qDebug() << "圆心: (" << result.x << ", " << result.y << "), 半径: " << result.r ;
        }
        else {
            qDebug() << "圆形检测失败！";
        }
    }
};

#endif // IMAGEWIDGET_H
