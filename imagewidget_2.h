#ifndef IMAGEWIDGET_2_H
#define IMAGEWIDGET_2_H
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

namespace Ui {
class ImageWidget_2;
}

class ImageWidget_2 : public QWidget {
    Q_OBJECT

public:
    ImageWidget_2(QWidget* parent = nullptr);
    ~ImageWidget_2();
    void updatePix(QImage dispImage);

    void updatePix(QPixmap dispPix);

    QPixmap getPixmap();

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QPainter painter(this);
        if (!m_pixmap.isNull()) {
            painter.drawPixmap(0, 0, m_pixmap.scaled(size().width(), size().height(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    }

private:
    QPixmap m_pixmap; // 存储显示的图像
    Ui::ImageWidget_2* ui;
};

#endif // IMAGEWIDGET_2_H
