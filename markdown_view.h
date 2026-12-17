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

#ifndef CYBERIADA_MARKDOWN_VIEW
#define CYBERIADA_MARKDOWN_VIEW

#include <QCursor>
#include <QList>
#include <QTextBrowser>

#include "quantity_symbols.h"

// the Markdown with its formulas and images (EDIT-MODE-14, docs/MARKDOWN.md)
class MarkdownView: public QTextBrowser {
Q_OBJECT
public:
    explicit MarkdownView(QWidget* parent = nullptr);

    // the text rendered again, its image paths relative to baseDir (empty: none)
    void setMarkdownText(const QString& text, const QString& baseDir);
    QString baseDir() const { return m_baseDir; }

    // the GitHub anchor of a heading: lower case, the spaces as '-', no punctuation
    static QString headingAnchor(const QString& heading);
    // scroll to the heading of the anchor; false when there is none
    bool scrollToHeading(const QString& anchor);
    // the block of a source line from 1 brought into view, the last block beginning at or
    // before it; false without one (EDIT-MD-11)
    bool scrollToSourceLine(int line);
    // the quantities whose symbols are framed in the formulas, the page stays as it is (EDIT-DATA-2)
    void setQuantities(const QList<QuantitySymbol>& list, const QColor& color);
    // the number of the one whose frame is under a point of the viewport, -1 when none
    int  quantityAt(const QPoint& pos) const;

signals:
    // a link that is no #anchor: the tab opens it (EDIT-MODE-14)
    void linkActivated(const QString& target);
    // a framed symbol is Ctrl+clicked (EDIT-DATA-2)
    void quantityActivated(int quantity);

protected:
    bool viewportEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    // a palette of another theme renders the text again: the quote grey is mixed from it
    void changeEvent(QEvent* event) override;
    // the bars of the quotes over the drawn document
    void paintEvent(QPaintEvent* event) override;

private slots:
    void openLink(const QUrl& url);

private:
    QString m_text;
    QString m_baseDir;
    QList<QuantitySymbol> m_quantities;
    // the quantity a Ctrl+press started on, -1 without one
    int     m_pressedQuantity = -1;
    // a hand over a framed symbol while Ctrl is down, then the pointer it took the place of
    void    updatePointer(const QPoint& pos, bool ctrl);
    bool    m_hand = false;
    QCursor m_pointer;
};

#endif
