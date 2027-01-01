/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The contents of the Assistant dock (docs/ASSISTANT.md)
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

#include <QComboBox>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextDocumentFragment>
#include <QTextTable>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>

#include "assistant_view.h"
#include "dialogs/multilinetextdialog.h"
#include "elided_label.h"
#include "fontmanager.h"
#include "markdown_importer.h"
#include "markdown_objects.h"

#define NEXT_DELAY        500
#define INPUT_LINES       3
#define THOUSAND          1000
#define EXACT_LIMIT       100
#define VIEW_COLUMNS      52
#define PROFILE_COLUMNS   12
#define TITLE_LIMIT       40
#define BLOCK_COLUMNS     3
#define BLOCK_PADDING     3
#define MARGIN_LINES      0.4

#define ACTION_BLOCK      "block"
#define ACTION_USE        "use"
#define ACTION_EDIT       "edit"
#define ACTION_REMOVE     "remove"
#define ACTION_AGAIN      "again"
#define ACTION_LOG        "log"
#define ACTION_DIFF       "diff"
#define ACTION_APPLY      "apply"
#define ACTION_REJECT     "reject"
#define ACTION_MODELS     "models"

// the values of a call follow its document in the title
#define CARD_TITLE_END    ": "

namespace {

QString shortTitle(const QString& title)
{
    if (title.size() <= TITLE_LIMIT) return title;
    return title.left(TITLE_LIMIT / 2) + QChar(0x2026) + title.right(TITLE_LIMIT / 2 - 1);
}

// the values of a run the model gave, a parameter a line
QString cardTask(const AssistantCall& call)
{
    const QJsonObject values = QJsonDocument::fromJson(call.arguments.toUtf8()).object();
    QStringList lines;
    for (const QString& key: values.keys()) {
        if (key != "document") lines << key + ": " + values.value(key).toVariant().toString();
    }
    return lines.join('\n');
}

QString titleText(const AssistantBlock& block)
{
    return block.item ? block.title : AssistantTranscript::tr("Instructions");
}

} // namespace

AssistantTranscript::AssistantTranscript(QWidget* parent):
    QTextBrowser(parent), m_scheme("assistant-" + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    setOpenLinks(false);
    setUndoRedoEnabled(false);
    connect(this, &QTextBrowser::anchorClicked, this, &AssistantTranscript::activated);
}

QVariant AssistantTranscript::loadResource(int, const QUrl&)
{
    return QVariant();
}

QString AssistantTranscript::sizeText(int tokens)
{
    // "0.0k" would say that nothing is sent
    if (tokens < EXACT_LIMIT) return QString::number(tokens);
    return tr("%1k").arg(QLocale::c().toString(double(tokens) / THOUSAND, 'f', 1));
}

QString AssistantTranscript::stateText(const AssistantDialog& dialog, int message, int block)
{
    if (!dialog.isSent(message, block)) return tr("no longer sent");
    switch (dialog.messages.at(message).blocks.at(block).state) {
    case AssistantBlock::New:     return tr("new");
    case AssistantBlock::Changed: return tr("changed");
    case AssistantBlock::Same:    break;
    }
    return tr("same as before");
}

void AssistantTranscript::show(const AssistantDialog& dialog, bool running, bool again)
{
    m_dialog = dialog;
    m_running = running;
    m_again = again;
    render();
}

void AssistantTranscript::setOpen(int message, int block, bool open)
{
    if (open == isOpen(message, block)) return;
    const QPair<int, int> key(message, block);
    if (!m_toggled.remove(key)) m_toggled.insert(key);
    render();
}

bool AssistantTranscript::isOpen(int message, int block) const
{
    const QList<AssistantCall>& calls = m_dialog.messages.at(message).calls;
    const bool first = block < calls.size() && (calls.at(block).isOpen() || calls.at(block).canStart() || !calls.at(block).question.isEmpty());
    return first != m_toggled.contains(qMakePair(message, block));
}

