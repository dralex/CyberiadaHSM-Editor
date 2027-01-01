/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Models page of the Preferences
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

#ifndef CYBERIADA_MODELS_PAGE
#define CYBERIADA_MODELS_PAGE

#include <QWidget>
#include "llm_profiles.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QToolButton;
class UsageView;

// The profiles of the model servers (EDIT-LLM-1, docs/ASSISTANT.md): the page edits
// a copy, apply() stores it
class ModelsPage: public QWidget {
Q_OBJECT
public:
    explicit ModelsPage(QWidget* parent = nullptr);

    // the settings shown, the edits dropped
    void              load();
    void              apply();

private slots:
    void              showProfile(int row);
    void              fieldChanged();
    void              addProfile();
    void              copyProfile();
    void              deleteProfile();
    void              makeDefault();

private:
    struct Row {
        LlmProfile profile;
        // the name in the settings, empty for a new one
        QString    stored;
    };

    void              insertRow(const Row& row);
    void              updateList();
    void              updateKeyNote();
    void              updateUsage();

    QList<Row>        m_rows;
    int               m_default = 0;
    bool              m_filling = false;

    QListWidget*      m_list;
    QWidget*          m_form;
    QLineEdit*        m_name;
    QComboBox*        m_protocol;
    QLineEdit*        m_url;
    QLineEdit*        m_model;
    QLineEdit*        m_key;
    QLabel*           m_keyNote;
    QToolButton*      m_limits;
    QSpinBox*         m_maxTokens;
    QSpinBox*         m_contextSize;
    QComboBox*        m_instructions;
    QSpinBox*         m_timeout;
    QSpinBox*         m_requests;
    QLineEdit*        m_effort;
    QCheckBox*        m_pictures;
    QDoubleSpinBox*   m_priceInput;
    QDoubleSpinBox*   m_priceCached;
    QDoubleSpinBox*   m_priceOutput;
    QCheckBox*        m_keep;
    UsageView*        m_usage;
    QPushButton*      m_copy;
    QPushButton*      m_delete;
    QPushButton*      m_makeDefault;
};

#endif
