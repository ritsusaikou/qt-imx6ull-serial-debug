#ifndef COMPAT_H
#define COMPAT_H

#include <QtGlobal>

/* Qt 5.12 / 5.15 / 6.x 通用兼容宏 */
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
#  define SKIP_EMPTY_PARTS Qt::SkipEmptyParts
#else
#  define SKIP_EMPTY_PARTS QString::SkipEmptyParts
#endif

#endif // COMPAT_H
