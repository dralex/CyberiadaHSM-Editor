/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The batch mode edit script interpreter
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

#include <iostream>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QTextStream>
#include <QRegularExpression>
#include <QApplication>
#include <QStyleHints>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QTextCursor>

#include "batch_script.h"
#include "execution_context.h"
#include "program_edit.h"
#include "batch_assistant.h"
#include "batch_git.h"
#include "batch_data.h"
#include "batch_project.h"
#include "autoreplace.h"
#include "batch_plugin.h"
#include "batch_driver.h"
#include "plugin_registry.h"
#include "arch_edit.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_scene.h"
#include "document_mode.h"
#include "element_library.h"
#include "smeditor_window.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_dump.h"
#include "editable_text_item.h"
#include "settings_manager.h"
#include "markdown_tools.h"
#include "markdown_objects.h"
#include "markdown_formula.h"
#include "text_document.h"
#include "scheme_sync.h"

static bool toNumbers(const QStringList& tokens, int from, int count, double* values)
{
	if (tokens.size() < from + count) return false;
	for (int i = 0; i < count; i++) {
		bool ok = false;
		values[i] = tokens.at(from + i).toDouble(&ok);
		if (!ok) return false;
	}
	return true;
}

static QString restOfLine(const QStringList& tokens, int from)
{
	QString text = tokens.mid(from).join(" ");
	// the trailing text field is one physical line; the escape \n embeds
	// a newline, \\ a backslash
	QString result;
	result.reserve(text.size());
	for (int i = 0; i < text.size(); i++) {
		if (text.at(i) == QChar('\\') && i + 1 < text.size()) {
			QChar next = text.at(i + 1);
			if (next == QChar('n')) { result += QChar('\n'); i++; continue; }
			if (next == QChar('\\')) { result += QChar('\\'); i++; continue; }
		}
		result += text.at(i);
	}
	return result;
}

// action text uses the CyberiadaML notation: 'entry/ behaviour',
// 'exit/ behaviour' or 'TRIGGER [guard]/ behaviour'; a transition may have
// no trigger ('/ behaviour': the initial or completion transition)
static bool parseActionText(const QString& text, bool transition, Cyberiada::ActionType* type,
							QString* trigger, QString* guard, QString* behaviour,
							QString* error)
{
	int slash = -1;
	int depth = 0;
	for (int i = 0; i < text.length(); i++) {
		QChar c = text.at(i);
		if (c == QChar('[')) depth++;
		else if (c == QChar(']')) depth--;
		else if (c == QChar('/') && depth == 0) { slash = i; break; }
	}
	if (slash < 0 && !transition) {
		*error = "action text requires the 'trigger [guard]/ behaviour' notation";
		return false;
	}
	// a transition may carry just a trigger and/or a [guard] with no behaviour,
	// e.g. a bare event or a choice's `[else]` - then there is no slash
	QString head;
	if (slash < 0) {
		head = text.trimmed();
		behaviour->clear();
	} else {
		head = text.left(slash).trimmed();
		*behaviour = text.mid(slash + 1).trimmed();
	}
	*trigger = head;
	guard->clear();
	int bracket = head.indexOf(QChar('['));
	if (bracket >= 0) {
		if (!head.endsWith("]")) { *error = "unbalanced guard brackets in the action text"; return false; }
		*trigger = head.left(bracket).trimmed();
		*guard = head.mid(bracket + 1, head.length() - bracket - 2).trimmed();
	}
	if (*trigger == "entry" || *trigger == "exit") {
		if (!guard->isEmpty()) { *error = "guards are not allowed for entry/exit activities"; return false; }
		if (transition) { *error = "an entry/exit block belongs to a state, not to a transition"; return false; }
		*type = *trigger == "entry" ? Cyberiada::actionEntry : Cyberiada::actionExit;
		trigger->clear();
		return true;
	}
	// the reserved words of PNST 1044 6.8.1 are not event names (EDIT-TEXT-5);
	// the editor's model has no do block, so 'do' is refused too
	if (*trigger == "do" || *trigger == "propagate" || *trigger == "block" ||
		*trigger == "defer" || *trigger == "else") {
		*error = "'" + *trigger + "' is a reserved word, not an event name";
		return false;
	}
	// defer is the whole behaviour of an internal reaction of a state and never
	// labels a transition (PNST 1044 6.8.1, EDIT-TEXT-6)
	if (*behaviour == "defer" || behaviour->startsWith("defer ") || behaviour->startsWith("defer\n")) {
		if (transition) { *error = "defer belongs to an internal transition of a state"; return false; }
		if (*behaviour != "defer") { *error = "nothing may follow defer"; return false; }
	}
	*type = Cyberiada::actionTransition;
	if (trigger->isEmpty() && !transition) { *error = "the action trigger is required"; return false; }
	return true;
}

// the verbs of an architecture (docs/ARCH.md, Editing): the edits through ArchEditor; the
// comments, the metainformation and undo as in HSM (handled false); the rest refused
static bool runArchCommand(CyberiadaSMModel* model, const QStringList& tokens, bool* handled, QString* error)
{
	static const QStringList passed = { "undo", "redo", "new-comment", "update-comment", "update-meta",
										 "set-color", "new-subject", "delete-subject", "subject-points",
										 "subject-polyline", "retarget-subject" };
	const QString& cmd = tokens.first();
	// the level of the whole diagram is checked, the rest of the metainformation as in HSM
	bool mark = cmd == "update-meta" && tokens.size() > 1 &&
		(tokens.at(1) == CYBERIADA_ARCH_RECORD_LEVEL || tokens.at(1) == CYBERIADA_ARCH_RECORD_TIME);
	*handled = mark || !passed.contains(cmd);
	// chosen by new-architecture (EDIT-ARCH-38)
	if (cmd == "update-meta" && tokens.value(1) == ARCH_META_SCHEME) {
		*handled = true;
		*error = "the scheme of an architecture is chosen when it is made";
		return false;
	}
	if (cmd == "update-meta" && tokens.value(1) == ARCH_META_IMPLEMENTS) {
		*handled = true;
		*error = "the block diagram of a circuit is set by set-implements";
		return false;
	}
	if (!*handled) return false;
	ArchEditor editor(model, ArchElementItem::metrics());
	double v[4];
	if (mark) return editor.setMark(tokens.at(1), restOfLine(tokens, 2), error);
	if (cmd == "new-element") {
		// new-element <type> <id> [<x> <y>]
		if (tokens.size() != 3 && tokens.size() != 5) { *error = "new-element requires <type> <id> [<x> <y>]"; return false; }
		QPointF at;
		bool point = tokens.size() == 5;
		if (point) {
			if (!toNumbers(tokens, 3, 2, v)) { *error = "new-element requires the x y numbers"; return false; }
			at = QPointF(v[0], v[1]);
		}
		return editor.newElement(tokens.at(1), tokens.at(2), point ? &at : nullptr, error);
	}
	if (cmd == "new-part") {
		BoardPart part;
		if (tokens.size() < 3 || tokens.size() > 5) {
			*error = "new-part requires <board> <component> or <board> <type> <id> [<pin>]";
			return false;
		}
		part.type = tokens.at(2);
		part.id = tokens.value(3);
		if (tokens.size() == 5) part.values << qMakePair(QString(BoardPart::PIN), tokens.at(4));
		return editor.newPart(tokens.at(1), part, error);
	}
	if (cmd == "rename-element") {
		if (tokens.size() != 3) { *error = "rename-element requires <id> <new id>"; return false; }
		return editor.renameElement(tokens.at(1), tokens.at(2), error);
	}
	if (cmd == "set-title" || cmd == "set-run" || cmd == "set-architecture") {
		if (tokens.size() < 2) { *error = cmd + " requires an element id"; return false; }
		QString text = restOfLine(tokens, 2);
		if (cmd == "set-title") return editor.setTitle(tokens.at(1), text, error);
		return cmd == "set-run" ? editor.setRun(tokens.at(1), text, error)
								: editor.setArchitecture(tokens.at(1), text, error);
	}
	if (cmd == "set-implements") {
		// set-implements [<file>]: none removes it (EDIT-ARCH-39)
		return editor.setImplements(restOfLine(tokens, 1), error);
	}
	if (cmd == "set-param") {
		if (tokens.size() < 3) { *error = "set-param requires <id> <name> [<value>]"; return false; }
		return editor.setParameter(tokens.at(1), tokens.at(2), restOfLine(tokens, 3), error);
	}
	if (cmd == "move") {
		// move <id> <x> <y> [<w> <h>]: the centre relative to the parent, as in HSM
		if (tokens.size() == 6 && toNumbers(tokens, 2, 4, v)) {
			QSizeF size(v[2], v[3]);
			return editor.move(tokens.at(1), QPointF(v[0], v[1]), &size, error);
		}
		if (tokens.size() == 4 && toNumbers(tokens, 2, 2, v)) {
			return editor.move(tokens.at(1), QPointF(v[0], v[1]), nullptr, error);
		}
		*error = "move requires <id> <x> <y> [<w> <h>]";
		return false;
	}
	if (cmd == "move-port") {
		ArchWireEnd end;
		if (tokens.size() != 4 || !ArchWireEnd::parse(tokens.at(1), &end) || end.element.isEmpty() ||
			!toNumbers(tokens, 2, 2, v)) {
			*error = "move-port requires <id>.<port> <x> <y>";
			return false;
		}
		return editor.movePort(end.element, end.port, QPointF(v[0], v[1]), error);
	}
	if (cmd == "new-wire") {
		// new-wire <end> <end> [via <x>,<y> ...]
		ArchWireEnd from, to;
		if (tokens.size() < 3 || !ArchWireEnd::parse(tokens.at(1), &from) || !ArchWireEnd::parse(tokens.at(2), &to) ||
			(tokens.size() > 3 && (tokens.at(3) != "via" || tokens.size() == 4))) {
			*error = "new-wire requires <end> <end> [via <x>,<y> ...]";
			return false;
		}
		QPolygonF via;
		for (int i = 4; i < tokens.size(); i++) {
			ArchWireEnd bend;
			if (!ArchWireEnd::parse(tokens.at(i), &bend) || !bend.atPoint) {
				*error = "a via point is <x>,<y>: '" + tokens.at(i) + "'";
				return false;
			}
			via.append(bend.point);
		}
		return editor.newWire(from, to, via, error);
	}
	if (cmd == "rewire") {
		// rewire <wire> source|target <end>
		ArchWireEnd end;
		if (tokens.size() != 4 || (tokens.at(2) != "source" && tokens.at(2) != "target") ||
			!ArchWireEnd::parse(tokens.at(3), &end)) {
			*error = "rewire requires <wire> source|target <end>";
			return false;
		}
		return editor.rewire(tokens.at(1), tokens.at(2) == "source", end, error);
	}
	if (cmd == "route") {
		if (tokens.size() != 2) { *error = "route requires a wire"; return false; }
		return editor.routeAgain(QStringList() << tokens.at(1), error);
	}
	if (cmd == "normalize-geometry") {
		if (tokens.size() != 1) { *error = "normalize-geometry takes no argument"; return false; }
		return editor.bakeGeometry(error);
	}
	if (cmd == "new-junction") {
		ArchWireEnd at;
		if (tokens.size() != 2 || !ArchWireEnd::parse(tokens.at(1), &at) || !at.atPoint) {
			*error = "new-junction requires <x>,<y>";
			return false;
		}
		return editor.newJunction(at.point, error);
	}
	if (cmd == "new-level") {
		// new-level <kind> <time> <y> <height> [<name>]
		if (tokens.size() < 5 || !toNumbers(tokens, 3, 2, v)) {
			*error = "new-level requires <kind> <time> <y> <height> [<name>]";
			return false;
		}
		return editor.newLevel(tokens.at(1), tokens.at(2), v[0], v[1], restOfLine(tokens, 5), error);
	}
	if (cmd == "delete") {
		if (tokens.size() != 2) { *error = "delete requires an id"; return false; }
		return editor.remove(tokens.at(1), error);
	}
	*error = "'" + cmd + "' is not a verb of an architecture";
	return false;
}

