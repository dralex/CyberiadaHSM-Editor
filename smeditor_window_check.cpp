/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The window: Check and Check Project (docs/ARCH.md, Checks)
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


#include <algorithm>

#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

#include "smeditor_window.h"
#include "cyberiada_constants.h"
#include "execution_context.h"
#include "markdown_tools.h"
#include "plugin_dock.h"
#include "project_checks.h"
#include "project_view.h"
#include "text_document.h"

static QString absoluteFile(const EditorDocument* doc)
{
    return doc->hasFile() ? QDir::cleanPath(QFileInfo(doc->filePath()).absoluteFilePath()) : QString();
}

bool CyberiadaSMEditorWindow::canCheck() const
{
    if (!current) return false;
    const Cyberiada::LocalDocument* document = current->model()->rootDocument();
    if (!document) return false;
    if (current->mode() == MODE_FA || document->is_architecture()) return true;
    return current->mode() == MODE_HSM && ExecutionContext::described(document);
}

ProjectFiles CyberiadaSMEditorWindow::projectFiles() const
{
    // a file open in a tab is read as edited there
    return ProjectFiles([this](const QString& file) {
        const CyberiadaSMEditorDocument* doc = findDocument(file, false);
        return doc ? doc->model()->rootDocument() : nullptr;
    }, [this](const QString& file) {
        const TextDocument* tab = findTextTab(file);
        return tab ? tab->text() : QString();
    });
}

void CyberiadaSMEditorWindow::showFindings(const QList<PluginDiagnostic>& findings, EditorDocument* doc,
                                           const QString& folder)
{
    pluginDockWidget->showDiagnostics(findings, doc, folder);
    pluginDockWidget->show();
    pluginDockWidget->raise();
}

static PluginDiagnostic diagnostic(const CheckFinding& f)
{
    PluginDiagnostic d;
    d.severity = f.severity;
    d.rule = f.rule;
    d.element = f.element;
    d.line = f.line;
    d.column = f.column;
    d.message = f.message;
    d.file = f.file;
    d.subject = f.subject;
    return d;
}

QList<PluginDiagnostic> CyberiadaSMEditorWindow::checkDiagram()
{
    QList<PluginDiagnostic> diagnostics;
    if (!canCheck()) return diagnostics;
    const Cyberiada::LocalDocument* document = current->model()->rootDocument();
    // an implicit view is checked as if it were beside its program
    const QString base = current->baseFile();
    const QString file = base.isEmpty() ? base : QDir::cleanPath(QFileInfo(base).absoluteFilePath());
    ProjectChecks checks(projectFiles());
    const QList<CheckFinding> findings = document->is_architecture() ? checks.checkArchitecture(document, file)
                                                                     : checks.checkProgram(document, file, project());
    QStringList marked;
    for (const CheckFinding& f : findings) {
        PluginDiagnostic d = diagnostic(f);
        // a definition or a description it uses keeps its file
        if (f.file == file) {
            d.file.clear();
            d.linked = !d.element.isEmpty() && current->model()->idToElement(d.element);
            if (f.serious()) marked << f.element;
        }
        diagnostics << d;
    }
    current->scene()->setCheckMarks(marked);
    showFindings(diagnostics, current, file.isEmpty() ? QString() : QFileInfo(file).absolutePath());
    return diagnostics;
}

QList<PluginDiagnostic> CyberiadaSMEditorWindow::checkProject()
{
    QList<PluginDiagnostic> diagnostics;
    if (!project().isValid()) return diagnostics;
    // the overview as edited in its tab too
    const QString overview = project().file();
    const TextDocument* text = findTextTab(overview);
    const ProjectModel model = text ? ProjectModel::parse(text->text(), project().folder()) : project();
    ProjectChecks checks(projectFiles());
    QHash<QString, QStringList> serious, marked;
    for (const CheckFinding& f : checks.checkProject(model)) {
        diagnostics << diagnostic(f);
        if (!f.serious()) continue;
        serious[f.file] << f.message;
        if (!f.element.isEmpty()) marked[f.file] << f.element;
    }
    for (EditorDocument* doc : documents) {
        CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(doc);
        if (diagram && diagram == findDocument(doc->filePath(), false)) {
            diagram->scene()->setCheckMarks(marked.value(absoluteFile(doc)));
        }
    }
    m_projectView->setFindings(serious);
    showFindings(diagnostics, nullptr, project().folder());
    return diagnostics;
}

void CyberiadaSMEditorWindow::findingsEdited(EditorDocument* doc)
{
    if (CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(doc)) {
        diagram->scene()->setCheckMarks(QStringList());
    }
    pluginDockWidget->fileEdited(absoluteFile(doc));
    scheduleSyncMarks();
}

static bool isProjectFile(const TextDocument* text)
{
    return text->hasFile() && QFileInfo(text->filePath()).fileName() == PROJECT_FILE;
}