void AssistantTranscript::changeEvent(QEvent* event)
{
    QTextBrowser::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) render();
}

void AssistantTranscript::addText(const QString& text)
{
    const bool atEnd = verticalScrollBar()->value() == verticalScrollBar()->maximum();
    m_dialog.messages.last().text += text;
    if (m_waiting) {
        render();
        return;
    }
    QTextCursor cursor(document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text);
    if (atEnd) verticalScrollBar()->setValue(verticalScrollBar()->maximum());
}

void AssistantTranscript::addLine(QTextCursor& cursor, const QString& text, const QTextCharFormat& format)
{
    if (!document()->isEmpty()) cursor.insertBlock(QTextBlockFormat());
    cursor.insertText(text, format);
}

void AssistantTranscript::addLink(QTextCursor& cursor, const QString& text, const QString& action)
{
    QTextCharFormat link;
    link.setAnchor(true);
    link.setAnchorHref(address(action));
    link.setForeground(palette().color(QPalette::Link));
    cursor.insertText(text, link);
    cursor.insertText("  ", QTextCharFormat());
}

void AssistantTranscript::addMarkdown(QTextCursor& cursor, const QString& text, bool sent)
{
    QTextDocument answer;
    answer.setDefaultFont(document()->defaultFont());
    const QColor color = palette().color(sent ? QPalette::Active : QPalette::Disabled, QPalette::Text);
    setMarkdownColors(&answer, color, palette().color(QPalette::Base));
    importMarkdown(&answer, text, QString());
    if (!sent) {
        QTextCharFormat grey;
        grey.setForeground(color);
        QTextCursor all(&answer);
        all.select(QTextCursor::Document);
        all.mergeCharFormat(grey);
    }
    cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    cursor.insertFragment(QTextDocumentFragment(&answer));
    cursor.movePosition(QTextCursor::End);
}

void AssistantTranscript::addBlocks(QTextCursor& cursor, int message)
{
    const QList<AssistantBlock>& blocks = m_dialog.messages.at(message).blocks;
    QList<Row> rows;
    for (int i = 0; i < blocks.size(); i++) {
        rows << Row{titleText(blocks.at(i)), m_dialog.shownBlock(message, i).text, stateText(m_dialog, message, i),
                    m_dialog.isSent(message, i), QList<QPair<QString, QString>>()};
    }
    addTable(cursor, message, rows);
}

QString AssistantTranscript::callState(const AssistantCall& call)
{
    switch (call.state) {
    case AssistantCall::Done:     return QString();
    case AssistantCall::Failed:   return call.card ? tr("failed") : tr("refused");
    case AssistantCall::Offered:  return tr("proposed");
    case AssistantCall::Started:  return call.question.isEmpty() ? tr("running") : tr("asks");
    case AssistantCall::Proposed: {
        QStringList parts(call.outdated ? tr("outdated") : tr("proposed"));
        if (!call.earlier.isEmpty()) parts << tr("%n edit(s)", nullptr, call.earlier.size() + 1);
        if (call.problems) parts << tr("%n new problem(s)", nullptr, call.problems);
        return parts.join(", ");
    }
    case AssistantCall::Joined:   return tr("in the draft");
    case AssistantCall::Applied:  return tr("applied");
    case AssistantCall::Rejected: return tr("rejected");
    case AssistantCall::Running:  return tr("running");
    case AssistantCall::Replaced: break;
    }
    return tr("replaced");
}

