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

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QDir>
#include <QComboBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include "models_page.h"
#include "plugin_registry.h"
#include "settings_manager.h"
#include "usage_view.h"

#define TOKENS_MAX    1000000
#define TOKENS_STEP   1024
#define TIMEOUT_MAX   3600
#define REQUESTS_MAX  1000
#define CONTEXT_MAX   10000000
#define PRICE_MAX     100000
#define PRICE_DIGITS  4

ModelsPage::ModelsPage(QWidget* parent): QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    QLabel* about = new QLabel(tr("The servers of language models, used by the assistant and the plugins"), this);
    layout->addWidget(about);
    QHBoxLayout* columns = new QHBoxLayout();
    layout->addLayout(columns, 1);

    m_list = new QListWidget(this);
    m_list->setObjectName("modelsList");
    columns->addWidget(m_list, 1);

    m_form = new QWidget(this);
    columns->addWidget(m_form, 2);
    QVBoxLayout* right = new QVBoxLayout(m_form);
    right->setContentsMargins(0, 0, 0, 0);
    QFormLayout* form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    right->addLayout(form);
    auto line = [this](const char* name) {
        QLineEdit* edit = new QLineEdit(m_form);
        edit->setObjectName(name);
        connect(edit, &QLineEdit::textChanged, this, &ModelsPage::fieldChanged);
        return edit;
    };
    m_name = line("modelNameEdit");
    m_protocol = new QComboBox(m_form);
    m_protocol->setObjectName("modelProtocolBox");
    m_protocol->addItems(LlmProfile::protocols());
    connect(m_protocol, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ModelsPage::fieldChanged);
    m_url = line("modelUrlEdit");
    m_url->setPlaceholderText("https://api.example.com/v1");
    m_model = line("modelModelEdit");
    m_key = line("modelKeyEdit");
    // a reference to the key, never the key (EDIT-LLM-2)
    m_key->setPlaceholderText(tr("env:NAME or file:PATH"));
    m_key->setValidator(new QRegularExpressionValidator(QRegularExpression("^(|env:.*|file:.*)$"), m_key));
    m_keyNote = new QLabel(m_form);
    m_keyNote->setObjectName("modelKeyNote");
    form->addRow(tr("Name"), m_name);
    form->addRow(tr("Protocol"), m_protocol);
    form->addRow(tr("Server"), m_url);
    form->addRow(tr("Model"), m_model);
    form->addRow(tr("API key"), m_key);
    form->addRow(QString(), m_keyNote);

    m_limits = new QToolButton(m_form);
    m_limits->setObjectName("modelLimitsButton");
    m_limits->setText(tr("Limits and prices"));
    m_limits->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_limits->setAutoRaise(true);
    m_limits->setCheckable(true);
    m_limits->setArrowType(Qt::RightArrow);
    right->addWidget(m_limits);
    QWidget* limits = new QWidget(m_form);
    QFormLayout* limitsForm = new QFormLayout(limits);
    limitsForm->setContentsMargins(0, 0, 0, 0);
    auto spin = [this, limits](const char* name, int min, int max, int step) {
        QSpinBox* box = new QSpinBox(limits);
        box->setObjectName(name);
        box->setRange(min, max);
        box->setSingleStep(step);
        connect(box, QOverload<int>::of(&QSpinBox::valueChanged), this, &ModelsPage::fieldChanged);
        return box;
    };
    m_maxTokens = spin("modelTokensBox", 0, TOKENS_MAX, TOKENS_STEP);
    m_maxTokens->setSpecialValueText(tr("the server's own"));
    m_contextSize = spin("modelContextBox", 0, CONTEXT_MAX, TOKENS_STEP);
    m_contextSize->setSpecialValueText(tr("not known"));
    m_contextSize->setToolTip(tr("How much the model reads at once; a long dialog is warned of by it"));
    m_timeout = spin("modelTimeoutBox", 1, TIMEOUT_MAX, 10);
    m_timeout->setSuffix(tr(" s"));
    m_requests = spin("modelRequestsBox", 1, REQUESTS_MAX, 1);
    m_effort = line("modelEffortEdit");
    m_effort->setToolTip(tr("The reasoning effort as the server names it; empty: not sent"));
    m_pictures = new QCheckBox(tr("The model reads pictures"), limits);
    m_pictures->setObjectName("modelPicturesBox");
    connect(m_pictures, &QCheckBox::toggled, this, &ModelsPage::fieldChanged);
    limitsForm->addRow(tr("Tokens of an answer"), m_maxTokens);
    limitsForm->addRow(tr("Tokens of the context"), m_contextSize);
    limitsForm->addRow(tr("Timeout"), m_timeout);
    limitsForm->addRow(tr("Requests per message"), m_requests);
    limitsForm->addRow(tr("Effort"), m_effort);
    m_instructions = new QComboBox(limits);
    m_instructions->setObjectName("modelInstructionsBox");
    m_instructions->addItem(tr("The language of the message"), QString());
    m_instructions->addItem(tr("English"), "en");
    m_instructions->addItem(tr("Russian"), "ru");
    connect(m_instructions, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ModelsPage::fieldChanged);
    limitsForm->addRow(tr("Instructions"), m_instructions);
    limitsForm->addRow(QString(), m_pictures);
    auto price = [this, limits](const char* name) {
        QDoubleSpinBox* box = new QDoubleSpinBox(limits);
        box->setObjectName(name);
        box->setDecimals(PRICE_DIGITS);
        box->setRange(0, PRICE_MAX);
        box->setSpecialValueText(tr("not told"));
        box->setToolTip(tr("Of a million tokens, in any currency: for the cost below only"));
        connect(box, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelsPage::fieldChanged);
        return box;
    };
    m_priceInput = price("modelPriceInputBox");
    m_priceCached = price("modelPriceCachedBox");
    m_priceCached->setSpecialValueText(tr("as the input"));
    m_priceOutput = price("modelPriceOutputBox");
    limitsForm->addRow(tr("Price of the input"), m_priceInput);
    limitsForm->addRow(tr("Price of the cached input"), m_priceCached);
    limitsForm->addRow(tr("Price of the output"), m_priceOutput);
    limits->hide();
    right->addWidget(limits);
    right->addStretch(1);
    connect(m_limits, &QToolButton::toggled, this, [this, limits](bool on) {
        m_limits->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
        limits->setVisible(on);
    });

    QHBoxLayout* buttons = new QHBoxLayout();
    layout->addLayout(buttons);
    QPushButton* add = new QPushButton(tr("Add"), this);
    add->setObjectName("modelAddButton");
    m_copy = new QPushButton(tr("Copy"), this);
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setObjectName("modelDeleteButton");
    m_makeDefault = new QPushButton(tr("Make Default"), this);
    m_makeDefault->setObjectName("modelDefaultButton");
    for (QPushButton* button: { add, m_copy, m_delete, m_makeDefault }) {
        button->setAutoDefault(false);
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    m_usage = new UsageView(this);
    layout->addWidget(m_usage, 1);
    m_keep = new QCheckBox(tr("Keep the dialogs of the assistant"), this);
    m_keep->setObjectName("keepDialogsBox");
    m_keep->setToolTip(tr("In the folder .cyberiada/dialogs of the project or of the document, which git does not see; "
                          "a dialog without a file in %1. Off: nothing new is written, the files there stay.")
                       .arg(QDir::toNativeSeparators(SettingsManager::userDataFolder())));
    layout->addWidget(m_keep);
    connect(add, &QPushButton::clicked, this, &ModelsPage::addProfile);
    connect(m_copy, &QPushButton::clicked, this, &ModelsPage::copyProfile);
    connect(m_delete, &QPushButton::clicked, this, &ModelsPage::deleteProfile);
    connect(m_makeDefault, &QPushButton::clicked, this, &ModelsPage::makeDefault);
    connect(m_list, &QListWidget::currentRowChanged, this, &ModelsPage::showProfile);
    load();
}

