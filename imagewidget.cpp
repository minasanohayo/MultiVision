#include "imagewidget.h"
#include <QDebug>

void ImageWidget::updatePix(QImage dispImage)
{
    m_pixmap = QPixmap::fromImage(dispImage);
    Xe_QtCVUtils::qImgToMat(dispImage, m_cvImage);
    update();
}

void ImageWidget::updatePix(const QPixmap& dispPix)
{
    m_pixmap = dispPix;
    QImage img = m_pixmap.toImage();
    Xe_QtCVUtils::qImgToMat(img, m_cvImage);
    update();
}

const QPixmap& ImageWidget::getPixmap() const
{
    return m_pixmap;
}

void ImageWidget::paintEvent(QPaintEvent* event)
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

void ImageWidget::mousePressEvent(QMouseEvent* event)
{
    if (m_pixmap.isNull()) return;

    // 卡尺交互只由鼠标左键触发;右键交给 contextMenuEvent
    if (event->button() != Qt::LeftButton) return;

    const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
    const int offsetX = (width() - targetSize.width()) / 2;
    const int offsetY = (height() - targetSize.height()) / 2;

    QPoint widgetPos = event->pos();

    if (widgetPos.x() < offsetX || widgetPos.x() >= offsetX + targetSize.width() ||
        widgetPos.y() < offsetY || widgetPos.y() >= offsetY + targetSize.height()) {
        return;
    }

    int displayX = widgetPos.x() - offsetX;
    int displayY = widgetPos.y() - offsetY;

    double scaleX = (double)m_pixmap.width() / targetSize.width();
    double scaleY = (double)m_pixmap.height() / targetSize.height();
    int pixmapX = qBound(0, (int)(displayX * scaleX), m_pixmap.width() - 1);
    int pixmapY = qBound(0, (int)(displayY * scaleY), m_pixmap.height() - 1);

    switch (m_interactionState) {
    case InteractionState::Idle:
        firstPoint = QPoint(pixmapX, pixmapY);
        secPoint = QPoint();
        currentPoint = QPoint();
        m_interactionState = InteractionState::FirstPointSet;
        break;

    case InteractionState::FirstPointSet:
        secPoint = QPoint(pixmapX, pixmapY);
        currentPoint = QPoint();
        m_interactionState = InteractionState::SecondPointSet;
        break;

    case InteractionState::SecondPointSet:
        firstPoint = QPoint();
        secPoint = QPoint();
        currentPoint = QPoint();
        m_interactionState = InteractionState::Idle;
        break;
    }

    emit updatePoint(firstPoint, secPoint);
    update();
}

void ImageWidget::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_pixmap.isNull()) return;
    showContextMenu(event->pos());
}

void ImageWidget::showContextMenu(const QPoint& pos)
{
    QMenu menu(this);
    QAction* saveAction = menu.addAction(tr("另存为"));
    if (menu.exec(mapToGlobal(pos)) == saveAction)
        saveImageAs();
}

void ImageWidget::saveImageAs()
{
    if (m_pixmap.isNull()) return;

    // 默认文件名:来源文件名 + "_xe",默认目录为来源目录;没有来源则用时间戳
    QString baseName = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + "_xe";
    QString defaultPath = baseName;
    QString defaultFilter = tr("PNG 图像 (*.png)");
    if (!m_sourcePath.isEmpty()) {
        QFileInfo info(m_sourcePath);
        baseName = info.completeBaseName() + "_xe";
        defaultPath = info.absolutePath() + "/" + baseName;
        if (info.suffix().compare("jpg", Qt::CaseInsensitive) == 0 ||
            info.suffix().compare("jpeg", Qt::CaseInsensitive) == 0)
            defaultFilter = tr("JPEG 图像 (*.jpg)");
    }

    // 保存类型可选 PNG 或 JPG
    QString selectedFilter = defaultFilter;
    QString filePath = QFileDialog::getSaveFileName(
        this, tr("另存为"), defaultPath,
        tr("PNG 图像 (*.png);;JPEG 图像 (*.jpg)"), &selectedFilter);

    if (filePath.isEmpty()) return;

    // 文件名未带扩展名时,按所选类型补全
    if (QFileInfo(filePath).suffix().isEmpty())
        filePath += selectedFilter.contains("*.jpg") ? ".jpg" : ".png";

    if (!m_pixmap.save(filePath))
        QMessageBox::warning(this, tr("错误"), tr("保存图像失败"));
}

void ImageWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_interactionState != InteractionState::FirstPointSet || m_pixmap.isNull()) return;

    const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
    const int offsetX = (width() - targetSize.width()) / 2;
    const int offsetY = (height() - targetSize.height()) / 2;

    QPoint widgetPos = event->pos();

    if (widgetPos.x() < offsetX || widgetPos.x() >= offsetX + targetSize.width() ||
        widgetPos.y() < offsetY || widgetPos.y() >= offsetY + targetSize.height()) {
        return;
    }

    int displayX = widgetPos.x() - offsetX;
    int displayY = widgetPos.y() - offsetY;

    double scaleX = (double)m_pixmap.width() / targetSize.width();
    double scaleY = (double)m_pixmap.height() / targetSize.height();
    int pixmapX = qBound(0, (int)(displayX * scaleX), m_pixmap.width() - 1);
    int pixmapY = qBound(0, (int)(displayY * scaleY), m_pixmap.height() - 1);

    currentPoint = QPoint(pixmapX, pixmapY);

    emit updateCurrentPoint(currentPoint);
    update();
}

void ImageWidget::resizeEvent(QResizeEvent* event)
{
    auto updateWidgetPoint = [this](QPoint& point) {
        if (point != QPoint()) {
            const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
            const int offsetX = (width() - targetSize.width()) / 2;
            const int offsetY = (height() - targetSize.height()) / 2;

            double scaleX = (double)targetSize.width() / m_pixmap.width();
            double scaleY = (double)targetSize.height() / m_pixmap.height();

            int widgetX = static_cast<int>(point.x() * scaleX) + offsetX;
            int widgetY = static_cast<int>(point.y() * scaleY) + offsetY;
        }
    };
    updateWidgetPoint(firstPoint);
    updateWidgetPoint(secPoint);
    updateWidgetPoint(currentPoint);

    QWidget::resizeEvent(event);
    update();
}

QPoint ImageWidget::widgetPosToImagePos(QPoint widgetPos) const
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

QPointF ImageWidget::imagePosToWidgetPos(QPointF imagePos) const
{
    const QSize targetSize = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
    const int offsetX = (width() - targetSize.width()) / 2;
    const int offsetY = (height() - targetSize.height()) / 2;

    double scaleX = (double)targetSize.width() / m_pixmap.width();
    double scaleY = (double)targetSize.height() / m_pixmap.height();

    return QPointF(imagePos.x() * scaleX + offsetX,
                   imagePos.y() * scaleY + offsetY);
}

void ImageWidget::drawLine(QPainter& painter)
{
    if (m_interactionState == InteractionState::Idle) return;

    if (m_interactionState == InteractionState::SecondPointSet) {
        if (firstPoint == QPoint() || secPoint == QPoint()) return;
        QPen pen(Qt::red, 2);
        painter.setPen(pen);

        auto startP = imagePosToWidgetPos(firstPoint);
        auto endP = imagePosToWidgetPos(secPoint);
        painter.drawLine(startP, endP);
        qDebug() << "画线:" << startP << endP;

        testCaliper.testLineCaliper(m_cvImage,
                                    cv::Point(firstPoint.x(), firstPoint.y()),
                                    cv::Point(secPoint.x(), secPoint.y()));

        paintLineCaliperWithQt(painter, testCaliper.lineResult);

    } else {
        if (firstPoint == QPoint() || currentPoint == QPoint()) return;
        QPen pen(Qt::red, 2);
        painter.setPen(pen);
        painter.drawLine(imagePosToWidgetPos(firstPoint),
                         imagePosToWidgetPos(currentPoint));
    }
}