void AssistantTranscript::addCalls(QTextCursor& cursor, int message)
{
    const QList<AssistantCall>& calls = m_dialog.messages.at(message).calls;
    QList<Row> rows;
    for (int i = 0; i < calls.size(); i++) {
        const AssistantCall& c = calls.at(i);
        Row row{(c.name + " " + c.title).trimmed(), QString(), callState(c), m_dialog.isSent(message), QList<QPair<QString, QString>>()};
        // what came of it; of an edit then the operations, a line each
        row.text = c.sentText();
        const QJsonArray operations = QJsonDocument::fromJson(c.arguments.toUtf8()).object().value("operations").toArray();
        if (!operations.isEmpty()) row.text += "\n";
        for (const QJsonValue& o: operations) {
            row.text += "\n" + QString::fromUtf8(QJsonDocument(o.toObject()).toJson(QJsonDocument::Compact));
        }
        if (c.name == ASSISTANT_TOOL_CREATE && operations.isEmpty()) {
            row.text += "\n\n" + QJsonDocument::fromJson(c.arguments.toUtf8()).object().value("text").toString();
        }
        if (operations.isEmpty() && c.name == ASSISTANT_TOOL_EDIT) row.text += "\n\n" + c.arguments;
        const QString place = QString("/%1/%2").arg(message).arg(i);
        if (c.state == AssistantCall::Proposed && !m_running) {
            if (c.isOpen()) row.links << qMakePair(tr("[Show Diff]"), ACTION_DIFF + place) << qMakePair(tr("[Apply]"), ACTION_APPLY + place);
            row.links << qMakePair(tr("[Reject]"), ACTION_REJECT + place);
        }
        if (c.card) {
            // for the user: the question or the outcome, else the task; the sent text is for the model
            row.title = c.name + " " + c.title.section(CARD_TITLE_END, 0, 0);
            row.text = c.question.isEmpty() ? c.text : c.question;
            if (row.text.isEmpty()) row.text = cardTask(c);
            if (c.canStart() && !m_running) {
                row.links << qMakePair(tr("[Run...]"), ASSISTANT_CARD_RUN + place) << qMakePair(tr("[Reject]"), ACTION_REJECT + place);
            }
            if (c.state == AssistantCall::Started) {
                if (!c.question.isEmpty()) row.links << qMakePair(tr("[Answer...]"), ASSISTANT_CARD_ANSWER + place);
                row.links << qMakePair(tr("[Stop]"), ASSISTANT_CARD_STOP + place);
            }
        }
        rows << row;
    }
    addTable(cursor, message, rows);
}

void AssistantTranscript::addTable(QTextCursor& cursor, int message, const QList<Row>& rows)
{
    if (rows.isEmpty()) return;
    QTextTableFormat format;
    format.setBorder(0);
    format.setCellSpacing(0);
    format.setCellPadding(BLOCK_PADDING);
    format.setLeftMargin(fontMetrics().height());
    int row = 0, count = rows.size();
    for (int i = 0; i < rows.size(); i++) count += (isOpen(message, i) ? 1 : 0) + (rows.at(i).links.isEmpty() ? 0 : 1);
    QTextTable* table = cursor.insertTable(count, BLOCK_COLUMNS, format);
    QTextCharFormat grey, code;
    grey.setForeground(palette().color(QPalette::Disabled, QPalette::Text));
    // as in a text tab
    code.setFont(FontManager::instance().editorFont());
    for (int i = 0; i < rows.size(); i++) {
        const bool open = isOpen(message, i);
        const Row& r = rows.at(i);
        const QTextCharFormat plain = r.sent ? QTextCharFormat() : grey;
        QTextCursor cell = table->cellAt(row, 0).firstCursorPosition();
        addLink(cell, open ? "[-]" : "[+]", QString(ACTION_BLOCK "/%1/%2").arg(message).arg(i));
        cell.insertText(r.title, plain);
        table->cellAt(row, 1).firstCursorPosition().insertText(sizeText(AssistantContext::tokens(r.text)), plain);
        table->cellAt(row, 2).firstCursorPosition().insertText(r.state, plain);
        row++;
        if (open) {
            table->mergeCells(row, 0, 1, BLOCK_COLUMNS);
            QTextCharFormat text = code;
            if (!r.sent) text.setForeground(grey.foreground());
            table->cellAt(row, 0).firstCursorPosition().insertText(r.text, text);
            row++;
        }
        if (r.links.isEmpty()) continue;
        table->mergeCells(row, 0, 1, BLOCK_COLUMNS);
        cell = table->cellAt(row, 0).firstCursorPosition();
        for (const QPair<QString, QString>& link: r.links) addLink(cell, link.first, link.second);
        row++;
    }
    cursor.movePosition(QTextCursor::End);
}

