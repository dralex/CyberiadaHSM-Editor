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

#include <QColor>
#include <QPainter>

#include "quantity_symbols.h"
#include "data_edit.h"
#include "json_text.h"
#include "project_files.h"
#include "project_model.h"
#include "si_units.h"

namespace {

const char* const PLUS_MINUS = "\xc2\xb1";
const char* const FROM_ARROW = "\xe2\x86\x90";
const char* const TIMES = "\xc3\x97";
const qreal FRAME_RADIUS = 2;
const qreal FRAME_WIDTH = 1;

// the parts that say something
QString joined(QStringList parts, const char* separator)
{
    parts.removeAll(QString());
    return parts.join(separator);
}

QString unitOf(const QString& unit)
{
    return unit == UNIT_ONE ? QString() : unit;
}

} // namespace

QList<QuantitySymbol> QuantitySymbols::read(ProjectFiles files, const ProjectModel& project,
                                           const QList<QuantitySymbol>& before)
{
    files.readData(project);
    QList<QuantitySymbol> result;
    for (const ProjectDataFile& d : files.dataFiles()) {
        if (!checkJson(files.text(d.file)).ok) {
            for (const QuantitySymbol& s : before) {
                if (s.file == d.file) result << s;
            }
            continue;
        }
        for (const DataQuantity& q : d.model.quantities()) {
            if (q.tex.trimmed().isEmpty()) continue;
            QString value = q.text("value");
            const ProjectFiles::Value number = files.value(d.file, q);
            if (value.isEmpty() && number.known) value = DataEdit::numberText(number.number);
            // 4.883 ± 0.005 mV ← R2.R
            QStringList measure;
            measure << value;
            if (!value.isEmpty() && q.hasUncertainty) measure << QString::fromUtf8(PLUS_MINUS) << q.text("uncertainty");
            measure << unitOf(q.unit);
            if (!q.from.isEmpty() && !q.hasValue) measure << QString::fromUtf8(FROM_ARROW) << q.from;
            const QString values = joined(QStringList() << joined(measure, " ") << q.source, ", ");

            QStringList lines;
            lines << (q.title.isEmpty() ? q.id : q.id + ": " + q.title);
            // measured: 4.883 mV; observed, mV
            const QString given = joined(QStringList() << q.kind << values, value.isEmpty() ? ", " : ": ");
            if (!given.isEmpty()) lines << given;
            for (const DataCode& c : d.model.code()) {
                if (c.quantity != q.id) continue;
                const QString scale = c.has("scale") ? QString::fromUtf8(TIMES) + c.text("scale") : QString();
                const QString unit = unitOf(c.unit.isEmpty() ? q.unit : c.unit);
                lines << c.name + ": " + joined(QStringList() << c.role << c.type << unit << scale, ", ");
            }
            lines << tr("Ctrl+click to open %1").arg(d.label);
            result << QuantitySymbol{q.tex, q.id, d.file, lines.join('\n')};
        }
    }
    return result;
}

QStringList QuantitySymbols::tex(const QList<QuantitySymbol>& list)
{
    QStringList result;
    for (const QuantitySymbol& s : list) result << s.tex;
    return result;
}

void drawQuantityFrame(QPainter* painter, const QRectF& rect, const QColor& color)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(color, FRAME_WIDTH));
    painter->setBrush(Qt::NoBrush);
    const qreal inside = FRAME_WIDTH / 2;
    painter->drawRoundedRect(QRectF(rect.toAlignedRect()).adjusted(inside, inside, -inside, -inside), FRAME_RADIUS, FRAME_RADIUS);
    painter->restore();
}
