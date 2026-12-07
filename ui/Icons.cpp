#include "ui/Icons.h"

#include "ui/Theme.h"
#include "ui/YbzTokens.h"

#include <QApplication>
#include <QColor>
#include <QFile>
#include <QHash>
#include <QIconEngine>
#include <QLoggingCategory>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QXmlStreamReader>
#include <utility>

namespace yp::ui {
namespace {

Q_LOGGING_CATEGORY(lcIcons, "yp.ui.icons")

QString resourcePath(Glyph glyph) {
    const char* name = "play";
    switch (glyph) {
        case Glyph::Play: name = "play"; break;
        case Glyph::Pause: name = "pause"; break;
        case Glyph::Stop: name = "stop"; break;
        case Glyph::Previous: name = "previous"; break;
        case Glyph::Next: name = "next"; break;
        case Glyph::Volume: name = "volume"; break;
        case Glyph::Mute: name = "mute"; break;
        case Glyph::Fullscreen: name = "fullscreen"; break;
        case Glyph::Playlist: name = "playlist"; break;
        case Glyph::ExitFullscreen: name = "exit-fullscreen"; break;
        case Glyph::Settings: name = "settings"; break;
        case Glyph::Subtitles: name = "subtitles"; break;
        case Glyph::Add: name = "add"; break;
        case Glyph::Remove: name = "remove"; break;
        case Glyph::Close: name = "close"; break;
        case Glyph::Open: name = "open"; break;
        case Glyph::Trash: name = "trash"; break;
    }
    return QStringLiteral(":/yp/icons/%1.svg").arg(QLatin1String(name));
}

// Minimal parser for SVG path data: absolute and relative M L H V C Q Z (what ui/icons/ uses).
class PathData {
public:
    explicit PathData(QStringView d) : d_(d) {}

    void appendTo(QPainterPath& path) {
        QChar command;
        QPointF current;
        QPointF start;
        while (true) {
            skipSeparators();
            if (pos_ >= d_.size()) return;
            const QChar c = d_.at(pos_);
            if (c.isLetter()) {
                command = c;
                ++pos_;
            } else if (command.isNull()) {
                return;  // malformed: numbers before any command
            }
            const bool rel = command.isLower();
            const QPointF origin = rel ? current : QPointF();
            switch (command.toUpper().unicode()) {
                case 'M': {
                    current = origin + point();
                    start = current;
                    path.moveTo(current);
                    command = rel ? QLatin1Char('l') : QLatin1Char('L');  // further pairs are lines
                    break;
                }
                case 'L': current = origin + point(); path.lineTo(current); break;
                case 'H': current.setX((rel ? current.x() : 0.0) + number()); path.lineTo(current); break;
                case 'V': current.setY((rel ? current.y() : 0.0) + number()); path.lineTo(current); break;
                case 'C': {
                    const QPointF c1 = origin + point();
                    const QPointF c2 = origin + point();
                    current = origin + point();
                    path.cubicTo(c1, c2, current);
                    break;
                }
                case 'Q': {
                    const QPointF c1 = origin + point();
                    current = origin + point();
                    path.quadTo(c1, current);
                    break;
                }
                case 'Z':
                    path.closeSubpath();
                    current = start;
                    command = QChar();  // a number after Z is an error
                    break;
                default:
                    qCWarning(lcIcons) << "unsupported SVG path command" << command;
                    return;
            }
            if (failed_) return;
        }
    }

private:
    void skipSeparators() {
        while (pos_ < d_.size() && (d_.at(pos_).isSpace() || d_.at(pos_) == QLatin1Char(','))) ++pos_;
    }

    qreal number() {
        skipSeparators();
        const qsizetype begin = pos_;
        if (pos_ < d_.size() && (d_.at(pos_) == QLatin1Char('-') || d_.at(pos_) == QLatin1Char('+'))) ++pos_;
        bool dot = false;
        while (pos_ < d_.size()) {
            const QChar c = d_.at(pos_);
            if (c.isDigit()) {
                ++pos_;
            } else if (c == QLatin1Char('.') && !dot) {
                dot = true;
                ++pos_;
            } else {
                break;
            }
        }
        bool ok = false;
        const qreal value = d_.mid(begin, pos_ - begin).toDouble(&ok);
        if (!ok) failed_ = true;
        return value;
    }

    QPointF point() {
        const qreal x = number();
        const qreal y = number();
        return {x, y};
    }

