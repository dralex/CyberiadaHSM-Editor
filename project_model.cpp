/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The project of a CYBERIADA.md: its entries by role and their findings (docs/ARCH.md)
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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextDocumentFragment>
#include <QUrl>
#include <QVector>
#include <QXmlStreamReader>

#include <cyberiada/cyberiadaml.h>

#include "cyberiada_constants.h"
#include "document_mode.h"
#include "markdown_tools.h"
#include "md4c.h"
#include "project_model.h"
#include "project_root.h"

static const char* const ROLE_NAMES[] = { "ontology", "architecture", "program", "data" };

static const char* const RULE_ROLE = "PROJ-1";
static const char* const RULE_MISSING = "PROJ-2";
static const char* const RULE_KIND = "PROJ-3";
static const char* const RULE_OUTSIDE = "PROJ-4";
static const char* const SEVERITY_ERROR = "error";
static const char* const SEVERITY_WARNING = "warning";

// the format of a data description without its version (docs/DATA.md)
static const char* const DATA_FORMAT_FAMILY = "Cyberiada-Data-";

// the dash or the colon between a link and its description
static const char* const DESCRIPTION_LEAD = R"(^\s*(?:[–—-]+|:)\s*)";

QString projectRoleName(ProjectRole role)
{
    return ROLE_NAMES[int(role)];
}

const QList<ProjectRole>& projectRoles()
{
    static const QList<ProjectRole> roles = QList<ProjectRole>()
        << ProjectRole::ontology << ProjectRole::architecture << ProjectRole::program << ProjectRole::data;
    return roles;
}

QString projectLink(ProjectRole role, const QString& text, const QString& file)
{
    // the # and the % of a file name are no part of an address
    return markdownLinkLine(text, QString(file).replace('%', "%25").replace('#', "%23"), projectRoleName(role));
}

bool ProjectEntry::operator==(const ProjectEntry& e) const
{
    return role == e.role && title == e.title && description == e.description && target == e.target &&
        file == e.file && fragment == e.fragment && line == e.line && column == e.column && missing == e.missing;
}

bool ProjectFinding::operator==(const ProjectFinding& f) const
{
    return rule == f.rule && severity == f.severity && line == f.line && column == f.column &&
        message == f.message && entry == f.entry;
}

namespace {

// a link with a title, as md4c reads it
struct TitledLink {
    QString text;
    QString description;
    QString target;
    QString title;
    int     line = 0;
    int     column = 0;
    bool    inList = false;
};

// the first heading and the titled links of a text
class LinkReader {
public:
    explicit LinkReader(const QString& text): source(text.toUtf8())
    {
        lineStarts << 0;
        for (int i = 0; i < source.size(); i++) {
            if (source.at(i) == '\n') lineStarts << i + 1;
        }
        // the dialect of the editor (markdown_md4c_reader.cpp)
        MD_PARSER parser = {0, MD_DIALECT_GITHUB | MD_FLAG_LATEXMATHSPANS, enterBlock, leaveBlock, enterSpan,
                            leaveSpan, onText, nullptr, nullptr};
        md_parse(source.constData(), MD_SIZE(source.size()), &parser, this);
        for (TitledLink& l : links) {
            l.text = l.text.simplified();
            l.description = l.description.simplified().remove(QRegularExpression(DESCRIPTION_LEAD));
        }
        heading = heading.simplified();
    }

    QString           heading;
    QList<TitledLink> links;

private:
    static QString attribute(const MD_ATTRIBUTE& a) { return QString::fromUtf8(a.text, int(a.size)); }