static bool runCommand(CyberiadaSMModel* model, const QStringList& tokens, QString* error)
{
	const QString& cmd = tokens.first();
	double v[4];

	if (cmd == "new-state" || cmd == "new-comment" || cmd == "new-formal-comment" ||
		cmd == "new-initial" || cmd == "new-final" ||
		cmd == "new-choice" || cmd == "new-terminate" ||
		cmd == "new-shallow-history" || cmd == "new-deep-history" ||
		cmd == "new-submachine-state" ||
		cmd == "new-entry-point" || cmd == "new-exit-point") {
		if (tokens.size() < 2) { *error = cmd + " requires a parent id"; return false; }
		Cyberiada::Element* parent = model->idToElement(tokens.at(1));
		Cyberiada::ElementCollection* collection = dynamic_cast<Cyberiada::ElementCollection*>(parent);
		if (!collection) { *error = "unknown parent id '" + tokens.at(1) + "'"; return false; }
		if (cmd == "new-state") {
			Cyberiada::Rect r;
			int name_from = 2;
			if (toNumbers(tokens, 2, 4, v)) {
				r = Cyberiada::Rect(v[0], v[1], v[2], v[3]);
				name_from = 6;
			}
			QString name = restOfLine(tokens, name_from);
			if (name.isEmpty()) { *error = "new-state requires a name"; return false; }
			return model->newState(collection, name.toStdString(), Cyberiada::Action(), r) != NULL;
		} else if (cmd == "new-comment" || cmd == "new-formal-comment") {
			QString body = restOfLine(tokens, 2);
			if (body.isEmpty()) { *error = cmd + " requires a body"; return false; }
			if (cmd == "new-comment") {
				return model->newComment(collection, body.toStdString()) != NULL;
			}
			return model->newFormalComment(collection, body.toStdString()) != NULL;
		} else if (cmd == "new-choice") {
			Cyberiada::Rect r;
			if (toNumbers(tokens, 2, 4, v)) {
				r = Cyberiada::Rect(v[0], v[1], v[2], v[3]);
			}
			return model->newChoice(collection, r) != NULL;
		} else if (cmd == "new-submachine-state") {
			Cyberiada::Rect r;
			int ref_from = 2;
			if (toNumbers(tokens, 2, 4, v)) {
				r = Cyberiada::Rect(v[0], v[1], v[2], v[3]);
				ref_from = 6;
			}
			QString ref = restOfLine(tokens, ref_from);
			return model->newSubmachineState(collection, ref.toStdString(), r) != NULL;
		} else {
			Cyberiada::Point p;
			if (toNumbers(tokens, 2, 2, v)) {
				p = Cyberiada::Point(v[0], v[1]);
			}
			if (cmd == "new-initial") {
				return model->newInitial(collection, p) != NULL;
			}
			if (cmd == "new-terminate") {
				return model->newTerminate(collection, p) != NULL;
			}
			if (cmd == "new-shallow-history") {
				return model->newShallowHistory(collection, p) != NULL;
			}
			if (cmd == "new-deep-history") {
				return model->newDeepHistory(collection, p) != NULL;
			}
			if (cmd == "new-entry-point") {
				return model->newEntryPoint(collection, p) != NULL;
			}
			if (cmd == "new-exit-point") {
				return model->newExitPoint(collection, p) != NULL;
			}
			return model->newFinal(collection, p) != NULL;
		}
	} else if (cmd == "new-transition") {
		if (tokens.size() < 4) { *error = "new-transition requires <sm> <source> <target>"; return false; }
		Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement(tokens.at(1)));
		if (!sm) { *error = "unknown state machine id '" + tokens.at(1) + "'"; return false; }
		Cyberiada::Element* source = model->idToElement(tokens.at(2));
		Cyberiada::Element* target = model->idToElement(tokens.at(3));
		if (!source) { *error = "unknown source id '" + tokens.at(2) + "'"; return false; }
		if (!target) { *error = "unknown target id '" + tokens.at(3) + "'"; return false; }
		// the trailing field is the action notation: a bare trigger, a `[guard]`
		// (e.g. a choice's `[else]`), or the full `trigger [guard] / behaviour`
		QString text = restOfLine(tokens, 4);
		Cyberiada::Action action;
		if (!text.isEmpty()) {
			Cyberiada::ActionType type;
			QString trigger, guard, behaviour;
			if (!parseActionText(text, true, &type, &trigger, &guard, &behaviour, error)) return false;
			if (type != Cyberiada::actionTransition) {
				*error = "entry/exit actions are not allowed on transitions";
				return false;
			}
			action = Cyberiada::Action(trigger.toStdString(), guard.toStdString(), behaviour.toStdString());
		}
		return model->newTransition(sm, Cyberiada::transitionExternal, source, target, action) != NULL;
	} else if (cmd == "new-sm") {
		// the state machine has no parent; the coordinates are optional and
		// precede the name (like new-state), the machine of a from-scratch
		// session which otherwise has no verb
		Cyberiada::Rect r;
		int name_from = 1;
		if (toNumbers(tokens, 1, 4, v)) {
			r = Cyberiada::Rect(v[0], v[1], v[2], v[3]);
			name_from = 5;
		}
		QString name = restOfLine(tokens, name_from);
		if (name.isEmpty()) { *error = "new-sm requires a name"; return false; }
		return model->newStateMachine(name.toStdString(), r) != NULL;
	} else if (cmd == "undo") {
		model->undoStack()->undo();
		return true;
	} else if (cmd == "redo") {
		model->undoStack()->redo();
		return true;
	} else if (cmd == "reconstruct") {
		if (!model->reconstructGeometry()) { *error = "geometry reconstruction failed"; return false; }
		return true;
	} else if (cmd == "update-geometry") {
		if (!model->updateGeometry()) { *error = "geometry update failed"; return false; }
		return true;
	} else if (cmd == "update-meta") {
		if (tokens.size() < 3) { *error = "update-meta requires <parameter> <value>"; return false; }
		QString param = tokens.at(1);
		QString value = restOfLine(tokens, 2);
		if ((param == "transitionOrder" && value != "actionFirst" && value != "transitionFirst" &&
			 value != "exitFirst" && value != METAINFORMATION_VALUE_NONE) ||
			(param == "eventPropagation" && value != "propagate" && value != "block" &&
			 value != METAINFORMATION_VALUE_NONE)) {
			*error = "invalid " + param + " value '" + value + "'";
			return false;
		}
		return model->updateMetainformation(model->documentIndex(), param, value);
	} else if (cmd == "set-platform-language" || cmd == "set-markup") {
		// the Edit > Language / Edit > Markup document choices (EDIT-TEXT-12),
		// document-wide; exposed headless so a test can vary them (polygon text/code drills)
		if (tokens.size() < 2) { *error = cmd + " requires a language"; return false; }
		QString value = restOfLine(tokens, 1);
		bool ok = (cmd == "set-markup") ? model->setMarkupLanguage(value)
										: model->setPlatformLanguage(value);
		if (!ok) { *error = "cannot " + cmd + " to '" + value + "'"; return false; }
		return true;
	}

	// the remaining commands address an existing element by id
	if (cmd != "rename" && cmd != "move" && cmd != "center" && cmd != "reparent" && cmd != "delete" &&
		cmd != "new-action" && cmd != "update-action" && cmd != "delete-action" &&
		cmd != "update-comment" && cmd != "update-id" && cmd != "polyline" &&
		cmd != "label" && cmd != "set-color" && cmd != "collapse" && cmd != "expand" &&
		cmd != "new-subject" && cmd != "delete-subject" && cmd != "subject-points" &&
		cmd != "subject-polyline" && cmd != "retarget-subject") {
		*error = "unknown command '" + cmd + "'";
		return false;
	}
	if (tokens.size() < 2) { *error = cmd + " requires an element id"; return false; }
	Cyberiada::Element* element = model->idToElement(tokens.at(1));
	if (!element) { *error = "unknown element id '" + tokens.at(1) + "'"; return false; }
	QModelIndex index = model->elementToIndex(element);

	if (cmd == "rename") {
		QString title = restOfLine(tokens, 2);
		if (title.isEmpty()) { *error = "rename requires a title"; return false; }
		if (element->get_type() == Cyberiada::elementTransition) {
			*error = "a transition carries no name; edit its label instead";
			return false;
		}
		return model->updateTitle(index, title);
	} else if (cmd == "collapse" || cmd == "expand") {
		if (tokens.size() != 2) { *error = cmd + " takes an element id only"; return false; }
		if (!model->setCollapsed(index, cmd == "collapse")) {
			*error = "cannot " + cmd + " '" + tokens.at(1) + "'";
			return false;
		}
		return true;
	} else if (cmd == "set-color") {
		QString color = restOfLine(tokens, 2);
		if (!model->setColor(index, color)) { *error = "cannot colour '" + tokens.at(1) + "'"; return false; }
		return true;
	} else if (cmd == "move") {
		if (toNumbers(tokens, 2, 4, v)) {
			if (!model->updateGeometry(index, Cyberiada::Rect(v[0], v[1], v[2], v[3]))) return false;
			// a drop: the siblings it overlaps move out of its way (EDIT-NODE-6)
			model->pushOverlappedSiblings(element);
			model->growToFitChildren(element);
			return true;
		}
		if (element->get_type() == Cyberiada::elementChoice) {
			*error = "the choice requires <x y w h>";
			return false;
		}
		if (toNumbers(tokens, 2, 2, v)) {
			if (!model->updateGeometry(index, Cyberiada::Point(v[0], v[1]))) return false;
			model->growToFitChildren(element);
			return true;
		}
		*error = "move requires <x y> or <x y w h>";
		return false;
	} else if (cmd == "center") {
		if (tokens.size() != 3 || (tokens.at(2) != "h" && tokens.at(2) != "v")) {
			*error = "center requires <id> h|v";
			return false;
		}
		if (!model->canCenterInParent(element)) {
			*error = "element '" + tokens.at(1) + "' has no parent frame to center in";
			return false;
		}
		return model->centerInParent(index, tokens.at(2) == "h" ? Qt::Horizontal : Qt::Vertical);
	} else if (cmd == "reparent") {
		if (tokens.size() != 3) { *error = "reparent requires <id> <new-parent-id>"; return false; }
		if (!model->idToElement(tokens.at(2))) {
			*error = "unknown parent id '" + tokens.at(2) + "'";
			return false;
		}
		return model->updateParent(index, tokens.at(2).toStdString());
	} else if (cmd == "delete") {
		if (CyberiadaSMModel::isMetainformation(element)) {
			*error = "the metainformation is not deleted";
			return false;
		}
		return model->deleteElement(index);
	} else if (cmd == "update-comment") {
		if (element->get_type() != Cyberiada::elementComment &&
			element->get_type() != Cyberiada::elementFormalComment) {
			*error = "element '" + tokens.at(1) + "' is not a comment";
			return false;
		}
		QString body = restOfLine(tokens, 2);
		if (body.isEmpty()) { *error = "update-comment requires a body"; return false; }
		return model->updateCommentBody(index, body);
	} else if (cmd == "update-id") {
		if (tokens.size() != 3) { *error = "update-id requires <id> <new-id>"; return false; }
		if (model->idToElement(tokens.at(2))) {
			*error = "id '" + tokens.at(2) + "' is already used";
			return false;
		}
		return model->updateID(index, tokens.at(2));
	} else if (cmd == "label") {
		if (element->get_type() != Cyberiada::elementTransition) {
			*error = "element '" + tokens.at(1) + "' is not a transition";
			return false;
		}
		// <x y w h> pins a label box, <x y> a label point, nothing resets it to
		// the automatic placement (an invalid geometry)
		if (toNumbers(tokens, 2, 4, v)) {
			return model->updateLabel(index, Cyberiada::Rect(v[0], v[1], v[2], v[3]));
		}
		Cyberiada::Point p;
		if (tokens.size() > 2) {
			if (!toNumbers(tokens, 2, 2, v)) { *error = "label requires <x y>, <x y w h> or no coordinates"; return false; }
			p = Cyberiada::Point(v[0], v[1]);
		}
		return model->updateLabel(index, p);
	} else if (cmd == "polyline") {
		if (element->get_type() != Cyberiada::elementTransition) {
			*error = "element '" + tokens.at(1) + "' is not a transition";
			return false;
		}
		int count = tokens.size() - 2;
		if (count % 2 != 0) { *error = "polyline requires x y coordinate pairs"; return false; }
		Cyberiada::Polyline pl;
		for (int i = 0; i < count; i += 2) {
			if (!toNumbers(tokens, 2 + i, 2, v)) {
				*error = "polyline requires numeric coordinates";
				return false;
			}
			pl.push_back(Cyberiada::Point(v[0], v[1]));
		}
		return model->updateGeometry(index, pl);
	} else if (cmd == "new-subject" || cmd == "delete-subject" || cmd == "subject-points" ||
			   cmd == "subject-polyline" || cmd == "retarget-subject") {
		if (element->get_type() != Cyberiada::elementComment &&
			element->get_type() != Cyberiada::elementFormalComment) {
			*error = "element '" + tokens.at(1) + "' is not a comment";
			return false;
		}
		const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);
		int pos = 2;
		int subject_index = 0;
		if (cmd != "new-subject") {
			// the subject addressed by its 0-based position in the comment's list
			bool index_ok = false;
			if (tokens.size() > pos) subject_index = tokens.at(pos).toInt(&index_ok);
			if (!index_ok) { *error = cmd + " requires a subject index"; return false; }
			if (subject_index < 0 || (size_t)subject_index >= comment->get_subjects().size()) {
				*error = QString("subject index %1 out of range").arg(subject_index);
				return false;
			}
			pos++;
		}
		if (cmd == "delete-subject") {
			return model->deleteCommentSubject(index, subject_index);
		}
		if (cmd == "subject-points" || cmd == "subject-polyline") {
			const Cyberiada::CommentSubject& s = comment->get_subjects().at(size_t(subject_index));
			int count = tokens.size() - pos;
			if (count % 2 != 0) { *error = cmd + " requires x y coordinate pairs"; return false; }
			std::vector<Cyberiada::Point> points;
			for (int i = 0; i < count; i += 2) {
				if (!toNumbers(tokens, pos + i, 2, v)) { *error = cmd + " requires numeric coordinates"; return false; }
				points.push_back(Cyberiada::Point(v[0], v[1]));
			}
			if (cmd == "subject-points") {
				// <sx sy> the source, <sx sy tx ty> both, nothing clears them
				if (points.size() > 2) { *error = "subject-points takes <sx sy [tx ty]>"; return false; }
				if (points.size() == 2 && s.has_fragment()) {
					*error = "a fragment subject has no target point";
					return false;
				}
				return model->updateSubjectGeometry(index, subject_index,
													points.size() > 0 ? points[0] : Cyberiada::Point(),
													points.size() > 1 ? points[1] : Cyberiada::Point(),
													s.get_geometry_polyline());
			}
			Cyberiada::Polyline pl;
			for (const Cyberiada::Point& p : points) pl.push_back(p);
			return model->updateSubjectGeometry(index, subject_index, s.get_geometry_source_point(),
												s.get_geometry_target_point(), pl);
		}
		if (tokens.size() <= pos) { *error = cmd + " requires a target"; return false; }
		Cyberiada::Element* target = model->idToElement(tokens.at(pos));
		if (!target) { *error = "unknown element id '" + tokens.at(pos) + "'"; return false; }
		if (target->get_type() == Cyberiada::elementRoot ||
			target->get_type() == Cyberiada::elementSM) {
			*error = "'" + tokens.at(pos) + "' cannot be the subject of a comment";
			return false;
		}
		pos++;
		// new-subject: [at sx sy [tx ty]] stores the ends in the model frame
		Cyberiada::Point source, target_point;
		if (cmd == "new-subject" && tokens.size() > pos && tokens.at(pos) == "at") {
			int count = 0;
			while (count < 4 && toNumbers(tokens, pos + 1 + count, 1, v)) count++;
			if (count != 2 && count != 4) { *error = "new-subject at requires <sx sy [tx ty]>"; return false; }
			toNumbers(tokens, pos + 1, count, v);
			source = Cyberiada::Point(v[0], v[1]);
			if (count == 4) target_point = Cyberiada::Point(v[2], v[3]);
			pos += 1 + count;
		}
		Cyberiada::CommentSubjectType type = Cyberiada::commentSubjectElement;
		QString fragment;
		if (tokens.size() > pos) {
			if (tokens.at(pos) == "name") type = Cyberiada::commentSubjectName;
			else if (tokens.at(pos) == "data") type = Cyberiada::commentSubjectData;
			else { *error = "the subject type must be 'name' or 'data'"; return false; }
			fragment = restOfLine(tokens, pos + 1);
			if (fragment.isEmpty()) { *error = "the subject fragment is required"; return false; }
		}
		if (type != Cyberiada::commentSubjectElement && target_point.valid) {
			*error = "a fragment subject has no target point";
			return false;
		}
		bool done = cmd == "new-subject" ?
			model->newCommentSubject(index, target, type, fragment, source, target_point) :
			model->updateCommentSubject(index, subject_index, target, type, fragment);
		if (!done) *error = "the subject is refused (EDIT-STRUCT-12)";
		return done;
	} else if (cmd == "new-action" || cmd == "update-action" || cmd == "delete-action") {
		bool is_state = element->get_type() == Cyberiada::elementSimpleState ||
			element->get_type() == Cyberiada::elementCompositeState;
		bool is_transition = element->get_type() == Cyberiada::elementTransition;
		if (!is_state && !is_transition) {
			*error = "element '" + tokens.at(1) + "' cannot have actions";
			return false;
		}
		const Cyberiada::State* state = is_state ? static_cast<const Cyberiada::State*>(element) : NULL;
		Cyberiada::Transition* trans = is_transition ? static_cast<Cyberiada::Transition*>(element) : NULL;

		// new-action appends; the other commands address the action by its
		// 0-based index in the state's action list (transitions hold a
		// single action, their index must be 0)
		int action_index = 0;
		int text_from = 2;
		if (cmd != "new-action") {
			bool index_ok = false;
			if (tokens.size() > 2) action_index = tokens.at(2).toInt(&index_ok);
			if (!index_ok) { *error = cmd + " requires an action index"; return false; }
			text_from = 3;
			if (is_state &&
				(action_index < 0 || (size_t)action_index >= state->get_actions().size())) {
				*error = QString("action index %1 out of range").arg(action_index);
				return false;
			}
			if (is_transition && action_index != 0) {
				*error = "a transition has a single action with index 0";
				return false;
			}
		}

		if (cmd == "delete-action") {
			if (is_transition && !trans->has_action()) { *error = "the transition has no action"; return false; }
			return model->deleteAction(index, action_index);
		}

		QString text = restOfLine(tokens, text_from);
		if (text.isEmpty()) { *error = cmd + " requires the action text"; return false; }
		Cyberiada::ActionType type;
		QString trigger, guard, behaviour;
		if (!parseActionText(text, is_transition, &type, &trigger, &guard, &behaviour, error)) return false;
		if (is_transition && type != Cyberiada::actionTransition) {
			*error = "entry/exit actions are not allowed on transitions";
			return false;
		}
		if (cmd == "new-action") {
			if (is_transition && trans->has_action()) {
				*error = "the transition already has an action";
				return false;
			}
			return model->newAction(index, type, trigger, guard, behaviour);
		}
		if (is_state && state->get_actions().at(action_index).get_type() != type) {
			*error = QString("the action text does not match the type of action %1").arg(action_index);
			return false;
		}
		return model->updateAction(index, action_index, trigger, guard, behaviour);
	}

	*error = "unknown command '" + cmd + "'";
	return false;
}

