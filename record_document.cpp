/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The tab of a record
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

#include <QDateTime>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QTableView>
#include <QUndoStack>
#include <QVBoxLayout>

#include "record_document.h"
#include "cyberiada_constants.h"
#include "fontmanager.h"
#include "record_rows_model.h"
#include "record_store.h"
#include "repository_status.h"

// the rows and the words of the device share the page so
static const int ROWS_STRETCH = 3;
static const int LINES_STRETCH = 1;
static const QChar BAR_SEPARATOR(0x00b7);
// a recording goes on
static const QChar RECORDING_MARK(0x25cf);
static const char* const TIME_FORMAT = "yyyy-MM-dd HH:mm:ss";

RecordBar::RecordBar(QWidget* parent): NoticeBar(parent), m_stop(addButton(tr("Stop")))
{
    // it says no news: the colors of the page
    setPalette(QPalette());
    setAutoFillBackground(false);
    m_label->setWordWrap(true);
    m_stop->setObjectName("recordStop");
    connect(m_stop, &QPushButton::clicked, this, &RecordBar::stopRequested);
}

void RecordBar::setRecord(const Record& record, bool recording)
{
    QStringList parts;
    RecordBuild build = record.build();
    if (build.isCommit()) build.revision = build.revision.left(GIT_SHORT_HASH);
    if (!record.value(RECORD_BUILD).isEmpty()) parts << build.text();
    const QString source = record.value(RECORD_SOURCE);
    if (!source.isEmpty()) parts << source;
    const QDateTime started = QDateTime::fromString(record.value(RECORD_STARTED), Qt::ISODate);
    if (started.isValid()) parts << tr("started %1").arg(started.toString(TIME_FORMAT));
    m_label->setText(parts.join(QString(" %1 ").arg(BAR_SEPARATOR)));
    m_stop->setVisible(recording);
    show();
}

void RecordChangesBar::setChanges(const QString& commit, const QStringList& files)
{
    for (QPushButton* button : m_buttons) {
        button->hide();
        button->deleteLater();
    }
    m_buttons.clear();
    m_label->setText(tr("Changed since %1:").arg(commit.left(GIT_SHORT_HASH)) + " " + files.join(", "));
    for (const QString& file : files) {
        QPushButton* button = addButton(files.size() == 1 ? tr("Compare") : tr("Compare %1").arg(QFileInfo(file).fileName()));
        connect(button, &QPushButton::clicked, this, [this, file]() { emit compareRequested(file); });
        m_buttons << button;
    }
    setVisible(!files.isEmpty());
}

void RecordFindingsBar::setFindings(const QStringList& findings)
{
    m_label->setWordWrap(true);
    m_label->setText(findings.join('\n'));
    setVisible(!findings.isEmpty());
}

RecordDocument::RecordDocument(QObject* parent):
    EditorDocument(parent), m_undo(new QUndoStack(this)), m_page(new QWidget)
{
    m_bar = new RecordBar(m_page);
    m_findings = new RecordFindingsBar(m_page);
    m_changesBar = new RecordChangesBar(m_page);
    m_rows = new RecordRowsModel(&m_record, this);
    QSplitter* splitter = new QSplitter(Qt::Vertical, m_page);
    m_view = new QTableView(splitter);
    m_view->setModel(m_rows);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->horizontalHeader()->hide();
    m_view->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_view->verticalHeader()->setDefaultSectionSize(m_view->verticalHeader()->minimumSectionSize());
    m_lines = new QPlainTextEdit(splitter);
    m_lines->setReadOnly(true);
    m_lines->setUndoRedoEnabled(false);
    m_lines->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_lines->setFont(FontManager::instance().font(fontRoleStateAction));
    m_lines->hide();
    splitter->setStretchFactor(0, ROWS_STRETCH);
    splitter->setStretchFactor(1, LINES_STRETCH);
    QVBoxLayout* layout = new QVBoxLayout(m_page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_bar);
    layout->addWidget(m_findings);
    layout->addWidget(m_changesBar);
    layout->addWidget(splitter);
    m_page->setFocusProxy(m_view);
    m_timer.setSingleShot(true);
    m_timer.setInterval(RECORD_REFRESH_MS);
    connect(&m_timer, &QTimer::timeout, this, &RecordDocument::refresh);
    connect(m_bar, &RecordBar::stopRequested, this, &RecordDocument::stopRequested);
    connect(m_changesBar, &RecordChangesBar::compareRequested, this, &RecordDocument::compareRequested);
    connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this, &RecordDocument::selectionChanged);
    connect(m_lines, &QPlainTextEdit::selectionChanged, this, &RecordDocument::selectionChanged);
}

