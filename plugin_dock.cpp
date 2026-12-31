/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Plugin Dock: the running plugins, the Diagnostics and the Output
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

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QTreeWidget>
#include <QUndoStack>
#include <QVBoxLayout>

#include "plugin_dock.h"
#include "plugin_runner.h"
#include "plugin_session.h"
#include "plugin_session_view.h"
#include "cyberiadasm_editor_document.h"
#include "document_mode.h"

#define TICK_MS              1000
#define OUTPUT_BLOCK_LIMIT   20000
// the name a saved output gets: <plugin id><suffix>
#define OUTPUT_FILE_SUFFIX   "-output.txt"

// the findings with a fix (EDIT-PROJ-19): out of sync, not declared, declared nowhere
static const char* const RULE_CONSTANTS = "DATA-10";
static const char* const RULE_UNDECLARED = "DATA-11";
static const char* const RULE_NOWHERE = "PROG-6";

enum DiagnosticColumn {
    columnSeverity = 0,
    columnRule,
    columnElement,
    columnLine,
    columnMessage,
    // shown after the rule, when a finding names its file
    columnFile,
    columnsCount
};

// the protocol token shown in the interface language
static QString severityText(const QString& severity)
{
    if (severity == "error") return PluginDock::tr("error", "severity");
    if (severity == "warning") return PluginDock::tr("warning", "severity");
    if (severity == "info") return PluginDock::tr("info", "severity");
    return severity;
}

static void scrollToTail(QPlainTextEdit* edit)
{
    QScrollBar* bar = edit->verticalScrollBar();
    bar->setValue(bar->maximum());
}

// a new line at the end, scrolled into view; the cursor and the selection of the user stay
// (EDIT-PLUG-17)
static void appendLine(QPlainTextEdit* edit, const QString& text, const QTextCharFormat& format)
{
    QTextCursor cursor(edit->document());
    cursor.movePosition(QTextCursor::End);
    if (!edit->document()->isEmpty()) cursor.insertBlock();
    cursor.insertText(text, format);
    scrollToTail(edit);
}

// the text of an output tab: a resize keeps the tail in view, the first show of the dock too
class OutputText : public QPlainTextEdit {
public:
    OutputText(QWidget* parent): QPlainTextEdit(parent) {}

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        bool tail = verticalScrollBar()->value() == verticalScrollBar()->maximum();
        QPlainTextEdit::resizeEvent(event);
        if (tail) scrollToTail(this);
    }
};

PluginDock::PluginDock(QWidget* parent):
    QDockWidget(tr("Plugins"), parent)
{
    setObjectName("pluginDock");
    QWidget* body = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    runsLayout = new QVBoxLayout();
    layout->addLayout(runsLayout);

    tabWidget = new QTabWidget(body);
    diagnosticsList = new QTreeWidget(tabWidget);
    diagnosticsList->setColumnCount(columnsCount);
    diagnosticsList->setHeaderLabels(QStringList() << tr("Severity") << tr("Rule") << tr("Element")
                                                   << tr("Line") << tr("Message") << tr("File"));
    diagnosticsList->header()->moveSection(columnFile, columnElement);
    diagnosticsList->setColumnHidden(columnFile, true);
    diagnosticsList->setRootIsDecorated(false);
    diagnosticsList->header()->setStretchLastSection(true);
    diagnosticsList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(diagnosticsList, &QTreeWidget::customContextMenuRequested, this, &PluginDock::slotDiagnosticMenu);
    tabWidget->addTab(diagnosticsList, tr("Diagnostics"));
    // the output tabs close, the Diagnostics stays
    tabWidget->setTabsClosable(true);
    tabWidget->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);
    tabWidget->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(tabWidget);
    setWidget(body);

    ticker.setInterval(TICK_MS);
    connect(&ticker, &QTimer::timeout, this, &PluginDock::slotTick);
    connect(diagnosticsList, &QTreeWidget::itemActivated, this, &PluginDock::slotItemActivated);
    connect(diagnosticsList, &QTreeWidget::itemClicked, this, &PluginDock::slotItemActivated);
    connect(tabWidget, &QTabWidget::tabCloseRequested, this, &PluginDock::slotTabCloseRequested);
    connect(tabWidget->tabBar(), &QWidget::customContextMenuRequested, this, &PluginDock::slotTabMenu);
}