    static int enterBlock(MD_BLOCKTYPE type, void*, void* self)
    {
        LinkReader* r = static_cast<LinkReader*>(self);
        r->described = -1;
        if (type == MD_BLOCK_LI) r->listDepth++;
        if (type == MD_BLOCK_H && r->heading.isEmpty()) r->inHeading = true;
        return 0;
    }
    static int leaveBlock(MD_BLOCKTYPE type, void*, void* self)
    {
        LinkReader* r = static_cast<LinkReader*>(self);
        r->described = -1;
        if (type == MD_BLOCK_LI) r->listDepth--;
        if (type == MD_BLOCK_H) r->inHeading = false;
        return 0;
    }
    static int enterSpan(MD_SPANTYPE type, void* detail, void* self)
    {
        LinkReader* r = static_cast<LinkReader*>(self);
        if (type == MD_SPAN_IMG) r->imageDepth++;
        if (type == MD_SPAN_LATEXMATH || type == MD_SPAN_LATEXMATH_DISPLAY) r->append("$");
        if (type != MD_SPAN_A || r->imageDepth > 0) return 0;
        const MD_SPAN_A_DETAIL* d = static_cast<const MD_SPAN_A_DETAIL*>(detail);
        if (d->title.size == 0) return 0;
        TitledLink l;
        l.target = attribute(d->href);
        l.title = attribute(d->title);
        l.inList = r->listDepth > 0;
        r->links << l;
        r->linked = r->links.size() - 1;
        return 0;
    }
    static int leaveSpan(MD_SPANTYPE type, void*, void* self)
    {
        LinkReader* r = static_cast<LinkReader*>(self);
        if (type == MD_SPAN_IMG) r->imageDepth--;
        if (type == MD_SPAN_LATEXMATH || type == MD_SPAN_LATEXMATH_DISPLAY) r->append("$");
        if (type != MD_SPAN_A || r->linked < 0) return 0;
        TitledLink& l = r->links[r->linked];
        // a link without a text: its [ is the next one after the text before it
        if (l.line == 0) r->place(&l, r->source.indexOf('[', r->textEnd));
        if (l.inList) r->described = r->linked;
        r->linked = -1;
        return 0;
    }
    static int onText(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* self)
    {
        LinkReader* r = static_cast<LinkReader*>(self);
        const char* begin = r->source.constData();
        // a text of md4c's own (a line break) points elsewhere
        bool inSource = text >= begin && text <= begin + r->source.size();
        if (inSource && r->linked >= 0 && r->links.at(r->linked).line == 0) {
            r->place(&r->links[r->linked], r->source.lastIndexOf('[', int(text - begin)));
        }
        if (inSource) r->textEnd = int(text - begin) + int(size);
        switch (type) {
        case MD_TEXT_HTML:
            break;
        case MD_TEXT_BR:
        case MD_TEXT_SOFTBR:
            r->append(" ");
            break;
        case MD_TEXT_ENTITY:
            r->append(QTextDocumentFragment::fromHtml(QString::fromUtf8(text, int(size))).toPlainText());
            break;
        default:
            r->append(QString::fromUtf8(text, int(size)));
            break;
        }
        return 0;
    }

    void append(const QString& s)
    {
        if (inHeading) heading += s;
        if (linked >= 0) links[linked].text += s;
        else if (described >= 0) links[described].description += s;
    }

    void place(TitledLink* link, int offset)
    {
        offset = qMax(0, offset);
        int n = int(std::upper_bound(lineStarts.constBegin(), lineStarts.constEnd(), offset) - lineStarts.constBegin());
        int start = lineStarts.at(n - 1);
        link->line = n;
        link->column = QString::fromUtf8(source.constData() + start, offset - start).size() + 1;
    }

    QByteArray   source;
    QVector<int> lineStarts;
    int          textEnd = 0;
    int          listDepth = 0;
    int          imageDepth = 0;
    int          linked = -1;      // the titled link being read
    int          described = -1;   // the link the text after it describes
    bool         inHeading = false;
};

// the gFormat of a GraphML file, read up to its first graph; false for no GraphML
bool graphmlFormat(const QString& path, QString* format)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QXmlStreamReader xml(&file);
    if (!xml.readNextStartElement() || xml.name() != QLatin1String("graphml")) return false;
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("graph")) break;
        if (xml.name() == QLatin1String("data") && xml.attributes().value("key") == QLatin1String("gFormat")) {
            *format = xml.readElementText().trimmed();
            break;
        }
        xml.skipCurrentElement();
    }
    return !xml.hasError();
}

bool isDataDescription(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    return QJsonDocument::fromJson(file.readAll()).object().value("format").toString().startsWith(DATA_FORMAT_FAMILY);
}

} // namespace

// ---------------------------------------------------------------------------- the model

ProjectModel ProjectModel::read(const QString& folder)
{
    QFile file(QDir(folder).filePath(PROJECT_FILE));
    if (folder.isEmpty() || !file.open(QIODevice::ReadOnly)) return ProjectModel();
    return parse(QString::fromUtf8(file.readAll()), folder);
}

ProjectModel ProjectModel::parse(const QString& text, const QString& folder)
{
    ProjectModel p;
    p.m_folder = QDir::cleanPath(QDir(folder).absolutePath());
    LinkReader reader(text);
    p.m_title = reader.heading.isEmpty() ? QFileInfo(p.m_folder).fileName() : reader.heading;
    // without git the project is its own folder (EDIT-PROJ-1)
    QString top = workTreeRoot(p.m_folder);
    if (top.isEmpty()) top = p.m_folder;
    for (const TitledLink& l : reader.links) {
        int role = -1;
        for (ProjectRole r : projectRoles()) {
            if (l.title == projectRoleName(r)) role = int(r);
        }
        QUrl url(l.target, QUrl::TolerantMode);
        if (role < 0) {
            // a web address may have any title; a one-letter scheme is a Windows drive
            if (url.scheme().size() > 1 || url.path().isEmpty()) continue;
            p.report(RULE_ROLE, SEVERITY_WARNING, l.line, l.column,
                     tr("unknown role \"%1\": the roles are ontology, architecture, program and data").arg(l.title), -1);
            continue;
        }
        ProjectEntry e;
        e.role = ProjectRole(role);
        e.title = l.text;
        e.description = l.description;
        e.line = l.line;
        e.column = l.column;
        e.target = url.scheme().isEmpty() ? url.path(QUrl::FullyDecoded) : l.target;
        e.fragment = url.hasFragment() ? url.fragment(QUrl::FullyDecoded) : QString();
        p.check(&e, top);
        p.m_entries << e;
    }
    return p;
}

