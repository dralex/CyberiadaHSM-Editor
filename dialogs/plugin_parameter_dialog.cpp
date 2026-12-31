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

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <climits>

#include "plugin_parameter_dialog.h"
#include "code_highlighter.h"
#include "fontmanager.h"

// the lines of a text box before it scrolls
#define TEXT_BOX_LINES 8
// the least width of the dialog and the room around a field value, in characters
#define DIALOG_COLUMNS  72
#define FIELD_MARGIN_COLUMNS 8

int pluginDialogWidth(const QWidget* dialog, int wanted)
{
    const QWidget* anchor = dialog->parentWidget() ? dialog->parentWidget() : dialog;
    QScreen* screen = QGuiApplication::screenAt(anchor->mapToGlobal(anchor->rect().center()));
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return wanted;
    return qMin(wanted, screen->availableGeometry().width() * PLUGIN_DIALOG_SCREEN_SHARE / 100);
}

PluginParameterDialog::PluginParameterDialog(const QString& title,
                                             const QList<const PluginParameter*>& list,
                                             const PluginValues& values, const QString& acceptText,
                                             QWidget* parent, const QStringList& machines,
                                             bool requireValues, const PluginModels& models):
    QDialog(parent), machines(machines), requireValues(requireValues)
{
    for (const PluginParameter* p: list) copies.append(*p);
    for (const PluginParameter& p: qAsConst(copies)) parameters.append(&p);
    if (models.isActive()) filled = models.fields.values();
    setWindowTitle(title);
    QVBoxLayout* layout = new QVBoxLayout(this);
    // the text boxes come first, the short fields form the form below them
    for (const PluginParameter* p: parameters) {
        if (p->type != PluginParameter::typeText) continue;
        QLabel* label = new QLabel(p->label, this);
        label->setToolTip(p->description);
        layout->addWidget(label);
        layout->addWidget(createEditor(p, values.value(p->id)));
    }
    QFormLayout* form = new QFormLayout();
    // the fields take the dialog width on every platform style
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for (const PluginParameter* p: parameters) {
        if (p->type == PluginParameter::typeText) continue;
        if (filled.contains(p->id)) {
            // one list stands for them, at the place of the first
            if (!modelCombo) {
                form->addRow(tr("Model"), createModelRow());
                modelNote = new QLabel(this);
                modelNote->setObjectName("modelNote");
                modelNote->setWordWrap(true);
                form->addRow(QString(), modelNote);
                setModels(models);
            }
            continue;
        }
        QWidget* editor = createEditor(p, values.value(p->id));
        QLabel* label = new QLabel(p->label, this);
        label->setToolTip(p->description);
        form->addRow(label, editor);
    }
    layout->addLayout(form);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    runButton = buttons->button(QDialogButtonBox::Ok);
    runButton->setText(acceptText);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateAccept();

    // wide enough for the longest label beside the longest value (a path, a server)
    QFontMetrics fm(font());
    int labels = 0;
    for (const QLabel* label: findChildren<QLabel*>()) {
        labels = qMax(labels, fm.horizontalAdvance(label->text()));
    }
    int wanted = fm.averageCharWidth() * DIALOG_COLUMNS;
    for (const QLineEdit* edit: findChildren<QLineEdit*>()) {
        wanted = qMax(wanted, labels + fm.horizontalAdvance(edit->text()) +
                              fm.averageCharWidth() * FIELD_MARGIN_COLUMNS);
    }
    resize(pluginDialogWidth(this, qMax(wanted, sizeHint().width())), sizeHint().height());
}

void PluginParameterDialog::addContext(QWidget* box)
{
    QVBoxLayout* column = static_cast<QVBoxLayout*>(layout());
    column->insertWidget(column->count() - 1, box);
    resize(width(), sizeHint().height());
}

QWidget* PluginParameterDialog::createModelRow()
{
    QWidget* field = new QWidget(this);
    QHBoxLayout* row = new QHBoxLayout(field);
    row->setContentsMargins(0, 0, 0, 0);
    modelCombo = new QComboBox(field);
    modelCombo->setObjectName("modelBox");
    row->addWidget(modelCombo, 1);
    QPushButton* edit = new QPushButton(tr("Models..."), field);
    edit->setObjectName("modelsButton");
    edit->setAutoDefault(false);
    row->addWidget(edit);
    connect(edit, &QPushButton::clicked, this, &PluginParameterDialog::modelsRequested);
    connect(modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PluginParameterDialog::updateAccept);
    return field;
}

