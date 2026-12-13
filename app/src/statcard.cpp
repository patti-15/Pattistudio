/*
 * Copyright (c) 2026 Patti'studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "statcard.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QJsonArray>
#include <QLinearGradient>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace StatCard {

// The card is laid out in design units: a 1080-line frame at scale 1.
static const double kWidth = 520;
static const double kPad = 22;
static const double kHeaderH = 84;
static const double kRowH = 76;
static const double kRowGap = 14;
static const double kIconSize = 60;
static const double kBadgeSize = 56;

static QString tr(const char *text)
{
    return QCoreApplication::translate("StatCard", text);
}

Card Card::defaults()
{
    Card s;
    s.title = QStringLiteral("AFTER");
    s.headerIcon = QStringLiteral("🏹");
    s.fontFamily = QStringLiteral("Bahnschrift");
    s.textColor = QColor("#ffffff");
    s.titleColor = QColor("#ffffff");
    s.titleBoxColor = QColor("#55585f");
    s.panelColor = QColor("#76797f");
    s.borderColor = QColor("#c9cbd0");
    s.iconBoxColor = QColor("#55585f");
    s.barTrackColor = QColor(30, 31, 35, 190);
    s.barFillColor = QColor("#f2b632");
    s.upColor = QColor("#3ddc5a");
    s.downColor = QColor("#ff4b4b");
    s.barEffect = QStringLiteral("liquid");
    s.position = QStringLiteral("center");
    s.rows = {{QStringLiteral("⚔️"), QStringLiteral("Arena"), 90, 2},
              {QStringLiteral("🛡️"), QStringLiteral("Survivability"), 88, 2},
              {QStringLiteral("👥"), QStringLiteral("Group Fights"), 88, 2},
              {QStringLiteral("🆚"), QStringLiteral("1v1s"), 88, 2},
              {QStringLiteral("💀"), QStringLiteral("PvE"), 92, 0}};
    return s;
}

static QString colorName(const QColor &color)
{
    return color.name(color.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb);
}

QJsonObject Card::toJson() const
{
    QJsonObject json;
    json["version"] = 1;
    json["title"] = title;
    json["headerIcon"] = headerIcon;
    json["fontFamily"] = fontFamily;
    json["textColor"] = colorName(textColor);
    json["titleColor"] = colorName(titleColor);
    json["titleBoxColor"] = colorName(titleBoxColor);
    json["panelColor"] = colorName(panelColor);
    json["borderColor"] = colorName(borderColor);
    json["iconBoxColor"] = colorName(iconBoxColor);
    json["barTrackColor"] = colorName(barTrackColor);
    json["barFillColor"] = colorName(barFillColor);
    json["upColor"] = colorName(upColor);
    json["downColor"] = colorName(downColor);
    json["barEffect"] = barEffect;
    json["bounce"] = bounce;
    json["ticks"] = ticks;
    json["showValue"] = showValue;
    json["panelFill"] = panelFill;
    json["radius"] = radius;
    json["fillSeconds"] = fillSeconds;
    json["staggerSeconds"] = staggerSeconds;
    json["durationSeconds"] = durationSeconds;
    json["scale"] = scale;
    json["position"] = position;
    QJsonArray rowsJson;
    for (const auto &row : rows) {
        QJsonObject r;
        r["icon"] = row.icon;
        r["label"] = row.label;
        r["value"] = row.value;
        r["verdict"] = row.verdict;
        r["from"] = row.from;
        if (row.color.isValid())
            r["color"] = colorName(row.color);
        rowsJson.append(r);
    }
    json["rows"] = rowsJson;
    return json;
}

Card Card::fromJson(const QJsonObject &json)
{
    Card s = defaults();
    auto color = [&json](const char *key, const QColor &fallback) {
        const QColor c(json.value(key).toString());
        return c.isValid() ? c : fallback;
    };
    s.title = json.value("title").toString(s.title);
    s.headerIcon = json.value("headerIcon").toString(s.headerIcon);
    s.fontFamily = json.value("fontFamily").toString(s.fontFamily);
    s.textColor = color("textColor", s.textColor);
    s.titleColor = color("titleColor", s.titleColor);
    s.titleBoxColor = color("titleBoxColor", s.titleBoxColor);
    s.panelColor = color("panelColor", s.panelColor);
    s.borderColor = color("borderColor", s.borderColor);
    s.iconBoxColor = color("iconBoxColor", s.iconBoxColor);
    s.barTrackColor = color("barTrackColor", s.barTrackColor);
    s.barFillColor = color("barFillColor", s.barFillColor);
    s.upColor = color("upColor", s.upColor);
    s.downColor = color("downColor", s.downColor);
    s.barEffect = json.value("barEffect").toString(s.barEffect);
    s.bounce = json.value("bounce").toBool(s.bounce);
    s.ticks = json.value("ticks").toBool(s.ticks);
    s.showValue = json.value("showValue").toBool(s.showValue);
    s.panelFill = json.value("panelFill").toBool(s.panelFill);
    s.radius = json.value("radius").toInt(s.radius);
    s.fillSeconds = json.value("fillSeconds").toDouble(s.fillSeconds);
    s.staggerSeconds = json.value("staggerSeconds").toDouble(s.staggerSeconds);
    s.durationSeconds = json.value("durationSeconds").toDouble(s.durationSeconds);
    s.scale = json.value("scale").toDouble(s.scale);
    s.position = json.value("position").toString(s.position);
    if (json.contains("rows")) {
        s.rows.clear();
        for (const auto &value : json.value("rows").toArray()) {
            const QJsonObject r = value.toObject();
            Row row;
            row.icon = r.value("icon").toString();
            row.label = r.value("label").toString();
            row.value = qBound(0, r.value("value").toInt(50), 100);
            row.verdict = r.value("verdict").toInt(0);
            row.from = qBound(0, r.value("from").toInt(0), 100);
            row.color = QColor(r.value("color").toString());
            s.rows << row;
        }
    }
    return s;
}

QStringList barEffects()
{
    return {"liquid", "glow", "solid", "gradient", "stripes", "shine"};
}

QString barEffectName(const QString &effect)
{
    if (effect == "gradient")
        return tr("Gradient");
    if (effect == "glow")
        return tr("Glow");
    if (effect == "stripes")
        return tr("Moving stripes");
    if (effect == "shine")
        return tr("Shine sweep");
    if (effect == "liquid")
        return tr("Liquid (water)");
    return tr("Solid");
}

double animationSeconds(const Card &settings)
{
    const int n = qMax(1, int(settings.rows.size()));
    // The last bar fills (and settles if it springs), then its badge pops in.
    const double settle = (settings.bounce || settings.barEffect == "liquid") ? 0.45 : 0.0;
    return (n - 1) * settings.staggerSeconds + settings.fillSeconds * (1.0 + settle) + 0.35;
}

bool isAnimatedAfterFill(const Card &settings)
{
    return settings.barEffect == "stripes" || settings.barEffect == "shine"
           || settings.barEffect == "liquid";
}

static double cardHeight(const Card &s)
{
    const int n = s.rows.size();
    return kPad + kHeaderH + kRowGap * 1.5 + n * kRowH + qMax(0, n - 1) * kRowGap + kPad;
}

static double unitScale(const Card &s, const QSize &frame)
{
    // Keep the card inside the frame however large it is set.
    const double k = frame.height() / 1080.0 * qBound(0.2, s.scale, 3.0);
    const double fit = qMin(frame.width() * 0.96 / kWidth, frame.height() * 0.96 / cardHeight(s));
    return qMin(k, fit);
}

QRectF panelRect(const Card &s, const QSize &frame)
{
    const double k = unitScale(s, frame);
    const double w = kWidth * k;
    const double h = cardHeight(s) * k;
    const double margin = frame.height() * 0.06;
    double x = (frame.width() - w) / 2.0;
    if (s.position == "left")
        x = margin;
    else if (s.position == "right")
        x = frame.width() - w - margin;
    return QRectF(x, (frame.height() - h) / 2.0, w, h);
}

static double easeOutCubic(double t)
{
    t = qBound(0.0, t, 1.0);
    return 1.0 - qPow(1.0 - t, 3.0);
}

static double easeOutBack(double t)
{
    t = qBound(0.0, t, 1.0);
    const double c1 = 1.70158;
    const double c3 = c1 + 1.0;
    return 1.0 + c3 * qPow(t - 1.0, 3.0) + c1 * qPow(t - 1.0, 2.0);
}

double fillProgress(const Card &s, double seconds)
{
    if (s.fillSeconds <= 0.0)
        return 1.0;
    const double t = seconds / s.fillSeconds;
    if (t <= 0.0)
        return 0.0;
    if (!s.bounce && s.barEffect != "liquid")
        return easeOutCubic(t);
    // An underdamped spring: past the value by about a tenth, then settles.
    const double zeta = 0.5;
    const double omega = 9.0;
    const double wd = omega * qSqrt(1.0 - zeta * zeta);
    const double decay = qExp(-zeta * omega * t);
    return 1.0 - decay * (qCos(wd * t) + zeta * omega / wd * qSin(wd * t));
}

static bool isImagePath(const QString &icon)
{
    return (icon.contains('/') || icon.contains('\\')) && QFileInfo::exists(icon);
}

static QImage loadIcon(const QString &path)
{
    // Rendering a card draws the same icons on every frame, from several
    // threads at once.
    static QHash<QString, QImage> cache;
    static QMutex mutex;
    QMutexLocker locker(&mutex);
    const QString key = path + QFileInfo(path).lastModified().toString(Qt::ISODate);
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    QImage image(path);
    if (cache.size() > 64)
        cache.clear();
    cache.insert(key, image);
    return image;
}

static void drawIcon(QPainter &p, const QString &icon, const QRectF &box, const QColor &textColor)
{
    if (icon.isEmpty())
        return;
    const QRectF inner = box.adjusted(box.width() * 0.12,
                                      box.height() * 0.12,
                                      -box.width() * 0.12,
                                      -box.height() * 0.12);
    if (isImagePath(icon)) {
        const QImage image = loadIcon(icon);
        if (!image.isNull()) {
            QSizeF size = image.size();
            size.scale(inner.size(), Qt::KeepAspectRatio);
            const QRectF target(inner.center().x() - size.width() / 2,
                                inner.center().y() - size.height() / 2,
                                size.width(),
                                size.height());
            p.drawImage(target, image);
        }
        return;
    }
    QFont font(QStringList{"Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji", "Segoe UI"});
    font.setPixelSize(qMax(4, int(inner.height() * 0.82)));
    p.setFont(font);
    p.setPen(textColor);
    p.drawText(box, Qt::AlignCenter, icon);
}

static QFont labelFont(const Card &s, double pixelSize, int weight = QFont::DemiBold)
{
    QFont font(QStringList{s.fontFamily, "Bahnschrift", "Segoe UI", "Arial"});
    font.setPixelSize(qMax(4, int(pixelSize)));
    font.setWeight(QFont::Weight(weight));
    return font;
}

// Text with a soft dark edge, readable on any background video.
static void drawShadowText(QPainter &p, const QRectF &rect, int flags, const QString &text,
                           const QColor &color, double k)
{
    p.setPen(QColor(0, 0, 0, 120));
    p.drawText(rect.translated(1.5 * k, 1.5 * k), flags, text);
    p.setPen(color);
    p.drawText(rect, flags, text);
}

static void drawChevron(QPainter &p, const QPointF &center, double w, double h, bool up)
{
    const double dir = up ? -1.0 : 1.0;
    QPainterPath path;
    path.moveTo(center.x() - w / 2, center.y() - dir * h / 2);
    path.lineTo(center.x(), center.y() + dir * h / 2);
    path.lineTo(center.x() + w / 2, center.y() - dir * h / 2);
    p.drawPath(path);
}

static void drawBadge(QPainter &p, const Card &s, int verdict, const QRectF &box, double k)
{
    if (verdict == NoVerdict)
        return;
    p.save();
    p.setBrush(Qt::NoBrush);
    if (verdict == 0) {
        // Neutral: a dark disc in a light ring.
        const double r = box.width() * 0.4;
        p.setPen(QPen(s.borderColor, 3.0 * k));
        p.setBrush(QColor(20, 20, 22));
        p.drawEllipse(box.center(), r, r);
        p.restore();
        return;
    }
    const bool up = verdict > 0;
    const int count = qMin(3, qAbs(verdict));
    const QColor color = up ? s.upColor : s.downColor;
    const double w = box.width() * 0.72;
    const double h = box.height() * 0.2;
    const double step = box.height() * 0.24;
    const double first = box.center().y() - (count - 1) * step / 2.0;
    for (int pass = 0; pass < 3; ++pass) {
        QPen pen;
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        if (pass == 0) {
            pen.setColor(QColor(color.red(), color.green(), color.blue(), 70));
            pen.setWidthF(13.0 * k); // glow
        } else if (pass == 1) {
            pen.setColor(QColor(10, 30, 14));
            pen.setWidthF(9.0 * k);
        } else {
            pen.setColor(color);
            pen.setWidthF(5.0 * k);
        }
        p.setPen(pen);
        for (int i = 0; i < count; ++i)
            drawChevron(p, QPointF(box.center().x(), first + i * step), w, h, up);
    }
    p.restore();
}

// Water in a sideways bar: the leading edge is a moving wave, a lighter wave
// sloshes behind it, and a few bubbles drift up.
static void drawLiquid(QPainter &p, const QRectF &inner, double fill, double velocity,
                       double seconds, int seed, const QColor &c, double k)
{
    const double edge = inner.left() + inner.width() * fill;
    const double h = inner.height();
    // Waves grow while the bar moves and calm down to a gentle ripple.
    const double amp = h * (0.07 + qMin(0.22, qAbs(velocity) * 0.12));
    const double phase = seconds * 7.0 + seed * 1.3;
    auto wave = [&](double offset, double phaseShift, double scale) {
        QPainterPath path;
        path.moveTo(inner.left() - 2 * k, inner.top() - 2 * k);
        const int steps = 16;
        for (int i = 0; i <= steps; ++i) {
            const double yr = double(i) / steps;
            const double x = edge + offset
                             + scale * amp
                                   * (qSin(2 * M_PI * yr * 1.1 + phase + phaseShift)
                                      + 0.45 * qSin(2 * M_PI * yr * 2.3 - 1.3 * (phase + phaseShift)));
            path.lineTo(qMax(inner.left(), x), inner.top() + yr * h);
        }
        path.lineTo(inner.left() - 2 * k, inner.bottom() + 2 * k);
        path.closeSubpath();
        return path;
    };
    // The lighter wave behind, a little ahead of the water.
    QColor back = c.lighter(135);
    back.setAlpha(110);
    p.setBrush(back);
    p.drawPath(wave(amp * 0.6, 1.9, 0.8));
    // The water: lighter at the top, deeper below.
    const QPainterPath front = wave(0.0, 0.0, 1.0);
    QLinearGradient body(inner.topLeft(), inner.bottomLeft());
    body.setColorAt(0, c.lighter(125));
    body.setColorAt(0.55, c);
    body.setColorAt(1, c.darker(150));
    p.setBrush(body);
    p.drawPath(front);
    // Bubbles rise inside the water.
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 110), 1.2 * k));
    for (int b = 0; b < 7; ++b) {
        const double r1 = std::fmod((seed * 7 + b) * 0.6180339, 1.0);
        const double r2 = std::fmod((seed * 13 + b) * 0.7548776, 1.0);
        const double x = inner.left() + (edge - inner.left() - amp * 2) * r1;
        if (x < inner.left() + 3 * k)
            continue;
        const double rise = std::fmod(seconds * (0.5 + r2) + r2, 1.0);
        const double y = inner.bottom() - rise * h;
        const double radius = h * (0.04 + 0.05 * r2);
        p.drawEllipse(QPointF(x + qSin(seconds * 5 + b) * 2 * k, y), radius, radius);
    }
    // A bright line on the surface.
    p.setPen(QPen(QColor(255, 255, 255, 120), 1.5 * k));
    QPainterPath surface;
    const int steps = 16;
    for (int i = 0; i <= steps; ++i) {
        const double yr = double(i) / steps;
        const double x = edge
                         + amp
                               * (qSin(2 * M_PI * yr * 1.1 + phase)
                                  + 0.45 * qSin(2 * M_PI * yr * 2.3 - 1.3 * phase));
        const QPointF point(qMax(inner.left(), x), inner.top() + yr * h);
        if (i == 0)
            surface.moveTo(point);
        else
            surface.lineTo(point);
    }
    p.drawPath(surface);
    p.setPen(Qt::NoPen);
}

static void drawBar(QPainter &p, const Card &s, const QRectF &bar, const QColor &c, double fill,
                    double velocity, bool moving, double seconds, int seed, double k)
{
    const double radius = 3.0 * k;
    p.setPen(QPen(s.borderColor, 1.5 * k));
    p.setBrush(s.barTrackColor);
    p.drawRoundedRect(bar, radius, radius);
    const QRectF inner = bar.adjusted(2 * k, 2 * k, -2 * k, -2 * k);
    if (fill > 0.002) {
        const QRectF filled(inner.left(), inner.top(), inner.width() * fill, inner.height());
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(inner, radius * 0.6, radius * 0.6);
        if (s.barEffect == "glow" || s.barEffect == "liquid") {
            // A soft halo around the filled part, outside the clip.
            for (int i = 4; i >= 1; --i) {
                QColor halo = c;
                halo.setAlpha((s.barEffect == "liquid" ? 10 : 18) * (5 - i));
                p.setPen(Qt::NoPen);
                p.setBrush(halo);
                p.drawRoundedRect(filled.adjusted(-i * 2 * k, -i * 2 * k, i * 2 * k, i * 2 * k),
                                  radius + i * 2 * k,
                                  radius + i * 2 * k);
            }
        }
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        if (s.barEffect == "liquid") {
            drawLiquid(p, inner, fill, velocity, seconds, seed, c, k);
            p.restore();
        } else {
            if (s.barEffect == "solid" || s.barEffect == "stripes" || s.barEffect == "shine") {
                p.setBrush(c);
            } else {
                QLinearGradient g(filled.topLeft(), filled.topRight());
                g.setColorAt(0, c.darker(170));
                g.setColorAt(1, s.barEffect == "glow" ? c.lighter(115) : c);
                p.setBrush(g);
            }
            p.drawRect(filled);
            // A glossy top half on every style.
            QLinearGradient gloss(filled.topLeft(), filled.bottomLeft());
            gloss.setColorAt(0, QColor(255, 255, 255, 60));
            gloss.setColorAt(0.5, QColor(255, 255, 255, 10));
            gloss.setColorAt(0.51, QColor(0, 0, 0, 0));
            gloss.setColorAt(1, QColor(0, 0, 0, 40));
            p.setBrush(gloss);
            p.drawRect(filled);
            if (s.barEffect == "stripes") {
                p.setClipRect(filled, Qt::IntersectClip);
                const double gap = 22.0 * k;
                const double offset = std::fmod(seconds * 40.0 * k, gap);
                QPainterPath stripes;
                for (double x = filled.left() - filled.height() - gap + offset; x < filled.right();
                     x += gap) {
                    QPolygonF band;
                    band << QPointF(x, filled.bottom()) << QPointF(x + gap / 2, filled.bottom())
                         << QPointF(x + gap / 2 + filled.height(), filled.top())
                         << QPointF(x + filled.height(), filled.top());
                    stripes.addPolygon(band);
                }
                p.setBrush(QColor(255, 255, 255, 45));
                p.drawPath(stripes);
            } else if (s.barEffect == "shine") {
                // A light band that sweeps across the bar every 2.2 seconds.
                p.setClipRect(filled, Qt::IntersectClip);
                const double cycle = std::fmod(seconds, 2.2) / 2.2;
                const double x = filled.left() - 60 * k + cycle * (filled.width() + 120 * k);
                QLinearGradient shine(QPointF(x - 40 * k, 0), QPointF(x + 40 * k, 0));
                shine.setColorAt(0, QColor(255, 255, 255, 0));
                shine.setColorAt(0.5, QColor(255, 255, 255, 120));
                shine.setColorAt(1, QColor(255, 255, 255, 0));
                p.setBrush(shine);
                p.drawRect(filled);
            }
            if (s.barEffect == "glow" && moving) {
                // The leading edge glows while the bar moves.
                QLinearGradient edge(QPointF(filled.right() - 14 * k, 0),
                                     QPointF(filled.right(), 0));
                edge.setColorAt(0, QColor(255, 255, 255, 0));
                edge.setColorAt(1, QColor(255, 255, 255, 170));
                p.setBrush(edge);
                p.drawRect(filled);
            }
            p.restore();
        }
    }
    if (s.ticks) {
        p.save();
        QColor tick = s.borderColor;
        tick.setAlpha(170);
        p.setPen(QPen(tick, 1.5 * k));
        for (int i = 1; i < 10; ++i) {
            const double x = inner.left() + inner.width() * i / 10.0;
            p.drawLine(QPointF(x, inner.top()), QPointF(x, inner.top() + inner.height() * 0.16));
        }
        p.restore();
    }
}

void paint(QPainter &p, const Card &s, const QSize &frame, double seconds)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF panel = panelRect(s, frame);
    const double k = unitScale(s, frame);
    auto unit = [&panel, k](double x, double y, double w, double h) {
        return QRectF(panel.left() + x * k, panel.top() + y * k, w * k, h * k);
    };

    // Panel
    const double radius = s.radius * k;
    if (s.panelFill) {
        p.setPen(Qt::NoPen);
        p.setBrush(s.panelColor);
        p.drawRoundedRect(panel, radius, radius);
    }
    p.setPen(QPen(s.borderColor, 3.0 * k));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(panel.adjusted(1.5 * k, 1.5 * k, -1.5 * k, -1.5 * k), radius, radius);

    // Header: optional icon box and the title box
    double titleX = kPad;
    if (!s.headerIcon.isEmpty()) {
        const QRectF box = unit(kPad, kPad, kHeaderH, kHeaderH);
        p.setPen(QPen(s.borderColor, 2.0 * k));
        p.setBrush(s.iconBoxColor);
        p.drawRoundedRect(box, 6 * k, 6 * k);
        drawIcon(p, s.headerIcon, box, s.textColor);
        titleX += kHeaderH + 14;
    }
    const QRectF titleBox = unit(titleX, kPad, kWidth - kPad - titleX, kHeaderH);
    p.setPen(QPen(s.borderColor, 2.0 * k));
    p.setBrush(s.titleBoxColor);
    p.drawRoundedRect(titleBox, 6 * k, 6 * k);
    QFont titleFont = labelFont(s, 52 * k, QFont::Bold);
    QFontMetricsF titleMetrics(titleFont);
    const double titleRoom = titleBox.width() - 24 * k;
    if (titleMetrics.horizontalAdvance(s.title) > titleRoom && titleRoom > 0)
        titleFont.setPixelSize(qMax(4, int(titleFont.pixelSize() * titleRoom
                                           / titleMetrics.horizontalAdvance(s.title))));
    p.setFont(titleFont);
    drawShadowText(p, titleBox, Qt::AlignCenter, s.title, s.titleColor, k);

    // Rows
    const double rowsTop = kPad + kHeaderH + kRowGap * 1.5;
    const double barX = kPad + kIconSize + 18;
    const double barW = kWidth - barX - kBadgeSize - 26 - kPad + 8;
    for (int i = 0; i < s.rows.size(); ++i) {
        const Row &row = s.rows.at(i);
        const double y = rowsTop + i * (kRowH + kRowGap);
        const double start = i * s.staggerSeconds;
        const double t = s.fillSeconds > 0 ? (seconds - start) / s.fillSeconds : 1.0;
        const double progress = fillProgress(s, seconds - start);
        const double change = (row.value - row.from) / 100.0;
        const double fill = qBound(0.0, row.from / 100.0 + change * progress, 1.0);
        // Bar widths per second, for waves that grow while the bar moves.
        const double velocity = (fillProgress(s, seconds - start + 0.02) - progress) / 0.02 * change;

        const QRectF iconBox = unit(kPad, y + (kRowH - kIconSize) / 2, kIconSize, kIconSize);
        p.setPen(QPen(s.borderColor, 2.0 * k));
        p.setBrush(s.iconBoxColor);
        p.drawRoundedRect(iconBox, 5 * k, 5 * k);
        drawIcon(p, row.icon, iconBox, s.textColor);

        const QRectF bar = unit(barX, y + 8, barW, kRowH - 16);
        const QColor color = row.color.isValid() ? row.color : s.barFillColor;
        drawBar(p, s, bar, color, fill, velocity, t < 1.0, seconds, i, k);
        p.setFont(labelFont(s, 30 * k));
        QRectF labelRect = bar;
        if (s.showValue) {
            labelRect.setRight(bar.right() - 62 * k);
            const QRectF valueRect(bar.right() - 62 * k, bar.top(), 54 * k, bar.height());
            const int shown = qBound(0, qRound(row.from + (row.value - row.from) * progress), 100);
            drawShadowText(p, valueRect, Qt::AlignRight | Qt::AlignVCenter,
                           QString::number(shown), s.textColor, k);
        }
        // Long names shrink to fit their bar.
        QFont font = labelFont(s, 30 * k);
        const double room = labelRect.width() - 16 * k;
        const double wide = QFontMetricsF(font).horizontalAdvance(row.label);
        if (wide > room && room > 0)
            font.setPixelSize(qMax(4, int(font.pixelSize() * room / wide)));
        p.setFont(font);
        drawShadowText(p, labelRect, Qt::AlignCenter, row.label, s.textColor, k);

        // The badge pops in when its bar is full.
        const double pop = easeOutBack((seconds - start - s.fillSeconds * 0.85) / 0.3);
        if (pop > 0.01) {
            const QRectF badge = unit(kWidth - kPad - kBadgeSize + 4,
                                      y + (kRowH - kBadgeSize) / 2,
                                      kBadgeSize,
                                      kBadgeSize);
            p.save();
            p.translate(badge.center());
            p.scale(pop, pop);
            p.translate(-badge.center());
            drawBadge(p, s, row.verdict, badge, k);
            p.restore();
        }
    }
    p.restore();
}

QImage renderFrame(const Card &settings, const QSize &frame, double seconds)
{
    QImage image(frame, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    paint(p, settings, frame, seconds);
    p.end();
    return image;
}

QImage renderMask(const Card &settings, const QSize &frame)
{
    QImage image(frame, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF panel = panelRect(settings, frame);
    const double k = unitScale(settings, frame);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawRoundedRect(panel, settings.radius * k, settings.radius * k);
    p.end();
    return image;
}

} // namespace StatCard