// the mouse state of a script: the gestures go through the scene as a view
// would send them, one left button, between a press and a release
struct GestureState {
	bool activated = false;
	bool pressed = false;
	Qt::KeyboardModifiers mods = Qt::NoModifier;
	// the command right before was a click (or a press and release) at clickPos
	bool clicked = false;
	QPointF clickPos;
};

static bool isGesture(const QString& cmd)
{
	return cmd == "press" || cmd == "drag" || cmd == "release" ||
		cmd == "click" || cmd == "double-click" || cmd == "tool" ||
		cmd == "type" || cmd == "key" || cmd == "select-all" || cmd == "commit" ||
		cmd == "edit-text" || cmd == "edit" || cmd == "comment-selection";
}

static bool parseModifiers(const QStringList& tokens, int from,
						   Qt::KeyboardModifiers* mods, QString* error);

// the text item in edit mode, if any
static EditableTextItem* editingItem(CyberiadaSMEditorScene* scene)
{
	EditableTextItem* text = dynamic_cast<EditableTextItem*>(scene->focusItem());
	if (text && (text->textInteractionFlags() & Qt::TextEditorInteraction)) return text;
	return NULL;
}

// a key press and release delivered through the scene to the focus item
static void sendKey(CyberiadaSMEditorScene* scene, int key, Qt::KeyboardModifiers mods,
					const QString& text = QString())
{
	QKeyEvent press(QEvent::KeyPress, key, mods, text);
	QApplication::sendEvent(scene, &press);
	QKeyEvent release(QEvent::KeyRelease, key, mods, text);
	QApplication::sendEvent(scene, &release);
}

static void typeText(CyberiadaSMEditorScene* scene, const QString& text)
{
	for (int i = 0; i < text.length(); i++) {
		QChar c = text.at(i);
		if (c == QChar('\n')) sendKey(scene, Qt::Key_Return, Qt::NoModifier, "\r");
		else sendKey(scene, 0, Qt::NoModifier, QString(c));
	}
}