void AssistantTranscript::addSummary(QTextCursor& cursor, int message)
{
    const AssistantMessage& m = m_dialog.messages.at(message);
    int count = 0;
    for (int i = 0; i < m.until; i++) count += m_dialog.messages.at(i).kind == AssistantMessage::Summary ? 0 : 1;
    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);
    addLine(cursor, tr("Summary of the messages 1-%1, made by the model:").arg(count), bold);
    if (m_running && message == m_dialog.messages.size() - 1) {
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        addComing(cursor, m.text);
        return;
    }
    if (!m.text.isEmpty()) addMarkdown(cursor, m.text, !m.used || message == m_dialog.summaryInUse());
    if (!m.error.isEmpty()) addLine(cursor, m.error, bold);
    cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    const QString number = QString("/%1").arg(message);
    if (!m.used && m.error.isEmpty()) addLink(cursor, tr("[Use]"), ACTION_USE + number);
    if (m.error.isEmpty()) addLink(cursor, tr("[Edit]"), ACTION_EDIT + number);
    addLink(cursor, m.used ? tr("[Remove]") : tr("[Discard]"), ACTION_REMOVE + number);
    if (m.log) addLink(cursor, tr("[Server Log]"), QString(ACTION_LOG "/%1").arg(m.log));
    if (m.used) cursor.insertText(tr("in use, the messages 1-%1 are no longer sent").arg(count));
}

// the text of the answer that comes; a model may think for long before its first word
void AssistantTranscript::addComing(QTextCursor& cursor, const QString& text)
{
    QTextCharFormat format;
    m_waiting = text.isEmpty();
    format.setFontItalic(m_waiting);
    cursor.insertText(m_waiting ? tr("Waiting for the answer...") : text, format);
}

void AssistantTranscript::render()
{
    QScrollBar* bar = verticalScrollBar();
    const int place = bar->value();
    const bool atEnd = place == bar->maximum();
    clear();
    m_waiting = false;
    installMarkdownObjects(document());
    QTextCursor cursor(document());
    QTextCharFormat bold, italic;
    bold.setFontWeight(QFont::Bold);
    italic.setFontItalic(true);
    const QColor grey = palette().color(QPalette::Disabled, QPalette::Text);
    for (int i = 0; i < m_dialog.messages.size(); i++) {
        const AssistantMessage& m = m_dialog.messages.at(i);
        const bool last = i == m_dialog.messages.size() - 1;
        const bool sent = m_dialog.isSent(i);
        if (m.kind == AssistantMessage::Summary) {
            addSummary(cursor, i);
            continue;
        }
        QTextBlockFormat paragraph;
        if (i) paragraph.setTopMargin(fontMetrics().height() * MARGIN_LINES);
        if (i) cursor.insertBlock(paragraph, QTextCharFormat());
        QTextCharFormat who = bold;
        if (!sent) who.setForeground(grey);
        if (m.kind == AssistantMessage::User) {
            cursor.insertText(tr("You: "), who);
            QTextCharFormat text;
            if (!sent) text.setForeground(grey);
            cursor.insertText(m.text, text);
            addBlocks(cursor, i);
            continue;
        }
        // the answers of one message are one
        const bool first = !i || m_dialog.messages.at(i - 1).kind != AssistantMessage::Answer;
        if (first) cursor.insertText(tr("Assistant:"), who);
        if (last && m_running) {
            if (first) cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
            addComing(cursor, m.text);
            continue;
        }
        if (!m.text.isEmpty()) addMarkdown(cursor, m.text, sent);
        if (m.stopped) addLine(cursor, tr("Stopped."), italic);
        if (m.truncated) {
            addLine(cursor, tr("The answer is cut: it reached the limit of the tokens of an answer."), italic);
        }
        if (!m.error.isEmpty()) addLine(cursor, tr("Failed: %1").arg(m.error), italic);
        addCalls(cursor, i);
        if (m.text.isEmpty() && m.error.isEmpty() && !m.stopped && m.calls.isEmpty()) addLine(cursor, tr("The answer has no text."), italic);
        if (!m.log && !(last && m_again)) continue;
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        if (last && m_again) addLink(cursor, tr("[Send Again]"), ACTION_AGAIN);
        if (m.log) addLink(cursor, tr("[Server Log]"), QString(ACTION_LOG "/%1").arg(m.log));
    }
    bar->setValue(atEnd ? bar->maximum() : place);
}

