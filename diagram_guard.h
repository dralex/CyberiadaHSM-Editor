/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What a valid diagram may hold and the editor cannot edit yet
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

#ifndef DIAGRAM_GUARD_HEADER
#define DIAGRAM_GUARD_HEADER

#include <QCoreApplication>
#include <QString>
#include <cyberiada/cyberiadamlpp.h>

// A diagram the editor would damage is not opened (EDIT-IO-10)
class DiagramGuard {
    Q_DECLARE_TR_FUNCTIONS(DiagramGuard)
public:
    // the first thing the editor cannot edit, empty for none
    static QString unsupported(const Cyberiada::Document& document);
    // the same of its bytes, empty for bytes that are no diagram
    static QString unsupported(const std::string& buffer);
    // throws Cyberiada::Exception naming it
    static void    check(const Cyberiada::Document& document);
};

#endif
