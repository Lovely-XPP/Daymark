#include "scenery.h"
#include <QFile>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <array>

namespace {
struct Landscape {
    QColor sky, horizon, sun, bird;
    // Lake, reflected light, distant mountains, water highlights and wooded banks.
    std::array<const char *,20> colors;
};
const Landscape mist{"#d9f4ec","#a7dedb","#ffb65e","#327774",{
    "#bbe6db","#82cfbf","#fff5cf","#bce6dc","#99d8cb","#7fcabd","#6fbfaf","#45aa9e","#7accba","#51b6a7",
    "#f5ffff","#fff5ce","#32998f","#3eae9a","#e9ffff","#26998b","#228c81","#268f83","#116c67","#168375"}};
const Landscape sand{"#ffebd5","#ffcb9b","#ff8953","#914637",{
    "#ffd8ac","#f8a57c","#fff2b6","#ffd39f","#f8b786","#efa477","#ec946b","#d97659","#ef9c69","#cd7056",
    "#fff5dc","#fff8ce","#b85b49","#c56352","#fff0c8","#a54941","#994641","#a45240","#64363b","#80413f"}};
const Landscape midnight{"#202e51","#485599","#fff5da","#d5dcff",{
    "#748ada","#344f9d","#bec5ff","#515f9b","#465690","#404c83","#394883","#2c3f7c","#374b87","#2e4079",
    "#a2bef2","#e5e4ff","#213775","#253876","#8496ce","#1e2d5e","#1d2d5c","#1e2f60","#111c3c","#18284e"}};
const Landscape forest{"#153e3c","#3e796f","#ffedbb","#aff4db",{
    "#5eab95","#247364","#ecf6ca","#498477","#417865","#3b6e60","#356c61","#2b6055","#326f5f","#26584f",
    "#91cfbd","#eaffd5","#184d45","#1d524b","#82c5ac","#143e3a","#123936","#133f3b","#092826","#0c312b"}};
}

QImage Scenery::requestImage(const QString &key, QSize *size, const QSize &requested)
{
    const auto name = key.section('/',0,0);
    const auto &palette = name == "sand" ? sand : name == "forest" ? forest : name == "midnight" ? midnight : mist;
    const bool dark = name == "forest" || name == "midnight";
    const bool tall = key.endsWith("/tall");
    const bool tile = key.endsWith("/tile");
    const int width = tall ? 440 : tile ? 480 : 1200;
    const int height = tall ? 580 : 156;
    const auto pixels = requested.isValid() ? requested : QSize(width,height);
    if (size) *size = pixels;
    QImage result(pixels,QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter p(&result);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(qreal(pixels.width())/width,qreal(pixels.height())/height);
    const QRectF area(0,0,width,height);
    QPainterPath outline;
    const int radius = tall ? 21 : tile ? 20 : 16;
    outline.addRoundedRect(area,radius,radius);
    p.setClipPath(outline);
    QLinearGradient sky(0,0,tall ? 40 : width,tall ? 490 : 90);
    sky.setColorAt(0,palette.sky);
    sky.setColorAt(tall ? .36 : .42,palette.sky);
    sky.setColorAt(1,palette.horizon);
    p.fillRect(area,sky);

    const QPointF sun = tall ? QPointF(267,295) : QPointF(tile ? 274 : 894,48);
    const int r = tall ? 38 : 23;
    p.setPen(Qt::NoPen);
    if (dark) {
        // Deterministic points keep the night sky stable when changing size.
        for (int i = 1; i <= (tall ? 98 : 52); ++i) {
            const int x = (i*137+41)%width, y = (i*i*31 + i*47)%(tall ? 360 : 84);
            if ((!tile && !tall && x < 460) || (tall && y<220 && x<348)) continue;
            p.setBrush(QColor(232,245,255,80+31*(i%6)));
            const double dot = (i%5+2)*.22;
            p.drawEllipse(QPointF(x,y),dot,dot);
        }
    }
    for (int i=3; i>0; --i) {
        auto glow = palette.sun;
        glow.setAlpha(dark ? 31/i : 58/i);
        p.setBrush(glow);
        p.drawEllipse(sun,r*(1+.39*i),r*(1+.39*i));
    }
    p.setBrush(palette.sun);
    p.drawEllipse(sun,qreal(r),qreal(r));
    if (!dark) {
        p.setPen(QPen(palette.bird,1.8,Qt::SolidLine,Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        const QPointF center = sun - QPointF(tall ? 138 : 115,tall ? 22 : 13);
        for (const auto &offset : {QPointF(0,0),QPointF(24,-10),QPointF(30,12)}) {
            const auto v = center + offset;
            QPainterPath bird(v-QPointF(10,3));
            bird.quadTo(v-QPointF(4,4),v+QPointF(0,2));
            bird.quadTo(v+QPointF(4,-6),v+QPointF(10,-5));
            p.drawPath(bird);
        }
    }
    QFile file(":/assets/valley.svg");
    if (!file.open(QFile::ReadOnly)) return {};
    QByteArray svg = file.readAll();
    for (size_t i=0; i<palette.colors.size(); ++i)
        svg.replace(mist.colors[i],palette.colors[i]);
    QSvgRenderer terrain(svg);
    const QRectF land = tall ? QRectF(-628,296,1200,284) : QRectF(tile ? -620 : 0,0,1200,156);
    terrain.render(&p,land);
    if (!tall && !tile) {
        QLinearGradient fade(385,0,690,0);
        fade.setColorAt(0,palette.sky);
        auto transparent = palette.sky;
        transparent.setAlpha(0);
        fade.setColorAt(1,transparent);
        p.fillRect(area,fade);
    }
    return result;
}