QPlainTextEdit* PluginDock::output(const QString& pluginId) const
{
    return outputs.value(pluginId).text;
}

QPlainTextEdit* PluginDock::outputTab(const QString& pluginId)
{
    OutputTab& tab = outputs[pluginId];
    if (tab.text) return tab.text;
    // a closed tab comes back empty (EDIT-PLUG-35)
    tab.text = new OutputText(tabWidget);
    tab.text->setReadOnly(true);
    tab.text->setMaximumBlockCount(OUTPUT_BLOCK_LIMIT);
    tab.text->viewport()->installEventFilter(this);
    tab.text->viewport()->setMouseTracking(true);
    tab.text->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tab.text, &QWidget::customContextMenuRequested, this, [this, pluginId](const QPoint& pos) {
        QMenu* menu = createOutputMenu(pluginId);
        if (!menu) return;
        menu->exec(output(pluginId)->viewport()->mapToGlobal(pos));
        delete menu;
    });
    int index = tabWidget->addTab(tab.text, tr("%1 output").arg(tab.name));
    tabWidget->setTabToolTip(index, pluginId);
    return tab.text;
}

QString PluginDock::pluginIdOf(const QWidget* tab) const
{
    for (QMap<QString, OutputTab>::const_iterator i = outputs.begin(); i != outputs.end(); i++) {
        if (tab && i.value().text == tab) return i.key();
    }
    return QString();
}

void PluginDock::slotTabCloseRequested(int index)
{
    if (PluginSessionTab* tab = qobject_cast<PluginSessionTab*>(tabWidget->widget(index))) {
        // a session tab closes only after its session (EDIT-PLUG-42)
        if (tab->isRunning()) return;
        tabWidget->removeTab(index);
        tab->deleteLater();
        return;
    }
    QString id = pluginIdOf(tabWidget->widget(index));
    if (id.isEmpty()) return;
    QPlainTextEdit* text = outputs[id].text;
    outputs[id].text = nullptr;
    tabWidget->removeTab(index);
    text->deleteLater();
}

void PluginDock::slotTabMenu(const QPoint& pos)
{
    QString id = pluginIdOf(tabWidget->widget(tabWidget->tabBar()->tabAt(pos)));
    if (id.isEmpty()) return;
    QMenu* menu = createOutputMenu(id);
    if (!menu) return;
    menu->exec(tabWidget->tabBar()->mapToGlobal(pos));
    delete menu;
}

QMenu* PluginDock::createOutputMenu(const QString& pluginId)
{
    QPlainTextEdit* text = output(pluginId);
    if (!text) return nullptr;
    QMenu* menu = text->createStandardContextMenu();
    menu->addSeparator();
    QAction* save = menu->addAction(tr("Save to File..."));
    QAction* clear = menu->addAction(tr("Clear..."));
    bool empty = text->document()->isEmpty();
    save->setEnabled(!empty);
    clear->setEnabled(!empty);
    connect(save, &QAction::triggered, this, [this, pluginId]() { askSave(pluginId); });
    connect(clear, &QAction::triggered, this, [this, pluginId]() { askClear(pluginId); });
    return menu;
}

void PluginDock::clearOutput(const QString& pluginId)
{
    if (QPlainTextEdit* text = output(pluginId)) text->clear();
}

