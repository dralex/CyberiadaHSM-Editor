/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The name an author gives an event (docs/ARCH.md, The interface of a program)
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


#ifndef CYBERIADA_ALIAS_DIALOG
#define CYBERIADA_ALIAS_DIALOG

#include <functional>

#include <QDialog>
#include <QString>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

// Add Alias..., Rename... and Change Event... of the Interface dock (EDIT-PROJ-17): the reason
// against the name or the event is shown while typing
class AliasDialog: public QDialog {
Q_OBJECT
public:
    enum Kind { addAlias, renameAlias, changeEvent };
    // why the name cannot be given to the event, empty when it can
    typedef std::function<QString(const QString& name, const QString& event)> Problem;
    // the triggers of the event
    typedef std::function<int(const QString& event)> Triggers;

    AliasDialog(Kind kind, const QString& name, const QString& event, const QStringList& events,
                const Problem& problem, const Triggers& triggers, QWidget* parent = nullptr);

    QString      name() const;
    QString      event() const;
    // the triggers of the event take the alias
    bool         use() const;
    QString      problemText() const;

private:
    void         update();

    Problem      m_problem;
    Triggers     m_triggers;
    QLineEdit*   m_name;
    QComboBox*   m_event;
    QCheckBox*   m_use = nullptr;
    QLabel*      m_reason;
    QPushButton* m_accept;
};

#endif
