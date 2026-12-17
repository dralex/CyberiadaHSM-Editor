/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The TeX formulas of Markdown drawn by JKQTMathText
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#include <QCoreApplication>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPaintEngine>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>

#include "math_renderer.h"
#include "tex_symbol.h"

#ifdef CYBERIADA_WITH_MATH
#include "jkqtmathtext/jkqtmathtext.h"

// the XITS fonts live in the static CyberiadaMathText library
static void initMathFonts()
{
    Q_INIT_RESOURCE(xits);
}
#endif

namespace {

// the number of boxes kept before the cache starts again
const int MATH_CACHE_LIMIT = 1000;
const QChar KEY_SEPARATOR(0x1f);
// a marked formula as large as the plain one, up to the rounding
const qreal MARKED_TOLERANCE = 0.01;

MathRenderer* theRenderer = nullptr;

// the fonts and the pictures go before the application does
void dropRenderer()
{
    delete theRenderer;
    theRenderer = nullptr;
}

#ifdef CYBERIADA_WITH_MATH
// what a drawing puts in each color: the marks of texMarked
class MarkEngine: public QPaintEngine {
public:
    MarkEngine(): QPaintEngine(QPaintEngine::AllFeatures) {}

    bool begin(QPaintDevice*) override { return true; }
    bool end() override { return true; }
    Type type() const override { return QPaintEngine::User; }
    void updateState(const QPaintEngineState&) override {}
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) override {}
    void drawTextItem(const QPointF& p, const QTextItem& item) override
    {
        const QFont font(item.font(), paintDevice());
        const QFontMetricsF metrics(font);
        const QString text = item.text();
        for (int i = 0; i < text.size(); i++) {
            if (text.at(i).isSpace()) continue;
            // by the outline: the metrics of a slanted upright font are too wide
            QPainterPath glyph;
            glyph.addText(p + QPointF(metrics.horizontalAdvance(text.left(i)), 0), font, text.mid(i, 1));
            add(state->pen().color(), glyph.boundingRect());
        }
    }
    void drawPath(const QPainterPath& path) override { add(drawingColor(), path.boundingRect()); }
    void drawPolygon(const QPointF* points, int count, PolygonDrawMode) override
    {
        QPolygonF polygon;
        for (int i = 0; i < count; i++) polygon << points[i];
        add(drawingColor(), polygon.boundingRect());
    }

    // in the order of the drawing
    QHash<QRgb, QVector<QRectF>> drawn;

private:
    QColor drawingColor() const
    {
        return state->pen().style() == Qt::NoPen ? state->brush().color() : state->pen().color();
    }
    void add(const QColor& color, const QRectF& rect) { drawn[color.rgb()] << state->transform().mapRect(rect); }
};

// as large as a picture, so the text is laid out the same
class MarkDevice: public QPaintDevice {
public:
    QPaintEngine* paintEngine() const override { return &engine; }

    mutable MarkEngine engine;

protected:
    int metric(PaintDeviceMetric m) const override
    {
        switch (m) {
        case PdmDpiX:          return like.logicalDpiX();
        case PdmDpiY:          return like.logicalDpiY();
        case PdmPhysicalDpiX:  return like.physicalDpiX();
        case PdmPhysicalDpiY:  return like.physicalDpiY();
        case PdmWidth:         return like.width();
        case PdmHeight:        return like.height();
        case PdmWidthMM:       return like.widthMM();
        case PdmHeightMM:      return like.heightMM();
        case PdmNumColors:     return like.colorCount();
        case PdmDepth:         return like.depth();
        case PdmDevicePixelRatio: return like.devicePixelRatio();
        case PdmDevicePixelRatioScaled: return int(like.devicePixelRatioF() * devicePixelRatioFScale());
        default:               return QPaintDevice::metric(m);
        }
    }

private:
    QPicture like;
};
#endif

} // namespace

MathRenderer& MathRenderer::instance()
{
    if (!theRenderer) {
        theRenderer = new MathRenderer();
        qAddPostRoutine(dropRenderer);
    }
    return *theRenderer;
}

MathRenderer::MathRenderer()
{
#ifdef CYBERIADA_WITH_MATH
    initMathFonts();
    engine = new JKQTMathText();
    engine->useXITS(false);
#endif
}

MathRenderer::~MathRenderer()
{
#ifdef CYBERIADA_WITH_MATH
    delete engine;
#endif
}

