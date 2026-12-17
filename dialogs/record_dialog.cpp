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

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QToolButton>
#include <QVBoxLayout>

#include "record_dialog.h"
#include "plugin_parameter_dialog.h"
#include "record.h"

// the width of the dialog, in characters
static const int DIALOG_WIDTH = 76;
static const QChar COMMITTED(0x2713);

RecordDialog::RecordDialog(const QList<QPair<QString, QString>>& programs, const QString& folder,
                           const OptionsReader& reader, const RecordRequest& first, QWidget* parent):
    QDialog(parent), m_reader(reader), m_folder(folder)
{
    setObjectName("recordDialog");
    setWindowTitle(tr("Record Measurements"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    QFormLayout* form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);

    m_program = new QComboBox(this);
    m_program->setObjectName("recordProgram");
    for (const QPair<QString, QString>& p : programs) m_program->addItem(p.second, p.first);
    m_program->setCurrentIndex(qMax(0, m_program->findData(first.program)));
    form->addRow(tr("Program"), m_program);

    auto source = [this](const QString& text, const QString& name) {
        QRadioButton* button = new QRadioButton(text, this);
        button->setObjectName(name);
        connect(button, &QRadioButton::toggled, this, &RecordDialog::updateButtons);
        return button;
    };
    m_device = source(tr("Device"), "recordDevice");
    m_simulator = source(tr("Simulator"), "recordSimulator");
    m_import = source(tr("Import"), "recordImport");
    QWidget* parameters = new QWidget(this);
    m_parameters = new QFormLayout(parameters);
    m_parameters->setContentsMargins(0, 0, 0, 0);
    m_parameters->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow(m_device, parameters);
    form->addRow(m_simulator, fileField(&m_scenario, m_simulator, "recordScenario", tr("Scenario"), tr("Scenarios (*.in);;All files (*)")));
    QWidget* import = fileField(&m_file, m_import, "recordFile", tr("Import"), tr("Tables (*.csv *.txt *.log);;All files (*)"));
    m_build = new QComboBox(this);
    m_build->setObjectName("recordBuild");
    m_build->setToolTip(tr("The revision of the program that printed the file"));
    import->layout()->addWidget(new QLabel(tr("build"), import));
    import->layout()->addWidget(m_build);
    form->addRow(m_import, import);

    m_store = new QComboBox(this);
    m_store->setObjectName("recordStore");
    form->addRow(tr("Store"), m_store);
    m_note = new QLineEdit(this);
    m_note->setObjectName("recordNote");
    form->addRow(tr("Note"), m_note);
    QHBoxLayout* project = new QHBoxLayout();
    m_project = new QLabel(this);
    m_project->setObjectName("recordProject");
    m_project->setWordWrap(true);
    m_commit = new QPushButton(tr("Commit..."), this);
    m_commit->setObjectName("recordCommit");
    m_commit->setAutoDefault(false);
    project->addWidget(m_project, 1);
    project->addWidget(m_commit);
    form->addRow(tr("Project"), project);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_record = buttons->addButton(tr("Record"), QDialogButtonBox::AcceptRole);
    m_record->setObjectName("recordStart");
    m_record->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_commit, &QPushButton::clicked, this, [this]() {
        emit commitRequested(m_options.files);
        readOptions();
    });
    connect(m_program, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &RecordDialog::readOptions);

    readOptions();
    if (first.source == RecordRequest::sourceSimulator) m_scenario->setText(shownPath(first.file));
    else if (first.source == RecordRequest::sourceImport) m_file->setText(shownPath(first.file));
    const int store = m_store->findData(first.store);
    if (store >= 0) m_store->setCurrentIndex(store);
    // the source of the last time, else the first one there is
    QRadioButton* sources[] = { m_device, m_simulator, m_import };
    QRadioButton* chosen = sources[first.source];
    for (size_t i = 0; i < sizeof(sources) / sizeof(sources[0]) && !chosen->isEnabled(); i++) chosen = sources[i];
    chosen->setChecked(true);
    updateButtons();
    resize(pluginDialogWidth(this, fontMetrics().averageCharWidth() * DIALOG_WIDTH), sizeHint().height());
}

QWidget* RecordDialog::fileField(QLineEdit** line, QRadioButton* source, const QString& name, const QString& title,
                                 const QString& filter)
{
    QWidget* field = new QWidget(this);
    QHBoxLayout* row = new QHBoxLayout(field);
    row->setContentsMargins(0, 0, 0, 0);
    QLineEdit* edit = *line = new QLineEdit(field);
    edit->setObjectName(name);
    QToolButton* browse = new QToolButton(field);
    browse->setText("...");
    row->addWidget(edit, 1);
    row->addWidget(browse);
    connect(edit, &QLineEdit::textChanged, this, &RecordDialog::updateButtons);
    // typing there chooses the source
    connect(edit, &QLineEdit::textEdited, source, [source]() { source->setChecked(true); });
    connect(browse, &QToolButton::clicked, this, [this, edit, source, title, filter]() {
        const QString at = edit->text().isEmpty() ? m_folder : QDir(m_folder).absoluteFilePath(edit->text());
        const QString path = QFileDialog::getOpenFileName(this, title, at, filter);
        if (path.isEmpty()) return;
        edit->setText(shownPath(path));
        source->setChecked(true);
    });
    return field;
}