void ModelsPage::load()
{
    LlmProfiles& profiles = LlmProfiles::instance();
    profiles.makeFirst(PluginRegistry::instance().entries());
    const QString byDefault = profiles.defaultName();
    m_rows.clear();
    m_default = 0;
    for (const LlmProfile& p: profiles.list()) {
        if (p.name == byDefault) m_default = m_rows.size();
        Row row;
        row.profile = p;
        row.stored = p.name;
        m_rows.append(row);
    }
    m_keep->setChecked(SettingsManager::instance().getKeepDialogs());
    updateList();
    updateUsage();
    m_list->setCurrentRow(m_rows.isEmpty() ? -1 : m_default);
    showProfile(m_list->currentRow());
}

void ModelsPage::apply()
{
    if (m_keep->isChecked() != SettingsManager::instance().getKeepDialogs()) {
        SettingsManager::instance().setKeepDialogs(m_keep->isChecked());
    }
    // no profile was ever made and none is added: the first one may still be
    if (m_rows.isEmpty() && LlmProfiles::instance().list().isEmpty()) return;
    QList<LlmProfile> list;
    for (const Row& row: m_rows) list.append(row.profile);
    LlmProfiles::completeNames(&list);
    QMap<QString, QString> renamed;
    for (int i = 0; i < m_rows.size(); i++) {
        Row& row = m_rows[i];
        if (!row.stored.isEmpty() && row.stored != list.at(i).name) renamed.insert(row.stored, list.at(i).name);
        row.profile.name = row.stored = list.at(i).name;
    }
    LlmProfiles::instance().store(list, list.isEmpty() ? QString() : list.at(m_default).name, renamed);
    updateList();
    showProfile(m_list->currentRow());
}