static bool keyByName(const QString& name, int* key, QString* text, QString* error)
{
	static const struct { const char* name; int key; } names[] = {
		{"return", Qt::Key_Return}, {"enter", Qt::Key_Enter}, {"escape", Qt::Key_Escape},
		{"tab", Qt::Key_Tab}, {"backspace", Qt::Key_Backspace}, {"delete", Qt::Key_Delete},
		{"left", Qt::Key_Left}, {"right", Qt::Key_Right}, {"up", Qt::Key_Up},
		{"down", Qt::Key_Down}, {"home", Qt::Key_Home}, {"end", Qt::Key_End},
		{"space", Qt::Key_Space},
	};
	text->clear();
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (name == names[i].name) { *key = names[i].key; return true; }
	}
	if (name.length() == 1) {
		*key = name.toUpper().at(0).unicode();
		*text = name;
		return true;
	}
	*error = "unknown key '" + name + "'";
	return false;
}

// the text item of an element by role: title, action <i>, label, body
static EditableTextItem* textItemByRole(CyberiadaSMEditorScene* scene, const QString& id,
										const QString& role, int index, QString* error)
{
	QGraphicsItem* item = scene->getMap().value(Cyberiada::ID(id.toStdString()), NULL);
	if (!item) { *error = "unknown id '" + id + "'"; return NULL; }
	if (!SettingsManager::instance().getShowText()) {
		*error = "the text is hidden: the text verbs need --text";
		return NULL;
	}
	std::vector<EditableTextItem*> texts = textItemsOf(item);
	int n = 0;
	for (size_t i = 0; i < texts.size(); i++) {
		FontRole fr = texts[i]->getFontRole();
		bool match = (role == "title" && fr == fontRoleStateTitle) ||
			(role == "action" && fr == fontRoleStateAction) ||
			(role == "label" && fr == fontRoleTransition) ||
			(role == "body" && (fr == fontRoleComment || fr == fontRoleFormalComment));
		if (!match) continue;
		if (n == index) return texts[i];
		n++;
	}
	*error = QString("%1 has no %2 text %3").arg(id, role).arg(index);
	return NULL;
}

// open the inline editor of an element's text by role and select the editable
// part; *from is the token index where an edit-text value would start
static EditableTextItem* openTextItem(CyberiadaSMEditorScene* scene, const QStringList& tokens,
									  int* from, QString* error)
{
	if (tokens.size() < 3) { *error = tokens.first() + " requires <id> <role> [<i>]"; return NULL; }
	const QString& role = tokens.at(2);
	int index = 0;
	*from = 3;
	if (role == "action") {
		bool ok = false;
		if (tokens.size() > 3) index = tokens.at(3).toInt(&ok);
		if (!ok) { *error = "the action role requires the action index"; return NULL; }
		*from = 4;
	} else if (role != "title" && role != "label" && role != "body") {
		*error = "unknown text role '" + role + "'";
		return NULL;
	}
	EditableTextItem* text = textItemByRole(scene, tokens.at(1), role, index, error);
	if (!text) return NULL;
	text->startEditing();
	QTextCursor cursor = text->textCursor();
	cursor.setPosition(text->protectedLength());
	cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
	text->setTextCursor(cursor);
	return text;
}

static bool runTextVerb(CyberiadaSMEditorScene* scene, const QStringList& tokens, QString* error)
{
	const QString& cmd = tokens.first();
	if (cmd == "commit") {
		EditableTextItem* text = editingItem(scene);
		if (!text) { *error = "no text is being edited"; return false; }
		text->clearFocus();
		return true;
	}
	if (cmd == "comment-selection") {
		// the context-menu action of the text being edited (EDIT-TOOL-17)
		EditableTextItem* text = editingItem(scene);
		if (!text) { *error = "no text is being edited"; return false; }
		if (tokens.size() > 2) { *error = "comment-selection takes one comment id at most"; return false; }
		Cyberiada::ID comment = tokens.size() == 2 ? tokens.at(1).toStdString() : Cyberiada::ID();
		if (!scene->commentSelection(text, comment)) {
			*error = "the selection does not lie in one field of a commentable text";
			return false;
		}
		return true;
	}
	if (cmd == "edit" || cmd == "edit-text") {
		int from;
		EditableTextItem* text = openTextItem(scene, tokens, &from, error);
		if (!text) return false;
		if (cmd == "edit") return true;   // leave the editor open for the keystroke verbs
		QString value = restOfLine(tokens, from);
		// the text is set as written, not typed (EDIT-AUTO-5)
		suspendAutoreplace(true);
		if (value.isEmpty()) sendKey(scene, Qt::Key_Delete, Qt::NoModifier);
		else typeText(scene, value);
		suspendAutoreplace(false);
		text->clearFocus();
		return true;
	}
	if (cmd == "key") {
		// a key reaches the scene focus item: a text editor or a focused dot
		if (tokens.size() < 2) { *error = "key requires a name"; return false; }
		int key;
		QString text;
		if (!keyByName(tokens.at(1), &key, &text, error)) return false;
		Qt::KeyboardModifiers mods;
		if (!parseModifiers(tokens, 2, &mods, error)) return false;
		if (mods & Qt::ControlModifier) text.clear();
		sendKey(scene, key, mods, text);
		return true;
	}
	// type and select-all drive the text editor in progress
	if (!editingItem(scene)) { *error = "no text is being edited"; return false; }
	if (cmd == "type") {
		typeText(scene, restOfLine(tokens, 1));
		return true;
	}
	if (cmd == "select-all") {
		sendKey(scene, Qt::Key_A, Qt::ControlModifier, "a");
		return true;
	}
	*error = "unknown text verb '" + cmd + "'";
	return false;
}

static bool parseModifiers(const QStringList& tokens, int from,
						   Qt::KeyboardModifiers* mods, QString* error)
{
	*mods = Qt::NoModifier;
	for (int i = from; i < tokens.size(); i++) {
		const QString& m = tokens.at(i);
		if (m == "ctrl") *mods |= Qt::ControlModifier;
		else if (m == "shift") *mods |= Qt::ShiftModifier;
		else if (m == "alt") *mods |= Qt::AltModifier;
		else { *error = "unknown modifier '" + m + "'"; return false; }
	}
	return true;
}

static void sendMouse(QGraphicsScene* scene, QEvent::Type type, const QPointF& pos,
					  Qt::MouseButtons buttons, Qt::KeyboardModifiers mods)
{
	QGraphicsSceneMouseEvent event(type);
	event.setScenePos(pos);
	event.setScreenPos(pos.toPoint());
	event.setButton(Qt::LeftButton);
	event.setButtons(buttons);
	event.setModifiers(mods);
	QApplication::sendEvent(scene, &event);
}

// the hint is Qt 5.14+; before it, the platform theme default is 5
static int doubleClickDistance()
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
	return QGuiApplication::styleHints()->mouseDoubleClickDistance();
#else
	return 5;
#endif
}

static bool runGesture(CyberiadaSMEditorScene* scene, const QStringList& tokens,
					   GestureState* state, QString* error)
{
	const QString& cmd = tokens.first();
	if (!state->activated) {
		// the scene handles the gestures of an active window only
		QEvent activate(QEvent::WindowActivate);
		QApplication::sendEvent(scene, &activate);
		state->activated = true;
	}
	// only the command right before a double click can be its first click
	bool clicked = state->clicked;
	state->clicked = false;
	if (cmd == "type" || cmd == "key" || cmd == "select-all" || cmd == "commit" ||
		cmd == "edit-text" || cmd == "edit" || cmd == "comment-selection") {
		return runTextVerb(scene, tokens, error);
	}
	if (cmd == "tool") {
		// element <type>: the element tool of an architecture (EDIT-ARCH-3)
		bool element = tokens.size() == 3 && tokens.at(1) == "element";
		if (tokens.size() != 2 && !element) { *error = "tool requires a name (element <type>)"; return false; }
		static const QMap<QString, ToolType> tools = {
			{"select", ToolType::Select}, {"pan", ToolType::Pan}, {"zoom", ToolType::Zoom},
			{"transition", ToolType::Transition},
			{"new-sm", ToolType::NewSM}, {"new-state", ToolType::NewState},
			{"new-initial", ToolType::NewInitial}, {"new-final", ToolType::NewFinal},
			{"new-choice", ToolType::NewChoice}, {"new-terminate", ToolType::NewTerminate},
			{"new-shallow-history", ToolType::NewShallowHistory},
			{"new-deep-history", ToolType::NewDeepHistory},
			{"new-submachine-state", ToolType::NewSubmachineState},
			{"new-entry-point", ToolType::NewEntryPoint},
			{"new-exit-point", ToolType::NewExitPoint},
			{"new-comment", ToolType::NewComment}, {"new-formal-comment", ToolType::NewFormalComment},
			{"wire", ToolType::ArchWire}, {"junction", ToolType::ArchJunction}, {"level", ToolType::ArchLevel},
			{"element", ToolType::ArchElement},
		};
		QMap<QString, ToolType>::const_iterator it = tools.find(tokens.at(1));
		if (it == tools.end()) { *error = "unknown tool '" + tokens.at(1) + "'"; return false; }
		// the toolbar of an FA or an architecture tab has no such tool (EDIT-MODE-7)
		if (!scene->hasTool(it.value()) && it.value() == ToolType::ArchJunction && scene->toolMode() == MODE_ARCH) {
			*error = "a block diagram has no junctions";
			return false;
		}
		if (!scene->hasTool(it.value())) {
			*error = "the tool " + tokens.at(1) + " is not in the " +
				(scene->toolMode() == MODE_FA ? QString("FA") : scene->toolMode()) + " mode";
			return false;
		}
		if (element) {
			if (!ElementLibrary::instance().definition(tokens.at(2))) {
				*error = "no element type '" + tokens.at(2) + "' in the library";
				return false;
			}
			if (!scene->hasArchElement(tokens.at(2))) {
				*error = "a block diagram has no " + tokens.at(2) + ": it is of the circuit";
				return false;
			}
			scene->setArchElementType(tokens.at(2));
		}
		scene->setCurrentTool(it.value());
		return true;
	}
	double v[2];
	if (!toNumbers(tokens, 1, 2, v)) { *error = cmd + " requires the x y coordinates"; return false; }
	QPointF pos(v[0], v[1]);
	if (cmd == "drag" || cmd == "release") {
		if (tokens.size() != 3) { *error = cmd + " takes the coordinates only"; return false; }
		if (!state->pressed) { *error = cmd + " without a press"; return false; }
		if (cmd == "drag") {
			sendMouse(scene, QEvent::GraphicsSceneMouseMove, pos, Qt::LeftButton, state->mods);
		} else {
			sendMouse(scene, QEvent::GraphicsSceneMouseRelease, pos, Qt::NoButton, state->mods);
			state->pressed = false;
			state->clicked = true;
			state->clickPos = pos;
		}
		return true;
	}
	Qt::KeyboardModifiers mods;
	if (!parseModifiers(tokens, 3, &mods, error)) return false;
	if (state->pressed) { *error = cmd + " while the button is pressed"; return false; }
	if (cmd == "double-click") {
		// a GUI double click is press, release, double click, release; the scene
		// turns a double click on another item than the last grabber into a press,
		// so the first click is sent unless the command before was it (the gesture
		// log records it as press and release). The last release ends the grab.
		if (!clicked || (state->clickPos - pos).manhattanLength() > doubleClickDistance()) {
			sendMouse(scene, QEvent::GraphicsSceneMousePress, pos, Qt::LeftButton, mods);
			sendMouse(scene, QEvent::GraphicsSceneMouseRelease, pos, Qt::NoButton, mods);
		}
		sendMouse(scene, QEvent::GraphicsSceneMouseDoubleClick, pos, Qt::LeftButton, mods);
		sendMouse(scene, QEvent::GraphicsSceneMouseRelease, pos, Qt::NoButton, mods);
		return true;
	}
	sendMouse(scene, QEvent::GraphicsSceneMousePress, pos, Qt::LeftButton, mods);
	if (cmd == "press") {
		state->pressed = true;
		state->mods = mods;
	} else {
		sendMouse(scene, QEvent::GraphicsSceneMouseRelease, pos, Qt::NoButton, mods);
		state->clicked = true;
		state->clickPos = pos;
	}
	return true;
}