void ImageWidget::drawCircle(QPainter& painter)
{
    if (m_interactionState == InteractionState::Idle) return;

    if (m_interactionState == InteractionState::SecondPointSet) {
        if (firstPoint == QPoint() || secPoint == QPoint()) return;
        QPen pen(Qt::red, 2);
        painter.setPen(pen);

        int imgRadius = QLineF(firstPoint, secPoint).length();
        int wgtRadius = QLineF(imagePosToWidgetPos(firstPoint),
                               imagePosToWidgetPos(secPoint)).length();
        painter.drawEllipse(imagePosToWidgetPos(firstPoint), wgtRadius, wgtRadius);

        qDebug() << "卡尺圆心和半径：" << firstPoint.x() << firstPoint.y() << imgRadius;
        testCaliper.testCircleCaliper(m_cvImage,
                                      cv::Point(firstPoint.x(), firstPoint.y()),
                                      imgRadius);

        paintCircleCaliperWithQt(painter, testCaliper.circleResult);

    } else {
        if (firstPoint == QPoint() || currentPoint == QPoint()) return;
        QPen pen(Qt::red, 2);
        painter.setPen(pen);
        int radius = QLineF(imagePosToWidgetPos(firstPoint),
                            imagePosToWidgetPos(currentPoint)).length();
        painter.drawEllipse(imagePosToWidgetPos(firstPoint), radius, radius);
    }
}

void ImageWidget::drawCross(QPainter& painter, QPointF pt, int size)
{
    painter.drawLine(
        pt.x() - size,
        pt.y(),
        pt.x() + size,
        pt.y());

    painter.drawLine(
        pt.x(),
        pt.y() - size,
        pt.x(),
        pt.y() + size);
}

void ImageWidget::paintLineCaliperWithQt(QPainter& painter, LineResult& result)
{
    auto& detectedPoints = result.detectedPoints;
    QPen pen(Qt::red);
    pen.setWidth(1);

    painter.setPen(pen);

    qDebug() << "线检测点数量:" << detectedPoints.size();

    for (auto& pt : detectedPoints) {
        QPointF pf = QPointF(pt.x, pt.y);

        drawCross(
            painter,
            imagePosToWidgetPos(pf.toPoint()),
            10);
    }

    if (result.found) {

        QPen pen(Qt::green);
        pen.setWidth(2);

        painter.setPen(pen);

        painter.drawLine(
            imagePosToWidgetPos(QPointF(result.start_point.x, result.start_point.y).toPoint()),
            imagePosToWidgetPos(QPointF(result.end_point.x, result.end_point.y).toPoint()));

        qDebug() << "直线检测成功";

        qDebug() << "直线方程: A=" << result.A << ", B=" << result.B << ", C=" << result.C;
    } else {
        qDebug() << "直线检测失败!\n";
    }
}

void ImageWidget::paintCircleCaliperWithQt(QPainter& painter, CircleResult& result)
{
    auto detectedPoints = result.detectedPoints;

    QPen pen(Qt::red);
    pen.setWidth(1);

    painter.setPen(pen);

    for (auto& pt : detectedPoints) {
        QPointF pf = QPointF(pt.x, pt.y);
        drawCross(
            painter,
            imagePosToWidgetPos(pf.toPoint()),
            10);
    }

    pen.setColor(Qt::blue);
    pen.setWidth(2);
    painter.setPen(pen);
    double scale;
    scale = qMin((float)this->width() / m_pixmap.width(), (float)this->height() / m_pixmap.height());
    qDebug() << "scale" << scale;
    if (result.found) {
        QPointF center = imagePosToWidgetPos(QPointF(result.x, result.y));
        painter.drawEllipse(center, scale * result.r, scale * result.r);
        qDebug() << "圆形检测成功!";
        qDebug() << "圆心: (" << result.x << ", " << result.y << "), 半径: " << scale * result.r;
    } else {
        qDebug() << "圆形检测失败!";
    }
}
