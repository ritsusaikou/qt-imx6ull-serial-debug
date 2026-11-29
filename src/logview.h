#ifndef LOGVIEW_H
#define LOGVIEW_H

#include <QPlainTextEdit>
#include <QColor>
#include <QString>

/* 数据日志视图：带前缀标签、颜色、自动滚动与行数上限 */
class LogView : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit LogView(QWidget *parent = 0);

    void appendBlock(const QString &tag, const QColor &tagColor,
                     const QString &body, const QColor &bodyColor);
    void appendPlain(const QString &text, const QColor &color);
    void appendInline(const QString &text, const QColor &color);
    void setAutoScroll(bool on) { m_autoScroll = on; }
    bool autoScroll() const { return m_autoScroll; }

    static QString toHexText(const QByteArray &data, int bytesPerLine = 16);

private:
    QColor m_defaultBody;
    bool m_autoScroll;
};

#endif // LOGVIEW_H