// the edits of the Interface dock (EDIT-PROJ-16, EDIT-PROJ-17): the events and the aliases of the machine
// of the selected element, else of the first one
static bool isProgramVerb(const QString& cmd)
{
	return cmd == "insert-event" || cmd == "new-alias" || cmd == "rename-alias" || cmd == "set-alias" ||
		cmd == "delete-alias";
}

static bool runProgramVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	const QString& cmd = tokens.first();
	CyberiadaSMModel* model = win->getModel();
	if (model->isArchitecture() || model->isFA()) {
		*error = "'" + cmd + "' is a verb of a state machine";
		return false;
	}
	const QStringList selected = win->getScene()->selectedIds();
	Cyberiada::Element* element = selected.size() == 1 ? model->idToElement(selected.first()) : nullptr;
	const PlatformDescription platform = ExecutionContext::platformOf(model->rootDocument(), win->currentTab()->baseFile());
	ProgramEdit edit(model, platform, ProgramEdit::machineOf(model, element));
	if (cmd == "insert-event" || cmd == "delete-alias") {
		if (tokens.size() != 2) { *error = cmd + " requires a name"; return false; }
		return cmd == "insert-event" ? edit.insertEvent(element, tokens.at(1), error)
									 : edit.deleteAlias(tokens.at(1), error);
	}
	if (cmd == "new-alias") {
		const bool leave = tokens.value(3) == "uses=no";
		if (tokens.size() != (leave ? 4 : 3)) { *error = "new-alias requires <name> <event> [uses=no]"; return false; }
		return edit.newAlias(tokens.at(1), tokens.at(2), !leave, error);
	}
	if (tokens.size() != 3) {
		*error = cmd + (cmd == "set-alias" ? " requires <name> <event>" : " requires <name> <new name>");
		return false;
	}
	return cmd == "set-alias" ? edit.setAlias(tokens.at(1), tokens.at(2), error)
							  : edit.renameAlias(tokens.at(1), tokens.at(2), error);
}

// the run settings (EDIT-TOOL-14, EDIT-TEXT-14): snap on|off, grid <n> and
// render-markdown on|off, never persisted
static bool isSettingVerb(const QString& cmd)
{
	return cmd == "snap" || cmd == "grid" || cmd == "render-markdown" || cmd == "preview" || cmd == "text-width" ||
		cmd == "indent-width" || cmd == "indent-with";
}

static bool runSettingVerb(const QStringList& tokens, QString* error)
{
	SettingsManager& sm = SettingsManager::instance();
	if (tokens.size() != 2) { *error = tokens.first() + " takes one argument"; return false; }
	if (tokens.first() == "snap") {
		if (tokens.at(1) != "on" && tokens.at(1) != "off") {
			*error = "snap requires on or off";
			return false;
		}
		sm.overrideSnapMode(tokens.at(1) == "on");
		return true;
	}
	if (tokens.first() == "preview") {
		// View > Preview for the run (EDIT-MD-11)
		if (tokens.at(1) != "on" && tokens.at(1) != "off") {
			*error = "preview requires on or off";
			return false;
		}
		sm.overrideMarkdownPreview(tokens.at(1) == "on");
		return true;
	}
	if (tokens.first() == "text-width") {
		// the width of the fill for the run (EDIT-MD-22)
		bool ok = false;
		int width = tokens.at(1).toInt(&ok);
		if (!ok || width < TEXT_WIDTH_MIN || width > TEXT_WIDTH_MAX) {
			*error = QString("text-width requires %1..%2").arg(TEXT_WIDTH_MIN).arg(TEXT_WIDTH_MAX);
			return false;
		}
		sm.overrideTextWidth(width);
		return true;
	}
	if (tokens.first() == "indent-width") {
		// the indent width for the run (EDIT-INDENT-7)
		bool ok = false;
		int width = tokens.at(1).toInt(&ok);
		if (!ok || width < INDENT_WIDTH_MIN || width > INDENT_WIDTH_MAX) {
			*error = QString("indent-width requires %1..%2").arg(INDENT_WIDTH_MIN).arg(INDENT_WIDTH_MAX);
			return false;
		}
		sm.overrideIndentWidth(width);
		return true;
	}
	if (tokens.first() == "indent-with") {
		// the form of the indents for the run (EDIT-INDENT-4)
		if (tokens.at(1) != EDITOR_INDENT_SPACES && tokens.at(1) != EDITOR_INDENT_TABS) {
			*error = "indent-with requires spaces or tabs";
			return false;
		}
		sm.overrideIndentTabs(tokens.at(1) == EDITOR_INDENT_TABS);
		return true;
	}
	if (tokens.first() == "render-markdown") {
		if (tokens.at(1) != "on" && tokens.at(1) != "off") {
			*error = "render-markdown requires on or off";
			return false;
		}
		sm.overrideRenderMarkdownComments(tokens.at(1) == "on");
		return true;
	}
	bool ok = false;
	int spacing = tokens.at(1).toInt(&ok);
	if (!ok || spacing <= 0) { *error = "grid requires a positive spacing"; return false; }
	sm.overrideGridSpacing(spacing);
	return true;
}

// the document verbs (EDIT-DOC-9/11, EDIT-MODE-16): the tab line and the Document
// menu as the GUI drives them
static bool isDocumentVerb(const QString& cmd)
{
	return cmd == "open" || cmd == "new-document" || cmd == "new-architecture" || cmd == "switch" || cmd == "close" ||
		cmd == "mode" || cmd == "read-only" || cmd == "compare" || cmd == "geometry" ||
		cmd == "refresh" || cmd == "save" || cmd == "next-change" || cmd == "previous-change" ||
		cmd == "ignore-whitespace" || cmd == "disk-check" || cmd == "disk" || cmd == "sync-schemes" ||
		cmd == "create-circuit" || cmd == "create-block-diagram";
}

// == schemes: the rows of Sync Schemes..., x ticked, - one that cannot be applied with its reason
// (EDIT-ARCH-41)
static void printSchemeRows(const QList<SchemeRow>& rows)
{
	printf("== schemes\n");
	if (rows.isEmpty()) printf("none\n");
	for (const SchemeRow& r : rows) {
		printf("[%s] %s %s %s: %s -> %s (%s)\n", r.ticked() ? "x" : r.problem.isEmpty() ? " " : "-",
			   qPrintable(r.label), qPrintable(r.element + (r.port.isEmpty() ? QString() : "." + r.port)),
			   qPrintable(r.whatText()), r.now.isEmpty() ? "-" : qPrintable(r.now),
			   r.next.isEmpty() ? "-" : qPrintable(r.next), qPrintable(r.problem.isEmpty() ? r.source : r.problem));
	}
	fflush(stdout);
}

// sync-schemes [dry-run], create-circuit|create-block-diagram [<file>] [link=no] (EDIT-ARCH-41/42)
static bool runSchemeVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	const QString& cmd = tokens.first();
	if (cmd == "sync-schemes") {
		const bool dry = tokens.value(1) == "dry-run";
		if (tokens.size() > (dry ? 2 : 1)) { *error = "sync-schemes takes dry-run only"; return false; }
		const QList<SchemeRow> rows = win->schemeRows(error);
		if (!error->isEmpty()) return false;
		printSchemeRows(rows);
		if (dry) return true;
		QList<SchemeRow> chosen;
		for (const SchemeRow& r : rows) {
			if (r.ticked()) chosen << r;
		}
		return win->applySchemes(chosen, error);
	}
	QString file;
	bool link = true;
	for (int i = 1; i < tokens.size(); i++) {
		if (tokens[i] == "link=no") link = false;
		else if (file.isEmpty()) file = tokens[i];
		else { *error = cmd + " takes [<file>] [link=no]"; return false; }
	}
	QString notice;
	if (!win->createScheme(cmd == "create-circuit" ? ArchScheme::Circuit : ArchScheme::Block, file, link, error,
						   &notice)) {
		return false;
	}
	if (!notice.isEmpty()) printf("%s\n", qPrintable(notice));
	fflush(stdout);
	return true;
}

// save [<file>]: Save, or Save As the file with the defaults of its dialog (EDIT-DOC-11)
static bool saveDocument(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	EditorDocument* doc = win->currentTab();
	if (win->currentComparison()) {
		*error = "a diff tab cannot be saved";
		return false;
	}
	if (win->currentRecord()) {
		*error = "a record is written as it is recorded";
		return false;
	}
	if (win->currentRecords()) {
		*error = "the list of the records has nothing to save";
		return false;
	}
	if (tokens.size() == 1) {
		if (!doc->hasFile()) {
			*error = "the document has no file: save <file> names one";
			return false;
		}
		// Save is enabled for a modified document in an editable tab (EDIT-IO-7)
		if (doc->isClean()) return true;
		if (!doc->isEditable()) {
			*error = "the tab is read-only";
			return false;
		}
		// the file changed on disk is not written over (EDIT-DOC-17)
		if (!win->confirmDiskOverwrite(doc, error)) return false;
		return doc->save(error);
	}
	QString path = tokens.mid(1).join(' ');
	if (TextDocument* text = win->currentFileText()) return text->saveAs(path, error);
	CyberiadaSMEditorDocument* diagram = win->currentDocument();
	return diagram->saveAs(path, Cyberiada::formatCyberiada10, false, false, false, false, false, error);
}

