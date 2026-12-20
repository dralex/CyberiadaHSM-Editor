/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The new port dialog: the id and the use of a pin of a board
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

#ifndef CYBERIADA_NEW_PORT_DIALOG
#define CYBERIADA_NEW_PORT_DIALOG

#include <functional>

#include <QDialog>
#include <QList>
#include <QPair>

class QAbstractButton;
class QButtonGroup;
class QLabel;
class QLineEdit;
class QPushButton;

// what a pin can be for: a port driver of the platform (EDIT-ARCH-34)
struct PortUse {
    QString type;
    QString title;
    // of the driver
    QString description;
    // why it cannot be now, empty when it can
    QString problem;
};

// a double click on a pin: the port is made by the dialog, a refusal shown in it
class NewPortDialog: public QDialog {
Q_OBJECT
public:
    typedef std::function<bool(const QString& id, const QString& type, QString* error)> Create;

    // note: who else uses the pin, empty for nobody
    NewPortDialog(const QString& pin, const QString& id, const QList<PortUse>& uses, const QString& note,
                  const Create& create, QWidget* parent = nullptr);

    QString         id() const;
    QString         use() const;
    QString         errorText() const;

private slots:
    void            tryCreate();
    void            updateButtons();

private:
    QLineEdit*      m_id;
    QButtonGroup*   m_uses;
    QLabel*         m_error;
    QPushButton*    m_add;
    Create          m_create;
};

#endif
