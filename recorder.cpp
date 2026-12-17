/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * Records the lines of a program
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

#include <QFileInfo>

#include "recorder.h"
#include "cyberiada_constants.h"
#include "plugin_runner.h"
#include "plugin_session.h"
#include "program_code.h"
#include "project_files.h"

// the time of the recordings instead of the clock, in seconds (docs/TESTING.md)
static const char* const TIME_VARIABLE = "CYBERIADA_RECORD_TIME";
// as fast as possible
static const double RUN_SPEED = 0;

static const char* const STATUS_RUNNING = "running";
static const char* const STATUS_FINISHED = "finished";

Recorder::Recorder(const RecordingSetup& setup, QObject* parent):
    QObject(parent), m_setup(setup), m_model(setup.model)
{
    m_buildTimer.setSingleShot(true);
    m_buildTimer.setInterval(RECORD_BUILD_WAIT_MS);
    connect(&m_buildTimer, &QTimer::timeout, this, &Recorder::slotNoBuild);
}

Recorder::~Recorder()
{
    // the file is closed with its end
    blockSignals(true);
    if (hasBegun()) finish();
}

QDateTime Recorder::timeOf(const QDateTime& clock)
{
    bool set = false;
    const qint64 seconds = qEnvironmentVariable(TIME_VARIABLE).toLongLong(&set);
    return set ? QDateTime::fromSecsSinceEpoch(seconds) : clock;
}

QString Recorder::timeText(const QDateTime& time)
{
    // with the offset, which the local time does not print
    return time.toOffsetFromUtc(time.offsetFromUtc()).toString(Qt::ISODate);
}

RecordBuild Recorder::buildOf(const QString& text)
{
    RecordBuild build;
    for (const QString& line : text.split('\n')) {
        if (RecordBuild::read(RecordEntry::device(line.trimmed(), 0, [](const QString&) { return false; }), &build)) break;
    }
    return build;
}

void Recorder::follow(PluginRunner* run, const QString& scenario)
{
    m_started = timeOf(QDateTime::currentDateTime());
    m_run = run;
    m_scenario = scenario;
    m_session = run->session();
    m_taking = scenario.isEmpty();
    connect(run, &PluginRunner::finished, this, &Recorder::slotFinished);
    connect(m_session, &PluginSession::lineReceived, this, &Recorder::slotLine);
    connect(m_session, &PluginSession::stateChanged, this, &Recorder::slotState);
    connect(m_session, &PluginSession::requestDone, this, &Recorder::slotRequest);
    if (!scenario.isEmpty()) {
        connect(m_session, &PluginSession::modelReceived, this, [this]() {
            if (!m_session->model().stream) fail(tr("the simulator takes no scenario"));
            else m_request = m_session->loadStream(m_scenario);
        });
    }
    if (run->isFinished()) slotFinished();
}

void Recorder::slotRequest(int id, bool ok, const QString& message)
{
    if (m_scenario.isEmpty() || m_taking || id != m_request) return;
    if (!ok) {
        fail(message);
        return;
    }
    // the program starts again with the scenario
    m_taking = true;
    if (m_session->streamItems() > 0) m_session->run(RUN_SPEED);
    else stop();
}

void Recorder::slotState()
{
    m_received++;
    if (!m_session || m_session->phase() != PluginSession::phaseRunning) return;
    const PluginSession::State state = m_session->state();
    if (state.status.isEmpty()) return;
    if (m_scenario.isEmpty()) {
        // "/dev/ttyACM0 at 115200 baud" goes into the header; the board tells its build soon
        if (!hasBegun() && !m_running) {
            m_running = true;
            if (state.status != STATUS_FINISHED && !state.text.isEmpty()) m_setup.source += " " + state.text;
            m_buildTimer.start();
        }
        if (state.status == STATUS_FINISHED) fail(state.text);
        return;
    }
    if (!m_taking) return;
    if (state.status == STATUS_RUNNING) {
        m_running = true;
    } else if (m_running || m_session->streamEnded() || state.status == STATUS_FINISHED) {
        if (!hasBegun() && m_waiting.isEmpty()) m_error = state.text.isEmpty() ? tr("the program printed nothing") : state.text;
        stop();
    }
}

void Recorder::slotLine(const QString& text)
{
    if (!m_taking || m_ended) return;
    m_received++;
    if (hasBegun()) {
        take(text);
        return;
    }
    m_waiting << text;
    RecordBuild build;
    const RecordEntry entry = read(text);
    if (RecordBuild::read(entry, &build)) begin(build);
    else if (entry.kind == RecordEntry::table) begin(RecordBuild());
}

void Recorder::slotNoBuild()
{
    if (!hasBegun() && !m_ended) begin(RecordBuild());
}