void PluginParameterDialog::setModels(const PluginModels& list)
{
    models = list;
    if (!modelCombo) return;
    {
        QSignalBlocker blocker(modelCombo);
        modelCombo->clear();
        for (const LlmProfile& p: models.profiles) {
            const bool isDefault = p.name == models.defaultName;
            modelCombo->addItem(isDefault ? tr("%1 (default)").arg(p.name) : p.name, p.name);
            modelCombo->setItemData(modelCombo->count() - 1, QString("%1, %2").arg(p.model, p.url), Qt::ToolTipRole);
        }
        int at = modelCombo->findData(models.chosen);
        if (at < 0) at = modelCombo->findData(models.defaultName);
        modelCombo->setCurrentIndex(at);
    }
    if (runButton) updateAccept();
}

const LlmProfile* PluginParameterDialog::profile() const
{
    const int at = modelCombo ? modelCombo->currentIndex() : -1;
    return at >= 0 && at < models.profiles.size() ? &models.profiles.at(at) : nullptr;
}

QString PluginParameterDialog::chosenModel() const
{
    const LlmProfile* p = profile();
    return p && p->name != models.defaultName ? p->name : QString();
}

QWidget* PluginParameterDialog::createEditor(const PluginParameter* p, const QString& value)
{
    QWidget* editor = nullptr;
    QWidget* field = nullptr;
    if (p->machine) {
        // the machines of the document, any other name typed in (EDIT-PLUG-66)
        QComboBox* combo = new QComboBox(this);
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
        combo->addItems(machines);
        int at = combo->findText(value);
        if (at >= 0) combo->setCurrentIndex(at);
        else combo->setEditText(value);
        connect(combo, &QComboBox::currentTextChanged, this, &PluginParameterDialog::updateAccept);
        combo->setToolTip(p->description);
        editors.insert(p->id, combo);
        return combo;
    }
    switch (p->type) {
    case PluginParameter::typeText: {
        QPlainTextEdit* edit = new QPlainTextEdit(this);
        edit->setFont(FontManager::instance().font(fontRoleStateAction));
        edit->setMinimumHeight(edit->fontMetrics().lineSpacing() * TEXT_BOX_LINES);
        // highlighted by the editor's own rules (docs/PLUGIN-API.md, Parameters)
        bool markup = false;
        CodeMarkup m = CodeStyle::findMarkup(p->language, &markup);
        if (markup && m == codeMarkupMarkdown) {
            new CodeHighlighter(edit->document(), codeRoleMarkup, nullptr, codeMarkupMarkdown);
        } else if (const CodeLanguage* language = CodeStyle::instance().find(p->language)) {
            new CodeHighlighter(edit->document(), codeRoleFormalComment, language);
        }
        edit->setPlainText(value);
        connect(edit, &QPlainTextEdit::textChanged, this, &PluginParameterDialog::updateAccept);
        editor = field = edit;
        break;
    }
    case PluginParameter::typeInt: {
        QSpinBox* spin = new QSpinBox(this);
        spin->setRange(p->hasMin ? int(p->min) : INT_MIN, p->hasMax ? int(p->max) : INT_MAX);
        spin->setValue(value.toInt());
        editor = field = spin;
        break;
    }
    case PluginParameter::typeDouble: {
        QDoubleSpinBox* spin = new QDoubleSpinBox(this);
        spin->setDecimals(6);
        spin->setRange(p->hasMin ? p->min : -1e12, p->hasMax ? p->max : 1e12);
        spin->setValue(value.toDouble());
        editor = field = spin;
        break;
    }
    case PluginParameter::typeBool: {
        QCheckBox* check = new QCheckBox(this);
        check->setChecked(value == "true");
        editor = field = check;
        break;
    }
    case PluginParameter::typeEnum: {
        QComboBox* combo = new QComboBox(this);
        // the shown label is translated, the value goes to the plugin (EDIT-UI-4)
        for (int i = 0; i < p->choices.size(); i++) {
            combo->addItem(p->choiceLabels.value(i, p->choices.at(i)), p->choices.at(i));
        }
        int current = combo->findData(value);
        if (current >= 0) combo->setCurrentIndex(current);
        editor = field = combo;
        break;
    }
    case PluginParameter::typeFile:
    case PluginParameter::typeDir: {
        QLineEdit* edit = new QLineEdit(value, this);
        QToolButton* browse = new QToolButton(this);
        browse->setText("...");
        field = new QWidget(this);
        QHBoxLayout* row = new QHBoxLayout(field);
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(edit);
        row->addWidget(browse);
        connect(browse, &QToolButton::clicked, this, [this, p, edit]() {
            QString path;
            if (p->type == PluginParameter::typeDir) {
                path = QFileDialog::getExistingDirectory(this, p->label, edit->text());
            } else if (p->saveFile) {
                path = QFileDialog::getSaveFileName(this, p->label, edit->text(), p->filter);
            } else {
                path = QFileDialog::getOpenFileName(this, p->label, edit->text(), p->filter);
            }
            if (!path.isEmpty()) edit->setText(path);
        });
        connect(edit, &QLineEdit::textChanged, this, &PluginParameterDialog::updateAccept);
        editor = edit;
        break;
    }
    case PluginParameter::typeSecret: {
        // a reference to the key, never the key (EDIT-PLUG-10)
        QLineEdit* edit = new QLineEdit(value, this);
        edit->setPlaceholderText(tr("env:NAME or file:PATH"));
        edit->setValidator(new QRegularExpressionValidator(QRegularExpression("^(|env:.*|file:.*)$"), edit));
        connect(edit, &QLineEdit::textChanged, this, &PluginParameterDialog::updateAccept);
        editor = field = edit;
        break;
    }
    default: {
        QLineEdit* edit = new QLineEdit(value, this);
        connect(edit, &QLineEdit::textChanged, this, &PluginParameterDialog::updateAccept);
        editor = field = edit;
        break;
    }
    }
    editor->setToolTip(p->description);
    editors.insert(p->id, editor);
    return field;
}

