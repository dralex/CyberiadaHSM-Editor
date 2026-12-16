/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The files of a new project (docs/PROJECT.md, New Project)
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

#include <cyberiada/cyberiadamlpp.h>

#include "arch_edit.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_model.h"
#include "element_library.h"
#include "git_process.h"
#include "markdown_tools.h"
#include "platform_catalog.h"
#include "project_maker.h"
#include "project_model.h"
#include "project_root.h"

// not in a folder name on any system, Windows being the strictest
static const char* const FORBIDDEN = "/\\:*?\"<>|";

static const char* const ARCHITECTURE_SUFFIX = "-arch.graphml";
static const char* const PROGRAM_SUFFIX = ".graphml";
static const char* const ONTOLOGY_FOLDER = "docs";
static const char* const ONTOLOGY_FILE = "ontology.md";
static const char* const DATA_FILE = "data.json";
static const char* const GITIGNORE_FILE = ".gitignore";
static const char* const DATA_TEXT =
    "{\n"
    "  \"format\": \"Cyberiada-Data-0.1\",\n"
    "  \"quantities\": {},\n"
    "  \"code\": {},\n"
    "  \"stores\": {\"local\": {\"driver\": \"csv\", \"path\": \"data\"}}\n"
    "}\n";

// the program of a new project: the initial state over the first state, in the Qt geometry
// (the centres, from the centre of the parent)
static const char* const STATE_NAME = "State";
static const double MACHINE_WIDTH = 420;
static const double MACHINE_HEIGHT = 300;
static const double STATE_WIDTH = 200;
static const double STATE_HEIGHT = 110;
static const double INITIAL_TOP = -80;
static const double STATE_TOP = 30;

// ---------------------------------------------------------------------------- what to make

QString NewProject::path() const
{
    return folder.trimmed().isEmpty() || name.isEmpty() ? QString()
        : QDir::cleanPath(QDir(QDir(folder.trimmed()).absolutePath()).filePath(name));
}

bool NewProject::gitByDefault(const QString& folder)
{
    return !GitProcess::program().isEmpty() && workTreeRoot(folder).isEmpty();
}

bool NewProject::leaveOut(const QString& part)
{
    const struct { const char* word; bool* made; } parts[] = {
        { "architecture", &architecture }, { "program", &program }, { "data", &data },
        { "ontology", &ontology }, { "git", &git }, { "gitignore", &gitignore }
    };
    for (const auto& p : parts) {
        if (part != p.word) continue;
        *p.made = false;
        return true;
    }
    return false;
}

static QString nameProblem(const QString& name)
{
    if (name.trimmed().isEmpty()) return ProjectMaker::tr("the name is empty");
    // Windows drops a dot or a space at the end
    if (name.endsWith('.') || name.startsWith(' ') || name.endsWith(' ')) {
        return ProjectMaker::tr("'%1' is not a folder name on every system").arg(name);
    }
    for (QChar c : name) {
        if (c.unicode() < ' ' || QString(FORBIDDEN).contains(c)) {
            return ProjectMaker::tr("the name holds one of %1 or a control character").arg(FORBIDDEN);
        }
    }
    return QString();
}

QString ProjectMaker::problem() const
{
    if (m_new.folder.trimmed().isEmpty()) return tr("the folder is empty");
    QString reason = nameProblem(m_new.name);
    if (!reason.isEmpty()) return reason;
    QFileInfo made(m_new.path());
    QString shown = QDir::toNativeSeparators(made.filePath());
    if (made.exists() && !made.isDir()) return tr("%1 is a file").arg(shown);
    if (made.exists() && !QDir(made.filePath()).entryList(QDir::AllEntries | QDir::Hidden | QDir::System |
                                                          QDir::NoDotAndDotDot).isEmpty()) {
        return tr("%1 exists and is not empty").arg(shown);
    }
    ProjectLibraryScope library{QString()};
    if (!ArchEditor::isBoard(m_new.board, &reason)) return reason;
    return QString();
}

// ---------------------------------------------------------------------------- making

QString ProjectMaker::overview() const
{
    return QDir(m_new.path()).filePath(PROJECT_FILE);
}

bool ProjectMaker::make(QString* error)
{
    *error = problem();
    if (!error->isEmpty()) return false;
    if (!makeFiles(error)) {
        removeMade();
        return false;
    }
    if (!m_new.git) return true;
    GitResult init = GitProcess::run(m_new.path(), QStringList() << "init" << "-q");
    if (!init.ok()) m_notice = tr("The project has no repository, git init failed:\n%1").arg(init.message());
    return true;
}