bool PluginDock::saveOutput(const QString& pluginId, const QString& path, QString* error) const
{
    QPlainTextEdit* text = output(pluginId);
    QFile file(path);
    QByteArray data = text ? text->toPlainText().toUtf8() : QByteArray();
    if (!data.isEmpty()) data += '\n';
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text) || file.write(data) != data.size()) {
        if (error) *error = tr("Cannot write %1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
        return false;
    }
    return true;
}

void PluginDock::askClear(const QString& pluginId)
{
    QMessageBox::StandardButton answer =
        QMessageBox::question(this, tr("Clear the output"),
                              tr("Clear the %1 output?").arg(outputs.value(pluginId).name),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) clearOutput(pluginId);
}

void PluginDock::askSave(const QString& pluginId)
{
    const OutputTab& tab = outputs[pluginId];
    QDir folder(tab.folder.isEmpty() ? QDir::homePath() : tab.folder);
    QString path = QFileDialog::getSaveFileName(this, tr("Save the %1 output").arg(tab.name),
                                                folder.filePath(pluginId + OUTPUT_FILE_SUFFIX),
                                                tr("Text files (*.txt)"));
    if (path.isEmpty()) return;
    QString error;
    if (!saveOutput(pluginId, path, &error)) QMessageBox::warning(this, tr("Save the output"), error);
}

QPushButton* PluginDock::cancelButton(PluginRunner* run) const
{
    if (!rows.contains(run)) return nullptr;
    const Row& row = rows[run];
    return row.controls ? row.controls->stopButton() : row.cancel;
}

PluginSessionControls* PluginDock::sessionControls(PluginRunner* run) const
{
    return rows.contains(run) ? rows[run].controls : nullptr;
}

PluginSessionTab* PluginDock::sessionTab(PluginRunner* run) const
{
    return rows.contains(run) ? rows[run].tab : nullptr;
}

void PluginDock::runStarted(PluginRunner* run, EditorDocument* doc)
{
    const PluginDescriptor& plugin = run->plugin().descriptor;
    QString id = plugin.id;
    OutputTab& tab = outputs[id];
    tab.name = plugin.name.isEmpty() ? id : plugin.name;
    tab.folder = doc && doc->hasFile() ? QFileInfo(doc->filePath()).absolutePath() : QString();
    Row row;
    row.title = QString("%1: %2").arg(run->plugin().descriptor.name, run->action().label);
    if (PluginSession* session = run->session()) {
        // a session: its controls replace Cancel, its tab holds the history (EDIT-PLUG-42)
        row.controls = new PluginSessionControls(run, row.title, widget());
        row.widget = row.controls;
        row.tab = new PluginSessionTab(run, doc, tabWidget);
        int index = tabWidget->addTab(row.tab, tr("%1 session").arg(doc ? doc->title() : row.title));
        tabWidget->setTabToolTip(index, row.title);
        connect(row.controls, &PluginSessionControls::asking, this, [this]() {
            if (!qApp->property("batchMode").toBool()) {
                show();
                raise();
            }
        });
        connect(row.tab, &PluginSessionTab::elementActivated, this, &PluginDock::diagnosticActivated);
        connect(row.tab, &PluginSessionTab::message, this, [this, id](const QString& text, bool isError) {
            append(id, text, isError);
        });
        connect(session, &PluginSession::logLine, this, [this, id](const QString& text, bool isError) {
            append(id, text, isError);
        });
    } else {
        row.widget = new QWidget(widget());
        QHBoxLayout* h = new QHBoxLayout(row.widget);
        h->setContentsMargins(4, 0, 4, 0);
        row.label = new QLabel(tr("%1: running").arg(row.title), row.widget);
        row.cancel = new QPushButton(tr("Cancel"), row.widget);
        h->addWidget(row.label, 1);
        h->addWidget(row.cancel);
        QPointer<PluginRunner> guard(run);
        connect(row.cancel, &QPushButton::clicked, this, [guard]() { if (guard) guard->cancel(); });
    }
    runsLayout->addWidget(row.widget);
    rows.insert(run, row);
    connect(run, &PluginRunner::output, this, [this, id](const QString& text, bool isError) {
        QString t = text;
        if (t.endsWith('\n')) t.chop(1);
        if (!t.isEmpty()) append(id, t, isError);
    });
    append(id, doc ? QString("== %1 - %2").arg(row.title, doc->title()) : QString("== %1").arg(row.title),
           false);
    tabWidget->setCurrentWidget(row.tab ? static_cast<QWidget*>(row.tab) : output(id));
    for (const PluginMetaNote& note: run->result().metaNotes) {
        switch (note.kind) {
        case PluginMetaNote::metaSet:
            append(id, tr("%1 is set to %2").arg(note.key, note.value), false);
            break;
        case PluginMetaNote::metaKept:
            append(id, tr("%1 is kept as %2; the plugin declares %3").arg(note.key, note.value, note.declared),
                   false);
            break;
        case PluginMetaNote::constantWritten:
            append(id, tr("%1/ %2 is written: %3").arg(note.key, note.value, note.declared), false);
            break;
        case PluginMetaNote::constantSkipped:
            append(id, tr("%1/ %2 is not written: the program is read-only").arg(note.key, note.value), false);
            break;
        default:
            append(id, tr("%1 is not set: the document has no state machine or is read-only").arg(note.key),
                   false);
            break;
        }
    }
    ticker.start();
    // the dock comes with the first run; the batch mode never shows it
    if (!qApp->property("batchMode").toBool()) show();
}

