/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The bar of the implicit view of a program (docs/ARCH.md, The implicit view)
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


#include <QLabel>
#include <QPushButton>
#include <QStringList>

#include "implicit_bar.h"

ImplicitBar::ImplicitBar(QWidget* parent): NoticeBar(parent)
{
    // a long list of the parts does not widen the window
    m_label->setWordWrap(true);
    m_create = addButton(tr("Create Architecture..."));
    connect(m_create, &QPushButton::clicked, this, &ImplicitBar::createRequested);
}

void ImplicitBar::setView(const QString& program, const QList<ImplicitArchitecture::Missing>& missing)
{
    QString text = tr("The architecture as %1 tells it, read-only").arg(program);
    QStringList parts, reasons;
    for (const ImplicitArchitecture::Missing& m : missing) {
        parts << m.part;
        reasons << m.part + ": " + m.reason;
    }
    if (!parts.isEmpty()) text += ". " + tr("Not shown: %1").arg(parts.join(", "));
    m_label->setText(text);
    m_label->setToolTip(reasons.join('\n'));
    show();
}
