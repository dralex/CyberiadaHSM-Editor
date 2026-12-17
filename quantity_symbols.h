/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The quantities of a project as the symbols of its formulas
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

#ifndef QUANTITY_SYMBOLS_H
#define QUANTITY_SYMBOLS_H

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

class ProjectFiles;
class ProjectModel;
class QColor;
class QPainter;
class QRectF;

// a quantity a data description has: its symbol is framed in the formulas (EDIT-DATA-2)
struct QuantitySymbol {
    QString tex;
    QString id;
    // the description, absolute
    QString file;
    // the hover
    QString text;

    bool operator==(const QuantitySymbol& other) const
    {
        return tex == other.tex && id == other.id && file == other.file && text == other.text;
    }
};

class QuantitySymbols {
    Q_DECLARE_TR_FUNCTIONS(QuantitySymbols)
public:
    // the quantities of the project in the order of its descriptions; those of a description whose
    // text is no valid JSON stay as they were before
    static QList<QuantitySymbol> read(ProjectFiles files, const ProjectModel& project,
                                      const QList<QuantitySymbol>& before);
    static QStringList tex(const QList<QuantitySymbol>& list);
};

// the line inside the rectangle, on whole pixels, the same in the source and on the rendered page
void drawQuantityFrame(QPainter* painter, const QRectF& rect, const QColor& color);

#endif
