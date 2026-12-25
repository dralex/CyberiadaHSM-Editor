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

#include "diagram_guard.h"

static QString nameOf(const Cyberiada::Element* element)
{
    return QString::fromStdString(element->has_name() ? element->get_name() : element->get_id());
}

QString DiagramGuard::unsupported(const Cyberiada::Document& document)
{
    const Cyberiada::ConstElementList states = document.find_elements_by_types({Cyberiada::elementSimpleState,
                                                                                Cyberiada::elementCompositeState});
    for (const Cyberiada::Element* element : states) {
        const Cyberiada::State* state = static_cast<const Cyberiada::State*>(element);
        if (state->has_regions()) return tr("several regions of the state '%1'").arg(nameOf(state));
        for (const Cyberiada::Action& action : state->get_actions()) {
            if (action.get_type() == Cyberiada::actionDo) {
                return tr("the do activity of the state '%1'").arg(nameOf(state));
            }
        }
    }
    return QString();
}

QString DiagramGuard::unsupported(const std::string& buffer)
{
    Cyberiada::LocalDocument document;
    Cyberiada::DocumentFormat format = Cyberiada::formatDetect;
    Cyberiada::String name;
    try {
        document.decode(buffer, format, name, Cyberiada::geometryFormatQt,
                        false, false, false, false, false, false, true);
    } catch (const Cyberiada::Exception&) {
        return QString();
    }
    return unsupported(document);
}

void DiagramGuard::check(const Cyberiada::Document& document)
{
    const QString found = unsupported(document);
    if (found.isEmpty()) return;
    throw Cyberiada::Exception(found.toStdString(), tr("The editor does not support").toStdString());
}