QString PluginParameterDialog::value(const PluginParameter* p) const
{
    if (filled.contains(p->id)) {
        const LlmProfile* chosen = profile();
        return chosen ? chosen->field(models.fields.key(p->id)) : QString();
    }
    QWidget* editor = editors.value(p->id);
    if (p->machine) return static_cast<QComboBox*>(editor)->currentText();
    switch (p->type) {
    case PluginParameter::typeText:
        return static_cast<QPlainTextEdit*>(editor)->toPlainText();
    case PluginParameter::typeInt:
        return QString::number(static_cast<QSpinBox*>(editor)->value());
    case PluginParameter::typeDouble:
        return QString::number(static_cast<QDoubleSpinBox*>(editor)->value());
    case PluginParameter::typeBool:
        return static_cast<QCheckBox*>(editor)->isChecked() ? "true" : "false";
    case PluginParameter::typeEnum:
        return static_cast<QComboBox*>(editor)->currentData().toString();
    default:
        return static_cast<QLineEdit*>(editor)->text();
    }
}

PluginValues PluginParameterDialog::values() const
{
    PluginValues result;
    for (const PluginParameter* p: parameters) result.insert(p->id, value(p));
    return result;
}

void PluginParameterDialog::updateAccept()
{
    bool ok = true;
    QString note;
    for (const PluginParameter* p: parameters) {
        QString v = value(p);
        QString error;
        if (requireValues && p->required && v.isEmpty()) error = tr("the profile has no value for '%1'").arg(p->label);
        else if (pluginCheckValue(*p, v, &error)) continue;
        ok = false;
        // a field shows its own state; what the profile lacks is told
        if (note.isEmpty() && filled.contains(p->id)) note = error;
    }
    if (modelNote) {
        modelNote->setText(note);
        modelNote->setVisible(!note.isEmpty());
    }
    runButton->setEnabled(ok);
}
