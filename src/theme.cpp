#include "theme.h"

#include <QPainter>
#include <QPixmap>
#include <QPainterPath>
#include <QLinearGradient>

namespace Theme {

QIcon appIcon()
{
    QPixmap pm(128, 128);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient g(0, 0, 128, 128);
    g.setColorAt(0.0, QColor("#4f8cff"));
    g.setColorAt(1.0, QColor("#1d4ed8"));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(QRectF(4, 4, 120, 120), 28, 28);

    QPen pen(QColor(255, 255, 255, 235), 9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.drawLine(QPointF(34, 50), QPointF(92, 50));
    p.drawLine(QPointF(34, 78), QPointF(92, 78));

    p.setBrush(QColor(255, 255, 255, 235));
    p.setPen(Qt::NoPen);
    QPolygonF a1;
    a1 << QPointF(92, 38) << QPointF(108, 50) << QPointF(92, 62);
    p.drawPolygon(a1);
    QPolygonF a2;
    a2 << QPointF(34, 66) << QPointF(18, 78) << QPointF(34, 90);
    p.drawPolygon(a2);

    p.end();
    return QIcon(pm);
}

QString styleSheet()
{
    return QString::fromUtf8(R"QSS(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Source Han Sans CN", "Noto Sans CJK SC", "PingFang SC", sans-serif;
    font-size: 12px;
    color: #1f2937;
}

QWidget#root, QMainWindow { background: #f4f6fa; }

QFrame#header {
    background: #ffffff;
    border-bottom: 1px solid #e6ebf4;
}
QLabel#appTitle { font-size: 15px; font-weight: 600; color: #0f172a; }
QLabel#appSub   { font-size: 11px; color: #8a97a8; }

QFrame#segmented {
    background: #eef2f9;
    border: 1px solid #e2e8f4;
    border-radius: 8px;
}
QPushButton#segBtn {
    background: transparent;
    border: none;
    border-radius: 6px;
    padding: 6px 18px;
    color: #5b6675;
    font-weight: 500;
}
QPushButton#segBtn:hover { color: #2f6fed; }
QPushButton#segBtn:checked {
    background: #ffffff;
    color: #1d4ed8;
    font-weight: 600;
    border: 1px solid #dbe6ff;
}

QLabel#pill {
    background: #f1f5f9;
    border: 1px solid #e2e8f3;
    border-radius: 11px;
    padding: 4px 12px;
    color: #64748b;
    font-size: 11px;
}
QLabel#pillOn {
    background: #eafaf1;
    border: 1px solid #c8f0d8;
    border-radius: 11px;
    padding: 4px 12px;
    color: #15803d;
    font-size: 11px;
}

QFrame#card {
    background: #ffffff;
    border: 1px solid #e6ebf4;
    border-radius: 10px;
}
QLabel#cardTitle { font-size: 12px; font-weight: 600; color: #334155; }
QLabel#subTitle  { font-size: 11px; font-weight: 600; color: #64748b; }
QLabel#muted     { font-size: 11px; color: #8a97a8; }
QLabel#hint      { font-size: 10px; color: #9aa6b6; }
QLabel#fieldLabel { font-size: 11px; color: #64748b; }

QFrame#subCard {
    background: #f8fafd;
    border: 1px solid #e8eef8;
    border-radius: 8px;
}

QFrame#tile {
    background: #f8fafd;
    border: 1px solid #e8eef8;
    border-radius: 7px;
}
QLabel#tileName  { font-size: 10px; color: #8a97a8; }
QLabel#tileValue { font-size: 12px; font-weight: 600; color: #334155; }

