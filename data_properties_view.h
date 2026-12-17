/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Properties dock of a data description: the whole file (EDIT-DATA-13)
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

#ifndef DATA_PROPERTIES_VIEW_H
#define DATA_PROPERTIES_VIEW_H

#include <QPointer>
#include <QWidget>

class DataDescription;
class DataStoresModel;
class DataView;

class DataPropertiesView: public QWidget {
Q_OBJECT
public:
    explicit DataPropertiesView(QWidget* parent = nullptr);

    // the one shown, nullptr for none
    void             setDescription(DataDescription* description);
    DataDescription* description() const;
    DataStoresModel* stores() const { return m_model; }
    DataView*        view() const { return m_view; }

signals:
    // a cell opened or closed, another one current
    void             stateChanged();

private:
    void             contextMenu(const QPoint& position);
    void             removeStore();

    QPointer<DataDescription> m_description;
    DataStoresModel*          m_model = nullptr;
    DataView*                 m_view = nullptr;
};

#endif
