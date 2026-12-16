/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A notice above the page of the active tab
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

#ifndef CYBERIADA_NOTICE_BAR
#define CYBERIADA_NOTICE_BAR

#include <QWidget>

class QHBoxLayout;
class QLabel;
class QPushButton;

// A line of text and its buttons, hidden until it has something to say
class NoticeBar: public QWidget {
Q_OBJECT
public:
    explicit NoticeBar(QWidget* parent = nullptr);

    // empty while hidden
    QString      text() const;

protected:
    QPushButton* addButton(const QString& text = QString());

    QLabel*      m_label;

private:
    QHBoxLayout* m_layout;
};

#endif