void AssistantTranscript::activated(const QUrl& url)
{
    if (url.scheme() != m_scheme) {
        emit linkActivated(url);
        return;
    }
    const QStringList parts = url.path().split('/');
    const QString& action = parts.first();
    const int message = parts.value(1).toInt();
    if (action == ACTION_BLOCK) {
        const int block = parts.value(2).toInt();
        setOpen(message, block, !isOpen(message, block));
    } else if (action == ACTION_USE) {
        emit summaryUsed(message);
    } else if (action == ACTION_EDIT) {
        emit summaryEdited(message);
    } else if (action == ACTION_REMOVE) {
        emit summaryRemoved(message);
    } else if (action == ACTION_AGAIN) {
        emit againRequested();
    } else if (action == ACTION_LOG) {
        emit logRequested(message);
    } else if (action == ACTION_DIFF) {
        emit diffRequested(message, parts.value(2).toInt());
    } else if (action == ACTION_APPLY) {
        emit applyRequested(message, parts.value(2).toInt());
    } else if (action == ACTION_REJECT) {
        emit rejectRequested(message, parts.value(2).toInt());
    } else {
        emit cardRequested(action, message, parts.value(2).toInt());
    }
}

void AssistantTranscript::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu* menu = createStandardContextMenu(event->pos());
    const QUrl url(anchorAt(event->pos()));
    const QStringList parts = url.path().split('/');
    if (url.scheme() == m_scheme && parts.first() == ACTION_BLOCK) {
        const int item = m_dialog.messages.value(parts.value(1).toInt()).blocks.value(parts.value(2).toInt()).item;
        const AssistantItem* owner = item ? m_dialog.item(item) : nullptr;
        if (owner && !owner->removed && !m_running) {
            QAction* first = menu->actions().value(0);
            QAction* remove = new QAction(tr("Send No More"), menu);
            menu->insertAction(first, remove);
            menu->insertSeparator(first);
            connect(remove, &QAction::triggered, this, [this, item]() { emit itemRemoved(item); });
        }
    }
    menu->exec(event->globalPos());
    delete menu;
}

AssistantLimitBar::AssistantLimitBar(QWidget* parent):
    NoticeBar(parent), m_summarize(addButton(tr("Summarize..."))), m_new(addButton(tr("New Dialog with This Context")))
{
    m_label->setWordWrap(true);
}

void AssistantLimitBar::setNotice(const QString& text)
{
    m_label->setText(text);
    setVisible(!text.isEmpty());
}

