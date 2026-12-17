/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The formulas and the images of a rendered Markdown document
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

#ifndef CYBERIADA_MARKDOWN_OBJECTS
#define CYBERIADA_MARKDOWN_OBJECTS

#include <QColor>
#include <QString>
#include <QStringList>
#include <QTextCharFormat>
#include <QTextFormat>
#include <QVector>

#include "math_renderer.h"

class QPainter;
class QTextDocument;

// the objects the Markdown readers put into a document (docs/MARKDOWN.md)
enum MarkdownObjectType {
    MarkdownMathObject = QTextFormat::UserObject + 1,
    MarkdownImageObject
};

enum MarkdownObjectProperty {
    MarkdownTex = QTextFormat::UserProperty + 1,
    MarkdownDisplay,
    // the absolute path of the image file, empty when it is not found
    MarkdownImagePath,
    // the image as the text names it, and its alt text
    MarkdownImageSource,
    MarkdownImageAlt,
    // the nesting level of a quote, a property of its blocks
    MarkdownQuoteLevel,
    // the source line from 1 a rendered block begins at (EDIT-MD-11)
    MarkdownSourceLine
};

// a formula or an image in the format of the text around it
QTextCharFormat markdownMathFormat(const QTextCharFormat& base, const QString& tex, bool display);
QTextCharFormat markdownImageFormat(const QTextCharFormat& base, const QString& source,
                                    const QString& alt, const QString& baseDir);

// the absolute path of a file the text names (an image, a link target), relative to
// baseDir; empty for a URL that is not a file and for a relative path without a base directory
QString markdownImagePath(const QString& source, const QString& baseDir);

// the drawing of the objects on the layout of the document, set once per layout
void installMarkdownObjects(QTextDocument* doc);

// the colours of the view: the text (of a formula whose text sets none) and the
// background; a quote takes a grey between the two
void setMarkdownColors(QTextDocument* doc, const QColor& text, const QColor& background);
QColor markdownQuoteColor(const QTextDocument* doc);

// the symbols framed in the formulas and the color of the frames (EDIT-DATA-2); no symbols, no
// frames. A property of the document as the colours, so an export has none
void setMarkdownQuantities(QTextDocument* doc, const QStringList& symbols, const QColor& color);
// the framed symbols of the formula at the position, in the coordinates of the laid out document
QVector<MathSymbol> markdownQuantities(QTextDocument* doc, int position);

// the indent of a quote level: its bar, then the text (docs/MARKDOWN.md, Layout)
qreal markdownQuoteIndent(const QTextDocument* doc);
// the bars at the left of the quotes, the document drawn at the origin of the painter
void drawMarkdownQuotes(QPainter* painter, QTextDocument* doc);

#endif
