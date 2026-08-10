#include "serialframeparser.h"

namespace {
QByteArray makeMarker(const char* hex)
{
    return QByteArray::fromHex(hex);
}
} // namespace

const QByteArray& SerialFrameParser::startMarker()
{
    static const QByteArray marker = makeMarker("FFD8FF");
    return marker;
}

const QByteArray& SerialFrameParser::endMarker()
{
    static const QByteArray marker = makeMarker("FFD9");
    return marker;
}

SerialFrameParser::SerialFrameParser(qint64 maxFrameSize)
    : m_maxFrameSize(maxFrameSize)
{
}

QList<QByteArray> SerialFrameParser::feed(const QByteArray& data)
{
    m_buffer.append(data);

    QList<QByteArray> frames;

    while (true) {
        if (!m_inFrame) {
            int startPos = m_buffer.indexOf(startMarker());
            if (startPos == -1) {
                if (m_buffer.size() > m_maxFrameSize)
                    m_buffer.clear();
                return frames;
            }
            if (startPos > 0)
                m_buffer.remove(0, startPos);
            m_inFrame = true;
        }

        int endPos = m_buffer.indexOf(endMarker());
        int newStartPos = m_buffer.indexOf(startMarker(), 1);
        if (newStartPos != -1 && (endPos == -1 || newStartPos < endPos)) {
            // 帧尾之前出现新帧头：当前帧不完整，丢弃残帧重新同步
            m_buffer.remove(0, newStartPos);
            continue;
        }
        if (endPos == -1) {
            if (m_buffer.size() > m_maxFrameSize) {
                m_buffer.clear();
                m_inFrame = false;
            }
            return frames;
        }

        int frameSize = endPos + endMarker().size();
        frames.append(m_buffer.left(frameSize));
        m_buffer.remove(0, frameSize);
        m_inFrame = false;
    }
}

void SerialFrameParser::reset()
{
    m_buffer.clear();
    m_inFrame = false;
}
