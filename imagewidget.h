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
        QPointF imagePoint;
    };

    enum class InteractionState {
        Idle,
        FirstPointSet,
        SecondPointSet
    };

    ImageWidget(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        QWidget::setAcceptDrops(true);
        setMouseTracking(true);
    }

    void updatePix(QImage dispImage);
    void updatePix(const QPixmap& dispPix);
    const QPixmap& getPixmap() const;

    auto readPoints() const
    {
        return std::make_pair(firstPoint, secPoint);
    }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

signals:
    void updatePoint(QPoint, QPoint);
    void updateCurrentPoint(QPoint);

private:
    QPixmap m_pixmap;
    cv::Mat m_cvImage;

    QPoint firstPoint;
    QPoint secPoint;
    QPoint currentPoint;
    InteractionState m_interactionState = InteractionState::Idle;

    TestCaliper testCaliper;

    QPoint widgetPosToImagePos(QPoint widgetPos) const;
    QPointF imagePosToWidgetPos(QPointF imagePos) const;
    void drawLine(QPainter& painter);
    void drawCircle(QPainter& painter);
    void drawCross(QPainter& painter, QPointF pt, int size);
    void paintLineCaliperWithQt(QPainter& painter, LineResult& result);
    void paintCircleCaliperWithQt(QPainter& painter, CircleResult& result);
};

#endif // IMAGEWIDGET_H
