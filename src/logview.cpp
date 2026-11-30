#include "logview.h"

#include <QTextCursor>
#include <QTextCharFormat>
#include <QScrollBar>
#include <QFontDatabase>
#include <QFont>
#include <QVector>

LogView::LogView(QWidget *parent)
    : QPlainTextEdit(parent),
      m_defaultBody(QColor("#e2e8f0")),
      m_autoScroll(true),
      m_ansiHasColor(false),
      m_ansiBold(false)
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


namespace {

/* 深色终端下的 ANSI 16 色配色；加粗时使用高亮色 */
QColor ansiBasic(int code)
{
    switch (code) {
    case 30: return QColor("#6b7280");
    case 31: return QColor("#f87171");
    case 32: return QColor("#4ade80");
    case 33: return QColor("#facc15");
    case 34: return QColor("#60a5fa");
    case 35: return QColor("#e879f9");
    case 36: return QColor("#22d3ee");
    case 37: return QColor("#e5e7eb");
    case 90: return QColor("#9ca3af");
    case 91: return QColor("#fca5a5");
    case 92: return QColor("#86efac");
    case 93: return QColor("#fde68a");
    case 94: return QColor("#93c5fd");
    case 95: return QColor("#f0abfc");
    case 96: return QColor("#67e8f9");
    case 97: return QColor("#f9fafb");
    default: return QColor();
    }
}

} // namespace

void LogView::resetAnsi()
{
    m_ansiCarry.clear();
    m_ansiColor = QColor();
    m_ansiHasColor = false;
    m_ansiBold = false;
}

void LogView::applySgr(const QString &params)
{
    QVector<int> codes;
    int val = -1;
    for (int i = 0; i < params.size(); ++i) {
        const QChar c = params.at(i);
        if (c.isDigit()) {
            val = (val < 0 ? 0 : val) * 10 + c.digitValue();
        } else if (c == ';') {
            codes.append(val < 0 ? 0 : val);
            val = -1;
        }
    }
    codes.append(val < 0 ? 0 : val);

    for (int i = 0; i < codes.size(); ++i) {
        const int code = codes.at(i);
        if (code == 0) {
            m_ansiHasColor = false;
            m_ansiBold = false;
        } else if (code == 1) {
            m_ansiBold = true;
        } else if (code == 22) {
            m_ansiBold = false;
        } else if ((code >= 30 && code <= 37) || (code >= 90 && code <= 97)) {
            int c = code;
            if (m_ansiBold && c >= 30 && c <= 37)
                c += 60;                       // 加粗 = 高亮色
            m_ansiColor = ansiBasic(c);
            m_ansiHasColor = m_ansiColor.isValid();
        } else if (code == 39) {
            m_ansiHasColor = false;
        } else if (code == 38 || code == 48) {
            /* 256 色 / 真彩色：跳过参数，取默认色 */
            if (i + 1 < codes.size() && codes.at(i + 1) == 5) {
                i += 2;
                if (code == 38) m_ansiHasColor = false;
            } else if (i + 1 < codes.size() && codes.at(i + 1) == 2) {
                i += 4;
                if (code == 38) m_ansiHasColor = false;
            }
        }
    }
}

void LogView::insertAnsi(QTextCursor &cur, const QString &text, const QColor &baseColor)
{
    const QString s = m_ansiCarry + text;
    m_ansiCarry.clear();

    QString plain;
    auto flush = [&]() {
        if (plain.isEmpty())
            return;
        QTextCharFormat fmt;
        fmt.setForeground(m_ansiHasColor ? m_ansiColor : baseColor);
        fmt.setFontWeight(m_ansiBold ? QFont::DemiBold : QFont::Normal);
        cur.insertText(plain, fmt);
        plain.clear();
    };

    int i = 0;
    while (i < s.size()) {
        if (s.at(i) != QChar(0x1b)) {
            plain += s.at(i);
            ++i;
            continue;
        }
        if (i + 1 >= s.size()) {
            m_ansiCarry = s.mid(i);            // 转义序列被拆包，留到下一包
            break;
        }
        const QChar kind = s.at(i + 1);
        if (kind == '[') {
            int j = i + 2;
            while (j < s.size()) {
                const ushort u = s.at(j).unicode();
                if (u >= 0x40 && u <= 0x7e)
                    break;
                ++j;
            }
            if (j >= s.size()) {
                m_ansiCarry = s.mid(i);
                break;
            }
            flush();
            if (s.at(j) == 'm')
                applySgr(s.mid(i + 2, j - i - 2));
            i = j + 1;
        } else if (kind == ']') {
            int j = i + 2;
            while (j < s.size() && s.at(j) != QChar(0x07)) {
                if (s.at(j) == QChar(0x1b) && j + 1 < s.size() && s.at(j + 1) == '\\')
                    break;
                ++j;
            }
            if (j >= s.size()) {
                m_ansiCarry = s.mid(i);
                break;
            }
            i = (s.at(j) == QChar(0x07)) ? j + 1 : j + 2;
        } else {
            i += 2;
        }
    }
    flush();
}

void LogView::appendAnsiBlock(const QString &tag, const QColor &tagColor,
                              const QString &body, const QColor &baseColor)
{
    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);

    QTextCharFormat tagFmt;
    tagFmt.setForeground(tagColor);
    tagFmt.setFontWeight(QFont::DemiBold);

    if (!document()->isEmpty())
        cur.insertBlock();

    cur.insertText(tag, tagFmt);
    insertAnsi(cur, body, baseColor);

    if (m_autoScroll) {
        QScrollBar *bar = verticalScrollBar();
        bar->setValue(bar->maximum());
    }
}

void LogView::appendAnsiInline(const QString &body, const QColor &baseColor)
{
    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);
    insertAnsi(cur, body, baseColor);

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