AssistantView::AssistantView(AssistantLoop* loop, QWidget* parent):
    QWidget(parent), m_loop(loop)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto tool = [this](const char* name, const QString& text) {
        QToolButton* button = new QToolButton(this);
        button->setObjectName(name);
        button->setText(text);
        button->setAutoRaise(true);
        return button;
    };
    auto button = [this](const char* name, const QString& text) {
        QPushButton* b = new QPushButton(text, this);
        b->setObjectName(name);
        b->setAutoDefault(false);
        return b;
    };

    QHBoxLayout* top = new QHBoxLayout();
    layout->addLayout(top);
    m_new = tool("assistantNewButton", tr("New"));
    m_new->setToolTip(tr("New dialog"));
    m_new->setPopupMode(QToolButton::InstantPopup);
    top->addWidget(m_new);
    m_profiles = new QComboBox(this);
    m_profiles->setObjectName("assistantProfileBox");
    m_profiles->setToolTip(tr("The model that answers"));
    m_profiles->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_profiles->setMinimumContentsLength(PROFILE_COLUMNS);
    top->addWidget(m_profiles, 1);
    m_mode = new QComboBox(this);
    m_mode->setObjectName("assistantModeBox");
    // in the order of AssistantDialog::Mode
    m_mode->addItems(QStringList() << tr("Ask") << tr("Review") << tr("Direct"));
    m_mode->setItemData(AssistantDialog::Ask, tr("The model changes nothing"), Qt::ToolTipRole);
    m_mode->setItemData(AssistantDialog::Review, tr("The changes wait until you apply them"), Qt::ToolTipRole);
    m_mode->setItemData(AssistantDialog::Direct, tr("The changes are made at once, undo returns them"), Qt::ToolTipRole);
    m_mode->setToolTip(tr("What the model may do with the documents"));
    top->addWidget(m_mode);
    m_history = tool("assistantHistoryButton", tr("History"));
    m_history->setToolTip(tr("The earlier dialogs"));
    top->addWidget(m_history);

    QHBoxLayout* context = new QHBoxLayout();
    layout->addLayout(context);
    m_context = new QLabel(this);
    m_context->setObjectName("assistantContext");
    m_context->setTextFormat(Qt::RichText);
    m_context->setWordWrap(true);
    m_context->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_context->setMargin(fontMetrics().averageCharWidth() / 2);
    context->addWidget(m_context, 1);
    m_add = tool("assistantAddButton", "+");
    m_add->setToolTip(tr("Add to the dialog"));
    m_add->setPopupMode(QToolButton::InstantPopup);
    context->addWidget(m_add, 0, Qt::AlignTop);
    m_project = tool("assistantProjectButton", tr("Extend to Project"));
    m_project->hide();
    context->addWidget(m_project, 0, Qt::AlignTop);

    m_transcript = new AssistantTranscript(this);
    m_transcript->setObjectName("assistantTranscript");
    layout->addWidget(m_transcript, 1);
    m_limitBar = new AssistantLimitBar(this);
    m_limitBar->setObjectName("assistantLimitBar");
    layout->addWidget(m_limitBar);
    m_note = new QLabel(this);
    m_note->setObjectName("assistantNote");
    m_note->setWordWrap(true);
    m_note->setMargin(fontMetrics().averageCharWidth() / 2);
    m_note->hide();
    layout->addWidget(m_note);

    QHBoxLayout* next = new QHBoxLayout();
    layout->addLayout(next);
    m_nextLabel = new ElidedLabel("assistantNext", this);
    next->addWidget(m_nextLabel, 1);
    m_showRequest = button("assistantRequestButton", tr("Show Request"));
    next->addWidget(m_showRequest);

    QHBoxLayout* message = new QHBoxLayout();
    layout->addLayout(message);
    m_input = new QPlainTextEdit(this);
    m_input->setObjectName("assistantInput");
    m_input->setPlaceholderText(tr("Message: Return sends, Shift+Return starts a new line"));
    m_input->setTabChangesFocus(true);
    m_input->setFixedHeight(m_input->fontMetrics().lineSpacing() * INPUT_LINES +
                            2 * (m_input->frameWidth() + int(m_input->document()->documentMargin())));
    m_input->installEventFilter(this);
    message->addWidget(m_input, 1);
    m_send = button("assistantSendButton", tr("Send"));
    message->addWidget(m_send, 0, Qt::AlignBottom);

    QHBoxLayout* bottom = new QHBoxLayout();
    layout->addLayout(bottom);
    m_totals = new ElidedLabel("assistantTotals", this);
    bottom->addWidget(m_totals, 1);
    m_stop = button("assistantStopButton", tr("Stop"));
    bottom->addWidget(m_stop);

    m_timer.setSingleShot(true);
    m_timer.setInterval(NEXT_DELAY);
    connect(&m_timer, &QTimer::timeout, this, &AssistantView::updateNext);
    connect(m_send, &QPushButton::clicked, this, &AssistantView::send);
    connect(m_stop, &QPushButton::clicked, m_loop, &AssistantLoop::stop);
    connect(m_showRequest, &QPushButton::clicked, this, &AssistantView::requestShown);
    connect(m_history, &QToolButton::clicked, this, &AssistantView::historyRequested);
    connect(m_input, &QPlainTextEdit::textChanged, this, [this]() {
        updateButtons();
        scheduleNext();
    });
    connect(m_profiles, QOverload<int>::of(&QComboBox::activated), this,
            [this](int index) { emit profileChosen(m_profiles->itemText(index)); });
    connect(m_mode, QOverload<int>::of(&QComboBox::activated), this,
            [this](int index) { m_loop->setMode(AssistantDialog::Mode(index)); });
    connect(m_project, &QToolButton::clicked, this, &AssistantView::extendRequested);
    connect(m_context, &QLabel::linkActivated, this, [this](const QString& link) {
        if (link == ACTION_MODELS) emit modelsRequested();
        else if (!m_loop->isRunning()) m_loop->removeItem(link.toInt());
    });
    connect(m_limitBar->summarizeButton(), &QPushButton::clicked, this, &AssistantView::summaryRequested);
    connect(m_limitBar->newButton(), &QPushButton::clicked, this, &AssistantView::newWithContextRequested);
    connect(m_transcript, &AssistantTranscript::itemRemoved, m_loop, &AssistantLoop::removeItem);
    // each of them draws the messages again: after the click
    connect(m_transcript, &AssistantTranscript::summaryUsed, this,
            [this](int message) { m_loop->useSummary(message, true); }, Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::summaryRemoved, m_loop, &AssistantLoop::removeSummary,
            Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::summaryEdited, this, &AssistantView::editSummary,
            Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::againRequested, this, &AssistantView::againRequested,
            Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::diffRequested, this, &AssistantView::diffRequested, Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::applyRequested, this, &AssistantView::applyRequested, Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::rejectRequested, this, &AssistantView::rejectRequested, Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::cardRequested, this, &AssistantView::cardRequested, Qt::QueuedConnection);
    connect(m_transcript, &AssistantTranscript::logRequested, this, &AssistantView::logRequested);
    connect(m_transcript, &AssistantTranscript::linkActivated, this, &AssistantView::linkActivated);
    connect(m_loop, &AssistantLoop::changed, this, &AssistantView::updateDialog);
    connect(m_loop, &AssistantLoop::textAdded, m_transcript, &AssistantTranscript::addText);
    updateDialog();
}

