#pragma once
#ifdef Q_OS_WIN

#include <QPlatformSurfaceEvent>
#include <QQuickWindow>
#include <qt_windows.h>
#include <commctrl.h>

// Windows can move a native caption without waiting for a Qt Quick gesture
// recognizer. Handle non-client clicks before Qt translates mouse messages.
class WindowCaption final : public QObject
{
public:
    explicit WindowCaption(QQuickWindow *window) : QObject(window)
    {
        window->installEventFilter(this);
        attach(window);
    }

private:
    bool eventFilter(QObject *target, QEvent *event) override
    {
        if (event->type() == QEvent::PlatformSurface) {
            auto *surface = static_cast<QPlatformSurfaceEvent *>(event);
            auto *window = static_cast<QQuickWindow *>(target);
            if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated)
                attach(window);
            else if (window->handle())
                RemoveWindowSubclass(reinterpret_cast<HWND>(window->winId()), dispatch, 1);
        }
        return false;
    }

    static void attach(QQuickWindow *window)
    {
        if (!SetWindowSubclass(reinterpret_cast<HWND>(window->winId()), dispatch, 1,
                               reinterpret_cast<DWORD_PTR>(window)))
            qWarning() << "Native caption unavailable, using Qt system move";
    }

    static LRESULT CALLBACK dispatch(HWND hwnd, UINT message, WPARAM button, LPARAM location,
                                     UINT_PTR id, DWORD_PTR data)
    {
        auto *window = reinterpret_cast<QQuickWindow *>(data);
        switch (message) {
        case WM_NCHITTEST: {
            POINT pt{short(LOWORD(location)),short(HIWORD(location))};
            if (!ScreenToClient(hwnd,&pt)) break;
            const auto pos = QPointF(pt.x,pt.y) / window->devicePixelRatio();
            if (pos.y() < 0 || pos.y() > 64 || !window->property("captionReady").toBool()) break;
            if (window->property("captionLeft").toRectF().contains(pos)
                || window->property("captionCenter").toRectF().contains(pos))
                return HTCAPTION;
            break;
        }
        case WM_NCRBUTTONDOWN:
            if (button == HTCAPTION) return 0;
            break;
        case WM_NCRBUTTONUP:
            if (button == HTCAPTION) {
                POINT pt{short(LOWORD(location)),short(HIWORD(location))};
                if (!ScreenToClient(hwnd,&pt)) break;
                const auto pos = QPointF(pt.x,pt.y) / window->devicePixelRatio();
                QMetaObject::invokeMethod(window,"openCaptionMenu",Qt::QueuedConnection,
                                          Q_ARG(QVariant,QVariant(pos.x())),Q_ARG(QVariant,QVariant(pos.y())));
                return 0;
            }
            break;
        case WM_NCLBUTTONDBLCLK:
            if (button == HTCAPTION) {
                if (window->visibility() == QWindow::Maximized) window->showNormal();
                else window->showMaximized();
                return 0;
            }
            break;
        case WM_ENTERSIZEMOVE:
        case WM_EXITSIZEMOVE:
            window->setProperty("systemMoving", message == WM_ENTERSIZEMOVE);
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd,dispatch,id);
            break;
        }
        return DefSubclassProc(hwnd,message,button,location);
    }
};
#endif
