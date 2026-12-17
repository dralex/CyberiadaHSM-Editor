/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The data description a text holds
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

#include <QTextDocument>
#include <QTimer>

#include "data_description.h"
#include "code_editor.h"
#include "cyberiada_constants.h"
#include "text_document.h"

DataDescription::DataDescription(TextDocument* text): QObject(text), m_text(text)
{
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(JSON_CHECK_DELAY_MS);
    connect(m_timer, &QTimer::timeout, this, &DataDescription::refresh);
    connect(m_text->editor()->document(), &QTextDocument::contentsChanged, m_timer, QOverload<>::of(&QTimer::start));
    connect(m_text, &EditorDocument::readOnlyChanged, this, &DataDescription::changed);
    refresh();
}

bool DataDescription::isEditable() const
{
    return m_valid && m_text->isEditable();
}

void DataDescription::refresh()
{
    m_timer->stop();
    const int revision = m_text->editor()->document()->revision();
    if (revision == m_revision) return;
    m_revision = revision;
    const QString text = m_text->text();
    m_error = checkJson(text);
    m_valid = m_error.ok && readJson(text).kind == JsonNode::object;
    if (m_error.ok && !m_valid) {
        m_error.line = m_error.column = 1;
        m_error.message = tr("not a JSON object");
    }
    if (m_valid) m_model = DataModel::parse(text);
    emit changed();
}

bool DataDescription::edit(const Change& change, const QString& label, QString* error)
{
    refresh();
    if (!isEditable()) {
        *error = m_valid ? tr("the tab is read-only") : tr("the text is not valid JSON");
        return false;
    }
    DataEdit edit(m_text->text());
    if (!change(edit)) {
        *error = edit.error();
        return false;
    }
    const bool ok = m_text->replaceRanges(edit.replacements(), label);
    refresh();
    return ok;
}

bool DataDescription::canEdit(const Change& change, QString* error) const
{
    DataEdit edit(m_text->text());
    if (change(edit)) return true;
    *error = edit.error();
    return false;
}
