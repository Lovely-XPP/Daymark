#include "icons.h"
#include <QPainter>
#include <QSvgRenderer>
#include <QHash>

QImage Icons::requestImage(const QString &key, QSize *size, const QSize &requested)
{
    static const QHash<QString, QByteArray> shapes{
        {"daymark", "M4 10L9 15L20 4M5 16L9 20L19 10M6 5h.1"},
        {"gantt", "M3 3V21H21M6 6H14V8H6ZM10 11H20V13H10ZM7 16H16V18H7Z"},
        {"minimize", "M4 12H20"},
        {"maximize", "M4 4H20V20H4Z"},
        {"restore", "M4 8H16V20H4ZM8 5V4H20V16H19"},
        {"palette", "M21.5 11.5C21.5 5.9 15.6 2 10 2.7C4 3.5.8 9.8 3.1 15.7C5.2 21 12 23 14.4 20.6C16 19 13.6 17.5 15 16C16.3 14.8 21.5 16.9 21.5 11.5ZM6.8 11.4h.2M10 7.3h.2M15.1 7.7h.2M17.8 11h.2"},
        {"sun", "M16.4 12a4.4 4.4 0 1 1-8.8 0a4.4 4.4 0 1 1 8.8 0M12 2v2M2 12h2M12 20v2M20 12h2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"},
        {"moon", "M21 13.1A9 9 0 0 1 10.9 3A9.1 9.1 0 1 0 21 13.1Z"},
        {"journal", "M7 3H19Q21 3 21 5V19Q21 21 19 21H7Q5 21 5 19V5Q5 3 7 3ZM3 8H7M3 12H7M3 16H7M10 8H17M10 12H17M10 16H14"},
        {"grid", "M3 4Q3 3 4 3H9Q10 3 10 4V9Q10 10 9 10H4Q3 10 3 9ZM14 4Q14 3 15 3H20Q21 3 21 4V9Q21 10 20 10H15Q14 10 14 9ZM3 15Q3 14 4 14H9Q10 14 10 15V20Q10 21 9 21H4Q3 21 3 20ZM14 15Q14 14 15 14H20Q21 14 21 15V20Q21 21 20 21H15Q14 21 14 20Z"},
        {"calendar", "M5 5H19Q21 5 21 7V19Q21 21 19 21H5Q3 21 3 19V7Q3 5 5 5ZM7 3V7M17 3V7M3 10H21"},
        {"today", "M5 5H19Q21 5 21 7V19Q21 21 19 21H5Q3 21 3 19V7Q3 5 5 5ZM7 3V7M17 3V7M3 10H21M8.5 15.5L11 18L15.5 13.5"},
        {"tasks", "M8 4H6Q4 4 4 6V20Q4 22 6 22H18Q20 22 20 20V6Q20 4 18 4H16M9 2H15Q16 2 16 3V6H8V3Q8 2 9 2ZM8 12L10.5 14.5L16 9M8 18H16"},
        {"folder", "M3 19V5Q3 3.5 5 3.5H9L12 7H19Q21.5 7 21.5 9V19Q21.5 20.5 20 20.5H5Q3 20.5 3 19ZM3 10H21"},
        {"members", "M13 7.5a4 4 0 1 1 -8 0a4 4 0 1 1 8 0M2 20V18Q2 14.5 6 14.5H12Q16 14.5 16 18V20M16 4Q19.5 4.5 19.5 7.5T16 11M18 14.5Q22 15.5 22 19.5"},
        {"user", "M16 7.5a4 4 0 1 1 -8 0a4 4 0 1 1 8 0M4 21V19Q4 14.5 9 14.5H15Q20 14.5 20 19V21"},
        {"lock", "M7 10V7a5 5 0 0 1 10 0V10M6 10H18Q20 10 20 12V19Q20 21 18 21H6Q4 21 4 19V12Q4 10 6 10M12 14V17"},
        {"report", "M4 20V4Q4 2.5 6 2.5H14L20 8.5V20Q20 21.5 18 21.5H6Q4 21.5 4 20ZM14 3V9H20M8 17V14M12 17V11M16 17V15"},
        {"settings", "M10 2h4l.7 2.4 2.1 1.2 2.6-.5 2 3.4-1.7 2v3l1.7 2-2 3.4-2.6-.5-2.1 1.2L14 22h-4l-.7-2.4-2.1-1.2-2.6.5-2-3.4 1.7-2v-3l-1.7-2 2-3.4 2.6.5 2.1-1.2zM15.5 12a3.5 3.5 0 1 1-7 0a3.5 3.5 0 1 1 7 0"},
        {"panel", "M3 6Q3 4 5 4H19Q21 4 21 6V18Q21 20 19 20H5Q3 20 3 18ZM9 4V20"},
        {"search", "M18 10.5a7.5 7.5 0 1 1-15 0a7.5 7.5 0 1 1 15 0M16 16l5 5"},
        {"bell", "M5 10Q5 3 12 3Q19 3 19 10V13L21 17H3L5 13ZM10 20Q12 23 14 20M12 2V3"},
        {"plus", "M5 12H19M12 5V19"},
        {"close", "M6 6L18 18M6 18L18 6"},
        {"arrow", "M4 12H20M14 6L20 12L14 18"},
        {"chevron-right", "M9 5L16 12L9 19"},
        {"chevron-left", "M15 5L8 12L15 19"},
        {"chevron-down", "M5 9L12 16L19 9"},
        {"clock", "M21 12a9 9 0 1 1-18 0a9 9 0 1 1 18 0M12 7V12L15 14"},
        {"alert", "M21 12a9 9 0 1 1-18 0a9 9 0 1 1 18 0M12 7V13M12 17V16.8"},
        {"completed", "M21 11V12a9 9 0 1 1-6-8.48M8 11L12 15L21 5"},
        {"check", "M4 12L10 18L20 6"},
        {"flag", "M5 21V4C10 0 13 8 20 4V14C14 18 11 10 5 14"},
        {"edit", "M4 16L17 3Q18 2 19 3L21 5Q22 6 21 7L8 20L3 21ZM15 5L19 9"},
        {"trash", "M3 6H21M8 6L9 3H15L16 6M5 6L6 20Q6 21 8 21H16Q18 21 18 20L19 6M10 10V17M14 10V17"},
        {"copy", "M9 10Q9 9 10 9H20Q21 9 21 10V20Q21 21 20 21H10Q9 21 9 20ZM5 15H4Q3 15 3 14V4Q3 3 4 3H14Q15 3 15 4V5"},
        {"download", "M12 3V15M6 10L12 16L18 10M3 15V20Q3 21 4 21H20Q21 21 21 20V15"},
        {"refresh", "M3 10A9 9 0 0 1 19.5 7L21 9M21 4V9H16M21 14A9 9 0 0 1 4.5 17L3 15M3 20V15H8"},
        {"list", "M9 6H21M9 12H21M9 18H21M3 6H4M3 12H4M3 18H4"},
        {"board", "M4 4H20Q21 4 21 5V19Q21 20 20 20H4Q3 20 3 19V5Q3 4 4 4ZM9 4V20M15 4V20"},
        {"layers", "M2 8L12 3L22 8L12 13ZM2 12L12 17L22 12M2 16L12 21L22 16"},
        {"phone", "M7 2H17Q19 2 19 4V20Q19 22 17 22H7Q5 22 5 20V4Q5 2 7 2ZM11 18H13"},
        {"pen", "M3 21L6 8L13 5L19 11L16 18ZM3 21L10 14M13.4 12.4a1.8 1.8 0 1 1-3.6 0a1.8 1.8 0 1 1 3.6 0M12 4L15 1L23 9L20 12Z"},
        {"trend", "M2 18L9 11L13 15L22 5M15 5H22V12"},
        {"inbox", "M3 14L7 4H17L21 14V20H3ZM3 14H8L10 17H14L16 14H21"},
        {"data", "M4 6a8 3 0 1 1 16 0a8 3 0 1 1 -16 0M4 6V18a8 3 0 0 0 16 0V6M4 12a8 3 0 0 0 16 0"}
    };
    const QSize dims = requested.isValid() ? requested : QSize(48, 48);
    *size = dims;
    QImage image(dims, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const auto data = shapes.value(key.section('/', 0, 0));
    if (data.isEmpty()) return image;
    const auto color = QColor("#" + key.section('/', 1, 1)).name().toLatin1();
    QSvgRenderer renderer(QByteArray("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path fill='none' stroke='")
                          + color + "' stroke-width='1.85' stroke-linecap='round' stroke-linejoin='round' d='" + data + "'/></svg>");
    QPainter painter(&image);
    renderer.render(&painter);
    return image;
}
