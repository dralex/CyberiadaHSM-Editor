/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The programs written from the architecture and the data (docs/ARCH.md, SyncEngine)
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
#include <QDockWidget>
#include <QMessageBox>
#include <QTimer>

#include "smeditor_window.h"
#include "dialogs/sync_dialog.h"
#include "project_files.h"
#include "project_view.h"
#include "sync_engine.h"
#include "timing_log.h"

// the marks of the dock wait for the typing to pause
static const int SYNC_DELAY_MS = 500;

QList<SyncRow> CyberiadaSMEditorWindow::syncRows() const
{
    if (!project().isValid()) return QList<SyncRow>();
    ProjectFiles files = projectFiles();
    files.read(project());
    QList<SyncRow> rows = SyncEngine(files).rows();
    for (SyncRow& r : rows) {
        const CyberiadaSMEditorDocument* tab = findDocument(r.program, false);
        if (tab && tab->model()->readOnly() && r.problem.isEmpty()) r.problem = tr("the program is read-only");
    }
    return rows;
}

bool CyberiadaSMEditorWindow::applySync(const QList<SyncRow>& rows, QString* error)
{
    commitPendingEdit();
    QPointer<EditorDocument> before(active);
    QList<CyberiadaSMEditorDocument*> changed;
    QStringList problems, programs;
    for (const SyncRow& r : rows) {
        if (!programs.contains(r.program)) programs << r.program;
    }
    for (const QString& program : programs) {
        QList<SyncRow> own;
        for (const SyncRow& r : rows) {
            if (r.program == program && r.problem.isEmpty()) own << r;
        }
        QString problem;
        if (own.isEmpty()) continue;
        if (!openFile(program, &problem) || !current) {
            problems << tr("Cannot open %1:\n%2").arg(program, problem);
        } else if (!SyncEngine::apply(current->model(), own)) {
            problems << tr("%1 was not changed as shown").arg(program);
        } else {
            changed << current;
        }
    }
    // the changes are seen: a changed tab is the active one
    CyberiadaSMEditorDocument* active_program = qobject_cast<CyberiadaSMEditorDocument*>(before.data());
    if (changed.contains(active_program)) setCurrentDocument(active_program);
    else if (!changed.isEmpty()) setCurrentDocument(changed.first());
    if (!problems.isEmpty() && error) *error = problems.join('\n');
    return problems.isEmpty();
}

void CyberiadaSMEditorWindow::slotSyncConfiguration()
{
    commitPendingEdit();
    if (!project().isValid()) return;
    const QList<SyncRow> rows = syncRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Sync Configuration"),
                                 tr("The programs agree with the architecture and the data."));
        return;
    }
    SyncDialog dialog(rows, this);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error;
    if (!applySync(dialog.chosen(), &error)) QMessageBox::warning(this, tr("Sync Configuration"), error);
}

void CyberiadaSMEditorWindow::scheduleSyncMarks()
{
    // the batch tells the rows by its verb and its dump
    if (qApp->property("batchMode").toBool()) return;
    if (!m_syncTimer) {
        m_syncTimer = new QTimer(this);
        m_syncTimer->setSingleShot(true);
        m_syncTimer->setInterval(SYNC_DELAY_MS);
        connect(m_syncTimer, &QTimer::timeout, this, &CyberiadaSMEditorWindow::updateSyncMarks);
        // out of date while it was hidden
        connect(projectDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
            if (visible) scheduleSyncMarks();
        });
    }
    m_syncTimer->start();
}

void CyberiadaSMEditorWindow::updateSyncMarks()
{
    for (EditorDocument* doc : documents) {
        if (DataDocument* table = qobject_cast<DataDocument*>(doc)) table->projectChanged();
    }
    updateQuantities();
    if (!projectDock->isVisible()) return;
    TimedStep step("sync marks");
    QHash<QString, QStringList> programs;
    for (const SyncRow& r : syncRows()) {
        if (r.used) programs[r.program] << r.message();
    }
    m_projectView->setOutOfSync(programs);
}
