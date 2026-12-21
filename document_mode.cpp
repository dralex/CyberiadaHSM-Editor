/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The document modes: what a tab edits, how, and with which parts of the window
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

#include <QCoreApplication>
#include <QFileInfo>
#include <QStringList>

#include "document_mode.h"
#include "code_highlighter.h"

const char* const MODE_HSM = "hsm";
const char* const MODE_INSPECTION = "inspection";
const char* const MODE_FA = "fa";
const char* const MODE_ARCH = "arch";
const char* const MODE_DATA = "data";
const char* const MODE_RECORD = "record";
const char* const MODE_RECORDS = "records";
const char* const MODE_DIFF = "diff";
const char* const MODE_TEXT_DIFF = "text-diff";
const char* const MODE_TEXT = "text";
const char* const MODE_MARKDOWN = "markdown";
const char* const LANGUAGE_JSON = "json";

static const int DIAGRAM_DOCKS = modeDockTree | modeDockProperties;
// an automaton has no platform (EDIT-PROJ-16)
static const int PROGRAM_DOCKS = DIAGRAM_DOCKS | modeDockInterface;

static const ModeTraits modes[] = {
    // id               marker                                     readOnly stored faTools text docks
    { MODE_HSM,        "",                                           false, false, false, false, PROGRAM_DOCKS },
    { MODE_INSPECTION, QT_TRANSLATE_NOOP("DocumentMode", "inspection"), true, true, false, false, PROGRAM_DOCKS },
    { MODE_FA,         QT_TRANSLATE_NOOP("DocumentMode", "FA"),     false, false, true, false, DIAGRAM_DOCKS },
    // edited through the architecture verbs (docs/ARCH.md, Editing)
    { MODE_ARCH,       QT_TRANSLATE_NOOP("DocumentMode", "arch"),   false, true, false, false, PROGRAM_DOCKS },
    { MODE_DATA,       QT_TRANSLATE_NOOP("DocumentMode", "table"),  false, false, false, false, modeDockProperties },
    { MODE_RECORD,     QT_TRANSLATE_NOOP("DocumentMode", "record"), true, false, false, false, modeDockProperties },
    { MODE_RECORDS,    QT_TRANSLATE_NOOP("DocumentMode", "records"), true, false, false, false, modeDockProperties },
    { MODE_DIFF,       QT_TRANSLATE_NOOP("DocumentMode", "diff"),   true, true, false, false, modeDockChanges },
    { MODE_TEXT_DIFF,  QT_TRANSLATE_NOOP("DocumentMode", "text diff"), true, false, false, false, modeDockChanges },
    { MODE_TEXT,       QT_TRANSLATE_NOOP("DocumentMode", "text"),   false, false, false, true, 0 },
    { MODE_MARKDOWN,   "Markdown",                                   false, false, false, true, modeDockOutline },
};
// a language: the marker is its name
static const ModeTraits languageTraits = { "", "", false, false, false, true, 0 };

const ModeTraits& modeTraits(const QString& id)
{
    for (const ModeTraits& traits : modes) {
        if (id == traits.id) return traits;
    }
    if (CodeStyle::instance().findId(id)) return languageTraits;
    return modes[0];
}

bool isTextMode(const QString& id)
{
    return modeTraits(id).text;
}

bool isKnownMode(const QString& id)
{
    for (const ModeTraits& traits : modes) {
        if (id == traits.id) return true;
    }
    return CodeStyle::instance().findId(id) != nullptr;
}

QStringList textModes()
{
    return QStringList() << MODE_TEXT << MODE_MARKDOWN << CodeStyle::instance().ids();
}