RecordDocument::~RecordDocument()
{
    // the views before their model
    delete m_page;
}

QString RecordDocument::title() const
{
    return QFileInfo(m_path).completeBaseName();
}

QString RecordDocument::markerDetail() const
{
    if (!m_recording) return QString();
    const int rows = m_record.rows();
    return RECORDING_MARK + QString(" ") + (rows == 1 ? tr("1 row") : tr("%n rows", nullptr, rows));
}

void RecordDocument::clear()
{
    m_record = Record();
    m_rows->reset();
    m_lines->clear();
    m_lines->hide();
    m_shown = 0;
}

bool RecordDocument::load(const QString& path, QString* error)
{
    Record read;
    if (!CsvStore::readFile(path, &read, error)) return false;
    clear();
    m_path = path;
    m_record = read;
    m_headerNew = true;
    refresh();
    m_view->resizeColumnsToContents();
    rememberDisk();
    emit titleChanged();
    return true;
}

bool RecordDocument::reload(QString* error)
{
    return load(m_path, error);
}

void RecordDocument::begin(const QString& path)
{
    clear();
    m_path = path;
    m_recording = true;
    m_headerNew = true;
    refresh();
    emit titleChanged();
}

void RecordDocument::append(const RecordEntry& entry)
{
    m_record.add(entry);
    if (entry.kind == RecordEntry::field) m_headerNew = true;
    if (!m_timer.isActive()) m_timer.start();
}

void RecordDocument::end()
{
    m_recording = false;
    m_headerNew = true;
    refresh();
    rememberDisk();
}

void RecordDocument::refresh()
{
    m_timer.stop();
    const int columns = m_rows->columnCount();
    const QScrollBar* bar = m_view->verticalScrollBar();
    const bool follow = m_recording && bar->value() == bar->maximum();
    m_rows->update();
    if (m_recording && m_rows->columnCount() > columns) m_view->resizeColumnsToContents();
    if (follow) m_view->scrollToBottom();
    showLines();
    if (m_headerNew) {
        m_headerNew = false;
        m_bar->setRecord(m_record, m_recording);
        // the table is told at its first columns
        m_findings->setFindings(m_record.findings());
        emit headerChanged();
    }
    emit countChanged();
}

void RecordDocument::showLines()
{
    QStringList words;
    for (; m_shown < m_record.entries().size(); m_shown++) {
        const RecordEntry& e = m_record.entries().at(m_shown);
        if (e.kind == RecordEntry::comment) words << e.line();
        else if (e.kind == RecordEntry::text) words << e.value;
    }
    if (words.isEmpty()) return;
    // a long line does not scroll the others away
    const int across = m_lines->horizontalScrollBar()->value();
    m_lines->appendPlainText(words.join('\n'));
    m_lines->horizontalScrollBar()->setValue(across);
    m_lines->show();
}

void RecordDocument::setChanges(const QStringList& files)
{
    if (files == m_changes) return;
    m_changes = files;
    m_changesBar->setChanges(m_record.value(RECORD_PROJECT), files);
}

QString RecordDocument::copyText() const
{
    if (m_lines->hasFocus()) return m_lines->textCursor().selectedText().replace(QChar::ParagraphSeparator, '\n');
    QModelIndexList cells = m_view->selectionModel()->selectedIndexes();
    std::sort(cells.begin(), cells.end());
    QString text;
    for (int i = 0; i < cells.size(); i++) {
        if (i) text += cells.at(i).row() == cells.at(i - 1).row() ? '\t' : '\n';
        text += cells.at(i).data().toString();
    }
    return text;
}
