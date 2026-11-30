#ifndef LOGVIEW_H
#define LOGVIEW_H

#include <QPlainTextEdit>
#include <QColor>
#include <QString>

class QTextCursor;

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

    /* 终端模式：解析 ANSI 转义序列，SGR 颜色按终端配色渲染，其余控制符丢弃 */
    void appendAnsiBlock(const QString &tag, const QColor &tagColor,
                         const QString &body, const QColor &baseColor);
    void appendAnsiInline(const QString &body, const QColor &baseColor);
    void resetAnsi();
    void setAutoScroll(bool on) { m_autoScroll = on; }
    bool autoScroll() const { return m_autoScroll; }

    static QString toHexText(const QByteArray &data, int bytesPerLine = 16);

private:
    void insertAnsi(QTextCursor &cur, const QString &text, const QColor &baseColor);
    void applySgr(const QString &params);

    QColor m_defaultBody;
    bool m_autoScroll;

    QColor m_ansiColor;          /* 当前 SGR 前景色 */
    bool m_ansiHasColor;
    bool m_ansiBold;
    QString m_ansiCarry;         /* 上一包末尾未完成的转义序列 */
};

#endif // LOGVIEW_H