// plugin <id>[:<action>] [<name>=<value> ...] (EDIT-PLUG-61): a session action takes
// the lines up to end as its verbs (EDIT-PLUG-62); a failed run goes on with the script
static bool runPluginVerb(CyberiadaSMEditorWindow* win, const QString& line, QTextStream& in, int* lineno,
						  BatchPluginRuns* plugins, QString* error)
{
	QStringList items;
	if (!splitPluginItems(line.section(QRegularExpression("\\s+"), 1), &items, error)) return false;
	if (items.isEmpty()) {
		*error = "plugin needs an id[:action]";
		return false;
	}
	BatchPluginRun run;
	if (!findBatchAction(items.takeFirst(), &run, error)) return false;
	QString reason = win->pluginDisabledReason(*run.plugin, *run.action, win->currentTab());
	if (!reason.isEmpty()) {
		*error = QString("%1:%2 is disabled: %3").arg(run.plugin->descriptor.id, run.action->id, reason);
		return false;
	}
	int verbLine = *lineno;
	QStringList session;
	if (run.action->session) {
		bool closed = false;
		while (!closed && !in.atEnd()) {
			QString next = in.readLine();
			(*lineno)++;
			if (next.trimmed() == "end") closed = true;
			else session.append(next);
		}
		if (!closed) {
			*error = QString("the session block of line %1 has no end").arg(verbLine);
			return false;
		}
	}
	QString message;
	int code = runBatchAction(*win, &run, items, run.action->session ? &session : nullptr, verbLine + 1,
							  QString("of line %1").arg(verbLine), plugins->dumping, &message);
	if (code == batchUsageError) {
		*error = message;
		return false;
	}
	plugins->runs.append(run);
	if (code != batchOK) {
		// indented, so no reader takes the reason for a script error of its own line
		fprintf(stderr, "the plugin run of line %d failed\n  %s\n", verbLine,
				qPrintable(message.replace('\n', "\n  ")));
	}
	return true;
}

// switch/close address a tab by its index or its title
static EditorDocument* documentByToken(CyberiadaSMEditorWindow* win, const QString& token)
{
	bool isIndex = false;
	int index = token.toInt(&isIndex);
	if (isIndex) return win->tabAt(index);
	for (int i = 0; i < win->documentCount(); i++) {
		if (win->tabAt(i)->title() == token) return win->tabAt(i);
	}
	return nullptr;
}

static bool runDocumentVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	const QString& cmd = tokens.first();
	if (cmd == "save") return saveDocument(win, tokens, error);
	if (cmd == "open") {
		// open <file> [reconstruct|reconstruct-sm|strict ...]
		if (tokens.size() < 2) { *error = "open needs a file"; return false; }
		bool reconstruct = false, reconstruct_sm = false, strict = false;
		for (int i = 2; i < tokens.size(); i++) {
			if (tokens[i] == "reconstruct") reconstruct = true;
			else if (tokens[i] == "reconstruct-sm") reconstruct_sm = true;
			else if (tokens[i] == "strict") strict = true;
			else { *error = "unknown open option " + tokens[i]; return false; }
		}
		return win->openFile(tokens[1], error, reconstruct, reconstruct_sm, strict);
	}
	if (cmd == "sync-schemes" || cmd == "create-circuit" || cmd == "create-block-diagram") {
		return runSchemeVerb(win, tokens, error);
	}
	if (cmd == "new-architecture") {
		// new-architecture [<platform> [<board type>]] [scheme=block|circuit]: an untitled tab of the
		// dialect (EDIT-ARCH-1), a circuit unless told (EDIT-ARCH-43)
		QStringList given;
		ArchScheme scheme = ArchScheme::Circuit;
		for (int i = 1; i < tokens.size(); i++) {
			if (tokens[i] == "scheme=" ARCH_SCHEME_BLOCK) scheme = ArchScheme::Block;
			else if (tokens[i] != "scheme=" ARCH_SCHEME_CIRCUIT) given << tokens[i];
		}
		if (given.size() > 2 || given.filter(QRegularExpression("^scheme=")).size() > 0) {
			*error = "new-architecture takes [<platform> [<board type>]] [scheme=block|circuit]";
			return false;
		}
		return win->newArchitectureDocument(given.value(0), given.value(1), error, scheme);
	}
	if (cmd == "new-document") {
		// new-document [hsm|fa|<text mode>]: an untitled tab, File > New (EDIT-MODE-5/13)
		if (tokens.size() > 2) { *error = "new-document takes one mode at most"; return false; }
		if (tokens.size() == 2 && isTextMode(tokens[1])) {
			win->setCurrentDocument(win->newTextDocument(tokens[1]));
			return true;
		}
		if (tokens.size() == 2 && tokens[1] != MODE_HSM && tokens[1] != MODE_FA) {
			*error = "a new document cannot be in the mode " + tokens[1];
			return false;
		}
		CyberiadaSMEditorDocument* doc = win->newDocument();
		if (tokens.size() == 2 && tokens[1] == MODE_FA) doc->model()->setNewDocumentFA(true);
		win->setCurrentDocument(doc);
		return true;
	}
	if (cmd == "mode") {
		// mode <id>: Document > Mode; inspection opens the inspection tab
		if (tokens.size() != 2) { *error = "mode needs a mode"; return false; }
		if (win->setDocumentMode(win->currentTab(), tokens[1], error)) return true;
		if (error->isEmpty()) *error = "the mode " + tokens[1] + " is refused";
		return false;
	}
	if (cmd == "read-only") {
		if (tokens.size() != 2 || (tokens[1] != "on" && tokens[1] != "off")) {
			*error = "read-only requires on or off";
			return false;
		}
		EditorDocument* doc = win->currentTab();
		if (tokens[1] == "off" && doc->traits().readOnly) {
			*error = "the mode " + doc->mode() + " is read-only";
			return false;
		}
		if (tokens[1] == "off" && doc->isImplicit()) { *error = "the implicit view is read-only"; return false; }
		win->setDocumentReadOnly(doc, tokens[1] == "on");
		return true;
	}
	if (cmd == "compare") {
		// compare <index|title|file|saved>: a diff tab of the active diagram (EDIT-MODE-16),
		// a text diff tab of the active text (EDIT-MODE-25)
		if (tokens.size() < 2) { *error = "compare needs a tab, a file or saved"; return false; }
		if (TextDocument* text = win->currentFileText()) {
			QString what = tokens.mid(1).join(' ');
			DiffOrigin base;
			if (what == "saved") {
				if (!text->hasFile()) { *error = "the document has no saved file"; return false; }
				base.kind = DiffOrigin::originSaved;
				base.tab = text;
				base.path = text->filePath();
				base.label = "saved";
			} else if (EditorDocument* tab = documentByToken(win, what)) {
				TextDocument* other = qobject_cast<TextDocument*>(tab->source());
				if (!other) { *error = "the tab " + what + " holds no text"; return false; }
				base.kind = DiffOrigin::originTab;
				base.tab = other;
				base.label = other->title();
			} else if (QFileInfo(what).isFile()) {
				base.kind = DiffOrigin::originFile;
				base.path = what;
				base.label = QFileInfo(what).fileName();
			} else {
				*error = "no tab or file " + what;
				return false;
			}
			return win->compareText(text, base, error) != nullptr;
		}
		CyberiadaSMEditorDocument* source = win->currentDocument();
		if (!source) { *error = "the active tab holds no diagram"; return false; }
		QString what = tokens.mid(1).join(' ');
		DiffOrigin base;
		if (what == "saved") {
			if (!source->hasFile()) { *error = "the document has no saved file"; return false; }
			base.kind = DiffOrigin::originSaved;
			base.tab = source;
			base.path = source->filePath();
			base.label = "saved";
		} else if (EditorDocument* tab = documentByToken(win, what)) {
			CyberiadaSMEditorDocument* doc = qobject_cast<CyberiadaSMEditorDocument*>(tab);
			if (!doc) { *error = "the tab " + what + " holds no diagram"; return false; }
			base.kind = DiffOrigin::originTab;
			base.tab = doc;
			base.label = doc->title();
		} else if (QFileInfo(what).isFile()) {
			base.kind = DiffOrigin::originFile;
			base.path = what;
			base.label = QFileInfo(what).fileName();
		} else {
			*error = "no tab or file " + what;
			return false;
		}
		return win->compareDocument(source, base, error) != nullptr;
	}
	if (cmd == "next-change" || cmd == "previous-change") {
		// the ends stop, as the menu does (EDIT-MODE-22)
		ComparisonDocument* diff = win->currentComparison();
		if (!diff) { *error = cmd + " needs an active diff tab"; return false; }
		if (tokens.size() != 1) { *error = cmd + " takes no argument"; return false; }
		diff->moveChange(cmd == "next-change" ? 1 : -1);
		return true;
	}
	if (cmd == "ignore-whitespace") {
		TextDiffDocument* diff = win->currentTextDiff();
		if (!diff) { *error = "ignore-whitespace needs an active text diff tab"; return false; }
		if (tokens.size() != 2 || (tokens[1] != "on" && tokens[1] != "off")) {
			*error = "ignore-whitespace requires on or off";
			return false;
		}
		diff->setIgnoreWhitespace(tokens[1] == "on");
		return true;
	}
	// disk-check and disk reload|keep|compare|close: the check of the window activation and
	// the answers of the bar (EDIT-DOC-18)
	if (cmd == "disk-check") {
		if (tokens.size() != 1) { *error = "disk-check takes no argument"; return false; }
		win->checkDisk();
		return true;
	}
	if (cmd == "disk") {
		if (tokens.size() != 2) { *error = "disk needs reload, keep, compare or close"; return false; }
		return win->answerDiskBar(tokens[1], error);
	}
	if (cmd == "refresh") {
		ComparisonDocument* diff = win->currentComparison();
		if (!diff) { *error = "refresh needs an active diff tab"; return false; }
		if (tokens.size() != 1) { *error = "refresh takes no argument"; return false; }
		return win->refreshDiff(diff, error, true);
	}
	if (cmd == "geometry") {
		DiffDocument* diff = win->currentDiff();
		if (!diff) { *error = cmd + " needs an active diff tab"; return false; }
		if (tokens.size() != 2 || (tokens[1] != "on" && tokens[1] != "off")) {
			*error = "geometry requires on or off";
			return false;
		}
		diff->setGeometry(tokens[1] == "on");
		return true;
	}
	if (cmd == "switch") {
		if (tokens.size() != 2) { *error = "switch needs a tab index or title"; return false; }
		EditorDocument* doc = documentByToken(win, tokens[1]);
		if (!doc) { *error = "no document " + tokens[1]; return false; }
		win->setCurrentDocument(doc);
		return true;
	}
	// close [index|title] [discard]: a modified document needs the discard word
	bool discard = tokens.last() == "discard" && tokens.size() > 1;
	int args = tokens.size() - (discard ? 2 : 1);
	if (args > 1) { *error = "close takes a tab and the discard word at most"; return false; }
	EditorDocument* doc = args == 1 ? documentByToken(win, tokens[1]) : win->currentTab();
	if (!doc) { *error = "no document " + tokens[1]; return false; }
	// a text and its table are one document (EDIT-DATA-9)
	if (!doc->isClean() && !discard && !win->otherTab(doc)) {
		*error = QString("document %1 has unsaved changes (close ... discard drops them)").arg(doc->title());
		return false;
	}
	return win->closeDocument(doc, true);
}

// the Markdown verbs (EDIT-MD-12): the tools of the active Markdown tab
static bool isMarkdownVerb(const QString& cmd)
{
	return cmd == "insert-image" || cmd == "insert-diagram" || cmd == "insert-link" ||
		cmd == "update-diagram-images" || cmd == "check" || cmd == "fill-paragraph" || cmd == "unfill-paragraph" ||
		cmd == "insert-formula" || cmd == "edit-formula" || cmd == "indent-region" || cmd == "untabify";
}

// the batch draws in the --font family, never in a font of the GUI settings
static QString batchDiagramFont;

void setBatchDiagramFont(const QString& family)
{
	batchDiagramFont = family;
}