void PluginDock::append(const QString& pluginId, const QString& text, bool isError)
{
    QTextCharFormat format;
    if (isError) format.setForeground(Qt::darkRed);
    appendLine(outputTab(pluginId), text, format);
}

void PluginDock::appendTool(const QString& id, const QString& name, const QString& text, bool isError)
{
    outputs[id].name = name;
    append(id, text, isError);
    tabWidget->setCurrentWidget(outputs[id].text);
    if (!qApp->property("batchMode").toBool()) show();
}

void PluginDock::appendLink(const QString& pluginId, const QString& text, const QString& path)
{
    QTextCharFormat format;
    format.setAnchor(true);
    format.setAnchorHref(path);
    format.setForeground(palette().link());
    format.setFontUnderline(true);
    format.setToolTip(QDir::toNativeSeparators(path));
    appendLine(outputTab(pluginId), text, format);
}

bool PluginDock::eventFilter(QObject* watched, QEvent* event)
{
    QPlainTextEdit* edit = qobject_cast<QPlainTextEdit*>(watched->parent());
    if (!edit || (event->type() != QEvent::MouseButtonRelease && event->type() != QEvent::MouseMove)) {
        return QDockWidget::eventFilter(watched, event);
    }
    QMouseEvent* mouse = static_cast<QMouseEvent*>(event);
    QString href = edit->anchorAt(mouse->pos());
    if (event->type() == QEvent::MouseMove) {
        edit->viewport()->setCursor(href.isEmpty() ? Qt::IBeamCursor : Qt::PointingHandCursor);
    } else if (mouse->button() == Qt::LeftButton && !href.isEmpty() && !edit->textCursor().hasSelection()) {
        emit fileActivated(href);
    }
    return QDockWidget::eventFilter(watched, event);
}

