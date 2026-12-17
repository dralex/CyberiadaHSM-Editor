/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * Project > Record Measurements...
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

#ifndef CYBERIADA_RECORD_DIALOG
#define CYBERIADA_RECORD_DIALOG

#include <functional>

#include <QDialog>
#include <QHash>

#include "record_request.h"

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;

// The program, the source, the store and a note (EDIT-DATA-3)
class RecordDialog: public QDialog {
Q_OBJECT
public:
    typedef std::function<RecordOptions(const QString& program)> OptionsReader;

    // programs: the files with their labels; folder: where the files are looked for; first: what the
    // last recording was told
    RecordDialog(const QList<QPair<QString, QString>>& programs, const QString& folder, const OptionsReader& reader,
                 const RecordRequest& first, QWidget* parent = nullptr);

    RecordRequest   request() const;
    // why Record is off, empty when it is on
    QString         problem() const;

signals:
    // Commit... with these files of the work tree; the options are read again after it
    void            commitRequested(const QStringList& files);

private slots:
    void            readOptions();
    void            updateButtons();

private:
    RecordRequest::Source source() const;
    const RecordAction* action() const;
    // relative to the project when it is inside
    QString         shownPath(const QString& path) const;
    // a line and its [...] for the source
    QWidget*        fileField(QLineEdit** line, QRadioButton* source, const QString& name, const QString& title,
                              const QString& filter);

    OptionsReader   m_reader;
    RecordOptions   m_options;
    QString         m_folder;
    QComboBox*      m_program;
    QRadioButton*   m_device;
    QRadioButton*   m_simulator;
    QRadioButton*   m_import;
    // the parameters of the device by their ids
    QFormLayout*    m_parameters;
    QHash<QString, QLineEdit*> m_fields;
    QString         m_fieldsOf;
    QLineEdit*      m_scenario;
    QLineEdit*      m_file;
    QComboBox*      m_build;
    QComboBox*      m_store;
    QLineEdit*      m_note;
    QLabel*         m_project;
    QPushButton*    m_commit;
    QPushButton*    m_record;
};

#endif
