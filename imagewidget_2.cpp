#include "imagewidget_2.h"
#include "ui_imagewidget_2.h"

ImageWidget_2::ImageWidget_2(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::ImageWidget_2)
{
    ui->setupUi(this);

    QWidget::setAcceptDrops(true);
}

ImageWidget_2::~ImageWidget_2()
{
    delete ui;
}

void ImageWidget_2::updatePix(QImage dispImage)
{

    // m_pixmap = QPixmap::fromImage(dispImage).scaled(size().width(), size().height(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_pixmap = QPixmap::fromImage(dispImage); // 转换为 QPixmap
    update(); // 触发控件重绘
}

void ImageWidget_2::updatePix(QPixmap dispPix)
{
    // m_pixmap = std::move(dispPix); // dispPix;
    //  update();
}

QPixmap ImageWidget_2::getPixmap()
{
    return m_pixmap;
}