// the active Markdown tab with a file: the inserted files go into its folder (EDIT-MD-4); a
// formula writes no file (EDIT-MD-24)
static TextDocument* markdownTab(CyberiadaSMEditorWindow* win, const QString& cmd, QString* error,
								 bool needsFile = true)
{
	TextDocument* text = win->currentText();
	if (!text || text->mode() != MODE_MARKDOWN) {
		*error = cmd + " needs an active Markdown tab";
		return nullptr;
	}
	if (!text->isEditable()) {
		*error = "the tab is read-only";
		return nullptr;
	}
	if (needsFile && !text->hasFile()) {
		*error = "the text has no file: save <file> names one";
		return nullptr;
	}
	return text;
}

// insert-image <file> [crop <x>,<y>,<w>,<h>] [rotate 90|180|270] [width <px>] [to <dir>]
// [line <n>] [<alt>]: Insert Image, a clash keeping both (EDIT-MD-2/3)
static bool insertImageVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = markdownTab(win, tokens.first(), error);
	if (!text) return false;
	if (tokens.size() < 2) { *error = "insert-image needs an image file"; return false; }
	ImageInsert insert;
	insert.source = QFileInfo(tokens[1]).absoluteFilePath();
	insert.baseDir = text->baseDir();
	if (!isInsertableImage(insert.source)) { *error = "not an image: " + tokens[1]; return false; }
	QString folder = MARKDOWN_IMAGE_FOLDER;
	int before = text->lineCount() + 1;
	int i = 2;
	for (; i + 1 < tokens.size(); i += 2) {
		const QString& key = tokens[i];
		const QString& value = tokens[i + 1];
		bool ok = true;
		if (key == "crop") {
			QStringList n = value.split(',');
			int v[] = {0, 0, 0, 0};
			const int parts = sizeof(v) / sizeof(v[0]);
			ok = n.size() == parts;
			for (int k = 0; ok && k < parts; k++) v[k] = n[k].toInt(&ok);
			ok = ok && v[2] > 0 && v[3] > 0;
			if (ok) insert.edits.crop = QRect(v[0], v[1], v[2], v[3]);
		} else if (key == "rotate") {
			insert.edits.rotation = value.toInt(&ok);
			ok = ok && insert.edits.rotation > 0 && insert.edits.rotation < IMAGE_FULL_TURN &&
				insert.edits.rotation % IMAGE_QUARTER_TURN == 0;
		} else if (key == "width") {
			insert.edits.maxWidth = value.toInt(&ok);
			ok = ok && insert.edits.maxWidth > 0;
		} else if (key == "to") {
			folder = value;
		} else if (key == "line") {
			before = value.toInt(&ok);
			ok = ok && before > 0;
		} else {
			break;
		}
		if (!ok) { *error = QString("bad %1 value %2").arg(key, value); return false; }
	}
	insert.alt = i < tokens.size() ? restOfLine(tokens, i) : QFileInfo(insert.source).completeBaseName();
	if (isSvgFile(insert.source) && !insert.edits.isEmpty()) {
		*error = "an SVG image is copied as it is, without the edits";
		return false;
	}
	insert.target = proposeImageTarget(insert, folder);
	QByteArray data;
	QString format;
	if (!imageInsertData(insert, &data, &format, error)) return false;
	if (imageTargetClashes(insert, data)) {
		QFileInfo target(insert.target);
		insert.target = numberedFileName(target.absolutePath(), target.completeBaseName(), target.suffix());
	}
	if (!writeImageInsert(insert, data, error)) return false;
	return text->insertBlock(markdownImageLine(insert.alt, insert.target, insert.baseDir), before,
							 "insert image");
}

// insert-diagram <graphml> [to <dir>] [line <n>] [<alt>]: Insert Diagram, a clash keeping
// both (EDIT-MD-5)
static bool insertDiagramVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = markdownTab(win, tokens.first(), error);
	if (!text) return false;
	if (tokens.size() < 2) { *error = "insert-diagram needs a diagram file"; return false; }
	QString source = QDir::cleanPath(QFileInfo(tokens[1]).absoluteFilePath());
	if (!QFileInfo(source).isFile()) { *error = "no diagram file " + tokens[1]; return false; }
	QString folder = MARKDOWN_DIAGRAM_FOLDER;
	int before = text->lineCount() + 1;
	int i = 2;
	for (; i + 1 < tokens.size(); i += 2) {
		bool ok = true;
		if (tokens[i] == "to") folder = tokens[i + 1];
		else if (tokens[i] == "line") ok = (before = tokens[i + 1].toInt(&ok)) > 0 && ok;
		else break;
		if (!ok) { *error = "bad line value " + tokens[i + 1]; return false; }
	}
	QString alt = i < tokens.size() ? restOfLine(tokens, i) : diagramFileTitle(source);
	QString baseDir = text->baseDir();
	QString target = source;
	if (!isInsideDirectory(source, baseDir)) {
		target = QDir::cleanPath(QDir(QDir(baseDir).filePath(folder)).filePath(QFileInfo(source).fileName()));
		if (QFileInfo::exists(target) && !sameFileContent(source, target)) {
			QFileInfo info(target);
			target = numberedFileName(info.absolutePath(), info.completeBaseName(), info.suffix());
		}
		if (!copyFileOver(source, target, error)) return false;
	}
	QFileInfo info(target);
	QString svg = QDir(info.absolutePath()).filePath(info.completeBaseName() + ".svg");
	if (!renderDiagramFile(target, svg, batchDiagramFont, error)) return false;
	return text->insertBlock(markdownDiagramLine(alt, svg, target, baseDir), before, "insert diagram");
}

// update-diagram-images [all]: Update Diagram Images, the results as == update (EDIT-MD-7)
static bool updateDiagramImagesVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = win->currentText();
	if (!text || text->mode() != MODE_MARKDOWN) {
		*error = tokens.first() + " needs an active Markdown tab";
		return false;
	}
	if (tokens.size() > 2 || (tokens.size() == 2 && tokens[1] != "all")) {
		*error = "update-diagram-images takes all at most";
		return false;
	}
	QList<DiagramImage> images = markdownDiagramImages(text->text(), text->baseDir());
	QList<DiagramUpdate> updates = updateDiagramImages(images, tokens.size() == 2, batchDiagramFont);
	std::cout << "== update" << std::endl;
	if (updates.isEmpty()) std::cout << "none" << std::endl;
	for (const DiagramUpdate& u : updates) {
		QString svg = markdownPath(u.image.svg, text->baseDir());
		std::cout << u.image.image.line << " " << qPrintable(u.updated ? "updated " + svg : "failed " + svg + ": " + u.error)
				  << std::endl;
	}
	return true;
}

// check: F7 as == check: the broken links of a Markdown tab (EDIT-MD-8), the findings of a diagram
// (EDIT-ARCH-15, EDIT-MODE-9, EDIT-PROJ-13) and of a data description (EDIT-DATA-1)
static bool checkVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = win->currentFileText();
	bool markdown = text && text->mode() == MODE_MARKDOWN;
	bool data = CyberiadaSMEditorWindow::canCheckData(text);
	if (!markdown && !data && !win->canCheck()) {
		*error = "check needs an active Markdown tab, a data description, an architecture, an automaton or a program of a described platform";
		return false;
	}
	if (tokens.size() != 1) { *error = "check takes no argument"; return false; }
	if (!markdown) {
		QString file = data ? text->filePath() : win->getModel()->documentPath();
		printFindings(data ? win->checkData(text) : win->checkDiagram(), file.isEmpty() ? QDir::currentPath() : QFileInfo(file).absolutePath());
		return true;
	}
	QList<PluginDiagnostic> findings = win->checkMarkdown(text);
	std::cout << "== check" << std::endl;
	if (findings.isEmpty()) std::cout << "none" << std::endl;
	for (const PluginDiagnostic& f : findings) {
		std::cout << f.line << ":" << f.column << " " << (f.rule.isEmpty() ? "" : qPrintable(f.rule + " "))
				  << qPrintable(f.message) << std::endl;
	}
	return true;
}

// insert-link <target> [line <n>] [<text>]: Insert Link as a paragraph of its own; the target
// is written as given, relative to the text; a missing file or an anchor no heading has is
// refused (EDIT-MD-9/12)
static bool insertLinkVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = markdownTab(win, tokens.first(), error);
	if (!text) return false;
	if (tokens.size() < 2) { *error = "insert-link needs a target"; return false; }
	QString target = tokens[1];
	int before = text->lineCount() + 1;
	int i = 2;
	if (i + 1 < tokens.size() && tokens[i] == "line") {
		bool ok = false;
		before = tokens[i + 1].toInt(&ok);
		if (!ok || before <= 0) { *error = "bad line value " + tokens[i + 1]; return false; }
		i += 2;
	}
	QString label = target;
	QUrl url(target, QUrl::TolerantMode);
	// an address is not checked; a one-letter scheme is a Windows drive
	if (url.scheme().size() <= 1) {
		QString fragment = url.hasFragment() ? url.fragment(QUrl::FullyDecoded) : QString();
		if (url.path().isEmpty() && fragment.isEmpty()) { *error = "insert-link needs a target"; return false; }
		QString markdown = text->text();
		if (!url.path().isEmpty()) {
			QString file = markdownImagePath(target, text->baseDir());
			if (file.isEmpty() || !QFileInfo::exists(file)) { *error = "no such file " + url.path(); return false; }
			label = QFileInfo(file).fileName();
			if (!fragment.isEmpty()) {
				TextDocument* open = win->findTextTab(file);
				QFile other(file);
				markdown = open ? open->text()
								: (other.open(QIODevice::ReadOnly) ? QString::fromUtf8(other.readAll()) : QString());
			}
		}
		if (!fragment.isEmpty()) {
			bool found = false;
			for (const MarkdownHeading& h : markdownHeadings(markdown)) {
				if (h.anchor == fragment.toLower()) {
					found = true;
					label = h.title;
					break;
				}
			}
			if (!found) { *error = "no heading for " + target; return false; }
		}
	}
	if (i < tokens.size()) label = restOfLine(tokens, i);
	return text->insertBlock(markdownLinkLine(label, target), before, "insert link");
}

// the TeX of a formula verb: the rest of the line as written, the \n of restOfLine would break \nu
static QString formulaTex(const QStringList& tokens, int from)
{
	return tokens.mid(from).join(" ");
}

// insert-formula [display] [line <n>] <tex>: Insert Formula as a paragraph of its own
// (EDIT-MD-24/26)
static bool insertFormulaVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = markdownTab(win, tokens.first(), error, false);
	if (!text) return false;
	int i = 1;
	bool display = i < tokens.size() && tokens[i] == "display";
	if (display) i++;
	int before = text->lineCount() + 1;
	if (i + 1 < tokens.size() && tokens[i] == "line") {
		bool ok = false;
		before = tokens[i + 1].toInt(&ok);
		if (!ok || before <= 0) { *error = "bad line value " + tokens[i + 1]; return false; }
		i += 2;
	}
	QString written = markdownFormulaText(formulaTex(tokens, i), display);
	if (written.isEmpty()) { *error = "insert-formula needs a TeX"; return false; }
	return text->insertBlock(written, before, "insert formula");
}