void Recorder::begin(const RecordBuild& told)
{
    m_buildTimer.stop();
    RecordBuild build = told;
    if (build.revision.isEmpty()) build.revision = RECORD_UNKNOWN;
    QString error;
    const QString id = m_setup.store->freeId(QFileInfo(m_setup.program).completeBaseName(), m_started);
    if (!m_setup.store->begin(id, &error)) {
        fail(error);
        return;
    }
    m_id = id;
    emit begun();
    auto field = [this](const char* key, const QString& value) {
        if (!value.isEmpty()) append(RecordEntry::header(key, value));
    };
    field(RECORD_ID, id);
    field(RECORD_BUILD, build.text());
    field(RECORD_PROJECT, m_setup.project);
    field(RECORD_PROGRAM, m_setup.program);
    field(RECORD_ARCHITECTURE, m_setup.architecture);
    field(RECORD_DATA, m_setup.data);
    field(RECORD_SOURCE, m_setup.source);
    field(RECORD_STARTED, timeText(m_started));
    for (const RecordConstant& c : constants(build)) field(RECORD_CONSTANT, c.text());
    field(RECORD_NOTE, m_setup.note);
    QStringList lines;
    lines.swap(m_waiting);
    for (const QString& line : lines) take(line);
}

QList<RecordConstant> Recorder::constants(const RecordBuild& build)
{
    QList<RecordConstant> list;
    QByteArray bytes;
    if (!build.isCommit() || !m_setup.fileAt) return list;
    if (!m_setup.data.isEmpty() && m_setup.fileAt(m_setup.data, build.revision, &bytes)) {
        m_model = DataModel::parse(QString::fromUtf8(bytes));
    }
    const QString program = build.program.isEmpty() ? m_setup.program : build.program;
    if (!m_setup.fileAt(program, build.revision, &bytes)) return list;
    const QSharedPointer<Cyberiada::LocalDocument> document = ProjectFiles::decodeDocument(bytes);
    if (!document || document->is_architecture()) return list;
    for (const Cyberiada::StateMachine* machine : document->get_state_machines()) {
        const ProgramCode code(machine, nullptr);
        if (!code.constants()) continue;
        for (const QPair<QString, QString>& value : code.constants()->values) {
            RecordConstant c;
            c.name = value.first;
            c.literal = value.second;
            meaning(m_model, c.name, false, &c.meaning);
            list << c;
        }
        break;
    }
    return list;
}

bool Recorder::meaning(const DataModel& model, const QString& name, bool title, RecordMeaning* meaning)
{
    const DataCode* entry = model.codeName(name);
    const DataQuantity* quantity = entry ? model.quantity(entry->quantity) : nullptr;
    if (!quantity) return false;
    meaning->quantity = quantity->id;
    meaning->unit = entry->unit.isEmpty() ? quantity->unit : entry->unit;
    meaning->scale = entry->scale;
    if (title) meaning->title = quantity->title;
    return true;
}

bool Recorder::columnMeaning(const QString& name, RecordMeaning* column) const
{
    return meaning(m_model, name, true, column) || meaning(m_setup.model, name, true, column);
}

RecordEntry Recorder::read(const QString& line) const
{
    return RecordEntry::device(line, m_record.currentColumns(), [this](const QString& name) {
        RecordMeaning column;
        return columnMeaning(name, &column);
    });
}

void Recorder::take(const QString& line)
{
    const RecordEntry entry = read(line);
    if (entry.kind == RecordEntry::table) {
        // a column is told once, before the first table that has it
        for (const QString& name : entry.fields) {
            if (m_record.knows(name)) continue;
            RecordMeaning column;
            columnMeaning(name, &column);
            append(RecordEntry::column(name, column));
        }
    }
    append(entry);
}

void Recorder::append(const RecordEntry& entry)
{
    if (m_ended) return;
    QString error;
    if (!m_setup.store->append(entry, &error)) {
        fail(error);
        return;
    }
    m_record.add(entry);
    emit entryAdded(entry);
}

void Recorder::import(const QString& text, const RecordBuild& build, const QDateTime& time)
{
    m_started = timeOf(time);
    m_taking = true;
    QStringList lines = text.split('\n');
    if (lines.last().isEmpty()) lines.removeLast();
    if (lines.isEmpty()) {
        fail(tr("the file is empty"));
        return;
    }
    begin(build);
    for (const QString& line : lines) take(line.endsWith('\r') ? line.left(line.size() - 1) : line);
    finish();
}

void Recorder::stop()
{
    if (m_session && m_run && !m_run->isFinished()) m_session->stop();
}

void Recorder::fail(const QString& error)
{
    if (m_error.isEmpty()) m_error = error;
    if (m_session) stop();
    else finish();
}

void Recorder::slotFinished()
{
    if (m_error.isEmpty() && m_run && m_run->result().state == PluginResult::stateFailed) m_error = m_run->result().error;
    // lines without a build or a table
    if (!hasBegun() && !m_waiting.isEmpty() && m_error.isEmpty()) begin(RecordBuild());
    finish();
}

void Recorder::finish()
{
    if (m_ended) return;
    m_buildTimer.stop();
    if (hasBegun()) {
        // an import ends when its file was written
        const RecordEntry stopped = RecordEntry::header(RECORD_STOPPED, timeText(m_session || m_run ? timeOf(QDateTime::currentDateTime()) : m_started));
        QString error;
        if (m_setup.store->append(stopped, &error)) {
            m_record.add(stopped);
            emit entryAdded(stopped);
        }
        m_setup.store->end();
    } else if (m_error.isEmpty()) {
        m_error = tr("nothing was recorded");
    }
    m_ended = true;
    emit ended();
}