QString modeName(const QString& id)
{
    if (id == MODE_HSM) return QCoreApplication::translate("DocumentMode", "HSM diagram");
    if (id == MODE_INSPECTION) return QCoreApplication::translate("DocumentMode", "HSM inspection");
    if (id == MODE_FA) return QCoreApplication::translate("DocumentMode", "FA diagram");
    if (id == MODE_ARCH) return QCoreApplication::translate("DocumentMode", "Architecture");
    if (id == MODE_DATA) return QCoreApplication::translate("DocumentMode", "Data description table");
    if (id == MODE_RECORD) return QCoreApplication::translate("DocumentMode", "Record");
    if (id == MODE_RECORDS) return QCoreApplication::translate("DocumentMode", "Records");
    if (id == MODE_DIFF) return QCoreApplication::translate("DocumentMode", "HSM diff");
    if (id == MODE_TEXT_DIFF) return QCoreApplication::translate("DocumentMode", "Text diff");
    if (id == MODE_TEXT) return QCoreApplication::translate("DocumentMode", "Plain text");
    if (id == MODE_MARKDOWN) return QStringLiteral("Markdown");
    const CodeLanguage* lang = CodeStyle::instance().findId(id);
    return lang ? lang->name : id;
}

QString modeForFile(const QString& path)
{
    QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "graphml") return MODE_HSM;
    if (suffix == "md" || suffix == "markdown") return MODE_MARKDOWN;
    const CodeLanguage* lang = CodeStyle::instance().forExtension("." + suffix);
    return lang ? lang->id : QString(MODE_TEXT);
}

bool isDocumentFile(const QString& path)
{
    QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "graphml" || suffix == "txt" || suffix == "csv" || suffix == "md" || suffix == "markdown") return true;
    return !suffix.isEmpty() && CodeStyle::instance().forExtension("." + suffix);
}

QString modeExtension(const QString& id)
{
    if (id == MODE_MARKDOWN) return ".md";
    const CodeLanguage* lang = CodeStyle::instance().findId(id);
    if (lang && !lang->extensions.isEmpty()) return lang->extensions.first();
    return isTextMode(id) ? ".txt" : ".graphml";
}

QString markdownFilePatterns()
{
    return "*.md *.markdown";
}

QString textFilePatterns()
{
    QStringList patterns;
    patterns << "*.txt" << "*.csv" << markdownFilePatterns();
    for (const QString& id : CodeStyle::instance().ids()) {
        for (const QString& e : CodeStyle::instance().findId(id)->extensions) patterns << "*" + e;
    }
    return patterns.join(' ');
}

bool modeHasTool(const QString& mode, ToolType tool)
{
    bool archTool = tool == ToolType::ArchWire || tool == ToolType::ArchJunction || tool == ToolType::ArchLevel ||
                    tool == ToolType::ArchElement;
    // its own tools and the informal comment (docs/ARCH.md, Editing)
    if (mode == MODE_ARCH) {
        return archTool || tool == ToolType::Select || tool == ToolType::Pan || tool == ToolType::Zoom ||
               tool == ToolType::NewComment;
    }
    if (archTool) return false;
    if (!modeTraits(mode).faTools) return true;
    switch (tool) {
    case ToolType::NewChoice:
    case ToolType::NewTerminate:
    case ToolType::NewShallowHistory:
    case ToolType::NewDeepHistory:
    case ToolType::NewSubmachineState:
    case ToolType::NewEntryPoint:
    case ToolType::NewExitPoint:
    case ToolType::NewSM:
        return false;
    default:
        return true;
    }
}

QString modeMarker(const QString& mode, bool readOnlyFlag, bool window, bool implicit, const QString& detail,
                   const QString& part)
{
    const ModeTraits& traits = modeTraits(mode);
    QStringList parts;
    if (&traits == &languageTraits) parts << modeName(mode);
    else if (*traits.marker) parts << QCoreApplication::translate("DocumentMode", traits.marker);
    if (!detail.isEmpty() && !parts.isEmpty()) parts.last() += " " + detail;
    // a read-only mode needs no flag in its marker
    if (implicit) {
        parts << QCoreApplication::translate("DocumentMode", "implicit");
        return " [" + parts.join(", ") + "]";
    }
    if (!part.isEmpty()) parts << part;
    if (readOnlyFlag && !traits.readOnly) {
        parts << (window ? QCoreApplication::translate("DocumentMode", "read-only")
                         : QCoreApplication::translate("DocumentMode", "ro"));
    }
    return parts.isEmpty() ? QString() : " [" + parts.join(", ") + "]";
}
