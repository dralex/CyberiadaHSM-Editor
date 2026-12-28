/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The window: Calibrate... (docs/DATA.md, The calibration)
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


#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>

#include "smeditor_window.h"
#include "calibration.h"
#include "data_description.h"
#include "data_document.h"
#include "dialogs/calibration_dialog.h"
#include "project_files.h"
#include "project_model.h"
#include "record_store.h"
#include "recorder.h"
#include "timing_log.h"

QSharedPointer<CalibrationSource> CyberiadaSMEditorWindow::calibrationSource(QString* error) const
{
    if (!project().isValid()) {
        *error = tr("a calibration needs a project");
        return QSharedPointer<CalibrationSource>();
    }
    TimedStep step("calibration source");
    ProjectFiles files = projectFiles();
    files.readData(project());
    // the table that is shown, else the first one
    const DataDocument* table = currentData();
    const QString shown = table ? ProjectFiles::clean(table->filePath()) : QString();
    const ProjectDataFile* description = nullptr;
    for (const ProjectDataFile& d : files.dataFiles()) {
        if (!description || d.file == shown) description = &d;
    }
    if (!description) {
        *error = tr("the project has no data description");
        return QSharedPointer<CalibrationSource>();
    }
    CalibrationSource::Stores stores;
    const QString folder = QFileInfo(description->file).absolutePath();
    for (const DataStore& store : description->model.storesInUse()) {
        const QSharedPointer<RecordStore> made = RecordStore::make(store, folder);
        if (made) stores << made;
    }
    return QSharedPointer<CalibrationSource>::create(files, *description, stores);
}

bool CyberiadaSMEditorWindow::applyCalibration(const CalibrationSource& source, const Calibration& calibration,
                                               const QStringList& ids, QString* error)
{
    QList<CalibrationResult> chosen;
    for (const CalibrationResult& r : calibration.results) {
        if (ids.contains(r.id)) chosen << r;
    }
    if (chosen.isEmpty()) {
        *error = tr("the calibration found nothing to apply");
        return false;
    }
    commitPendingEdit();
    const QString description = source.description().file;
    if (!openTable(description, error)) return false;
    DataDocument* table = currentData();
    if (!table || !table->isEditable()) {
        *error = tr("%1 cannot be changed").arg(source.description().label);
        return false;
    }
    const QString file = source.newFile(calibration.law, Recorder::timeOf(QDateTime::currentDateTime()));
    const QString name = QFileInfo(description).absoluteDir().relativeFilePath(file);
    auto change = [&chosen, &name](DataEdit& e) { return Calibration::apply(e, chosen, name); };
    // no file for a change that is refused
    if (!table->data()->canEdit(change, error)) return false;
    const QByteArray text = calibration.text(file, description).toUtf8();
    QFile written(file);
    if (!QDir().mkpath(QFileInfo(file).absolutePath()) || !written.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        written.write(text) != text.size() || !written.flush()) {
        *error = tr("Cannot write %1:\n%2").arg(QDir::toNativeSeparators(file), written.errorString());
        return false;
    }
    written.close();
    m_calibration = QSharedPointer<Calibration>::create(calibration);
    scheduleRepositoryRead();
    return table->data()->edit(change, tr("Calibrate"), error);
}

void CyberiadaSMEditorWindow::calibrate(const QString& quantity, const QString& record)
{
    commitPendingEdit();
    QString error;
    const QSharedPointer<CalibrationSource> source = calibrationSource(&error);
    if (!source) {
        QMessageBox::warning(this, tr("Calibration"), error);
        return;
    }
    CalibrationDialog dialog(source, quantity, record, this);
    // refused, it stays with all that was typed
    while (dialog.exec() == QDialog::Accepted) {
        if (applyCalibration(*source, dialog.calibration(), dialog.chosen(), &error)) return;
        QMessageBox::warning(this, tr("Calibration"), error);
    }
}