void PluginDock::slotTick()
{
    for (QMap<PluginRunner*, Row>::const_iterator i = rows.begin(); i != rows.end(); i++) {
        if (i.value().controls) {
            i.value().controls->tick(i.key()->elapsedMs());
            continue;
        }
        qint64 s = i.key()->elapsedMs() / 1000;
        i.value().label->setText(tr("%1: running %2:%3").arg(i.value().title)
                                 .arg(s / 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0')));
    }
}

void PluginDock::runFinished(PluginRunner* run, EditorDocument* doc)
{
    if (rows.contains(run)) {
        Row row = rows.take(run);
        // the session tab keeps its history until it is closed (EDIT-PLUG-42)
        if (row.tab) row.tab->finish();
        row.widget->deleteLater();
    }
    if (rows.isEmpty()) ticker.stop();
    const PluginResult& r = run->result();
    QString id = run->plugin().descriptor.id;
    switch (r.state) {
    case PluginResult::stateDone:
        append(id, r.exitCode >= 0 ? tr("done, exit code %1").arg(r.exitCode) : tr("done"), false);
        break;
    case PluginResult::stateCancelled:
        append(id, tr("cancelled"), true);
        break;
    default:
        append(id, tr("failed: %1").arg(r.error), true);
        break;
    }
    // the documents of an open result, the opened ones linked to their tabs (EDIT-PLUG-65)
    for (const PluginOpenFile& f: r.openFiles) {
        QString path = QDir::toNativeSeparators(f.path);
        if (f.tab >= 0) appendLink(id, tr("opened %1", "plugin file").arg(path), f.path);
        else append(id, tr("not opened %1: %2", "plugin file").arg(path, f.error), true);
    }
    if (r.state != PluginResult::stateDone) return;
    // a file the editor opens is a link (docs/MODES.md, Plugins)
    for (const PluginFileChange& f: r.files) {
        QString line = (f.isNew ? tr("new %1", "plugin file") : tr("changed %1", "plugin file")).arg(f.path);
        QString path = QDir(r.outdir).filePath(f.path);
        if (isDocumentFile(path)) appendLink(id, line, path);
        else append(id, line, false);
    }
    if (r.diagnostics.isEmpty() && run->action().result != PluginAction::resultDiagnostics) return;
    showDiagnostics(r.diagnostics, doc);
}

QString PluginDock::fixText(const QString& rule, const QString& subject)
{
    if (rule == RULE_CONSTANTS) return tr("Write the Constants");
    if (subject.isEmpty()) return QString();
    if (rule == RULE_UNDECLARED) return tr("Declare %1 in Global Initialization").arg(subject);
    if (rule == RULE_NOWHERE) return tr("Describe %1 in the Data").arg(subject);
    return QString();
}

QString PluginDock::currentFinding(QString* file) const
{
    const QTreeWidgetItem* item = diagnosticsList->currentItem();
    if (!item) return QString();
    *file = item->data(columnRule, Qt::UserRole + 1).toString();
    QStringList lines;
    for (int column = 0; column < diagnosticsList->columnCount(); column++) {
        if (item->text(column).isEmpty()) continue;
        lines << QString("%1: %2").arg(diagnosticsList->headerItem()->text(column), item->text(column));
    }
    return lines.join('\n');
}

void PluginDock::slotDiagnosticMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = diagnosticsList->itemAt(pos);
    if (!item) return;
    const QString rule = item->text(columnRule), subject = item->data(columnRule, Qt::UserRole).toString();
    const QString text = fixText(rule, subject);
    if (text.isEmpty()) return;
    QMenu menu(this);
    QAction* fix = menu.addAction(text);
    if (menu.exec(diagnosticsList->viewport()->mapToGlobal(pos)) != fix) return;
    emit fixRequested(rule, subject, item->data(columnRule, Qt::UserRole + 1).toString(),
                      item->data(columnMessage, Qt::UserRole).toString());
}

void PluginDock::showDiagnostics(const QList<PluginDiagnostic>& diagnostics, EditorDocument* doc,
                                 const QString& folder)
{
    // the findings of this run replace the previous ones
    diagnosticsList->clear();
    disconnect(documentChanged);
    diagnosticsDocument = doc;
    stale = false;
    bool files = false;
    for (const PluginDiagnostic& d: diagnostics) {
        QTreeWidgetItem* item = new QTreeWidgetItem(diagnosticsList);
        if (!d.file.isEmpty()) {
            files = true;
            item->setText(columnFile, QDir::toNativeSeparators(folder.isEmpty() ? d.file
                                                                                : QDir(folder).relativeFilePath(d.file)));
            item->setData(columnFile, Qt::UserRole, d.file);
        }
        item->setText(columnSeverity, severityText(d.severity));
        item->setText(columnRule, d.rule);
        item->setText(columnElement, d.element.isEmpty() ? QString() :
                      (d.linked ? d.element : tr("%1 (absent)").arg(d.element)));
        if (d.line > 0) {
            item->setText(columnLine, d.column > 0 ? QString("%1:%2").arg(d.line).arg(d.column)
                                                   : QString::number(d.line));
            item->setData(columnLine, Qt::UserRole, d.line);
            item->setData(columnLine, Qt::UserRole + 1, d.column);
        }
        item->setText(columnMessage, d.message);
        if (d.linked) item->setData(columnElement, Qt::UserRole, d.element);
        // what a fix takes: the name, the file and the element as written
        item->setData(columnRule, Qt::UserRole, d.subject);
        item->setData(columnRule, Qt::UserRole + 1, d.file.isEmpty() && doc ? doc->filePath() : d.file);
        item->setData(columnMessage, Qt::UserRole, d.element);
    }
    diagnosticsList->setColumnHidden(columnFile, !files);
    if (files) diagnosticsList->resizeColumnToContents(columnFile);
    tabWidget->setTabText(tabWidget->indexOf(diagnosticsList),
                          tr("Diagnostics %1").arg(diagnostics.size()));
    if (!diagnostics.isEmpty()) tabWidget->setCurrentWidget(diagnosticsList);
    if (doc) {
        documentChanged = connect(doc->undoStack(), &QUndoStack::indexChanged,
                                  this, &PluginDock::slotDocumentChanged);
    }
}

void PluginDock::slotDocumentChanged()
{
    markStale();
}

void PluginDock::markStale()
{
    // the findings describe the document as it was (EDIT-PLUG-15)
    if (stale) return;
    stale = true;
    disconnect(documentChanged);
    for (int i = 0; i < diagnosticsList->topLevelItemCount(); i++) {
        QTreeWidgetItem* item = diagnosticsList->topLevelItem(i);
        // a finding of another file waits for an edit of that file
        if (item->data(columnFile, Qt::UserRole).toString().isEmpty()) markStale(item);
    }
}

void PluginDock::markStale(QTreeWidgetItem* item)
{
    for (int c = 0; c < columnsCount; c++) item->setForeground(c, QBrush(Qt::gray));
}

void PluginDock::fileEdited(const QString& file)
{
    if (file.isEmpty()) return;
    for (int i = 0; i < diagnosticsList->topLevelItemCount(); i++) {
        QTreeWidgetItem* item = diagnosticsList->topLevelItem(i);
        if (item->data(columnFile, Qt::UserRole).toString() == file) markStale(item);
    }
}

void PluginDock::slotItemActivated(QTreeWidgetItem* item, int)
{
    if (!item) return;
    QString file = item->data(columnFile, Qt::UserRole).toString();
    if (!file.isEmpty()) {
        emit findingActivated(file, item->data(columnElement, Qt::UserRole).toString(),
                              item->data(columnLine, Qt::UserRole).toInt(),
                              item->data(columnLine, Qt::UserRole + 1).toInt());
        return;
    }
    if (!diagnosticsDocument) return;
    QString id = item->data(columnElement, Qt::UserRole).toString();
    if (!id.isEmpty()) {
        emit diagnosticActivated(diagnosticsDocument.data(), id);
        return;
    }
    // a line of a diagram is one of its file, not of the canvas
    int line = item->data(columnLine, Qt::UserRole).toInt();
    int column = item->data(columnLine, Qt::UserRole + 1).toInt();
    if (line > 0 && diagnosticsDocument->source()->traits().text) emit lineActivated(diagnosticsDocument.data(), line, column);
}