QLineEdit, QComboBox, QSpinBox {
    background: #ffffff;
    border: 1px solid #dde5f1;
    border-radius: 6px;
    padding: 4px 8px;
    min-height: 20px;
    selection-background-color: #bfdbfe;
    selection-color: #1e3a8a;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border: 1px solid #2f6fed; }
QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled {
    background: #f5f7fb; color: #a3aebd;
}
QComboBox::drop-down { border: none; width: 18px; }
QComboBox::down-arrow {
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid #7b8794;
    width: 0; height: 0;
    margin-right: 6px;
}
QComboBox QAbstractItemView {
    background: #ffffff;
    border: 1px solid #dde5f1;
    selection-background-color: #eaf1ff;
    selection-color: #1d4ed8;
    outline: none;
}
QSpinBox::up-button, QSpinBox::down-button { width: 0; border: none; }

QPushButton {
    background: #ffffff;
    border: 1px solid #dbe3f0;
    border-radius: 6px;
    padding: 5px 10px;
    color: #334155;
}
QPushButton:hover   { border-color: #b9cdf5; color: #1d4ed8; }
QPushButton:pressed { background: #eef3ff; }
QPushButton:disabled { color: #a9b4c3; border-color: #e8eef7; background: #f7f9fc; }

QPushButton#primary {
    background: #2f6fed;
    border: 1px solid #2f6fed;
    color: #ffffff;
    font-weight: 600;
    border-radius: 7px;
    padding: 8px 14px;
}
QPushButton#primary:hover   { background: #245fd8; border-color: #245fd8; }
QPushButton#primary:pressed { background: #1e4fbd; }
QPushButton#primary:disabled { background: #c9d9fb; border-color: #c9d9fb; color: #ffffff; }

QPushButton#primarySmall {
    background: #2f6fed;
    border: 1px solid #2f6fed;
    color: #ffffff;
    font-weight: 600;
    border-radius: 6px;
    padding: 4px 8px;
}
QPushButton#primarySmall:hover { background: #245fd8; }

QPushButton#ghost { background: #ffffff; }
QPushButton#soft {
    background: #f2f6ff;
    border: 1px solid #dbe6ff;
    color: #2455c3;
}
QPushButton#soft:hover { background: #e8efff; }

QPushButton#link {
    background: transparent;
    border: none;
    color: #2f6fed;
    padding: 2px;
    text-align: left;
}
QPushButton#link:hover { color: #1d4ed8; }

QPushButton#chip {
    background: #f4f7fd;
    border: 1px solid #e2e9f6;
    border-radius: 10px;
    padding: 2px 9px;
    font-size: 11px;
    color: #4b5a6b;
}
QPushButton#chip:hover { background: #eaf1ff; border-color: #c7d9fb; color: #1d4ed8; }

QCheckBox { spacing: 6px; font-size: 11px; color: #4b5a6b; }
QCheckBox::indicator {
    width: 14px; height: 14px;
    border: 1px solid #cfd9e8;
    border-radius: 4px;
    background: #ffffff;
}
QCheckBox::indicator:checked {
    background: #2f6fed;
    border-color: #2f6fed;
    image: none;
}
QCheckBox::indicator:hover { border-color: #2f6fed; }

QPlainTextEdit#logView {
    background: #0f172a;
    border: 1px solid #1e293b;
    border-radius: 8px;
    color: #dbe6f5;
    selection-background-color: #1d4ed8;
    selection-color: #ffffff;
}
QPlainTextEdit#sendEdit {
    background: #ffffff;
    border: 1px solid #dde5f1;
    border-radius: 8px;
    padding: 6px;
    font-family: Consolas, "DejaVu Sans Mono", monospace;
    font-size: 12px;
}
QPlainTextEdit#sendEdit:focus { border: 1px solid #2f6fed; }

QListWidget#eventList {
    background: #f8fafd;
    border: 1px solid #e8eef8;
    border-radius: 7px;
    font-size: 10px;
    outline: none;
}
QListWidget#eventList::item { padding: 2px 4px; }

QStatusBar { background: #ffffff; border-top: 1px solid #e6ebf4; padding-right: 10px; }
QStatusBar::item { border: none; }
QLabel#statusText { font-size: 11px; color: #64748b; }

QToolTip {
    background: #1f2937;
    color: #f8fafc;
    border: none;
    padding: 5px 8px;
    border-radius: 4px;
}

QScrollBar:vertical {
    background: transparent;
    width: 9px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #cbd5e1;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover { background: #94a3b8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }

QScrollBar:horizontal {
    background: transparent;
    height: 9px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: #cbd5e1;
    border-radius: 4px;
    min-width: 24px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
)QSS");
}

} // namespace Theme