bool MathRenderer::parse(const QString& tex, bool display, const QFont& font, const QColor& color, QString* errors)
{
#ifdef CYBERIADA_WITH_MATH
    static const QRegularExpression colon("\\\\colon(?![A-Za-z])");
    QString source = tex.trimmed();
    source.replace(colon, ":");
    if (display) source.prepend("\\displaystyle ");
    engine->setFontColor(color);
    if (font.pointSizeF() > 0) engine->setFontSize(font.pointSizeF());
    else engine->setFontSizePixels(font.pixelSize());
    const bool ok = engine->parse(source, JKQTMathText::LatexParser, JKQTMathText::StartWithMathMode);
    const QStringList list = engine->getErrorList();
    if (ok && list.isEmpty()) return true;
    *errors = list.isEmpty() ? QCoreApplication::translate("MathRenderer", "The formula cannot be read") : list.join("\n");
#else
    Q_UNUSED(tex)
    Q_UNUSED(display)
    Q_UNUSED(font)
    Q_UNUSED(color)
    *errors = QCoreApplication::translate("MathRenderer", "The editor is built without the TeX formulas");
#endif
    return false;
}

const MathBox& MathRenderer::render(const QString& tex, bool display, const QFont& font, const QColor& color)
{
    QString key = QString::number(display) + KEY_SEPARATOR + font.key() + KEY_SEPARATOR +
                  color.name(QColor::HexArgb) + KEY_SEPARATOR + tex;
    QHash<QString, MathBox>::const_iterator found = cache.constFind(key);
    if (found != cache.constEnd()) return found.value();
    if (cache.size() >= MATH_CACHE_LIMIT) cache.clear();

    MathBox box;
    if (parse(tex, display, font, color, &box.errors)) {
#ifdef CYBERIADA_WITH_MATH
        QPainter painter(&box.picture);
        double strikeout = 0;
        engine->getSizeDetail(painter, box.width, box.ascent, box.descent, strikeout);
        engine->draw(painter, 0, 0);
        painter.end();
#endif
    } else {
        drawSource(tex, font, &box);
    }
    return cache.insert(key, box).value();
}

const QVector<MathSymbol>& MathRenderer::symbols(const QString& tex, bool display, const QFont& font,
                                                 const QStringList& symbols)
{
    const QString key = QString::number(display) + KEY_SEPARATOR + font.key() + KEY_SEPARATOR + tex + KEY_SEPARATOR +
                        symbols.join(KEY_SEPARATOR);
    QHash<QString, QVector<MathSymbol>>::const_iterator found = symbolCache.constFind(key);
    if (found != symbolCache.constEnd()) return found.value();
    if (symbolCache.size() >= MATH_CACHE_LIMIT) symbolCache.clear();

    QVector<MathSymbol> result;
    const QVector<TexSymbolPlace> places = texSymbolPlaces(tex, texSymbols(symbols));
    QVector<TexMark> marks;
    const QString marked = texMarked(tex, places, &marks);
    QString errors;
    if (!marks.isEmpty() && parse(marked, display, font, Qt::black, &errors)) {
#ifdef CYBERIADA_WITH_MATH
        MarkDevice device;
        QPainter painter(&device);
        double width = 0, ascent = 0, descent = 0, strikeout = 0;
        engine->getSizeDetail(painter, width, ascent, descent, strikeout);
        engine->draw(painter, 0, 0);
        painter.end();
        // a mark that moved the drawing tells no places
        const MathBox& plain = render(tex, display, font, Qt::black);
        const bool same = qAbs(width - plain.width) < MARKED_TOLERANCE && qAbs(ascent - plain.ascent) < MARKED_TOLERANCE &&
                          qAbs(descent - plain.descent) < MARKED_TOLERANCE;
        for (const TexSymbolPlace& p : places) {
            MathSymbol symbol;
            symbol.symbol = p.symbol;
            for (int i = 0; same && i < marks.size(); i++) {
                const TexMark& m = marks.at(i);
                const QVector<QRectF> drawn = device.engine.drawn.value(qRgb(0, 0, 0) | QRgb(i + 1));
                int glyph = 0;
                for (int at = m.begin; at < m.end; at++) {
                    if (m.letters && tex.at(at).isSpace()) continue;
                    const bool inside = at >= p.begin && at < p.end;
                    if (inside && m.letters && glyph < drawn.size()) symbol.rect |= drawn.at(glyph);
                    glyph++;
                }
                if (m.letters || m.begin < p.begin || m.begin >= p.end) continue;
                for (const QRectF& rect : drawn) symbol.rect |= rect;
            }
            if (!symbol.rect.isEmpty()) result << symbol;
        }
#endif
    }
    return symbolCache.insert(key, result).value();
}

void MathRenderer::drawSource(const QString& tex, const QFont& font, MathBox* box)
{
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (font.pointSizeF() > 0) mono.setPointSizeF(font.pointSizeF());
    else mono.setPixelSize(font.pixelSize());
    QString text = tex.simplified();
    QFontMetricsF metrics(mono);
    box->width = metrics.horizontalAdvance(text);
    box->ascent = metrics.ascent();
    box->descent = metrics.descent();
    box->picture = QPicture();
    QPainter painter(&box->picture);
    painter.setFont(mono);
    painter.setPen(Qt::red);
    painter.drawText(QPointF(0, 0), text);
}
