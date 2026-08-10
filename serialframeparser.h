#ifndef SERIALFRAMEPARSER_H
#define SERIALFRAMEPARSER_H

#include <QByteArray>
#include <QList>

/*
 * 串口 JPEG 流拆包器（状态机，纯逻辑类，不依赖 UI，可单测）
 *
 * 帧头: FFD8FF
 * 帧尾: FFD9
 * 支持帧头/帧尾跨 chunk 分裂的情况；收到新帧头时丢弃残帧重新同步；
 * 超过 maxFrameSize 仍未收尾则清空缓冲重新等待帧头。
 */
class SerialFrameParser {
public:
    explicit SerialFrameParser(qint64 maxFrameSize = 1024 * 1024);

    // 喂入任意长度的串口数据，返回本次解析出的完整 JPEG 帧列表
    QList<QByteArray> feed(const QByteArray& data);
    void reset();

private:
    static const QByteArray& startMarker();
    static const QByteArray& endMarker();

    QByteArray m_buffer;
    qint64 m_maxFrameSize;
    bool m_inFrame = false;
};

#endif // SERIALFRAMEPARSER_H
