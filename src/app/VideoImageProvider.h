#pragma once
// 把 Stateful 里的视频画面提供给 QML：image://logicsimvideo/<memKey>?<修订号>
#include <QQuickImageProvider>
#include "logic/memory/Stateful.h"

class VideoImageProvider : public QQuickImageProvider {
public:
    VideoImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize&) override {
        QString key = id;
        const int q = key.indexOf('?');
        if (q >= 0) key = key.left(q);
        QImage img = Stateful::videoImage(key);
        if (img.isNull()) { img = QImage(2, 2, QImage::Format_RGB32); img.fill(Qt::black); }
        if (size) *size = img.size();
        return img;
    }
};