QList<PluginDiagnostic> CyberiadaSMEditorWindow::checkMarkdown(TextDocument* text)
{
    QList<PluginDiagnostic> diagnostics;
    if (!text || text->mode() != MODE_MARKDOWN) return diagnostics;
    // a Markdown file open in a tab is checked by its text there, unsaved headings too
    auto openText = [this](const QString& path) {
        TextDocument* tab = findTextTab(path);
        return tab ? tab->text() : QString();
    };
    // the entries of a CYBERIADA.md by the rules of the project (EDIT-PROJ-12)
    QSet<QPair<int, int>> entries;
    if (isProjectFile(text)) {
        const ProjectModel project = ProjectModel::parse(text->text(), text->baseDir());
        for (const ProjectFinding& f : project.findings()) {
            PluginDiagnostic d;
            d.severity = f.severity;
            d.rule = f.rule;
            d.line = f.line;
            d.column = f.column;
            d.message = f.message;
            diagnostics << d;
            entries.insert(qMakePair(f.line, f.column));
        }
    }
    for (const MarkdownFinding& f : markdownCheck(text->text(), text->baseDir(), openText)) {
        // told by its entry already
        if (entries.contains(qMakePair(f.line, f.column))) continue;
        PluginDiagnostic d;
        d.severity = "warning";
        d.line = f.line;
        d.column = f.column;
        d.message = f.message;
        diagnostics << d;
    }
    std::stable_sort(diagnostics.begin(), diagnostics.end(), [](const PluginDiagnostic& a, const PluginDiagnostic& b) {
        return a.line < b.line || (a.line == b.line && a.column < b.column);
    });
    // the findings link to the lines of the source (EDIT-PLUG-57)
    showFindings(diagnostics, text, QString());
    return diagnostics;
}

bool CyberiadaSMEditorWindow::canCheckData(const TextDocument* text)
{
    return text && text->isJson() && DataModel::isDataDescription(text->text());
}

QList<PluginDiagnostic> CyberiadaSMEditorWindow::checkData(TextDocument* text)
{
    QList<PluginDiagnostic> diagnostics;
    QList<DataMark> marks;
    if (!canCheckData(text)) return diagnostics;
    const QString file = absoluteFile(text);
    ProjectChecks checks(projectFiles());
    for (const CheckFinding& f : checks.checkData(text->text(), file, project())) {
        PluginDiagnostic d = diagnostic(f);
        // a program out of sync keeps its file
        if (f.file == file) {
            d.file.clear();
            DataMark mark;
            mark.line = f.line;
            mark.column = f.column;
            mark.message = f.message;
            if (f.serious()) marks << mark;
        }
        diagnostics << d;
    }
    // the rows go to the cells of the table when the user is in it, else to the lines
    DataDocument* table = tableOf(text);
    if (table) table->setMarks(marks);
    const bool inTable = table && (table == active || !documents.contains(text));
    showFindings(diagnostics, inTable ? static_cast<EditorDocument*>(table) : text,
                 file.isEmpty() ? QString() : QFileInfo(file).absolutePath());
    return diagnostics;
}

void CyberiadaSMEditorWindow::slotCheck()
{
    commitPendingEdit();
    const bool batch = qApp->property("batchMode").toBool();
    // a Markdown text: its broken links (EDIT-MD-8); a data description: its rules (EDIT-DATA-1)
    if (TextDocument* text = currentFileText()) {
        if (canCheckData(text)) {
            if (checkData(text).isEmpty() && !batch) {
                QMessageBox::information(this, tr("Check"), tr("The data description has no findings."));
            }
            return;
        }
        if (checkMarkdown(text).isEmpty() && text->mode() == MODE_MARKDOWN && !batch) {
            QMessageBox::information(this, tr("Check"), isProjectFile(text) ? tr("The links and the roles of the project have no findings.")
                                                                              : tr("The text has no broken link."));
        }
        return;
    }
    if (!canCheck()) return;
    if (!checkDiagram().isEmpty() || batch) return;
    QMessageBox::information(this, tr("Check"),
                             current->mode() == MODE_FA ? tr("The automaton breaks no EXT-FA rule.")
                             : current->mode() == MODE_ARCH ? tr("The architecture has no findings.")
                             : tr("The program has no findings."));
}

void CyberiadaSMEditorWindow::slotCheckProject()
{
    commitPendingEdit();
    if (!project().isValid()) return;
    if (checkProject().isEmpty() && !qApp->property("batchMode").toBool()) {
        QMessageBox::information(this, tr("Check Project"), tr("The project has no findings."));
    }
}

void CyberiadaSMEditorWindow::slotFindingActivated(const QString& file, const QString& elementId, int line, int column)
{
    QString error;
    const TextDocument* read = findTextTab(file);
    bool opened = read || openFileOrTable(file, &error);
    DataDocument* table = read ? tableOf(read) : currentData();
    // the table the user is in, or the only tab of the file
    if (opened && table && (table == active || !documents.contains(table->text())) && showInTable(table, line, column)) return;
    opened = opened && openFile(file, &error);
    if (!opened) {
        if (!qApp->property("batchMode").toBool()) QMessageBox::warning(this, tr("Open"), error);
        return;
    }
    if (TextDocument* text = currentText()) {
        if (line > 0) text->goToLine(line, column);
    } else if (!elementId.isEmpty()) {
        slotDiagnosticActivated(current, elementId);
    }
}
