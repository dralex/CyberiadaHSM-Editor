/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The context row of a plugin dialog
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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

#ifndef PLUGIN_CONTEXT_BOX_H
#define PLUGIN_CONTEXT_BOX_H

#include <QWidget>

#include "plugin_context.h"

class QCheckBox;
class QComboBox;
class QListWidget;
class QPushButton;

// the documents a run gets (EDIT-PLUG-70): files added, taken from the dialog of the assistant or
// taken out, the project, and what the edits of a session do
class PluginContextBox : public QWidget {
    Q_OBJECT

public:
    // project: the folder and the name of the project of the document, empty without one
    PluginContextBox(const PluginContextChoice& choice, const QString& project, const QString& projectName,
                     bool edits, QWidget* parent = nullptr);

    PluginContextChoice choice() const;
    void                addItems(const QList<AssistantItem>& items);

    QListWidget*        list() const { return m_list; }
    QCheckBox*          projectBox() const { return m_project; }
    QComboBox*          modeBox() const { return m_mode; }
    QPushButton*        assistantButton() const { return m_assistant; }

signals:
    void                filesRequested();
    void                assistantRequested();

private:
    void                fill();

    QList<AssistantItem> m_items;
    QString              m_folder;
    QListWidget*         m_list;
    QPushButton*         m_assistant;
    QPushButton*         m_remove;
    QCheckBox*           m_project = nullptr;
    QComboBox*           m_mode = nullptr;
};

#endif
