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


#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include "notice_bar.h"

NoticeBar::NoticeBar(QWidget* parent):
    QWidget(parent), m_label(new QLabel(this)), m_layout(new QHBoxLayout(this))
{
    // the colors of a tooltip: a notice in the light and the dark schemes alike
    setAutoFillBackground(true);
    QPalette p = palette();
    p.setColor(QPalette::Window, p.color(QPalette::ToolTipBase));
    p.setColor(QPalette::WindowText, p.color(QPalette::ToolTipText));
    setPalette(p);
    m_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_layout->addWidget(m_label, 1);
    hide();
}

QPushButton* NoticeBar::addButton(const QString& text)
{
    QPushButton* button = new QPushButton(text, this);
    button->setAutoDefault(false);
    m_layout->addWidget(button);
    return button;
}

QString NoticeBar::text() const
{
    return isHidden() ? QString() : m_label->text();
}
