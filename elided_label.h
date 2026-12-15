/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A label of one line cut to its room (the lines of the project and repository docks)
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

#ifndef CYBERIADA_ELIDED_LABEL
#define CYBERIADA_ELIDED_LABEL

#include <QLabel>

// a label of one line that never widens its dock: the text cut to its room
class ElidedLabel: public QLabel {
public:
    explicit ElidedLabel(const char* name, QWidget* parent): QLabel(parent)
    {
        setObjectName(name);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setMargin(fontMetrics().averageCharWidth() / 2);
    }

    void           setFullText(const QString& text) { m_text = text; elide(); }
    const QString& fullText() const { return m_text; }

protected:
    void           resizeEvent(QResizeEvent* event) override { QLabel::resizeEvent(event); elide(); }

private:
    void           elide()
    {
        int room = contentsRect().width() - 2 * margin();
        setText(fontMetrics().elidedText(m_text, Qt::ElideRight, qMax(0, room)));
    }

    QString        m_text;
};

#endif
