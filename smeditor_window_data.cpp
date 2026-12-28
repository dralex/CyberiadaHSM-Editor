/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The main window: the table of a data description and its text as two tabs (EDIT-DATA-9)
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
#include <QClipboard>
#include <QFileInfo>
#include <QMessageBox>

#include "smeditor_window.h"
#include "code_editor.h"
#include "data_context.h"
#include "data_description.h"
#include "data_properties_view.h"
#include "data_view.h"
#include "project_files.h"
#include "project_root.h"
#include "quantity_symbols.h"
#include "record_document.h"
#include "records_document.h"
#include "record_properties_view.h"
#include "settings_manager.h"
#include "timing_log.h"

void CyberiadaSMEditorWindow::initDataTabs()
{
    m_dataProperties = new DataPropertiesView(this);
    m_dataProperties->setObjectName("dataProperties");
    m_dataProperties->hide();
    propertiesDockLayout->addWidget(m_dataProperties);
    // a value being typed there can be saved
    connect(m_dataProperties, &DataPropertiesView::stateChanged, this, [this]() {
        if (currentData()) updateDataActions();
        else if (currentText()) updateTextActions();
    });
    auto add = [this](const QString& name, const QString& text) {
        QAction* action = new QAction(text, this);
        action->setObjectName(name);
        menuDocument->insertAction(actionReadOnly, action);
        return action;
    };
    actionOpenAsTable = add("actionOpenAsTable", tr("Open as Table"));
    actionOpenAsText = add("actionOpenAsText", tr("Open as Text"));
    connect(actionOpenAsTable, &QAction::triggered, this, [this]() {
        QString error;
        openAsTable(&error);
    });
    connect(actionOpenAsText, &QAction::triggered, this, [this]() {
        QString error;
        openAsText(&error);
    });
}

QList<EditorDocument*> CyberiadaSMEditorWindow::sourceTabs() const
{
    QList<EditorDocument*> tabs, sources;
    for (EditorDocument* doc : documents) {
        if (sources.contains(doc->source())) continue;
        sources << doc->source();
        tabs << doc;
    }
    return tabs;
}

EditorDocument* CyberiadaSMEditorWindow::otherTab(const EditorDocument* doc) const
{
    for (EditorDocument* other : documents) {
        if (other != doc && other->source() == doc->source()) return other;
    }
    return nullptr;
}

// a document out of the list of the tabs; a text goes with the last of its tabs
void CyberiadaSMEditorWindow::deleteDocument(EditorDocument* doc)
{
    EditorDocument* source = doc->source();
    const bool used = otherTab(doc);
    if (source != doc) {
        doc->disconnect(this);
        delete doc;
    }
    if (used) return;
    source->undoStack()->disconnect(this);
    source->disconnect(this);
    delete source;
}

DataDocument* CyberiadaSMEditorWindow::tableOf(const TextDocument* text) const
{
    for (EditorDocument* doc : documents) {
        DataDocument* table = qobject_cast<DataDocument*>(doc);
        if (table && table->text() == text) return table;
    }
    return nullptr;
}

DataContext CyberiadaSMEditorWindow::dataContext(const DataModel& model, const QString& file) const
{
    TimedStep step("data context");
    // its own project, whatever tab is active
    const QString root = file.isEmpty() ? QString() : projectRoot(file);
    return DataContext::read(projectFiles(), root.isEmpty() ? ProjectModel() : ProjectModel::read(root), model, file);
}

DataDocument* CyberiadaSMEditorWindow::showTable(TextDocument* text)
{
    DataDocument* table = tableOf(text);
    if (!table) {
        table = new DataDocument(text, [this](const DataModel& model, const QString& file) {
            return dataContext(model, file);
        }, this);
        connect(table, &DataDocument::viewChanged, this, [this, table]() { if (table == active) updateDataActions(); });
        connect(table, &DataDocument::showErrorRequested, this, [this, table]() { showDataError(table); }, Qt::QueuedConnection);
        // after the click: another tab takes the place of the view
        connect(table, &DataDocument::programActivated, this,
                [this](const DataProgram& p) { slotFindingActivated(p.file, p.element, 0, 0); }, Qt::QueuedConnection);
        connect(table, &DataDocument::calibrateRequested, this,
                [this](const QString& quantity) { calibrate(quantity, QString()); });
        connect(table->view(), &DataView::deleteRequested, this, &CyberiadaSMEditorWindow::slotDeleteElement);
        addTab(table);
    }
    setCurrentDocument(table);
    return table;
}

void CyberiadaSMEditorWindow::showText(TextDocument* text)
{
    // its table is open without it
    if (!documents.contains(text)) addTab(text);
    setCurrentDocument(text);
}

bool CyberiadaSMEditorWindow::openTable(const QString& path, QString* error)
{
    const QString file = QFileInfo(path).absoluteFilePath();
    TextDocument* text = findTextTab(file);
    if (!text) {
        // what is no data description, or cannot be read, opens as any text
        TextDocument* read = createTextDocument(modeForFile(file));
        if (!read->load(file, error) || !canCheckData(read) || !checkJson(read->text()).ok) {
            read->disconnect(this);
            delete read;
            return openFile(file, error);
        }
        EditorDocument* untitled = untitledTab();
        showTable(read);
        if (untitled) closeDocument(untitled, true);
        SettingsManager::instance().addRecentFile(file);
        return true;
    }
    if (!canCheckData(text)) return openFile(file, error);
    showTable(text);
    return true;
}