QSize AssistantView::sizeHint() const
{
    return QSize(fontMetrics().averageCharWidth() * VIEW_COLUMNS, QWidget::sizeHint().height());
}

QString AssistantView::nextText() const
{
    return m_nextLabel->fullText();
}

QString AssistantView::noteText() const
{
    return m_note->isHidden() ? QString() : m_note->text();
}

void AssistantView::setProfiles(const QStringList& names, const QString& chosen)
{
    const QSignalBlocker blocker(m_profiles);
    m_profiles->clear();
    m_profiles->addItems(names);
    m_profiles->setCurrentIndex(names.indexOf(chosen));
    updateContext();
    updateButtons();
    scheduleNext();
}

void AssistantView::setNote(const QString& text)
{
    m_note->setText(text);
    m_note->setVisible(!text.isEmpty());
}

void AssistantView::setProject(const QString& title)
{
    m_project->setVisible(!title.isEmpty());
    m_project->setToolTip(tr("The model may read the files of the project %1").arg(title));
}

void AssistantView::setMessage(const QString& text)
{
    if (!text.isEmpty()) {
        m_input->setPlainText(text);
        m_input->moveCursor(QTextCursor::End);
    }
    m_input->setFocus();
}

void AssistantView::updateContext()
{
    QStringList items;
    if (!m_profiles->count()) {
        items << QString("<a href=\"" ACTION_MODELS "\">%1</a>").arg(tr("No model is set up: Models..."));
    }
    const QList<AssistantItem> context = m_loop->dialog().context();
    for (const AssistantItem& i: context) {
        // a name is not cut by the end of a line
        QString title = shortTitle(i.title).toHtmlEscaped().replace(' ', "&nbsp;").replace('-', "&#8209;");
        items << title + QString("&nbsp;<a href=\"%1\" style=\"text-decoration:none\">&times;</a>").arg(i.key);
    }
    if (context.isEmpty() && m_profiles->count()) items << tr("No documents are given to the model").toHtmlEscaped();
    m_context->setText(items.join(" &nbsp; "));
}

