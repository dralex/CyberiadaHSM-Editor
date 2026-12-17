/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The rendered page of a read-only Markdown tab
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

#include <QAbstractTextDocumentLayout>
#include <QEvent>
#include <QHash>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QToolTip>

#include "markdown_view.h"
#include "markdown_importer.h"
#include "markdown_objects.h"

MarkdownView::MarkdownView(QWidget* parent): QTextBrowser(parent)
{
    // the links are opened here: a heading inside, a file or a site outside
    setOpenLinks(false);
    connect(this, &QTextBrowser::anchorClicked, this, &MarkdownView::openLink);
    // black on white as the PDF, whatever the color scheme and the theme (EDIT-COLOR-7)
    QPalette p = palette();
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::Text, Qt::black);
    setPalette(p);
}

void MarkdownView::setMarkdownText(const QString& text, const QString& baseDir)
{
    m_text = text;
    m_baseDir = baseDir;
    setMarkdownColors(document(), palette().color(QPalette::Text), palette().color(QPalette::Base));
    importMarkdown(document(), text, baseDir);
    // the import inserts at the view's cursor and pushes it to the end: the page starts at the top
    setTextCursor(QTextCursor(document()));
}

QString MarkdownView::headingAnchor(const QString& heading)
{
    QString anchor;
    const QString text = heading.trimmed().toLower();
    for (const QChar& c : text) {
        if (c.isLetterOrNumber() || c == '-' || c == '_') anchor += c;
        else if (c.isSpace()) anchor += '-';
    }
    return anchor;
}

bool MarkdownView::scrollToHeading(const QString& anchor)
{
    // a repeated heading is anchor-1, anchor-2, ... as GitHub numbers them
    QHash<QString, int> seen;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        if (b.blockFormat().headingLevel() <= 0) continue;
        QString name = headingAnchor(b.text());
        int n = seen.value(name, 0);
        seen.insert(name, n + 1);
        if (n > 0) name += "-" + QString::number(n);
        if (name == anchor.toLower()) {
            setTextCursor(QTextCursor(b));
            verticalScrollBar()->setValue(int(document()->documentLayout()->blockBoundingRect(b).top()));
            return true;
        }
    }
    return false;
}

bool MarkdownView::scrollToSourceLine(int line)
{
    QTextBlock target;
    int targetLine = 0;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        int l = b.blockFormat().intProperty(MarkdownSourceLine);
        if (l > 0 && l <= line && l > targetLine) {
            target = b;
            targetLine = l;
        }
    }
    if (!target.isValid()) return false;
    QRectF rect = document()->documentLayout()->blockBoundingRect(target);
    int top = verticalScrollBar()->value();
    int height = viewport()->height();
    // a block in view stays where it is; another one comes a line below the top
    if (rect.top() < top || rect.bottom() > top + height) {
        verticalScrollBar()->setValue(int(rect.top() - fontMetrics().height()));
    }
    return true;
}

void MarkdownView::setQuantities(const QList<QuantitySymbol>& list, const QColor& color)
{
    m_quantities = list;
    setMarkdownQuantities(document(), QuantitySymbols::tex(list), color);
    viewport()->update();
}

int MarkdownView::quantityAt(const QPoint& pos) const
{
    if (m_quantities.isEmpty()) return -1;
    const QPointF at = pos + QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const int hit = document()->documentLayout()->hitTest(at, Qt::FuzzyHit);
    // the formula is after or before the nearest gap
    for (int position = qMax(0, hit - 1); position <= hit; position++) {
        for (const MathSymbol& s : markdownQuantities(document(), position)) {
            if (s.rect.contains(at)) return s.symbol;
        }
    }
    return -1;
}

bool MarkdownView::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        QHelpEvent* help = static_cast<QHelpEvent*>(event);
        const int quantity = quantityAt(help->pos());
        if (quantity >= 0) {
            QToolTip::showText(help->globalPos(), m_quantities.at(quantity).text, viewport());
            return true;
        }
    }
    return QTextBrowser::viewportEvent(event);
}

void MarkdownView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier)) {
        m_pressedQuantity = quantityAt(event->pos());
        if (m_pressedQuantity >= 0) {
            event->accept();
            return;
        }
    }
    QTextBrowser::mousePressEvent(event);
}

void MarkdownView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_pressedQuantity >= 0) return;
    // the pointer of a symbol goes first: the browser may set the one of a link after it
    updatePointer(event->pos(), event->modifiers() & Qt::ControlModifier);
    QTextBrowser::mouseMoveEvent(event);
}

void MarkdownView::updatePointer(const QPoint& pos, bool ctrl)
{
    const bool hand = ctrl && quantityAt(pos) >= 0;
    if (hand == m_hand) return;
    m_hand = hand;
    if (hand) m_pointer = viewport()->cursor();
    viewport()->setCursor(hand ? QCursor(Qt::PointingHandCursor) : m_pointer);
}

void MarkdownView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Control) updatePointer(viewport()->mapFromGlobal(QCursor::pos()), true);
    QTextBrowser::keyPressEvent(event);
}

void MarkdownView::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Control) updatePointer(viewport()->mapFromGlobal(QCursor::pos()), false);
    QTextBrowser::keyReleaseEvent(event);
}

void MarkdownView::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_pressedQuantity < 0) {
        QTextBrowser::mouseReleaseEvent(event);
        return;
    }
    const int quantity = m_pressedQuantity;
    m_pressedQuantity = -1;
    event->accept();
    if (event->button() == Qt::LeftButton && quantityAt(event->pos()) == quantity) emit quantityActivated(quantity);
}

void MarkdownView::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::PaletteChange) setMarkdownText(m_text, m_baseDir);
    QTextBrowser::changeEvent(event);
}

void MarkdownView::paintEvent(QPaintEvent* event)
{
    QTextBrowser::paintEvent(event);
    QPainter painter(viewport());
    painter.translate(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    drawMarkdownQuotes(&painter, document());
}

void MarkdownView::openLink(const QUrl& url)
{
    if (url.scheme().isEmpty() && url.path().isEmpty() && url.hasFragment()) {
        scrollToHeading(url.fragment(QUrl::FullyDecoded));
        return;
    }
    // the tab opens it as the source does: the editor's files in a tab (EDIT-MODE-14)
    emit linkActivated(url.toString());
}
