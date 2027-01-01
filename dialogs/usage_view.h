/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The use of the models on the Models page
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

#ifndef CYBERIADA_USAGE_VIEW
#define CYBERIADA_USAGE_VIEW

#include <QWidget>

#include "llm_profiles.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;
struct LlmSpent;

// the requests, the tokens and the cost of a period (EDIT-LLM-30): a row a model with its total, the askers under it,
// the total of all the models at the end
class UsageView: public QWidget {
Q_OBJECT
public:
    explicit UsageView(QWidget* parent = nullptr);

    // with the prices; of two profiles of one model the first with prices counts
    void         setProfiles(const QList<LlmProfile>& profiles);
    void         fill();

    QTreeWidget* tree() const { return m_tree; }
    QComboBox*   periodBox() const { return m_period; }

private:
    const LlmProfile* profileOf(const QString& server, const QString& model) const;
    void              setNumbers(class QTreeWidgetItem* item, const LlmSpent& spent, double cost, bool known, bool whole);
    void              reset();

    QList<LlmProfile> m_profiles;
    QComboBox*        m_period;
    QTreeWidget*      m_tree;
    QLabel*           m_note;
    QPushButton*      m_reset;
};

#endif