    QStringView d_;
    qsizetype pos_ = 0;
    bool failed_ = false;
};

QList<QPointF> parsePoints(QStringView text) {
    QList<QPointF> points;
    QList<qreal> values;
    QString normalized = text.toString();
    normalized.replace(QLatin1Char(','), QLatin1Char(' '));
    for (const QString& part : normalized.split(QLatin1Char(' '), Qt::SkipEmptyParts)) values << part.toDouble();
    for (qsizetype i = 0; i + 1 < values.size(); i += 2) points << QPointF(values.at(i), values.at(i + 1));
    return points;
}

struct Shape {
    QPainterPath path;
    qreal stroke = ybz::kIconStroke;
};

Shape parseSvg(const QString& resource) {
    Shape shape;
    QFile file(resource);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcIcons) << "missing icon resource" << resource;
        return shape;
    }
    QXmlStreamReader xml(&file);
    const auto num = [&xml](const char* name) {
        return xml.attributes().value(QLatin1String(name)).toDouble();
    };
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement) continue;
        const QStringView tag = xml.name();
        if (tag == QLatin1String("svg")) {
            if (const qreal w = num("stroke-width"); w > 0.0) shape.stroke = w;
        } else if (tag == QLatin1String("path")) {
            PathData(xml.attributes().value(QLatin1String("d"))).appendTo(shape.path);
        } else if (tag == QLatin1String("line")) {
            shape.path.moveTo(num("x1"), num("y1"));
            shape.path.lineTo(num("x2"), num("y2"));
        } else if (tag == QLatin1String("rect")) {
            const qreal r = num("rx");
            shape.path.addRoundedRect(QRectF(num("x"), num("y"), num("width"), num("height")), r, r);
        } else if (tag == QLatin1String("circle")) {
            shape.path.addEllipse(QPointF(num("cx"), num("cy")), num("r"), num("r"));
        } else if (tag == QLatin1String("polyline") || tag == QLatin1String("polygon")) {
            const QList<QPointF> points = parsePoints(xml.attributes().value(QLatin1String("points")));
            if (points.isEmpty()) continue;
            shape.path.moveTo(points.first());
            for (qsizetype i = 1; i < points.size(); ++i) shape.path.lineTo(points.at(i));
            if (tag == QLatin1String("polygon")) shape.path.closeSubpath();
        }
    }
    if (xml.hasError()) qCWarning(lcIcons) << resource << xml.errorString();
    return shape;
}

const Shape& shapeFor(Glyph glyph) {
    static QHash<int, Shape> cache;  // parsed once per process; GUI thread only
    const int key = static_cast<int>(glyph);
    auto it = cache.find(key);
    if (it == cache.end()) it = cache.insert(key, parseSvg(resourcePath(glyph)));
    return it.value();
}

struct Tints {
    QColor normal;    // at rest
    QColor emphasis;  // hover (QIcon::Active), checked (QIcon::On)
    QColor selected;  // on a selection fill
    QColor disabled;
};

// Read on every paint, so an icon made before a theme change follows the new palette.
Tints currentTints(GlyphTone tone) {
    if (nativeContrastActive()) {  // Windows high contrast: the user's system colours
        const QPalette p = QApplication::palette();
        return {p.color(QPalette::Active, QPalette::ButtonText), p.color(QPalette::Active, QPalette::ButtonText),
                p.color(QPalette::Active, QPalette::HighlightedText), p.color(QPalette::Disabled, QPalette::ButtonText)};
    }
    const ybz::Palette& t = currentPalette();
    const auto c = [](std::uint32_t v) { return QColor::fromRgb(v); };
    switch (tone) {
        case GlyphTone::Label: return {c(t.text5), c(t.text1), c(t.selectionText), c(t.text6)};
        case GlyphTone::Active: return {c(t.text1), c(t.text1), c(t.selectionText), c(t.text6)};
        case GlyphTone::Control: break;
    }
    return {c(t.text4), c(t.text1), c(t.selectionText), c(t.text6)};
}

class GlyphEngine final : public QIconEngine {
public:
    GlyphEngine(Shape shape, GlyphTone tone) : shape_(std::move(shape)), tone_(tone) {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override {
        const qreal side = qMin(rect.width(), rect.height());
        if (side <= 0 || shape_.path.isEmpty()) return;
        const qreal scale = side / ybz::kIconGrid;
        // Optical sizing: the grid stroke would thin out below about 1 px at 14-18 px; keep the
        // drawn line at kIconMinStrokePx there, and at the true 1.5 grid weight from 18 px up.
        const qreal stroke = qMax(shape_.stroke, ybz::kIconMinStrokePx / scale);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0);
        painter->scale(scale, scale);
        const QPen pen(colorFor(mode, state), stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(shape_.path);
        painter->restore();
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
        if (size.isEmpty()) return {};
        QPixmap pm(size * scale);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(scale);
        QPainter painter(&pm);
        paint(&painter, QRect(QPoint(0, 0), size), mode, state);
        painter.end();
        return pm;
    }

    [[nodiscard]] QIconEngine* clone() const override { return new GlyphEngine(*this); }
    [[nodiscard]] QString key() const override { return QStringLiteral("yp-glyph"); }

private:
    [[nodiscard]] QColor colorFor(QIcon::Mode mode, QIcon::State state) const {
        const Tints tints = currentTints(tone_);
        switch (mode) {
            case QIcon::Disabled: return tints.disabled;
            case QIcon::Selected: return tints.selected;
            case QIcon::Active: return tints.emphasis;
            case QIcon::Normal: break;
        }
        return state == QIcon::On ? tints.emphasis : tints.normal;
    }

    Shape shape_;
    GlyphTone tone_;
};

}  // namespace

QIcon glyphIcon(Glyph glyph, GlyphTone tone) {
    return QIcon(new GlyphEngine(shapeFor(glyph), tone));
}

}  // namespace yp::ui