bool ProjectMaker::makeFiles(QString* error)
{
    const QDir folder(m_new.path());
    const QString title = m_new.title.simplified().isEmpty() ? m_new.name : m_new.title.simplified();
    if (!makeFolder(folder.path(), error)) return false;
    QString links;
    auto link = [&links](ProjectRole role, const QString& text, const QString& file) {
        // the # and the % of a file name are no part of an address
        QString target = QString(file).replace('%', "%25").replace('#', "%23");
        links += "* " + markdownLinkLine(text, target, projectRoleName(role)) + "\n";
    };
    if (m_new.ontology) {
        if (!makeFolder(folder.filePath(ONTOLOGY_FOLDER), error)) return false;
        QString file = QString(ONTOLOGY_FOLDER) + "/" + ONTOLOGY_FILE;
        if (!writeText(folder.filePath(file), "# " + title + "\n", error)) return false;
        link(ProjectRole::ontology, tr("Ontology"), file);
    }
    QString program = m_new.program ? m_new.name + PROGRAM_SUFFIX : QString();
    if (m_new.architecture) {
        QString file = m_new.name + ARCHITECTURE_SUFFIX;
        if (!writeArchitecture(folder.filePath(file), program, error)) return false;
        m_architecture = folder.filePath(file);
        link(ProjectRole::architecture, tr("Architecture"), file);
    }
    if (m_new.program) {
        if (!writeProgram(folder.filePath(program), error)) return false;
        link(ProjectRole::program, tr("Program"), program);
    }
    if (m_new.data) {
        if (!writeText(folder.filePath(DATA_FILE), DATA_TEXT, error)) return false;
        link(ProjectRole::data, tr("Data"), DATA_FILE);
    }
    if (m_new.gitignore) {
        // the build outputs of the platform
        const PlatformDescription* platform = PlatformCatalog::instance().platform(m_new.platform.trimmed());
        const QStringList ignore = platform ? platform->ignore : QStringList(PLATFORM_IGNORE_DEFAULT);
        QString text = ignore.isEmpty() ? QString() : ignore.join('\n') + "\n";
        if (!writeText(folder.filePath(GITIGNORE_FILE), text, error)) return false;
    }
    return writeText(overview(), "# " + title + "\n" + (links.isEmpty() ? QString() : "\n" + links), error);
}

bool ProjectMaker::makeFolder(const QString& folder, QString* error)
{
    // each missing folder apart, so a failure removes what was made and no more
    QStringList missing;
    for (QString path = QDir::cleanPath(folder); !QFileInfo::exists(path); path = QFileInfo(path).path()) {
        missing.prepend(path);
        if (QFileInfo(path).path() == path) break;
    }
    for (const QString& path : missing) {
        if (!QDir().mkdir(path)) {
            *error = tr("cannot make the folder %1").arg(QDir::toNativeSeparators(path));
            return false;
        }
        m_folders << path;
    }
    return true;
}

bool ProjectMaker::writeText(const QString& path, const QString& text, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
        return false;
    }
    m_files << path;
    QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size() || !file.flush()) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
        return false;
    }
    return true;
}

bool ProjectMaker::writeProgram(const QString& file, QString* error)
{
    m_files << file;
    try {
        Cyberiada::LocalDocument document;
        document.set_geometry(Cyberiada::geometryFormatQt);
        Cyberiada::StateMachine* machine = document.new_state_machine(
            m_new.name.toStdString(), Cyberiada::Rect(0, 0, MACHINE_WIDTH, MACHINE_HEIGHT));
        if (!m_new.platform.trimmed().isEmpty()) {
            const QString id = m_new.platform.trimmed();
            document.meta().set_string(METAINFORMATION_KEY_PLATFORM, id.toStdString());
            const PlatformDescription* platform = PlatformCatalog::instance().platform(id);
            if (platform && !platform->language.isEmpty()) {
                document.meta().set_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE, platform->language.toStdString());
            }
        }
        document.meta().set_geometry(Cyberiada::geometryDeclarationFull);
        document.update_metainfo_element();
        Cyberiada::Element* initial = document.new_initial(machine, Cyberiada::Point(0, INITIAL_TOP));
        Cyberiada::Element* state = document.new_state(machine, STATE_NAME, Cyberiada::Action(),
                                                       Cyberiada::Rect(0, STATE_TOP, STATE_WIDTH, STATE_HEIGHT));
        document.new_transition(machine, Cyberiada::transitionExternal, initial, state,
                                Cyberiada::Action(Cyberiada::actionTransition), Cyberiada::Polyline(),
                                Cyberiada::Point(0, 0), Cyberiada::Point(0, -STATE_HEIGHT / 2));
        document.save_as(file.toStdString(), Cyberiada::formatCyberiada10);
    } catch (const Cyberiada::Exception& e) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(file), QString(e.str().c_str()));
        return false;
    }
    return true;
}

bool ProjectMaker::writeArchitecture(const QString& file, const QString& program, QString* error)
{
    m_files << file;
    ProjectLibraryScope library{QString()};
    CyberiadaSMModel model(nullptr);
    const ArchMetrics metrics = ArchElementItem::metrics();
    QString board;
    QString title = m_new.title.simplified();
    if (!ArchEditor::newDocument(&model, metrics, title.isEmpty() ? m_new.name : title, m_new.platform.trimmed(),
                                 m_new.board, &board, error)) return false;
    if (!board.isEmpty() && !program.isEmpty() && !ArchEditor(&model, metrics).setRun(board, program, error)) return false;
    try {
        model.saveAsDocument(file, Cyberiada::formatCyberiada10);
    } catch (const Cyberiada::Exception& e) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(file), QString(e.str().c_str()));
        return false;
    }
    return true;
}

void ProjectMaker::removeMade()
{
    for (const QString& file : m_files) QFile::remove(file);
    // the inner folders first; a folder that got a file of another program stays
    for (int i = m_folders.size() - 1; i >= 0; i--) QDir().rmdir(m_folders.at(i));
    m_files.clear();
    m_folders.clear();
    m_architecture.clear();
}