QString RecordDialog::shownPath(const QString& path) const
{
    const QString inside = QDir(m_folder).relativeFilePath(path);
    return inside.startsWith("..") ? path : inside;
}

void RecordDialog::readOptions()
{
    m_options = m_reader(m_program->currentData().toString());
    auto enable = [](QRadioButton* button, const RecordAction& action) {
        button->setEnabled(action.reason.isEmpty());
        button->setToolTip(action.reason);
    };
    enable(m_device, m_options.device);
    enable(m_simulator, m_options.simulator);
    // the fields of another action
    const QString of = m_options.device.plugin + ":" + m_options.device.action;
    if (of != m_fieldsOf || m_fields.isEmpty()) {
        m_fieldsOf = of;
        m_fields.clear();
        while (m_parameters->rowCount() > 0) m_parameters->removeRow(0);
        for (const PluginParameter* p : m_options.device.parameters) {
            // the others have their stored values
            if (p->type != PluginParameter::typeString || p->machine) continue;
            QLineEdit* edit = new QLineEdit(m_options.device.values.value(p->id), this);
            edit->setObjectName("recordParameter-" + p->id);
            edit->setToolTip(p->description);
            edit->setPlaceholderText(p->description);
            m_parameters->addRow(p->label, edit);
            m_fields.insert(p->id, edit);
        }
        // the reason stands where the fields would
        if (!m_options.device.reason.isEmpty()) {
            QLabel* reason = new QLabel(m_options.device.reason, this);
            reason->setWordWrap(true);
            reason->setEnabled(false);
            m_parameters->addRow(reason);
        }
    }
    m_scenario->setPlaceholderText(m_options.simulator.reason);

    const QString build = m_build->currentData().toString();
    m_build->clear();
    m_build->addItem(tr("the one in the file"), QString());
    for (const LogEntry& e : m_options.builds) m_build->addItem(e.shortHash + " " + e.subject, e.hash);
    m_build->addItem(tr("unknown"), QString(RECORD_UNKNOWN));
    m_build->setCurrentIndex(qMax(0, m_build->findData(build)));

    const QString store = m_store->currentData().toString();
    m_store->clear();
    for (int i = 0; i < m_options.stores.size(); i++) m_store->addItem(m_options.storeTitles.at(i), m_options.stores.at(i));
    m_store->setCurrentIndex(qMax(0, m_store->findData(store)));

    m_project->setText(m_options.problems.isEmpty()
                       ? tr("%1 %2 committed").arg(m_options.commit.left(GIT_SHORT_HASH)).arg(COMMITTED)
                       : m_options.problems.join('\n'));
    m_commit->setVisible(!m_options.files.isEmpty());
    updateButtons();
}

RecordRequest::Source RecordDialog::source() const
{
    return m_device->isChecked() ? RecordRequest::sourceDevice
         : m_simulator->isChecked() ? RecordRequest::sourceSimulator : RecordRequest::sourceImport;
}

const RecordAction* RecordDialog::action() const
{
    switch (source()) {
    case RecordRequest::sourceDevice: return &m_options.device;
    case RecordRequest::sourceSimulator: return &m_options.simulator;
    case RecordRequest::sourceImport: break;
    }
    return nullptr;
}

RecordRequest RecordDialog::request() const
{
    RecordRequest r;
    r.program = m_program->currentData().toString();
    r.source = source();
    if (r.source == RecordRequest::sourceDevice) {
        for (auto i = m_fields.constBegin(); i != m_fields.constEnd(); ++i) r.values.insert(i.key(), i.value()->text().trimmed());
    } else {
        r.file = (r.source == RecordRequest::sourceSimulator ? m_scenario : m_file)->text().trimmed();
        if (!r.file.isEmpty()) r.file = QDir::cleanPath(QDir(m_folder).absoluteFilePath(r.file));
    }
    if (r.source == RecordRequest::sourceImport) r.build = m_build->currentData().toString();
    r.store = m_store->currentData().toString();
    r.note = m_note->text().trimmed();
    return r;
}

QString RecordDialog::problem() const
{
    const RecordRequest r = request();
    const RecordAction* a = action();
    if (a && !a->reason.isEmpty()) return a->reason;
    if (r.source != RecordRequest::sourceDevice && !QFileInfo(r.file).isFile()) {
        return r.source == RecordRequest::sourceSimulator ? tr("Choose the scenario") : tr("Choose the file to import");
    }
    if (r.store.isEmpty()) return tr("The project has no store this editor can write");
    return m_options.problems.join('\n');
}

void RecordDialog::updateButtons()
{
    const RecordRequest::Source s = source();
    m_scenario->parentWidget()->setEnabled(m_simulator->isEnabled());
    m_build->setEnabled(s == RecordRequest::sourceImport);
    const QString reason = problem();
    m_record->setEnabled(reason.isEmpty());
    m_record->setToolTip(reason);
}
