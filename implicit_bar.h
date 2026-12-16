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

#ifndef CYBERIADA_IMPLICIT_BAR
#define CYBERIADA_IMPLICIT_BAR

#include "implicit_architecture.h"
#include "notice_bar.h"

// What the view is and what of the program it does not show; Create Architecture... (EDIT-ARCH-16)
class ImplicitBar: public NoticeBar {
Q_OBJECT
public:
    explicit ImplicitBar(QWidget* parent = nullptr);

    void         setView(const QString& program, const QList<ImplicitArchitecture::Missing>& missing);
    QPushButton* createButton() const { return m_create; }

signals:
    void         createRequested();

private:
    QPushButton* m_create;
};

#endif
