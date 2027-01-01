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

#ifndef ASSISTANT_VIEW_H
#define ASSISTANT_VIEW_H

#include <QPair>
#include <QSet>
#include <QTextBrowser>
#include <QTimer>
#include <QWidget>

#include "assistant_loop.h"
#include "notice_bar.h"

// of a card, in its links and in cardRequested()
#define ASSISTANT_CARD_RUN    "run"
#define ASSISTANT_CARD_STOP   "stop"
#define ASSISTANT_CARD_ANSWER "answer"

class ElidedLabel;
class QComboBox;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QTextCursor;
class QTextTable;
class QToolButton;

// the messages of a dialog with their blocks, each opened by its [+] (EDIT-LLM-9); the answers
// are drawn as Markdown, nothing they name is loaded
class AssistantTranscript: public QTextBrowser {
Q_OBJECT
public:
    explicit AssistantTranscript(QWidget* parent = nullptr);

    // drawn again, the scroll kept, or at the end when it was there
    void                  show(const AssistantDialog& dialog, bool running, bool again);
    // to the end of the last answer while it comes
    void                  addText(const QString& text);
    // a proposal is open at first, the other blocks are closed
    void                  setOpen(int message, int block, bool open);
    bool                  isOpen(int message, int block) const;
    void                  closeBlocks() { m_toggled.clear(); }

    // the address of a link of the transcript itself: use/3
    QString               address(const QString& action) const { return m_scheme + ":" + action; }
    static QString        stateText(const AssistantDialog& dialog, int message, int block);
    static QString        callState(const AssistantCall& call);
    // 0.9k
    static QString        sizeText(int tokens);

    QVariant              loadResource(int type, const QUrl& name) override;

signals:
    // of an item: taken out of the context by the menu of its block
    void                  itemRemoved(int item);
    void                  summaryUsed(int message);
    void                  summaryEdited(int message);
    void                  summaryRemoved(int message);
    void                  againRequested();
    void                  logRequested(int log);
    // of a proposal (EDIT-LLM-19)
    void                  diffRequested(int message, int call);
    void                  applyRequested(int message, int call);
    void                  rejectRequested(int message, int call);
    // of a card (EDIT-LLM-38): run, stop or answer
    void                  cardRequested(const QString& action, int message, int call);
    // a link of an answer
    void                  linkActivated(const QUrl& url);

protected:
    void                  contextMenuEvent(QContextMenuEvent* event) override;
    void                  changeEvent(QEvent* event) override;

private:
    void                  render();
    void                  activated(const QUrl& url);
    void                  addBlocks(QTextCursor& cursor, int message);
    void                  addCalls(QTextCursor& cursor, int message);
    // a row of the blocks: its [+], its name, the size and the state; the text under it
    struct Row {
        QString title;
        QString text;
        QString state;
        bool    sent;
        QList<QPair<QString, QString>> links;
    };
    void                  addTable(QTextCursor& cursor, int message, const QList<Row>& rows);
    void                  addSummary(QTextCursor& cursor, int message);
    void                  addComing(QTextCursor& cursor, const QString& text);
    void                  addMarkdown(QTextCursor& cursor, const QString& text, bool sent);
    void                  addLine(QTextCursor& cursor, const QString& text, const QTextCharFormat& format);
    void                  addLink(QTextCursor& cursor, const QString& text, const QString& action);

    AssistantDialog       m_dialog;
    QSet<QPair<int, int>> m_toggled;
    // an answer cannot name it, so its links are never taken for those of the transcript
    QString               m_scheme;
    bool                  m_running = false;
    bool                  m_again = false;
    // the line in place of an answer that has not begun
    bool                  m_waiting = false;
};

// near the limit of the model (EDIT-LLM-24)
class AssistantLimitBar: public NoticeBar {
Q_OBJECT
public:
    explicit AssistantLimitBar(QWidget* parent = nullptr);

    void                  setNotice(const QString& text);
    QPushButton*          summarizeButton() const { return m_summarize; }
    QPushButton*          newButton() const { return m_new; }

private:
    QPushButton*          m_summarize;
    QPushButton*          m_new;
};

// the dialog of the loop: its context, messages and input. The window makes the items, asks for
// the permission to send and shows the other dialogs
class AssistantView: public QWidget {
Q_OBJECT
public:
    explicit AssistantView(AssistantLoop* loop, QWidget* parent = nullptr);
    // the width of a readable line: the dock opens with it
    QSize                sizeHint() const override;

    AssistantTranscript*  transcript() const { return m_transcript; }
    AssistantLimitBar*    limitBar() const { return m_limitBar; }
    QPlainTextEdit*       input() const { return m_input; }
    QPushButton*          sendButton() const { return m_send; }
    QPushButton*          stopButton() const { return m_stop; }
    QPushButton*          requestButton() const { return m_showRequest; }
    QToolButton*          newButton() const { return m_new; }
    QToolButton*          addButton() const { return m_add; }
    QToolButton*          historyButton() const { return m_history; }
    QComboBox*            profileBox() const { return m_profiles; }
    QComboBox*            modeBox() const { return m_mode; }
    QToolButton*          projectButton() const { return m_project; }
    QLabel*               contextLabel() const { return m_context; }
    QString               nextText() const;
    QString               noteText() const;

    // the names of the profiles, the one of the dialog chosen; none: a line that leads to them
    void                  setProfiles(const QStringList& names, const QString& chosen);
    // why the last action was refused; empty hides the line
    void                  setNote(const QString& text);
    // the project the context may be extended to; empty hides the button (EDIT-LLM-7)
    void                  setProject(const QString& title);
    // a message to finish and to send
    void                  setMessage(const QString& text);
    // the next request is counted again a little later, while the dock is shown (EDIT-LLM-9)
    void                  scheduleNext();
    void                  updateNext();

signals:
    void                  sendRequested(const QString& text);
    void                  againRequested();
    void                  requestShown();
    // of one answer
    void                  logRequested(int log);
    void                  historyRequested();
    void                  diffRequested(int message, int call);
    void                  applyRequested(int message, int call);
    void                  rejectRequested(int message, int call);
    void                  cardRequested(const QString& action, int message, int call);
    void                  extendRequested();
    void                  modelsRequested();
    void                  profileChosen(const QString& name);
    void                  summaryRequested();
    void                  newWithContextRequested();
    void                  linkActivated(const QUrl& url);

protected:
    bool                  eventFilter(QObject* watched, QEvent* event) override;
    void                  showEvent(QShowEvent* event) override;

private:
    void                  updateDialog();
    void                  updateButtons();
    void                  updateContext();
    void                  send();
    void                  editSummary(int message);

    AssistantLoop*        m_loop;
    QToolButton*          m_new;
    QComboBox*            m_profiles;
    QComboBox*            m_mode;
    QToolButton*          m_history;
    QLabel*               m_context;
    QToolButton*          m_add;
    QToolButton*          m_project;
    AssistantTranscript*  m_transcript;
    AssistantLimitBar*    m_limitBar;
    QLabel*               m_note;
    ElidedLabel*          m_nextLabel;
    QPushButton*          m_showRequest;
    QPlainTextEdit*       m_input;
    QPushButton*          m_send;
    ElidedLabel*          m_totals;
    QPushButton*          m_stop;
    QTimer                m_timer;
    QString               m_shownDialog;
};

#endif
