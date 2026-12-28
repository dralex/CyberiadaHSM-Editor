/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * Records the lines of a program: of a board, of a run on this computer or of a file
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

#ifndef RECORDER_H
#define RECORDER_H

#include <functional>

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QSharedPointer>
#include <QStringList>
#include <QTimer>

#include "data_model.h"
#include "record.h"
#include "record_store.h"

class PluginRunner;
class PluginSession;

// what a recording is told before it starts
struct RecordingSetup {
    // relative to the folder of the project; the last two empty without one
    QString                     program;
    QString                     architecture;
    QString                     data;
    // the commit of the project
    QString                     project;
    // "simulator <scenario>", "import <file>", "device <board>": the session adds the port
    QString                     source;
    QString                     note;
    QSharedPointer<RecordStore> store;
    // the data description as it is now
    DataModel                   model;
    // the bytes of a file of the project at a commit; false for none
    std::function<bool(const QString& file, const QString& commit, QByteArray* bytes)> fileAt;
};

// One recording (docs/ARCH.md, Recorder and RecordStore), no GUI: the lines of a session, the
// header when the build is known, the entries into the store and to the tab
class Recorder: public QObject {
Q_OBJECT
public:
    explicit Recorder(const RecordingSetup& setup, QObject* parent = nullptr);
    // a record begun is closed
    ~Recorder() override;

    // a run just started: a scenario for the simulator, an empty path for a device
    void             follow(PluginRunner* run, const QString& scenario);
    // the lines of a file, printed by the build, at once; started and stopped are its time
    void             import(const QString& text, const RecordBuild& build, const QDateTime& time);
    // the clock, else the time of the tests
    static QDateTime timeOf(const QDateTime& clock);
    // the session is asked to end; the recording ends with it
    void             stop();

    const RecordingSetup& setup() const { return m_setup; }
    const Record&    record() const { return m_record; }
    // of the record, empty before it begins
    const QString&   id() const { return m_id; }
    QString          file() const { return m_id.isEmpty() ? QString() : m_setup.store->file(m_id); }
    bool             hasBegun() const { return !m_id.isEmpty(); }
    bool             isEnded() const { return m_ended; }
    // the lines and the states received: it goes on while they come
    int              received() const { return m_received; }
    // why nothing was recorded, or why it stopped; empty for a good end
    const QString&   error() const { return m_error; }

    // the build line of a text, invalid without one: the build proposed for an import
    static RecordBuild buildOf(const QString& text);

signals:
    // the record has its id, no entry yet
    void             begun();
    void             entryAdded(const RecordEntry& entry);
    void             ended();

private slots:
    void             slotLine(const QString& text);
    void             slotState();
    void             slotRequest(int id, bool ok, const QString& message);
    void             slotNoBuild();
    void             slotFinished();

private:
    // the clock, or the fixed time of the tests
    static QString   timeText(const QDateTime& time);
    void             begin(const RecordBuild& build);
    // the constants the program had at the commit
    QList<RecordConstant> constants(const RecordBuild& build);
    // of the entry of the data description; title: of the quantity too. False without one
    static bool      meaning(const DataModel& model, const QString& name, bool title, RecordMeaning* meaning);
    // the entry of a column: at the build, else as the description is now
    bool             columnMeaning(const QString& name, RecordMeaning* column) const;
    RecordEntry      read(const QString& line) const;
    void             take(const QString& line);
    void             append(const RecordEntry& entry);
    void             finish();
    void             fail(const QString& error);

    RecordingSetup   m_setup;
    Record           m_record;
    QString          m_id;
    QDateTime        m_started;
    // the data description of the build
    DataModel        m_model;
    // the lines before the header
    QStringList      m_waiting;
    QPointer<PluginRunner>  m_run;
    QPointer<PluginSession> m_session;
    QString          m_scenario;
    // the request of the scenario
    int              m_request = 0;
    // the lines are of the recording: those of the simulator after its scenario
    bool             m_taking = false;
    // the board is connected; the simulator ran after its scenario
    bool             m_running = false;
    bool             m_ended = false;
    int              m_received = 0;
    QString          m_error;
    QTimer           m_buildTimer;
};

#endif