// edit-formula <line> <column> [inline|display] <tex>: Edit Formula of the formula holding the
// character at line:column from 1, its kind kept unless given (EDIT-MD-25/26)
static bool editFormulaVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = markdownTab(win, tokens.first(), error, false);
	if (!text) return false;
	bool lineOk = false, columnOk = false;
	int line = tokens.size() > 2 ? tokens[1].toInt(&lineOk) : 0;
	int column = tokens.size() > 2 ? tokens[2].toInt(&columnOk) : 0;
	if (!lineOk || !columnOk) { *error = "edit-formula needs <line> <column>"; return false; }
	QString source = text->text();
	QStringList lines = source.split('\n');
	if (line <= 0 || line > lines.size() || column <= 0 || column > lines[line - 1].length()) {
		*error = QString("the text has no %1:%2").arg(line).arg(column);
		return false;
	}
	int position = column - 1;
	for (int k = 0; k < line - 1; k++) position += lines[k].length() + 1;
	MarkdownFormula formula = markdownFormulaAt(source, position);
	if (formula.isNull()) { *error = QString("no formula at %1:%2").arg(line).arg(column); return false; }
	int i = 3;
	bool display = formula.display;
	if (i < tokens.size() && (tokens[i] == "inline" || tokens[i] == "display")) {
		display = tokens[i] == "display";
		i++;
	}
	QString written = markdownFormulaText(formulaTex(tokens, i), display, markdownCharBefore(source, formula.begin),
										  markdownCharAfter(source, formula.end));
	if (written.isEmpty()) { *error = "edit-formula needs a TeX"; return false; }
	return text->replaceRange(formula.begin, formula.end, written, "edit formula");
}

// fill-paragraph|unfill-paragraph [line <n>|lines <n>-<m>|all]: Fill or Unfill Paragraph of the
// active Markdown or Plain text tab, the unit of the cursor without an argument (EDIT-MD-20)
static bool fillVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = win->currentText();
	bool unfill = tokens.first() == "unfill-paragraph";
	if (!text || text->fillKind() == textFillNone) {
		*error = tokens.first() + " needs an active Markdown or Plain text tab";
		return false;
	}
	if (!text->canFill()) { *error = "the tab is read-only"; return false; }
	if (tokens.size() == 1) return text->fill(unfill);
	int first = 0;
	int last = 0;
	bool ok = false;
	if (tokens.size() == 2 && tokens[1] == "all") {
		first = 1;
		last = text->lineCount();
		ok = true;
	} else if (tokens.size() == 3 && tokens[1] == "line") {
		first = last = tokens[2].toInt(&ok);
	} else if (tokens.size() == 3 && tokens[1] == "lines") {
		QStringList range = tokens[2].split('-');
		bool lastOk = false;
		if (range.size() == 2) {
			first = range[0].toInt(&ok);
			last = range[1].toInt(&lastOk);
		}
		ok = ok && lastOk;
	}
	if (!ok) { *error = tokens.first() + " takes line <n>, lines <n>-<m> or all"; return false; }
	if (!text->fillLines(first, last, unfill)) {
		*error = QString("the text has no lines %1-%2").arg(first).arg(last);
		return false;
	}
	return true;
}

// indent-region|untabify [line <n>|lines <n>-<m>]: Indent Region or Convert Tabs to Spaces of the
// active text tab, the whole text without an argument (EDIT-INDENT-6/9)
static bool indentVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	TextDocument* text = win->currentText();
	bool untabify = tokens.first() == "untabify";
	if (!text) {
		*error = tokens.first() + " needs an active text tab";
		return false;
	}
	if (!text->canUntabify()) { *error = "the tab is read-only"; return false; }
	if (!untabify && !text->canIndent()) {
		*error = "indent-region needs a Markdown tab or a tab of a language with indent rules";
		return false;
	}
	int first = 1;
	int last = text->lineCount();
	bool ok = tokens.size() == 1;
	if (tokens.size() == 3 && tokens[1] == "line") {
		first = last = tokens[2].toInt(&ok);
	} else if (tokens.size() == 3 && tokens[1] == "lines") {
		QStringList range = tokens[2].split('-');
		bool lastOk = false;
		if (range.size() == 2) {
			first = range[0].toInt(&ok);
			last = range[1].toInt(&lastOk);
		}
		ok = ok && lastOk;
	}
	if (!ok) { *error = tokens.first() + " takes line <n> or lines <n>-<m>"; return false; }
	if (!text->indentLines(first, last, untabify)) {
		*error = QString("the text has no lines %1-%2").arg(first).arg(last);
		return false;
	}
	return true;
}

static bool runMarkdownVerb(CyberiadaSMEditorWindow* win, const QStringList& tokens, QString* error)
{
	if (tokens.first() == "fill-paragraph" || tokens.first() == "unfill-paragraph") return fillVerb(win, tokens, error);
	if (tokens.first() == "indent-region" || tokens.first() == "untabify") return indentVerb(win, tokens, error);
	if (tokens.first() == "insert-link") return insertLinkVerb(win, tokens, error);
	if (tokens.first() == "insert-formula") return insertFormulaVerb(win, tokens, error);
	if (tokens.first() == "edit-formula") return editFormulaVerb(win, tokens, error);
	if (tokens.first() == "check") return checkVerb(win, tokens, error);
	if (tokens.first() == "insert-diagram") return insertDiagramVerb(win, tokens, error);
	if (tokens.first() == "update-diagram-images") return updateDiagramImagesVerb(win, tokens, error);
	return insertImageVerb(win, tokens, error);
}

bool runEditScript(CyberiadaSMEditorWindow* win, const QString& path, QString* error,
				   BatchPluginRuns* plugins)
{
	// the runs of a caller that keeps none are dropped at the end
	BatchPluginRuns ownRuns;
	if (!plugins) plugins = &ownRuns;
	CyberiadaSMModel* model = win->getModel();
	CyberiadaSMEditorScene* scene = win->getScene();
	GestureState gesture;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		*error = "cannot open script " + path;
		return false;
	}
	QTextStream in(&file);
	int lineno = 0;
	while (!in.atEnd()) {
		QString line = in.readLine();
		lineno++;
		QString trimmed = line.trimmed();
		if (trimmed.isEmpty() || trimmed.startsWith("#")) continue;
		QStringList tokens = trimmed.split(QRegularExpression("\\s+"));
		QString message;
		bool ok = false;
		// every command is one undo step; undo/redo themselves are not, a
		// gesture is bracketed by the scene between the press and the release,
		// the document verbs act on the tab line and the setting verbs on the
		// run, not on a document
		const QString& cmd = tokens.first();
		bool docVerb = isDocumentVerb(cmd);
		bool markdownVerb = isMarkdownVerb(cmd);
		// a plugin run pushes its own step, a replace result (EDIT-PLUG-12)
		bool pluginVerb = cmd == "plugin";
		// the git verbs act on the work tree of the tab, any tab (EDIT-GIT-21)
		bool gitVerb = isGitVerb(cmd);
		bool projectVerb = isProjectVerb(cmd);
		// the dialog is of the window, any tab (EDIT-LLM-22)
		bool assistantVerb = isAssistantVerb(cmd);
		bool dataVerb = isDataVerb(win, cmd);
		bool step = !docVerb && !markdownVerb && !pluginVerb && !gitVerb && !assistantVerb && !projectVerb && !dataVerb &&
			!isSettingVerb(cmd) && cmd != "undo" &&
			cmd != "redo" && !isGesture(cmd);
		// a text tab takes the document, the Markdown, the data, the plugin, the git and the setting
		// verbs only (EDIT-MODE-16, EDIT-MD-12)
		if (!model && !docVerb && !markdownVerb && !pluginVerb && !gitVerb && !assistantVerb && !projectVerb &&
			!dataVerb && !isSettingVerb(cmd)) {
			*error = QString("line %1: the active tab holds no diagram").arg(lineno);
			return false;
		}
		if (step) model->beginUndoStep(cmd);
		if (!isGesture(cmd)) gesture.clicked = false;
		try {
			if (docVerb || pluginVerb) {
				ok = docVerb ? runDocumentVerb(win, tokens, &message)
							 : runPluginVerb(win, trimmed, in, &lineno, plugins, &message);
				// the verbs change the active document
				model = win->getModel();
				scene = win->getScene();
			} else if (gitVerb || projectVerb || dataVerb) {
				ok = gitVerb ? runGitVerb(win, trimmed, &message) : projectVerb ? runProjectVerb(win, trimmed, &message)
																				: runDataVerb(win, trimmed, &message);
				// a verb may read the tabs of the work tree again
				model = win->getModel();
				scene = win->getScene();
			} else if (assistantVerb) {
				ok = runAssistantVerb(win, trimmed, &message);
			} else if (markdownVerb) {
				ok = runMarkdownVerb(win, tokens, &message);
			} else if (isSettingVerb(cmd)) {
				ok = runSettingVerb(tokens, &message);
			} else if (isGesture(cmd)) {
				ok = runGesture(scene, tokens, &gesture, &message);
			} else if (cmd == "delete-selected") {
				if (scene->selectedItems().isEmpty()) {
					message = "nothing is selected";
				} else if (model->isArchitecture()) {
					// the reason of a refusal, not a message box (docs/ARCH.md, Input)
					ok = win->archDeleteSelected(&message);
				} else {
					win->actionDeleteElement->trigger();
					ok = true;
				}
			} else if (isProgramVerb(cmd)) {
				ok = runProgramVerb(win, tokens, &message);
			} else if ((cmd == "copy" || cmd == "cut" || cmd == "paste") && model->isArchitecture()) {
				message = "'" + cmd + "' is not a verb of an architecture";
			} else if (cmd == "copy" || cmd == "cut") {
				if (scene->selectedItems().isEmpty()) {
					message = "nothing is selected";
				} else {
					(cmd == "copy" ? win->actionCopy : win->actionCut)->trigger();
					ok = true;
				}
			} else if (cmd == "paste") {
				if (!win->hasClipboard()) {
					message = "the clipboard is empty";
				} else {
					win->actionPaste->trigger();
					ok = true;
				}
			} else if (cmd == "repaint") {
				// force the view's backing-store paint (QGraphicsView::paintEvent ->
				// drawItems -> every item's boundingRect()/paint()); scene->render used
				// by --export bypasses the view, so this exercises the real paint path
				if (win->sceneView && win->sceneView->viewport()) {
					win->sceneView->viewport()->repaint();
				}
				ok = true;
			} else {
				// an architecture takes its own verbs first (docs/ARCH.md, Editing)
				bool handled = false;
				if (model->isArchitecture()) ok = runArchCommand(model, tokens, &handled, &message);
				if (!handled) ok = runCommand(model, tokens, &message);
			}
			if (!ok && message.isEmpty()) {
				message = "command failed";
			}
		} catch (const Cyberiada::Exception& e) {
			message = QString(e.str().c_str());
		}
		if (step) model->endUndoStep();
		// a note edited is laid out by a posted call: before the next verb
		if (model && model->isArchitecture()) QCoreApplication::sendPostedEvents(scene, QEvent::MetaCall);
		if (!ok) {
			*error = QString("line %1: %2").arg(lineno).arg(message);
			return false;
		}
	}
	if (gesture.pressed) {
		*error = QString("line %1: the script ends with the button pressed").arg(lineno);
		return false;
	}
	return true;
}
