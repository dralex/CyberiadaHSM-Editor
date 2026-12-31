/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Plugin Parameter Dialog, generated from the parameters (docs/PLUGIN-API.md)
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

#ifndef PLUGIN_PARAMETER_DIALOG_H
#define PLUGIN_PARAMETER_DIALOG_H

#include <QDialog>
#include <QList>
#include <QMap>

#include "plugin_values.h"

class QComboBox;
class QDialogButtonBox;
class QLabel;
class QPushButton;

// a plugin dialog is as wide as its content, within this share of the screen (percent)
#define PLUGIN_DIALOG_SCREEN_SHARE 80

// the wanted width of a dialog, limited by the screen it opens on
int pluginDialogWidth(const QWidget* dialog, int wanted);

// the model profiles a dialog offers in place of the parameters of the llm block; without
// profiles these parameters are shown (EDIT-LLM-21)
struct PluginModels {
    // the field of a profile -> the parameter
    QMap<QString, QString> fields;
    QList<LlmProfile>      profiles;
    QString                defaultName;
    // empty for the default
    QString                chosen;

    bool isActive() const { return !fields.isEmpty() && !profiles.isEmpty(); }
};

// one widget per parameter type; a text parameter is a large box on top, the
// accept button waits for well-formed values and, unless requireValues is false
// (Settings...), for every required one (EDIT-PLUG-7)
class PluginParameterDialog : public QDialog {
    Q_OBJECT

public:
    // machines: the list of a machine parameter (EDIT-PLUG-66)
    PluginParameterDialog(const QString& title, const QList<const PluginParameter*>& parameters,
                          const PluginValues& values, const QString& acceptText,
                          QWidget* parent = nullptr, const QStringList& machines = QStringList(),
                          bool requireValues = true, const PluginModels& models = PluginModels());

    PluginValues values() const;
    // the editor widget of a parameter (the tests address it)
    QWidget*     editor(const QString& parameterId) const { return editors.value(parameterId); }
    // the documents of the run, above the buttons (EDIT-PLUG-70)
    void         addContext(QWidget* box);
    QPushButton* acceptButton() const { return runButton; }
    QComboBox*   modelBox() const { return modelCombo; }
    // the profile chosen, empty for the default
    QString      chosenModel() const;
    // the profiles changed while the dialog is open; the chosen one stays
    void         setModels(const PluginModels& models);

signals:
    void         modelsRequested();

private slots:
    void         updateAccept();

private:
    QWidget*     createEditor(const PluginParameter* parameter, const QString& value);
    QString      value(const PluginParameter* parameter) const;
    QWidget*     createModelRow();
    const LlmProfile* profile() const;

    // copies: the plugins may be scanned anew from the Preferences while the dialog is open
    QList<PluginParameter>        copies;
    QList<const PluginParameter*> parameters;
    QStringList                   machines;
    bool                          requireValues = true;
    QMap<QString, QWidget*>       editors;
    QPushButton*                  runButton = nullptr;
    PluginModels                  models;
    // the parameters the profile fills, without a widget
    QStringList                   filled;
    QComboBox*                    modelCombo = nullptr;
    QLabel*                       modelNote = nullptr;
};

#endif