void ModelsPage::updateList()
{
    const QSignalBlocker blocker(m_list);
    const int current = m_list->currentRow();
    m_list->clear();
    for (int i = 0; i < m_rows.size(); i++) {
        const LlmProfile& p = m_rows.at(i).profile;
        const QString name = p.name.trimmed().isEmpty() ? p.model : p.name;
        m_list->addItem(i == m_default ? tr("%1 (default)").arg(name) : name);
    }
    m_list->setCurrentRow(qMin(current, m_rows.size() - 1));
}

void ModelsPage::showProfile(int row)
{
    const bool found = row >= 0 && row < m_rows.size();
    const LlmProfile p = found ? m_rows.at(row).profile : LlmProfile();
    m_filling = true;
    m_name->setText(p.name);
    m_protocol->setCurrentIndex(qMax(0, m_protocol->findText(p.protocol)));
    m_url->setText(p.url);
    m_model->setText(p.model);
    m_key->setText(p.key);
    m_maxTokens->setValue(p.maxTokens);
    m_contextSize->setValue(p.contextSize);
    m_instructions->setCurrentIndex(qMax(0, m_instructions->findData(p.instructions)));
    m_timeout->setValue(p.timeout);
    m_requests->setValue(p.requests);
    m_effort->setText(p.effort);
    m_pictures->setChecked(p.pictures);
    m_priceInput->setValue(p.priceInput);
    m_priceCached->setValue(p.priceCached);
    m_priceOutput->setValue(p.priceOutput);
    m_filling = false;
    m_form->setEnabled(found);
    m_copy->setEnabled(found);
    m_delete->setEnabled(found);
    m_makeDefault->setEnabled(found && row != m_default);
    updateKeyNote();
}

void ModelsPage::fieldChanged()
{
    const int row = m_list->currentRow();
    if (m_filling || row < 0 || row >= m_rows.size()) return;
    LlmProfile& p = m_rows[row].profile;
    p.name = m_name->text();
    p.protocol = m_protocol->currentText();
    p.url = m_url->text().trimmed();
    p.model = m_model->text().trimmed();
    p.key = m_key->text().trimmed();
    p.maxTokens = m_maxTokens->value();
    p.contextSize = m_contextSize->value();
    p.instructions = m_instructions->currentData().toString();
    p.timeout = m_timeout->value();
    p.requests = m_requests->value();
    p.effort = m_effort->text().trimmed();
    p.pictures = m_pictures->isChecked();
    const bool priced = p.priceInput != m_priceInput->value() || p.priceCached != m_priceCached->value() ||
        p.priceOutput != m_priceOutput->value();
    p.priceInput = m_priceInput->value();
    p.priceCached = m_priceCached->value();
    p.priceOutput = m_priceOutput->value();
    if (priced) updateUsage();
    updateList();
    updateKeyNote();
}

void ModelsPage::updateUsage()
{
    QList<LlmProfile> profiles;
    for (const Row& row: m_rows) profiles << row.profile;
    m_usage->setProfiles(profiles);
}

// whether the key can be read, never the key
void ModelsPage::updateKeyNote()
{
    const QString key = m_key->text().trimmed();
    QString note;
    if (key.isEmpty()) {
        note = tr("no key: a local server");
    } else if (!LlmProfile::isKeyReference(key)) {
        note = tr("env:NAME or file:PATH");
    } else if (key.startsWith("env:")) {
        note = qEnvironmentVariableIsEmpty(key.mid(4).toLocal8Bit().constData()) ? tr("the variable is not set")
                                                                                : tr("the variable is set");
    } else {
        note = QFileInfo(key.mid(5)).isReadable() ? tr("the file is found") : tr("the file cannot be read");
    }
    m_keyNote->setText(m_form->isEnabled() ? note : QString());
}

void ModelsPage::insertRow(const Row& row)
{
    m_rows.append(row);
    updateList();
    m_list->setCurrentRow(m_rows.size() - 1);
    showProfile(m_list->currentRow());
    m_name->setFocus();
    m_name->selectAll();
}

void ModelsPage::addProfile()
{
    Row row;
    row.profile.name = tr("New model");
    insertRow(row);
}

void ModelsPage::copyProfile()
{
    const int at = m_list->currentRow();
    if (at < 0) return;
    Row row;
    row.profile = m_rows.at(at).profile;
    row.profile.name = tr("%1 copy").arg(row.profile.name);
    insertRow(row);
}

void ModelsPage::deleteProfile()
{
    const int at = m_list->currentRow();
    if (at < 0) return;
    m_rows.removeAt(at);
    if (at == m_default) m_default = 0;
    else if (at < m_default) m_default--;
    updateList();
    showProfile(m_list->currentRow());
}

void ModelsPage::makeDefault()
{
    if (m_list->currentRow() < 0) return;
    m_default = m_list->currentRow();
    updateList();
    showProfile(m_default);
}
