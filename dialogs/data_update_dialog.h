/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The dialog of the data updated from the ontology (docs/DATA.md)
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

#ifndef CYBERIADA_DATA_UPDATE_DIALOG
#define CYBERIADA_DATA_UPDATE_DIALOG

#include <QDialog>
#include <QHash>

#include "ontology_symbols.h"

class DataCellDelegate;
class QComboBox;
class QLabel;
class QModelIndex;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// Project > Update Data... (EDIT-DATA-15, 16): the changes of the quantities and the new ones, a
// tick a row; the cells of a new quantity are edited as in the table
class DataUpdateDialog: public QDialog {
Q_OBJECT
public:
    enum ChangeColumn { changeQuantity = 0, changeName, changeNow, changeNew, changeSection, changeFile, changeColumns };
    enum NewColumn { newSymbol = 0, newId, newTitle, newKind, newValue, newUnit, newSection, newColumns };

    // files: read, the texts and the descriptions of the project; notice: shown when no row has
    // a reason to tell
    DataUpdateDialog(const QList<OntologyRow>& rows, const ProjectFiles& files, const QString& notice, QWidget* parent = nullptr);

    // the ticked rows in their order, the new ones as edited
    QList<OntologyRow> chosen() const;
    QTreeWidget*    changes() const { return m_changes; }
    QTreeWidget*    quantities() const { return m_new; }
    QComboBox*      target() const { return m_target; }
    QLabel*         status() const { return m_status; }
    QPushButton*    applyButton() const { return m_apply; }

    // a kind with its group: Constant: given
    static QString  kindText(const QString& kind);

protected:
    void            keyPressEvent(QKeyEvent* event) override;

private slots:
    void            changeEdited(QTreeWidgetItem* item, int column);
    void            quantityEdited(QTreeWidgetItem* item, int column);
    void            finish(QWidget* editor, int step);
    void            updateState();

private:
    void            fillChanges();
    void            fillQuantities();
    QTreeWidget*    makeTable(const QString& name, const QStringList& titles);
    void            fit(QTreeWidget* table, int rows);
    // the value cell of a variable is closed
    void            showKind(QTreeWidgetItem* item);
    void            openCell(const QModelIndex& cell);
    QModelIndex     nextCell(const QModelIndex& cell, int step) const;
    OntologyRow     quantity(int row) const;
    // why the row cannot be applied, empty when it can
    QString         problem(const OntologyRow& row) const;

    // the changes, the new quantities
    QList<OntologyRow>      m_rows;
    QList<OntologyRow>      m_added;
    // of the descriptions
    QHash<QString, QString> m_texts;
    QString                 m_notice;
    bool                    m_filling = false;
    QTreeWidget*            m_changes;
    QTreeWidget*            m_new;
    DataCellDelegate*       m_delegate;
    QComboBox*              m_target;
    QLabel*                 m_status;
    QPushButton*            m_apply;
};

#endif