bool CyberiadaSMEditorWindow::openFileOrTable(const QString& path, QString* error)
{
    return modeForFile(path) == LANGUAGE_JSON ? openTable(path, error) : openFile(path, error);
}

bool CyberiadaSMEditorWindow::openAsTable(QString* error)
{
    commitPendingEdit();
    if (currentData()) return true;
    TextDocument* text = currentText();
    if (!canCheckData(text)) {
        *error = tr("the active tab is no data description");
        return false;
    }
    const int line = text->currentLine(), column = text->editor()->textCursor().positionInBlock() + 1;
    showTable(text)->showPlace(line, column);
    return true;
}

bool CyberiadaSMEditorWindow::openAsText(QString* error)
{
    commitPendingEdit();
    DataDocument* table = currentData();
    if (!table) {
        if (canCheckData(currentText())) return true;
        *error = tr("the active tab is no data description");
        return false;
    }
    int line = 0, column = 0;
    const bool placed = table->currentPlace(&line, &column);
    TextDocument* text = table->text();
    showText(text);
    if (placed) text->goToLine(line, column);
    return true;
}

void CyberiadaSMEditorWindow::updateQuantities()
{
    TextDocument* text = currentText();
    if (!text || text->mode() != MODE_MARKDOWN || !text->hasFile()) return;
    TimedStep step("quantities");
    text->setQuantities(QuantitySymbols::read(projectFiles(), project(), text->quantities()));
}

void CyberiadaSMEditorWindow::openQuantity(const QString& file, const QString& id)
{
    QString error;
    if (!openTable(file, &error)) {
        if (!qApp->property("batchMode").toBool()) {
            QMessageBox::warning(this, tr("Open"), tr("Cannot open %1:\n%2").arg(file, error));
        }
        return;
    }
    if (currentData()) showQuantity(currentData(), id);
}

void CyberiadaSMEditorWindow::showQuantity(DataDocument* table, const QString& id)
{
    const DataQuantity* quantity = table->data()->model().quantity(id);
    if (!quantity) return;
    int line = 0, column = 0;
    table->data()->model().place(quantity->position, &line, &column);
    table->showPlace(line, column);
}

void CyberiadaSMEditorWindow::showDataError(DataDocument* table)
{
    if (!documents.contains(table)) return;
    const JsonCheck error = table->data()->error();
    TextDocument* text = table->text();
    showText(text);
    text->goToLine(error.line, error.column);
}

bool CyberiadaSMEditorWindow::showInTable(DataDocument* table, int line, int column)
{
    if (!table || line <= 0) return false;
    setCurrentDocument(table);
    return table->showPlace(line, column);
}

bool CyberiadaSMEditorWindow::isCellOpen() const
{
    const DataDocument* table = currentData();
    const DataView* stores = m_dataProperties ? m_dataProperties->view() : nullptr;
    return (table && table->view()->openEditor()) || (stores && stores->openEditor());
}

void CyberiadaSMEditorWindow::updateDataTabActions()
{
    if (!actionOpenAsTable) return;
    const bool data = currentText() && canCheckData(currentText());
    actionOpenAsTable->setEnabled(data);
    actionOpenAsText->setEnabled(currentData());
}

void CyberiadaSMEditorWindow::updateDataProperties()
{
    if (!m_dataProperties) return;
    TextDocument* text = currentFileText();
    DataDescription* description = text && (currentData() || text->isDataDescription()) ? text->data() : nullptr;
    m_dataProperties->setDescription(description);
    m_dataProperties->setVisible(description);
    // of a Records tab: the selected one
    const RecordDocument* tab = currentRecord();
    const RecordsDocument* records = currentRecords();
    const RecordItem* item = records ? records->currentItem() : nullptr;
    m_recordProperties->setRecord(tab ? &tab->record() : item ? &item->record : nullptr);
    m_recordProperties->setVisible(tab || records);
    propertiesWidget->setVisible(!description && !tab && !records);
}

void CyberiadaSMEditorWindow::updateDataActions()
{
    DataDocument* table = currentData();
    const QList<QAction*> off = QList<QAction*>()
        << actionCut << actionPaste << actionCenterHorizontally << actionCenterVertically
        << actionReconstructGeometry << actionUpdateGeometry << actionDocumentProperties << actionExport
        << actionGeometry << actionRefresh << actionNextChange << actionPreviousChange << actionIgnoreWhitespace;
    for (QAction* action : off) action->setEnabled(false);
    actionGeometry->setChecked(false);
    actionIgnoreWhitespace->setChecked(false);
    for (QAction* tool : toolActMap) tool->setEnabled(false);
    updateArchTools(QString(), true);
    enableCanvasSwitches(false);
    actionCopy->setEnabled(table->view()->currentIndex().isValid());
    actionDeleteElement->setEnabled(table->canRemove());
    actionCheck->setEnabled(canCheckData(table->text()));
    // its text is compared
    actionCompare->setEnabled(true);
    actionSave->setEnabled((!table->isClean() || isCellOpen()) && !table->isReadOnly());
    actionSaveAs->setEnabled(true);
    updateModeActions();
    updateUndoActions();
    updatePluginActions();
}