void AssistantView::updateButtons()
{
    const bool running = m_loop->isRunning();
    m_send->setEnabled(!running && m_profiles->count() && !m_input->toPlainText().trimmed().isEmpty());
    m_stop->setEnabled(running);
    m_new->setEnabled(!running);
    m_history->setEnabled(!running);
    m_profiles->setEnabled(!running && m_profiles->count());
    m_add->setEnabled(!running);
    m_mode->setEnabled(!running);
    m_project->setEnabled(!running);
}

void AssistantView::updateDialog()
{
    const AssistantDialog& d = m_loop->dialog();
    if (d.id != m_shownDialog) {
        m_shownDialog = d.id;
        m_transcript->closeBlocks();
        setNote(QString());
    }
    m_mode->setCurrentIndex(d.mode);
    m_transcript->show(d, m_loop->isRunning(), m_loop->canAskAgain());
    QString totals = tr("%1 in, %2 out, %n request(s)", nullptr, d.requests)
        .arg(AssistantTranscript::sizeText(d.inputTokens), AssistantTranscript::sizeText(d.outputTokens));
    if (d.uncounted) totals += tr(", %n without a count", nullptr, d.uncounted);
    m_totals->setFullText(totals);
    m_totals->setToolTip(d.uncounted ? tr("The server tells the tokens at the end of an answer: those of a stopped one "
                                          "are not known") : QString());
    updateContext();
    updateButtons();
    scheduleNext();
}

void AssistantView::scheduleNext()
{
    if (isVisible()) m_timer.start();
}

void AssistantView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    scheduleNext();
}

void AssistantView::updateNext()
{
    if (m_loop->isRunning()) return;
    m_loop->refreshEdits();
    const AssistantLoop::Next next = m_loop->next(m_input->toPlainText());
    m_nextLabel->setFullText(next.error.isEmpty() ?
                             tr("Next request: %n part(s), about %1", nullptr, next.parts)
                             .arg(AssistantTranscript::sizeText(next.tokens)) : next.error);
    m_nextLabel->setToolTip(m_nextLabel->fullText());
    QString limit;
    if (m_loop->isNearLimit(next.tokens)) {
        const int size = m_loop->profile().contextSize;
        limit = size > 0 ? tr("This dialog takes about %1 of the %2 tokens of the model.")
                           .arg(AssistantTranscript::sizeText(next.tokens), AssistantTranscript::sizeText(size))
                         : tr("This dialog is too long for the model.");
    }
    m_limitBar->setNotice(limit);
    m_limitBar->summarizeButton()->setEnabled(m_loop->dialog().summaryLimit() > 0);
}

void AssistantView::send()
{
    if (m_send->isEnabled()) emit sendRequested(m_input->toPlainText());
}

void AssistantView::editSummary(int message)
{
    MultilineTextDialog dialog(tr("Summary"), tr("The text sent in place of the older messages"),
                               m_loop->dialog().messages.value(message).text, codeRoleNone, nullptr, this);
    if (dialog.exec() == QDialog::Accepted) m_loop->editSummary(message, dialog.text());
}

bool AssistantView::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        QKeyEvent* key = static_cast<QKeyEvent*>(event);
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && !(key->modifiers() & Qt::ShiftModifier)) {
            send();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
