#include "logview.h"

#include <QTextCursor>
#include <QTextCharFormat>
#include <QScrollBar>
#include <QFontDatabase>
#include <QFont>

LogView::LogView(QWidget *parent)
    : QPlainTextEdit(parent),
      m_defaultBody(QColor("#e2e8f0")),
      m_autoScroll(true)
{
    setReadOnly(true);
    setUndoRedoEnabled(false);
    setMaximumBlockCount(6000);
    setFrameShape(QFrame::NoFrame);
    setWordWrapMode(QTextOption::WrapAnywhere);

    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPointSize(9);
#ifdef Q_OS_WIN
    f.setFamily("Consolas");
#else
    f.setFamily("DejaVu Sans Mono");
#endif
    setFont(f);

    document()->setDocumentMargin(10);
    setObjectName("logView");
}

void LogView::appendBlock(const QString &tag, const QColor &tagColor,
                          const QString &body, const QColor &bodyColor)
{
    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);

    QTextCharFormat tagFmt;
    tagFmt.setForeground(tagColor);
    tagFmt.setFontWeight(QFont::DemiBold);

    QTextCharFormat bodyFmt;
    bodyFmt.setForeground(bodyColor);

    if (!document()->isEmpty())
        cur.insertBlock();

    cur.insertText(tag, tagFmt);
    cur.insertText(body, bodyFmt);

    if (m_autoScroll) {
        QScrollBar *bar = verticalScrollBar();
        bar->setValue(bar->maximum());
    }
}

void LogView::appendPlain(const QString &text, const QColor &color)
{
    appendBlock(QString(), color, text, color);
}

void LogView::appendInline(const QString &text, const QColor &color)
{
    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);

    QTextCharFormat fmt;
    fmt.setForeground(color);
    cur.insertText(text, fmt);

    if (m_autoScroll) {
        QScrollBar *bar = verticalScrollBar();
        bar->setValue(bar->maximum());
    }
}

QString LogView::toHexText(const QByteArray &data, int bytesPerLine)
{
    QString out;
    out.reserve(data.size() * 3 + 8);
    for (int i = 0; i < data.size(); ++i) {
        if (i > 0 && bytesPerLine > 0 && i % bytesPerLine == 0)
            out += "\n         ";
        out += QString("%1 ").arg(static_cast<quint8>(data.at(i)), 2, 16, QChar('0')).toUpper();
    }
    if (out.endsWith(' '))
        out.chop(1);
    return out;
}