QString ProjectModel::linkItem(const QString& text, const QString& link, int entry, int* position) const
{
    // the marker of a list item with its spaces
    static const QRegularExpression item("^\\s*(?:[*+-]|\\d+[.)])\\s+");
    const QStringList lines = text.split('\n');
    const bool before = entry >= 0;
    if (!before) entry = m_entries.size() - 1;
    int line = entry < 0 ? -1 : m_entries.at(entry).line - 1;
    // the link may stand in a later line of its item
    while (line >= 0 && !item.match(lines.at(line)).hasMatch()) {
        if (lines.at(line).trimmed().isEmpty()) line = -1;
        else line--;
    }
    if (line < 0) {
        *position = text.size();
        const QString apart = text.isEmpty() || text.endsWith("\n\n") ? "" : text.endsWith('\n') ? "\n" : "\n\n";
        return apart + "* " + link + "\n";
    }
    const QString marker = item.match(lines.at(line)).captured();
    if (!before) {
        do line++; while (line < lines.size() && !lines.at(line).trimmed().isEmpty() && !item.match(lines.at(line)).hasMatch());
    }
    *position = 0;
    for (int i = 0; i < line; i++) *position += lines.at(i).size() + 1;
    // the last line of the text may have no end
    if (*position > text.size()) {
        *position = text.size();
        return "\n" + marker + link;
    }
    return marker + link + "\n";
}

void ProjectModel::check(ProjectEntry* entry, const QString& top)
{
    int index = m_entries.size();
    bool relative = !entry->target.isEmpty() && QUrl(entry->target, QUrl::TolerantMode).scheme().isEmpty() &&
        !QDir::isAbsolutePath(entry->target);
    QString path = relative ? QDir::cleanPath(QDir(m_folder).absoluteFilePath(entry->target)) : QString();
    if (path.isEmpty() || !isInsideDirectory(path, top)) {
        report(RULE_OUTSIDE, SEVERITY_ERROR, entry->line, entry->column,
               tr("not a file of the work tree: %1").arg(entry->target), index);
        return;
    }
    entry->file = path;
    if (!QFileInfo::exists(path)) {
        entry->missing = true;
        report(RULE_MISSING, SEVERITY_ERROR, entry->line, entry->column, tr("file not found: %1").arg(entry->target), index);
        return;
    }
    QString problem = kindProblem(entry->role, path, entry->target);
    if (!problem.isEmpty()) report(RULE_KIND, SEVERITY_ERROR, entry->line, entry->column, problem, index);
}

QString ProjectModel::kindProblem(ProjectRole role, const QString& file, const QString& target)
{
    if (QFileInfo(file).isDir()) return tr("%1 is a folder").arg(target);
    switch (role) {
    case ProjectRole::ontology:
        if (modeForFile(file) != MODE_MARKDOWN) return tr("%1 is not a Markdown file").arg(target);
        break;
    case ProjectRole::architecture:
    case ProjectRole::program: {
        QString format;
        if (!graphmlFormat(file, &format)) return tr("%1 is not a GraphML file").arg(target);
        bool architecture = format == CYBERIADA_ARCH_FORMAT;
        if (role == ProjectRole::architecture && !architecture) return tr("%1 is not an architecture").arg(target);
        if (role == ProjectRole::program && architecture) return tr("%1 is an architecture, not a program").arg(target);
        break;
    }
    case ProjectRole::data:
        if (!isDataDescription(file)) return tr("%1 is not a data description").arg(target);
        break;
    }
    return QString();
}

void ProjectModel::report(const char* rule, const char* severity, int line, int column, const QString& message, int entry)
{
    ProjectFinding f;
    f.rule = rule;
    f.severity = severity;
    f.line = line;
    f.column = column;
    f.message = message;
    f.entry = entry;
    m_findings << f;
}

QString ProjectModel::file() const
{
    return isValid() ? QDir(m_folder).filePath(PROJECT_FILE) : QString();
}

QList<ProjectEntry> ProjectModel::entries(ProjectRole role) const
{
    QList<ProjectEntry> found;
    for (const ProjectEntry& e : m_entries) {
        if (e.role == role) found << e;
    }
    return found;
}

QStringList ProjectModel::messages(int entry) const
{
    QStringList texts;
    for (const ProjectFinding& f : m_findings) {
        if (f.entry == entry) texts << f.message;
    }
    return texts;
}

bool ProjectModel::operator==(const ProjectModel& p) const
{
    return m_folder == p.m_folder && m_title == p.m_title && m_entries == p.m_entries && m_findings == p.m_findings;
}
