/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine Properties Widget
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <QFileInfo>
#include <QCursor>
#include <QDebug>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QToolButton>
#include <QToolTip>

#include "myassert.h"
#include "cyberiadasm_properties_widget.h"
#include "cyberiada_constants.h"
#include "settings_manager.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_items.h"
#include "code_highlighter.h"
#include "dialogs/multilinetextdialog.h"
#include "subject_fragment.h"
#include "dialogs/fragmentdialog.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "execution_context.h"
#include "cyberiadasm_editor_arch_items.h"

// a smaller difference of a size is the rounding of its row
static const double RECT_STEP = 0.01;

CyberiadaSMPropertiesWidget::CyberiadaSMPropertiesWidget(QWidget *parent):
	QtTreePropertyBrowser(parent), model(NULL), element(NULL)
{
    cProperties = {
		{propActionType,           propEditorActionType,        tr("Action Type", "Property name")},
		{propBehavior,             propEditorMultilineString,   tr("Behavior", "Property name")},
		{propBody,                 propEditorMultilineString,   tr("Body", "Property name")},
		{propColor,                propEditorColor,             tr("Color", "Property name")},
		{propFormat,               propEditorFormatType,        tr("Format", "Property name")},
		{propFragment,             propEditorMultilineString,   tr("Fragment", "Property name")},
		{propGroupAction,          propEditorGroup,             tr("Action", "Property name")},
		{propGroupActions,         propEditorGroup,             tr("Actions", "Property name")},
		{propGroupComment,         propEditorGroup,             tr("Comment", "Property name")},
		{propGroupDocument,        propEditorGroup,             tr("Document", "Property name")},
		{propGroupElement,         propEditorGroup,             tr("Element", "Property name")},
		{propGroupGeometry,        propEditorGroup,             tr("Geometry", "Property name")},
		{propGroupLabelPoint,      propEditorPointGroup,        tr("Label Point", "Property name")},
		{propGroupLabelRect,       propEditorRectGroup,         tr("Label Rect", "Property name")},
		{propGroupMeta,            propEditorGroup,             tr("Metainformation", "Property name")},
		{propGroupPoint,           propEditorPointGroup,        tr("Point", "Property name")},
		{propGroupPolyline,        propEditorGroup,             tr("Polyline", "Property name")},
		{propGroupRect,            propEditorRectGroup,         tr("Rect", "Property name")},
        // {c,    propEditorRectGroup,         tr("Bounding Rect", "Property name")},
		{propGroupSourcePoint,     propEditorPointGroup,        tr("Source Point", "Property name")},
		{propGroupSubject,         propEditorGroup,             tr("Subject", "Property name")},
		{propGroupSubjects,        propEditorGroup,             tr("Subjects", "Property name")},
		{propGroupTargetPoint,     propEditorPointGroup,        tr("Target Point", "Property name")},
		{propGroupTransition,      propEditorGroup,             tr("Transition", "Property name")},
		{propGuard,                propEditorString,            tr("Guard", "Property name")},
		{propID,                   propEditorString,            tr("ID", "Property name")},
		{propMarkup,               propEditorString,            tr("Markup", "Property name")},
		{propMetaString,           propEditorString,            ""},
		{propMetaMultilineString,  propEditorMultilineString,   ""},
		{propArchGroup,            propEditorGroup,             ""},
		{propArchString,           propEditorString,            ""},
		{propMetaEventPropagation, propEditorEventPropagation,  tr("Event Propagation", "Property name")},
		{propMetaGeometry,         propEditorGeometryDeclaration, tr("Geometry", "Property name")},
		{propMetaStandardVersion,  propEditorString,            tr("Standard Version", "Property name")},
		{propMetaTransitionOrder,  propEditorTransitionOrder,   tr("Transition Order", "Property name")},
		{propName,                 propEditorString,            tr("Name", "Property name")},
		{propCollapsed,            propEditorFlag,              tr("Collapsed", "Property name")},
		{propSubmachineRef,        propEditorString,            tr("Submachine", "Property name")},
		{propSource,               propEditorSourceElementLink, tr("Source", "Property name")},
		{propSubjectTarget,        propEditorSubjectElementLink, tr("Subject Target", "Property name")},
		{propSubjectType,          propEditorSubjectType,       tr("Subject Type", "Property name")},
		{propTarget,               propEditorTargetElementLink, tr("Target", "Property name")},
		{propTrigger,              propEditorString,            tr("Trigger", "Property name")},
		{propType,                 propEditorElementType,       tr("Type", "Property name")},
	};

	groupManager = new QtGroupPropertyManager(this);

	stringManager = new QtStringPropertyManager(this);
    connect(stringManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
    lineEditFactory = new NameLineEditFactory(this, this);
    setFactoryForManager(stringManager, lineEditFactory);

	multilineStringManager = new QtStringPropertyManager(this);
    connect(multilineStringManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
    multilineEditFactory = new MultilineEditorFactory(this, this);
    setFactoryForManager(multilineStringManager, multilineEditFactory);

	enumManager = new QtEnumPropertyManager(this);
    connect(enumManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
    enumEditorFactory = new QtEnumEditorFactory(this);
    setFactoryForManager(enumManager, enumEditorFactory);

	pointManager = new QtPointFPropertyManager(this);
    connect(pointManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
	rectManager = new QtRectFPropertyManager(this);
    connect(rectManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
    // the composite rows have no editor, their X/Y/W/H sub-rows do
    doubleSpinBoxFactory = new QtDoubleSpinBoxFactory(this);
    setFactoryForManager(pointManager->subDoublePropertyManager(), doubleSpinBoxFactory);
    setFactoryForManager(rectManager->subDoublePropertyManager(), doubleSpinBoxFactory);
	dateManager = new QtDateTimePropertyManager(this);

	boolManager = new QtBoolPropertyManager(this);
    connect(boolManager, SIGNAL(propertyChanged(QtProperty*)), this, SLOT(slotPropertyChanged(QtProperty*)));
    checkBoxFactory = new QtCheckBoxFactory(this);
    setFactoryForManager(boolManager, checkBoxFactory);

    connect(this, &QtAbstractPropertyBrowser::currentItemChanged,
            this, &CyberiadaSMPropertiesWidget::slotCurrentItemChanged);

	QMap<Cyberiada::ActionType, QString> actionTypes = {
		{Cyberiada::actionTransition, tr("Transition", "Action type")},
		{Cyberiada::actionEntry,      tr("Entry", "Action type")},
		{Cyberiada::actionExit,       tr("Exit", "Action type")}
	};
	QMap<Cyberiada::ActionType, QIcon> actionTypeIcons = {
		{Cyberiada::actionTransition, QIcon(":/Icons/images/trans.png")},
		{Cyberiada::actionEntry,      QIcon(":/Icons/images/entry.png")},
		{Cyberiada::actionExit,       QIcon(":/Icons/images/exit.png")}
	};

	for (int i = 0; i < actionTypes.size(); i++) {
		Cyberiada::ActionType t = Cyberiada::ActionType(i);
		actionTypesEnumNames << actionTypes[t];
		actionTypesEnumIcons[t] = actionTypeIcons[t];
	}

	QMap<Cyberiada::CommentSubjectType, QString> subjectTypes = {
		{Cyberiada::commentSubjectElement, tr("Element", "Subject type")},
		{Cyberiada::commentSubjectName,    tr("Name", "Subject type")},
		{Cyberiada::commentSubjectData,    tr("Data", "Subject type")}
	};
	QMap<Cyberiada::CommentSubjectType, QIcon> subjectTypeIcons = {
		{Cyberiada::commentSubjectElement, QIcon(":/Icons/images/subject-element.png")},
		{Cyberiada::commentSubjectName,    QIcon(":/Icons/images/subject-name.png")},
		{Cyberiada::commentSubjectData,    QIcon(":/Icons/images/subject-data.png")}
	};

	for (int i = 0; i < subjectTypes.size(); i++) {
		Cyberiada::CommentSubjectType t = Cyberiada::CommentSubjectType(i);
		subjectTypesEnumNames << subjectTypes[t];
		subjectTypesEnumIcons[t] = subjectTypeIcons[t];
	}

	transitionOrderEnumNames << tr("Not set", "Transition order")
							 << tr("Action first", "Transition order")
							 << tr("Exit first", "Transition order");
	// the order follows Cyberiada::DocumentGeometryDeclaration
	geometryDeclarationEnumNames << tr("Not set", "Geometry declaration")
								 << tr("None", "Geometry declaration")
								 << tr("Short", "Geometry declaration")
								 << tr("Full", "Geometry declaration");
	eventPropagationEnumNames << tr("Not set", "Event propagation")
							  << tr("Block events", "Event propagation")
							  << tr("Propagate events", "Event propagation");

	// the enum values follow Cyberiada::DocumentFormat
	formatTypesEnumNames << tr("Cyberiada GraphML 1.0", "GraphML Format");
	formatTypesEnumNames << tr("Legacy YED", "GraphML Format");
	formatTypesEnumNames << tr("yEd Ostranna", "GraphML Format");
	formatTypesEnumNames << tr("yEd Berloga 1.6", "GraphML Format");
	formatTypesEnumIcons[0] = QIcon(":/Icons/images/format-cyberiada.png");
	formatTypesEnumIcons[1] = QIcon(":/Icons/images/format-yed.png");
	formatTypesEnumIcons[2] = QIcon(":/Icons/images/format-yed.png");
	formatTypesEnumIcons[3] = QIcon(":/Icons/images/format-yed.png");
	
	setResizeMode(ResizeToContents);

    updating = false;
}

void CyberiadaSMPropertiesWidget::setScene(CyberiadaSMEditorScene* scene)
{
	this->scene = scene;
}

void CyberiadaSMPropertiesWidget::detachModel()
{
	if (model) disconnect(model, nullptr, this, nullptr);
	clearProperties();
	model = NULL;
	scene = nullptr;
	element = NULL;
}

void CyberiadaSMPropertiesWidget::setModel(CyberiadaSMModel* model)
{
	MY_ASSERT(model);
	// re-targeting to another document: drop the old model's signals and rows
	if (this->model && this->model != model) {
		disconnect(this->model, nullptr, this, nullptr);
		clearProperties();
	}
	bool retarget = this->model != model;
	this->model = model;
	element = NULL;
	// the editors follow the read-only state of the document: inspected or flagged
	if (retarget) {
		connect(model, &CyberiadaSMModel::readOnlyChanged,
		        this, &CyberiadaSMPropertiesWidget::slotReadOnlyChanged);
		slotReadOnlyChanged(model->readOnlyDocument());
	}

	// the type names and icons are filled once
	if (elementTypesEnumNames.isEmpty()) {
	QMap<Cyberiada::ElementType, QString> types = {
		{Cyberiada::elementRoot,           tr("Document", "Element type")},
		{Cyberiada::elementSM,             tr("State Machine", "Element type")},
		{Cyberiada::elementSimpleState,    tr("Simple State", "Element type")},
		{Cyberiada::elementCompositeState, tr("Composite State", "Element type")},
		{Cyberiada::elementComment,        tr("Comment", "Element type")},
		{Cyberiada::elementFormalComment,  tr("Formal Comment", "Element type")},
		{Cyberiada::elementInitial,        tr("Initial", "Element type")},
		{Cyberiada::elementFinal,          tr("Final", "Element type")},
		{Cyberiada::elementChoice,         tr("Choice", "Element type")},
		{Cyberiada::elementTerminate,      tr("Terminate", "Element type")},
		{Cyberiada::elementShallowHistory, tr("Shallow History", "Element type")},
		{Cyberiada::elementDeepHistory,    tr("Deep History", "Element type")},
		{Cyberiada::elementSubmachineState, tr("Submachine State", "Element type")},
		{Cyberiada::elementEntryPoint,     tr("Entry Point", "Element type")},
		{Cyberiada::elementExitPoint,      tr("Exit Point", "Element type")},
		{Cyberiada::elementTransition,     tr("Transition", "Element type")},
		{Cyberiada::elementArchitecture,   tr("Architecture", "Element type")},
		{Cyberiada::elementArchElement,    tr("Element", "Element type")},
		{Cyberiada::elementPort,           tr("Port", "Element type")},
		{Cyberiada::elementJunction,       tr("Junction", "Element type")},
		{Cyberiada::elementLevel,          tr("Level", "Element type")},
		{Cyberiada::elementConnection,     tr("Connection", "Element type")}
	};
	
	for (int i = 0; i < types.size(); i++) {
		Cyberiada::ElementType t = Cyberiada::ElementType(i);
		elementTypesEnumNames << types[t];
		elementTypesEnumIcons[t] = model->getElementIcon(t);
    }
	}

    connect(model, &CyberiadaSMModel::dataChanged, this, &CyberiadaSMPropertiesWidget::slotModelDataChanged, Qt::UniqueConnection);
    connect(model, &CyberiadaSMModel::modelAboutToBeReset, this, &CyberiadaSMPropertiesWidget::slotModelAboutToBeReset, Qt::UniqueConnection);
    connect(model, &CyberiadaSMModel::rowsAboutToBeRemoved, this, &CyberiadaSMPropertiesWidget::slotRowsAboutToBeRemoved, Qt::UniqueConnection);
}

// the element goes away with the restored document
void CyberiadaSMPropertiesWidget::slotModelAboutToBeReset()
{
	clearProperties();
	element = NULL;
}

void CyberiadaSMPropertiesWidget::slotRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last)
{
	if (!element || !model) return;
	for (int row = first; row <= last; row++) {
		const Cyberiada::Element* removed = model->indexToElement(model->index(row, 0, parent));
		for (const Cyberiada::Element* e = element; e && removed; e = e->get_parent()) {
			if (e == removed) {
				clearProperties();
				element = NULL;
				return;
			}
		}
	}
}

void CyberiadaSMPropertiesWidget::clearProperties()
{
	metaStringKeys.clear();
	archEdits.clear();
	groupManager->clear();
	stringManager->clear();
	enumManager->clear();
	pointManager->clear();
	rectManager->clear();
	dateManager->clear();
	boolManager->clear();
}

void CyberiadaSMPropertiesWidget::commitArchEdit(QtProperty* property, const QString& text)
{
    auto e = archEdits.constFind(property);
    if (e == archEdits.constEnd() || !element || text == e->value) return;
    // left twice (Return, then the focus): once
    archEdits[property].value = text;
    ArchEdit::Kind kind = e->kind;
    QString name = e->name;
    QString id = archRowsOf;
    // posted: the edit resets the model, which removes the editor that asked
    QMetaObject::invokeMethod(this, [this, kind, id, name, text]() { applyArchEdit(kind, id, name, text); },
                              Qt::QueuedConnection);
}

void CyberiadaSMPropertiesWidget::applyArchEdit(ArchEdit::Kind kind, const QString& id, const QString& name,
                                                const QString& value)
{
    if (!model || !model->isArchitecture()) return;
    ArchEditor editor(model, ArchElementItem::metrics());
    QString error;
    bool ok = false;
    switch (kind) {
    case ArchEdit::Id:        ok = editor.renameElement(id, value.trimmed(), &error); break;
    case ArchEdit::Title:
    case ArchEdit::LevelName: ok = editor.setTitle(id, value.trimmed(), &error); break;
    case ArchEdit::Setting: {
        QString board, part;
        BoardPart::split(id, &board, &part);
        ok = editor.setParameter(board, name, value, &error);
        break;
    }
    case ArchEdit::Run:       ok = editor.setRun(id, value.trimmed(), &error); break;
    case ArchEdit::Architecture: ok = editor.setArchitecture(id, value.trimmed(), &error); break;
    case ArchEdit::Mark:      ok = editor.setMark(name, value, &error); break;
    case ArchEdit::Implements: ok = editor.setImplements(value, &error); break;
    case ArchEdit::Parameter:
    case ArchEdit::LevelKind:
    case ArchEdit::LevelTime: ok = editor.setParameter(id, name, value, &error); break;
    case ArchEdit::WireSource:
    case ArchEdit::WireTarget: {
        ArchWireEnd end;
        ok = ArchWireEnd::parse(value.trimmed(), &end);
        if (ok) ok = editor.rewire(id, kind == ArchEdit::WireSource, end, &error);
        else error = "'" + value + "' is not an end of a wire: <id>.<port> or a junction";
        break;
    }
    }
    if (ok && (kind == ArchEdit::Mark || kind == ArchEdit::Implements)) {
        archError.clear();
        // the document's own rows: no item of the canvas to select
        slotElementSelected(model->documentIndex());
        return;
    }
    // a renamed element, a timer on its board, is selected by its new id
    QString selected = id;
    if (kind == ArchEdit::Id) {
        QString board, part;
        selected = model->idToElement(id) || !BoardPart::split(id, &board, &part)
            ? value.trimmed() : BoardPart::path(board, value.trimmed());
    }
    finishArchEdit(ok, ok ? selected : id, error);
}

bool CyberiadaSMPropertiesWidget::addSelectedPart()
{
    const QString board = QString::fromStdString(element->get_id());
    archRowsOf = board;
    const ArchLayout* layout = scene ? scene->archLayout() : nullptr;
    const ArchElementPlace* place = layout ? layout->element(board) : nullptr;
    const QString part = place ? scene->archPartOf(board) : QString();
    if (part.isEmpty() || !place->has(part)) return false;
    archRowsOf = BoardPart::path(board, part);
    addPartProperties(*place, part);
    return true;
}

void CyberiadaSMPropertiesWidget::setArchRect(const QRectF& rect)
{
    QString id = QString::fromStdString(element->get_id());
    // posted as in commitArchEdit
    QMetaObject::invokeMethod(this, [this, id, rect]() {
        if (!model || !model->isArchitecture()) return;
        QString error;
        QSizeF size = rect.size();
        ArchEditor editor(model, ArchElementItem::metrics());
        const ArchLayout* layout = scene ? scene->archLayout() : nullptr;
        const ArchElementPlace* place = layout ? layout->element(id) : nullptr;
        bool ok;
        if (!place) {
            ok = editor.move(id, rect.topLeft(), &size, &error);
        } else if (qAbs(size.width() - place->size.width()) < RECT_STEP &&
                   qAbs(size.height() - place->size.height()) < RECT_STEP) {
            ok = editor.move(id, rect.topLeft(), nullptr, &error);
        } else {
            // round its centre, as a state
            size = layout->fit(id, size);
            ok = editor.resize(id, QRectF(rect.topLeft() - QPointF(size.width(), size.height()) / 2, size), &error);
        }
        finishArchEdit(ok, id, error);
    }, Qt::QueuedConnection);
}

void CyberiadaSMPropertiesWidget::finishArchEdit(bool ok, const QString& id, const QString& error)
{
    archError = ok ? QString() : error;
    if (ok) {
        if (scene) scene->archSelect(QStringList() << id);
        return;
    }
    // the rows back to the document, the reason at the cursor
    QToolTip::showText(QCursor::pos(), error, this);
    scheduleRebuild();
}

// a posted call, not a zero QTimer: Qt 5.12 runs QTimer::singleShot(0) on a member as a
// real timer that only an event loop fires, a posted call is sent with the posted events
void CyberiadaSMPropertiesWidget::scheduleRebuild()
{
	QMetaObject::invokeMethod(this, &CyberiadaSMPropertiesWidget::rebuildProperties, Qt::QueuedConnection);
}

void CyberiadaSMPropertiesWidget::rebuildProperties()
{
	Cyberiada::Element* current = element;
	clearProperties();
	if (current) newElement(current);
}

// the standard free-form metainformation parameters: canonical key and its label
// (translated where it is shown)
static const QVector<QPair<QString, QString>>& knownMetaParameters()
{
	static const QVector<QPair<QString, QString>> params = {
		{ "author",           QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Author") },
		{ "contact",          QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Contact") },
		{ "createdAt",        QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Date") },
		{ METAINFORMATION_KEY_DESCRIPTION, QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Description") },
		{ "markupLanguage",   QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Markup Language") },
		{ "platform",         QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Platform Name") },
		{ "platformLanguage", QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Platform Language") },
		{ "platformVersion",  QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Platform Version") },
		{ "target",           QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Target System") },
		{ "version",          QT_TRANSLATE_NOOP("CyberiadaSMPropertiesWidget", "Version") },
	};
	return params;
}

void CyberiadaSMPropertiesWidget::contextMenuEvent(QContextMenuEvent* event)
{
	// only the document metainformation offers the add/remove parameter menu
	if (!model || model->readOnly() || !element ||
	    element->get_type() != Cyberiada::elementRoot) {
		QtTreePropertyBrowser::contextMenuEvent(event);
		return;
	}
	const Cyberiada::DocumentMetainformation& meta = model->rootDocument()->meta();

	QMenu menu(this);
	QMenu* addMenu = menu.addMenu(tr("Add parameter"));
	for (const QPair<QString, QString>& p : knownMetaParameters()) {
		const Cyberiada::String key = p.first.toStdString();
		// offer only the parameters the document does not carry yet
		if (!meta.get_string(key).empty()) continue;
		bool present = false;
		for (const std::pair<Cyberiada::String, Cyberiada::String>& s : meta.strings) {
			if (s.first == key) { present = true; break; }
		}
		if (present) continue;
		QAction* a = addMenu->addAction(tr(p.second.toUtf8().constData()));
		const QString canonical = p.first;
		connect(a, &QAction::triggered, this, [this, canonical]() {
			model->updateMetainformation(model->documentIndex(), canonical, QString());
			rebuildProperties();
		});
	}
	addMenu->setEnabled(!addMenu->isEmpty());

	QMenu* removeMenu = menu.addMenu(tr("Remove parameter"));
	for (const std::pair<Cyberiada::String, Cyberiada::String>& s : meta.strings) {
		if (s.first == CYBERIADA_META_GEOMETRY) continue;
		QAction* a = removeMenu->addAction(s.first.c_str());
		const QString canonical = QString(s.first.c_str());
		connect(a, &QAction::triggered, this, [this, canonical]() {
			model->removeMetainformation(model->documentIndex(), canonical);
			rebuildProperties();
		});
	}
	removeMenu->setEnabled(!removeMenu->isEmpty());

	menu.exec(event->globalPos());
}

void CyberiadaSMPropertiesWidget::slotElementSelected(const QModelIndex& index)
{
	clearProperties();
	if (model && index.isValid() && index != model->rootIndex()) {
		Cyberiada::Element* new_element = model->indexToElement(index);
		MY_ASSERT(new_element);
		newElement(new_element);
	} else {
		element = NULL;
	}
}

void CyberiadaSMPropertiesWidget::slotModelDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight)
{
    if (model && topLeft.isValid() && topLeft != model->rootIndex()) {
        Cyberiada::Element* changed_element = model->indexToElement(topLeft);
        MY_ASSERT(changed_element);
        if (element == changed_element) {
            updateElement();
        }
    }
}

void CyberiadaSMPropertiesWidget::slotCurrentItemChanged(QtBrowserItem*)
{
    // a value the model refused stays in the row until the row is left
    if (element) {
        updateElement();
    }
}

// QtAbstractPropertyBrowser keeps the view -> manager -> factory links in static
// maps and does not drop them with the view: a later view at the same address
// would reach the freed factories, so the links go with this one
CyberiadaSMPropertiesWidget::~CyberiadaSMPropertiesWidget()
{
    unsetFactoryForManager(stringManager);
    unsetFactoryForManager(multilineStringManager);
    unsetFactoryForManager(enumManager);
    unsetFactoryForManager(boolManager);
    unsetFactoryForManager(pointManager->subDoublePropertyManager());
    unsetFactoryForManager(rectManager->subDoublePropertyManager());
}

void CyberiadaSMPropertiesWidget::slotReadOnlyChanged(bool on)
{
    // the read-only properties are displayed but not edited
    if (on == editorsOff) return;
    editorsOff = on;
    if (on) {
        unsetFactoryForManager(stringManager);
        unsetFactoryForManager(multilineStringManager);
        unsetFactoryForManager(enumManager);
        unsetFactoryForManager(boolManager);
        unsetFactoryForManager(pointManager->subDoublePropertyManager());
        unsetFactoryForManager(rectManager->subDoublePropertyManager());
    } else {
        setFactoryForManager(stringManager, lineEditFactory);
        setFactoryForManager(multilineStringManager, multilineEditFactory);
        setFactoryForManager(enumManager, enumEditorFactory);
        setFactoryForManager(boolManager, checkBoxFactory);
        setFactoryForManager(pointManager->subDoublePropertyManager(), doubleSpinBoxFactory);
        setFactoryForManager(rectManager->subDoublePropertyManager(), doubleSpinBoxFactory);
    }
}

QString CyberiadaSMPropertiesWidget::propertyString(QtProperty* property) const
{
    if (property && property->propertyManager() == multilineStringManager) {
        return multilineStringManager->value(property);
    }
    return stringManager->value(property);
}

void CyberiadaSMPropertiesWidget::editMultilineProperty(QtProperty* property)
{
    if (!property || !element) return;
    // no dialogs in batch mode: the tests drive the manager value directly
    if (qApp && qApp->property("batchMode").toBool()) return;

    // a behaviour and a formal/component comment body are code; an informal body
    // follows its markup; a free-form metainformation text (the description) is plain
    CodeRole role = codeRoleFormalComment;
    const CodeLanguage* language = NULL;
    CodeMarkup markup = codeMarkupPlain;
    // the description and an informal body are for people (EDIT-AUTO-2)
    AutoreplaceKind kind = autoreplaceNone;
    QString label;
    if (model && model->rootDocument()) {
        language = CodeStyle::instance().find(QString::fromStdString(
            model->rootDocument()->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
    }
    if (!metaStringKeys.contains(property) && findProperty(property).name == propFragment) {
        editFragmentProperty(property, language);
        return;
    }
    if (metaStringKeys.contains(property)) {
        role = codeRoleNone;
        kind = autoreplaceProse;
        label = property->propertyName();
    } else {
        const CyberiadaProperty& cp = findProperty(property);
        label = cp.propName;
        if (cp.name == propBody && CyberiadaSMModel::isMarkupBody(element)) {
            role = codeRoleMarkup;
        }
        if (model && model->rootDocument()) {
            const Cyberiada::DocumentMetainformation& meta = model->rootDocument()->meta();
            if (role == codeRoleMarkup) {
                const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);
                // a formal comment has no document default (EDIT-TEXT-11)
                CodeMarkup document = element->get_type() == Cyberiada::elementComment ?
                    CodeStyle::findMarkup(QString::fromStdString(meta.get_string(METAINFORMATION_KEY_MARKUP_LANGUAGE))) :
                    codeMarkupPlain;
                markup = CodeStyle::commentMarkup(QString::fromStdString(comment->get_markup()), document);
            }
        }
        if (role == codeRoleMarkup) kind = markup == codeMarkupMarkdown ? autoreplaceMarkdown : autoreplaceProse;
    }
    MultilineTextDialog dialog(tr("Edit text"), label,
                               multilineStringManager->value(property), role, language, this, markup,
                               kind);
    if (dialog.exec() == QDialog::Accepted) {
        multilineStringManager->setValue(property, dialog.text());
    }
}

void CyberiadaSMPropertiesWidget::editFragmentProperty(QtProperty* property, const CodeLanguage* language)
{
    // the subject's fragment and type are picked in its target's text (EDIT-TOOL-16)
    if (!element || !Cyberiada::element_is_comment(element)) return;
    const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);
    QtProperty* subject_prop = getPropertyParent(property);
    int subject_index = subject_prop ? getPropertyIndex(subject_prop) : -1;
    if (subject_index < 0 || size_t(subject_index) >= comment->get_subjects().size()) return;
    const Cyberiada::CommentSubject& cs = comment->get_subjects().at(size_t(subject_index));
    Cyberiada::Element* target = const_cast<Cyberiada::Element*>(cs.get_element());
    if (!target) return;
    QModelIndex index = model->elementToIndex(element);
    FragmentDialog dialog(target, cs.get_type(), QString::fromStdString(cs.get_fragment()), language, this);
    if (dialog.exec() != QDialog::Accepted) return;
    // a refused subject (EDIT-STRUCT-12) shows again as it is
    if (!model->updateCommentSubject(index, subject_index, target, dialog.subjectType(), dialog.fragment())) {
        scheduleRebuild();
    }
}

// the first line of a multiline value, for the collapsed row preview
static QString previewLine(const QString& text)
{
    int nl = text.indexOf('\n');
    if (nl < 0) return text;
    return text.left(nl) + QStringLiteral(" …");  // the ellipsis marks the hidden lines
}

MultilineEditButton::MultilineEditButton(CyberiadaSMPropertiesWidget* owner,
                                         QtStringPropertyManager* manager,
                                         QtProperty* property, QWidget* parent):
    QWidget(parent), owner(owner), manager(manager), property(property)
{
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    preview = new QLineEdit(this);
    preview->setReadOnly(true);
    preview->setFrame(false);
    layout->addWidget(preview);
    QToolButton* button = new QToolButton(this);
    button->setText(QStringLiteral("…"));  // the ellipsis button opens the dialog
    layout->addWidget(button);
    setFocusProxy(button);
    connect(button, &QToolButton::clicked, this, [this]() { this->owner->editMultilineProperty(this->property); });
    // follow the value: an edit through the dialog, or a model change, refreshes the preview
    connect(manager, &QtStringPropertyManager::valueChanged, this,
            [this](QtProperty* p, const QString&) { if (p == this->property) refresh(); });
    refresh();
}

// the line of a name takes the typed replacements, the other lines are values (EDIT-AUTO-2/3)
QWidget* NameLineEditFactory::createEditor(QtStringPropertyManager* manager, QtProperty* property,
                                           QWidget* parent)
{
    QWidget* editor = QtLineEditFactory::createEditor(manager, property, parent);
    QLineEdit* line = qobject_cast<QLineEdit*>(editor);
    if (line && owner->isNameProperty(property)) new AutoreplaceFilter(line, autoreplaceProse);
    if (line && owner->isArchEditRow(property)) {
        CyberiadaSMPropertiesWidget* widget = owner;
        connect(line, &QLineEdit::editingFinished, widget,
                [widget, line, property]() { widget->commitArchEdit(property, line->text()); });
    }
    return editor;
}

bool CyberiadaSMPropertiesWidget::isNameProperty(QtProperty* property)
{
    return property && !metaStringKeys.contains(property) && findProperty(property).name == propName;
}

void MultilineEditButton::refresh()
{
    preview->setText(previewLine(manager->value(property)));
}

void CyberiadaSMPropertiesWidget::slotPropertyChanged(QtProperty* p)
{
    if (updating) return;
    if (model && model->readOnly()) return;

    if (!element) return;

    if (model->isArchitecture()) {
        // a text row is committed by its line (commitArchEdit); a choice when it is chosen
        auto e = archEdits.constFind(p);
        if (e != archEdits.constEnd()) {
            if (!e->choices.isEmpty()) commitArchEdit(p, e->choices.value(enumManager->value(p)));
            return;
        }
        if (element->get_type() == Cyberiada::elementArchElement || element->get_type() == Cyberiada::elementLevel) {
            if (findProperty(p).name == propGroupRect) setArchRect(rectManager->value(p));
            return;
        }
        // the rows of the comments and of the metainformation are those of HSM
        if (element->get_type() != Cyberiada::elementRoot && !Cyberiada::element_is_comment(element)) return;
    }

    const CyberiadaProperty& cp = findProperty(p);
    Cyberiada::ElementType type = element->get_type();
    QModelIndex i = model->elementToIndex(element);

    if (type == Cyberiada::elementRoot) {
        const Cyberiada::LocalDocument* doc = model->rootDocument();
        MY_ASSERT(doc);

        // a free-form metainformation row carries its parameter key
        if (metaStringKeys.contains(p)) {
            model->updateMetainformation(model->documentIndex(),
                                         metaStringKeys.value(p), propertyString(p));
            return;
        }

        if (cp.name == propFormat) {
            // TODO
        }
        // QtProperty* format_type_prop = constructProperty(propFormat);
        // enumManager->setValue(format_type_prop, doc->get_file_format());
        // doc_group_prop->addSubProperty(format_type_prop);

        // // QtProperty* bounding_group_prop = constructProperty(propGroupBoundingRect);
        // // Cyberiada::Rect r = doc->get_bound_rect();
        // // rectManager->setValue(bounding_group_prop, QRectF(r.x, r.y, r.width, r.height));
        // // doc_group_prop->addSubProperty(bounding_group_prop);

        if (cp.name == propMetaStandardVersion) {
            // TODO
        }
        // QtProperty* standard_version_prop = constructProperty(propMetaStandardVersion);
        // stringManager->setValue(standard_version_prop, QString(doc->meta().standard_version.c_str()));
        // meta_group_prop->addSubProperty(standard_version_prop);

        // for (std::vector<std::pair<Cyberiada::String, Cyberiada::String>>::const_iterator i = doc->meta().strings.begin();
        //      i != doc->meta().strings.end();
        //      i++) {
        //     QtProperty* platform_string_prop = constructProperty(propMetaString, i->first.c_str());
        //     stringManager->setValue(platform_string_prop, i->second.c_str());
        //     meta_group_prop->addSubProperty(platform_string_prop);
        // }

        if (cp.name == propMetaTransitionOrder) {
            static const char* values[] = {METAINFORMATION_VALUE_NONE,
                                           CYBERIADA_META_AO_ACTION,
                                           CYBERIADA_META_AO_EXIT};
            int value = enumManager->value(p);
            if (value >= 0 && value < 3) {
                model->updateMetainformation(model->documentIndex(),
                                             CYBERIADA_META_TRANSITION_ORDER, values[value]);
            }
        }
//         QtProperty* transition_order_prop = constructProperty(propMetaTransitionOrder);
//         boolManager->setValue(transition_order_prop, doc->meta().transition_order_flag);
//         meta_group_prop->addSubProperty(transition_order_prop);

        if (cp.name == propMetaGeometry) {
            static const char* values[] = {"", CYBERIADA_META_GEOM_NONE,
                                           CYBERIADA_META_GEOM_SHORT, CYBERIADA_META_GEOM_FULL};
            int value = enumManager->value(p);
            if (value >= 0 && value < 4) {
                model->updateMetainformation(model->documentIndex(),
                                             CYBERIADA_META_GEOMETRY, values[value]);
            }
        }

        if (cp.name == propMetaEventPropagation) {
            static const char* values[] = {METAINFORMATION_VALUE_NONE,
                                           CYBERIADA_META_EP_BLOCK,
                                           CYBERIADA_META_EP_PROPAGATE};
            int value = enumManager->value(p);
            if (value >= 0 && value < 3) {
                model->updateMetainformation(model->documentIndex(),
                                             CYBERIADA_META_EVENT_PROPAGATION, values[value]);
            }
        }
//         QtProperty* event_propagation_prop = constructProperty(propMetaEventPropagation);
//         boolManager->setValue(event_propagation_prop, doc->meta().event_propagation_flag);
//         meta_group_prop->addSubProperty(event_propagation_prop);

    } else {
        if (cp.name == propID) {
            model->updateID(i, propertyString(p));
        }

        if (type == Cyberiada::elementTransition) {
            const Cyberiada::Transition* trans = static_cast<const Cyberiada::Transition*>(element);
            MY_ASSERT(trans);

            if (cp.name == propSource) {
                const Cyberiada::Element* sourceElement = getElementByNumber(listSource, enumManager->value(p));
                MY_ASSERT(sourceElement);
                model->updateGeometry(i, sourceElement->get_id(), trans->target_element_id());
                // TODO set new source point
            }

            if (cp.name == propTarget) {
                const Cyberiada::Element* targetElement = getElementByNumber(listTarget, enumManager->value(p));
                MY_ASSERT(targetElement);
                model->updateGeometry(i, trans->source_element_id(), targetElement->get_id());
                // TODO set new target point
            }

            const Cyberiada::Action& a = trans->get_action();

            if (cp.name == propTrigger) {
                model->updateAction(i, 0, propertyString(p), a.get_guard().c_str(), a.get_behavior().c_str());
            }
            if (cp.name == propGuard) {
                model->updateAction(i, 0, a.get_trigger().c_str(), propertyString(p), a.get_behavior().c_str());
            }
            if (cp.name == propBehavior) {
                model->updateAction(i, 0, a.get_trigger().c_str(), a.get_guard().c_str(), propertyString(p));
            }

            if (trans->has_geometry()) {
                if (trans->has_geometry_source_point()) {
                    if (cp.name == propGroupSourcePoint) {
                        QPointF sp = pointManager->value(p);
                        model->updateGeometry(i, Cyberiada::Point(sp.x(), sp.y()), trans->get_target_point());
                    }
                }
                if (trans->has_geometry_target_point()) {
                    if (cp.name == propGroupTargetPoint) {
                        QPointF tp = pointManager->value(p);
                        model->updateGeometry(i, trans->get_source_point(), Cyberiada::Point(tp.x(), tp.y()));
                    }
                }
                if (trans->has_polyline()) {
                    // the polyline group never changes, its points do
                    if (cp.name == propGroupPoint) {
                        Cyberiada::Polyline pl = trans->get_geometry_polyline();
                        int point_index = getPropertyIndex(p);
                        QPointF new_point = pointManager->value(p);
                        pl.at(point_index) = Cyberiada::Point(new_point.x(), new_point.y());
                        model->updateGeometry(i, pl);
                    }
                }
                if (trans->has_geometry_label_rect()) {
                    if (cp.name == propGroupLabelRect) {
                        QRectF lr = rectManager->value(p);
                        model->updateLabel(i, Cyberiada::Rect(lr.x(), lr.y(), lr.width(), lr.height()));
                    }
                }

//                 QtProperty* color_prop = constructProperty(propColor);
//                 stringManager->setValue(color_prop, QString(trans->get_color().c_str()));
//                 geom_group_prop->addSubProperty(color_prop);
            }

            } else {
                if (cp.name == propName) {
                    model->updateTitle(i, propertyString(p));
                }
                if (cp.name == propSubmachineRef) {
                    model->updateSubmachineReference(i, propertyString(p));
                }
                if (cp.name == propCollapsed) {
                    model->setCollapsed(i, boolManager->value(p));
                    return;
                }

            if (type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState) {
                const Cyberiada::State* state = static_cast<const Cyberiada::State*>(element);
                if (state->has_actions() && (cp.name == propActionType || cp.name == propTrigger ||
                                             cp.name == propGuard || cp.name == propBehavior)) {
                    const std::vector<Cyberiada::Action>& actions = state->get_actions();
                    QtProperty* action_property = getPropertyParent(p);
                    int action_index = getPropertyIndex(action_property);
                    const Cyberiada::Action& a = actions.at(action_index);

                    if (cp.name == propActionType) {
                        // TODO
                        // model->updateAction(i, action_index, a.get_trigger(), a.get_guard(), a.get_behavior());
                    }
                    if (a.get_type() == Cyberiada::actionTransition) {
                        if (cp.name == propTrigger) {
                            model->updateAction(i, action_index, propertyString(p), a.get_guard().c_str(), a.get_behavior().c_str());
                        }
                        if (cp.name == propGuard) {
                            model->updateAction(i, action_index, a.get_trigger().c_str(), propertyString(p), a.get_behavior().c_str());
                        }
                    }
                    if (cp.name == propBehavior) {
                        model->updateAction(i, action_index, a.get_trigger().c_str(), a.get_guard().c_str(), propertyString(p));
                    }
                }
            } else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
                const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);

                if (cp.name == propBody) {
                    model->updateCommentBody(i, propertyString(p));
                }

                if (cp.name == propMarkup) {
                    // TODO
                }

//                 QtProperty* markup_prop = constructProperty(propMarkup);
//                 stringManager->setValue(markup_prop, QString(comment->get_markup().c_str()));
//                 comment_group_prop->addSubProperty(markup_prop);

                if (comment->has_subjects() && (cp.name == propSubjectType || cp.name == propSubjectTarget ||
                                                cp.name == propFragment)) {
                    QtProperty* subject_prop = getPropertyParent(p);
                    int subject_index = subject_prop ? getPropertyIndex(subject_prop) : -1;
                    const std::vector<Cyberiada::CommentSubject>& subjects = comment->get_subjects();
                    if (subject_index >= 0 && size_t(subject_index) < subjects.size()) {
                        const Cyberiada::CommentSubject& cs = subjects.at(size_t(subject_index));
                        Cyberiada::Element* target = const_cast<Cyberiada::Element*>(cs.get_element());
                        Cyberiada::CommentSubjectType stype = cs.get_type();
                        QString fragment = QString::fromStdString(cs.get_fragment());
                        if (cp.name == propSubjectTarget) {
                            Cyberiada::ConstElementList list = getAllElements(listSubject);
                            int n = enumManager->value(p);
                            if (n >= 0 && size_t(n) < list.size()) target = const_cast<Cyberiada::Element*>(list.at(size_t(n)));
                        }
                        if (cp.name == propSubjectType) stype = Cyberiada::CommentSubjectType(enumManager->value(p));
                        if (cp.name == propFragment) fragment = propertyString(p);
                        // a name/data subject without a fragment of its target starts with
                        // the first field whole (EDIT-TOOL-16)
                        if (stype == Cyberiada::commentSubjectElement) {
                            fragment.clear();
                        } else if (target && cp.name != propFragment &&
                                   !SubjectFragment::locate(target, stype, fragment).found()) {
                            fragment = SubjectFragment::defaultFragment(target, stype);
                        }
                        // a refused subject (EDIT-STRUCT-12) shows again as it is
                        if (!model->updateCommentSubject(i, subject_index, target, stype, fragment)) {
                            scheduleRebuild();
                        }
                    }
                }
            }

            if (element->has_geometry()) {

                if (type == Cyberiada::elementSM ||
                    type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState ||
                    type == Cyberiada::elementComment || type == Cyberiada::elementChoice) {

                    if (cp.name == propGroupRect) {
                        QRectF newRect = rectManager->value(p);
                        Cyberiada::Rect req(newRect.x(), newRect.y(), newRect.width(), newRect.height());
                        if (model->isArchitecture()) {
                            setArchRect(newRect);
                            return;
                        }
                        // route a container edit through its item so it clamps to
                        // content and holds the nested states, like a border drag
                        CyberiadaSMEditorAbstractItem* item = scene ?
                            dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(element->get_id())) : nullptr;
                        if (item) {
                            item->resizeToRect(req);
                        } else {
                            model->updateGeometry(i, req);
                        }
                    }

                    if (cp.name == propColor) {
                        model->setColor(i, propertyString(p));
                    }
//                     QtProperty* color_prop = constructProperty(propColor);
//                     stringManager->setValue(color_prop, QString(col.c_str()));
//                     geom_group_prop->addSubProperty(color_prop);

                } else if (type == Cyberiada::elementInitial || type == Cyberiada::elementFinal ||
                           type == Cyberiada::elementTerminate ||
                           type == Cyberiada::elementShallowHistory || type == Cyberiada::elementDeepHistory || type == Cyberiada::elementEntryPoint || type == Cyberiada::elementExitPoint) {
                    if (cp.name == propGroupPoint) {
                        QPointF newPoint = pointManager->value(p);
                        model->updateGeometry(i, Cyberiada::Point(newPoint.x(), newPoint.y()));
                    }
                }
            }
        }
    }
}

// the row and its sub-rows are shown but never edited
QString CyberiadaSMPropertiesWidget::subjectsShape(const Cyberiada::Comment* comment)
{
	QString shape;
	for (const Cyberiada::CommentSubject& cs : comment->get_subjects()) {
		shape += cs.get_type() == Cyberiada::commentSubjectElement ? "e" : "f";
		if (cs.has_geometry_source_point()) shape += "s";
		if (cs.has_geometry_target_point()) shape += "t";
		shape += QString::number(cs.get_geometry_polyline().size()) + ";";
	}
	return shape;
}

static void disableRow(QtProperty* row)
{
	row->setEnabled(false);
	QList<QtProperty*> sub = row->subProperties();
	for (QList<QtProperty*>::iterator i = sub.begin(); i != sub.end(); i++) {
		(*i)->setEnabled(false);
	}
}

void CyberiadaSMPropertiesWidget::newElement(Cyberiada::Element* new_element)
{
	MY_ASSERT(new_element);
    element = new_element;

    updating = true;

	if (model->isArchitecture() && addSelectedPart()) {
		updating = false;
		return;
	}

	Cyberiada::ElementType type = element->get_type();

	QtProperty* element_group_prop = constructProperty(propGroupElement);
	addProperty(element_group_prop);

	QtProperty* element_type_prop = constructProperty(propType);
	enumManager->setValue(element_type_prop, type);
	element_group_prop->addSubProperty(element_type_prop);
	
	if (type == Cyberiada::elementRoot) {
		const Cyberiada::LocalDocument* doc = model->rootDocument();
		MY_ASSERT(doc);

		QtProperty* doc_group_prop = constructProperty(propGroupDocument);
		addProperty(doc_group_prop);
		
		QtProperty* format_type_prop = constructProperty(propFormat);
		enumManager->setValue(format_type_prop, doc->get_file_format());
		doc_group_prop->addSubProperty(format_type_prop);
		
		QtProperty* meta_group_prop = constructProperty(propGroupMeta);
		doc_group_prop->addSubProperty(meta_group_prop);

        // QtProperty* bounding_group_prop = constructProperty(propGroupBoundingRect);
        // Cyberiada::Rect r = doc->get_bound_rect();
        // rectManager->setValue(bounding_group_prop, QRectF(r.x, r.y, r.width, r.height));
        // doc_group_prop->addSubProperty(bounding_group_prop);

		QtProperty* standard_version_prop = constructProperty(propMetaStandardVersion);
		stringManager->setValue(standard_version_prop, QString(doc->meta().standard_version.c_str()));
		meta_group_prop->addSubProperty(standard_version_prop);

		for (std::vector<std::pair<Cyberiada::String, Cyberiada::String>>::const_iterator i = doc->meta().strings.begin();
			 i != doc->meta().strings.end();
			 i++) {
			// the geometry declaration has its own row, as the level and the scheme of an architecture
			if (i->first == CYBERIADA_META_GEOMETRY ||
				(model->isArchitecture() && (isMark(i->first) || i->first == ARCH_META_SCHEME ||
											 i->first == ARCH_META_IMPLEMENTS))) continue;
			// the description is a multiline text edited through the dialog (EDIT-TEXT-10)
			bool multiline = (i->first == METAINFORMATION_KEY_DESCRIPTION);
			QtProperty* platform_string_prop = constructProperty(
				multiline ? propMetaMultilineString : propMetaString, i->first.c_str());
			if (multiline) {
				multilineStringManager->setValue(platform_string_prop, i->second.c_str());
			} else {
				stringManager->setValue(platform_string_prop, i->second.c_str());
			}
			meta_group_prop->addSubProperty(platform_string_prop);
			// remember the key so an edit routes to the right parameter
			metaStringKeys.insert(platform_string_prop, QString(i->first.c_str()));
		}

		// the semantics of the state machines: not of an architecture
		if (!model->isArchitecture()) {
			QtProperty* transition_order_prop = constructProperty(propMetaTransitionOrder);
			enumManager->setValue(transition_order_prop, int(doc->meta().transition_order));
			meta_group_prop->addSubProperty(transition_order_prop);

			QtProperty* event_propagation_prop = constructProperty(propMetaEventPropagation);
			enumManager->setValue(event_propagation_prop, int(doc->meta().event_propagation));
			meta_group_prop->addSubProperty(event_propagation_prop);
		} else {
			// chosen by New Architecture... and changed by Create Block Diagram... alone (EDIT-ARCH-38)
			archRow(meta_group_prop, tr("Scheme", "Property name"),
					archSchemeOf(doc) == ArchScheme::Block ? tr("block diagram") : tr("circuit"));
			// the block diagram a circuit implements, a file as architecture/ is (EDIT-ARCH-39)
			if (archSchemeOf(doc) == ArchScheme::Circuit) {
				const QString implements = QString::fromStdString(doc->meta().get_string(ARCH_META_IMPLEMENTS));
				QtProperty* p = archRow(meta_group_prop, tr("Implements", "Property name"), implements);
				p->setEnabled(true);
				archEdits.insert(p, ArchEdit{ ArchEdit::Implements, QString(), implements, QStringList() });
				const ArchImplemented* implemented = scene && scene->archLayout() ? &scene->archLayout()->implemented() : nullptr;
				if (implemented && !implemented->reason().isEmpty()) p->setToolTip(implemented->reason());
			}
			// the level of the whole diagram (EDIT-ARCH-20), checked when the line is left
			const std::pair<const char*, QString> marks[] = {
				{ CYBERIADA_ARCH_RECORD_LEVEL, tr("Diagram Level", "Property name") },
				{ CYBERIADA_ARCH_RECORD_TIME, tr("Diagram Time", "Property name") } };
			for (const std::pair<const char*, QString>& mark : marks) {
				QString value = QString::fromStdString(doc->meta().get_string(mark.first));
				QtProperty* p = archRow(meta_group_prop, mark.second, value);
				p->setEnabled(true);
				archEdits.insert(p, ArchEdit{ ArchEdit::Mark, mark.first, value, QStringList() });
			}
		}

		QtProperty* geometry_prop = constructProperty(propMetaGeometry);
		enumManager->setValue(geometry_prop, int(doc->meta().get_geometry()));
		meta_group_prop->addSubProperty(geometry_prop);
		addContextProperties();
		
	} else {
		QtProperty* element_id_prop = constructProperty(propID);
		stringManager->setValue(element_id_prop, QString(element->get_id().c_str()));
		element_group_prop->addSubProperty(element_id_prop);
	
		if (type == Cyberiada::elementTransition) {
			const Cyberiada::Transition* trans = static_cast<const Cyberiada::Transition*>(element);
			MY_ASSERT(trans);
			QtProperty* trans_group_prop = constructProperty(propGroupTransition);
			addProperty(trans_group_prop);
			
			QtProperty* element_source_prop = constructProperty(propSource);
			enumManager->setValue(element_source_prop, getElementNumber(listSource,
																		model->idToElement(trans->source_element_id().c_str())));
			trans_group_prop->addSubProperty(element_source_prop);
			
			QtProperty* element_target_prop = constructProperty(propTarget);
			enumManager->setValue(element_target_prop, getElementNumber(listTarget,
																		model->idToElement(trans->target_element_id().c_str())));
			trans_group_prop->addSubProperty(element_target_prop);
			
			QtProperty* action_group_prop = constructProperty(propGroupAction);
			trans_group_prop->addSubProperty(action_group_prop);
			
			QtProperty* trigger_prop = constructProperty(propTrigger);
			stringManager->setValue(trigger_prop, QString(trans->get_action().get_trigger().c_str()));
			action_group_prop->addSubProperty(trigger_prop);
			
			QtProperty* guard_prop = constructProperty(propGuard);
			stringManager->setValue(guard_prop, QString(trans->get_action().get_guard().c_str()));
			action_group_prop->addSubProperty(guard_prop);
			
			QtProperty* behavior_prop = constructProperty(propBehavior);
			multilineStringManager->setValue(behavior_prop, QString(trans->get_action().get_behavior().c_str()));
			action_group_prop->addSubProperty(behavior_prop);

			if (trans->has_geometry()) {
				QtProperty* geom_group_prop = constructProperty(propGroupGeometry);
				addProperty(geom_group_prop);
				
				if (trans->has_geometry_source_point()) {
					QtProperty* spoint_group_prop = constructProperty(propGroupSourcePoint);
					geom_group_prop->addSubProperty(spoint_group_prop);
					pointManager->setValue(spoint_group_prop, QPointF(trans->get_source_point().x,
																	  trans->get_source_point().y));
				}
				if (trans->has_geometry_target_point()) {
					QtProperty* tpoint_group_prop = constructProperty(propGroupTargetPoint);
					geom_group_prop->addSubProperty(tpoint_group_prop);
					pointManager->setValue(tpoint_group_prop, QPointF(trans->get_target_point().x,
																	  trans->get_target_point().y));
				}
				if (trans->has_geometry_label_point()) {
					QtProperty* lpoint_group_prop = constructProperty(propGroupLabelPoint);
					disableRow(lpoint_group_prop);
					geom_group_prop->addSubProperty(lpoint_group_prop);
					pointManager->setValue(lpoint_group_prop, QPointF(trans->get_label_point().x,
																	  trans->get_label_point().y));
				}
				if (trans->has_geometry_label_rect()) {
					QtProperty* lrect_group_prop = constructProperty(propGroupLabelRect);
					geom_group_prop->addSubProperty(lrect_group_prop);
					const Cyberiada::Rect& lr = trans->get_label_rect();
					rectManager->setValue(lrect_group_prop, QRectF(lr.x, lr.y, lr.width, lr.height));
				}
				if (trans->has_polyline()) {
					QtProperty* poly_group_prop = constructProperty(propGroupPolyline);
					geom_group_prop->addSubProperty(poly_group_prop);
					const Cyberiada::Polyline& pl = trans->get_geometry_polyline();
					for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
						QtProperty* point_prop = constructProperty(propGroupPoint);
						poly_group_prop->addSubProperty(point_prop);
						pointManager->setValue(point_prop, QPointF(i->x, i->y));
					}
				}

				QtProperty* color_prop = constructProperty(propColor);
				stringManager->setValue(color_prop, QString(trans->get_color().c_str()));
				geom_group_prop->addSubProperty(color_prop);
			}
			
		} else {
			QtProperty* element_name_prop = constructProperty(propName);
			stringManager->setValue(element_name_prop, QString(element->get_name().c_str()));
			element_group_prop->addSubProperty(element_name_prop);
			// the document meta comment (CGML_META) is read-only
			bool isMeta = model && model->rootDocument() &&
			              element == model->rootDocument()->get_meta_element();
			if (isMeta) disableRow(element_name_prop);

			if (type == Cyberiada::elementSubmachineState) {
				const Cyberiada::SubmachineState* sub = static_cast<const Cyberiada::SubmachineState*>(element);
				QtProperty* ref_prop = constructProperty(propSubmachineRef);
				stringManager->setValue(ref_prop, QString(sub->get_submachine_reference().c_str()));
				element_group_prop->addSubProperty(ref_prop);
			}

			// a state without nested elements has nothing to hide (EDIT-COLL-9)
			if (type == Cyberiada::elementCompositeState && element->has_children()) {
				QtProperty* collapsed_prop = constructProperty(propCollapsed);
				boolManager->setValue(collapsed_prop, CyberiadaSMModel::isCollapsed(element));
				element_group_prop->addSubProperty(collapsed_prop);
				if (!model->canCollapse(element)) disableRow(collapsed_prop);
			}

			if (type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState) {
				const Cyberiada::State* state = static_cast<const Cyberiada::State*>(element);
				if (state->has_actions()) {
					QtProperty* actions_group_prop = constructProperty(propGroupActions);
					addProperty(actions_group_prop);	
					const std::vector<Cyberiada::Action>& actions = state->get_actions();
					for (std::vector<Cyberiada::Action>::const_iterator i = actions.begin(); i != actions.end(); i++) {
						const Cyberiada::Action& a = *i;
						
						QtProperty* action_prop = constructProperty(propGroupAction);
						actions_group_prop->addSubProperty(action_prop);
						
						QtProperty* action_type_prop = constructProperty(propActionType);
						enumManager->setValue(action_type_prop, a.get_type());
						action_prop->addSubProperty(action_type_prop);
						
						if (a.get_type() == Cyberiada::actionTransition) {
							QtProperty* trigger_prop = constructProperty(propTrigger);
							stringManager->setValue(trigger_prop, QString(a.get_trigger().c_str()));
							action_prop->addSubProperty(trigger_prop);

							QtProperty* guard_prop = constructProperty(propGuard);
							stringManager->setValue(guard_prop, QString(a.get_guard().c_str()));
							action_prop->addSubProperty(guard_prop);					
						}
												
						QtProperty* behavior_prop = constructProperty(propBehavior);
						multilineStringManager->setValue(behavior_prop, QString(a.get_behavior().c_str()));
						action_prop->addSubProperty(behavior_prop);
					}
				}
			} else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
				const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);
				
				QtProperty* comment_group_prop = constructProperty(propGroupComment);
				addProperty(comment_group_prop);

				QtProperty* body_prop = constructProperty(propBody);
				multilineStringManager->setValue(body_prop, QString(comment->get_body().c_str()));
				comment_group_prop->addSubProperty(body_prop);
				if (isMeta) disableRow(body_prop);

				QtProperty* markup_prop = constructProperty(propMarkup);
				stringManager->setValue(markup_prop, QString(comment->get_markup().c_str()));    
				comment_group_prop->addSubProperty(markup_prop);

				builtSubjectsShape = subjectsShape(comment);
				if (comment->has_subjects()) {
					QtProperty* subjects_group_prop = constructProperty(propGroupSubjects);
					addProperty(subjects_group_prop);	
					const std::vector<Cyberiada::CommentSubject>& subjects = comment->get_subjects();
					for (std::vector<Cyberiada::CommentSubject>::const_iterator i = subjects.begin(); i != subjects.end(); i++) {
						const Cyberiada::CommentSubject& cs = *i;

						QtProperty* subject_prop = constructProperty(propGroupSubject);
						subjects_group_prop->addSubProperty(subject_prop);
						
						QtProperty* cs_type_prop = constructProperty(propSubjectType);
						enumManager->setValue(cs_type_prop, cs.get_type());
						subject_prop->addSubProperty(cs_type_prop);

						QtProperty* cs_target_prop = constructProperty(propSubjectTarget);
						enumManager->setValue(cs_target_prop, getElementNumber(listSubject, cs.get_element()));
						subject_prop->addSubProperty(cs_target_prop);

						if (cs.get_type() != Cyberiada::commentSubjectElement) {
							QtProperty* fragment_prop = constructProperty(propFragment);
							multilineStringManager->setValue(fragment_prop, cs.get_fragment().c_str());
							subject_prop->addSubProperty(fragment_prop);
						}

						if (cs.has_geometry()) {
							QtProperty* geom_group_prop = constructProperty(propGroupGeometry);
							subject_prop->addSubProperty(geom_group_prop);
				
							if (cs.has_geometry_source_point()) {
								QtProperty* spoint_group_prop = constructProperty(propGroupSourcePoint);
								geom_group_prop->addSubProperty(spoint_group_prop);
								pointManager->setValue(spoint_group_prop, QPointF(cs.get_geometry_source_point().x,
																				  cs.get_geometry_source_point().y));
							}
							if (cs.has_geometry_target_point()) {
								QtProperty* tpoint_group_prop = constructProperty(propGroupTargetPoint);
								geom_group_prop->addSubProperty(tpoint_group_prop);
								pointManager->setValue(tpoint_group_prop, QPointF(cs.get_geometry_target_point().x,
																				  cs.get_geometry_target_point().y));
							}
							if (cs.has_polyline()) {
								QtProperty* poly_group_prop = constructProperty(propGroupPolyline);
								geom_group_prop->addSubProperty(poly_group_prop);
								const Cyberiada::Polyline& pl = cs.get_geometry_polyline();
								for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
									QtProperty* point_prop = constructProperty(propGroupPoint);
									poly_group_prop->addSubProperty(point_prop);
									pointManager->setValue(point_prop, QPointF(i->x, i->y));
								}
							}
							// the link ends are edited on the canvas (EDIT-EDGE-20)
							disableRow(geom_group_prop);
						}
					}
				}
			}

			if (type >= Cyberiada::elementArchitecture && type <= Cyberiada::elementConnection) {
				addArchProperties(element_group_prop);
			} else if (element->has_geometry()) {
				QtProperty* geom_group_prop = constructProperty(propGroupGeometry);
				addProperty(geom_group_prop);
				
				if (type == Cyberiada::elementSM ||
					type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState ||
					type == Cyberiada::elementComment || type == Cyberiada::elementChoice) {

					Cyberiada::Color col;
					Cyberiada::Rect r;
					if (type == Cyberiada::elementChoice) {
						const Cyberiada::ChoicePseudostate* c = static_cast<const Cyberiada::ChoicePseudostate*>(element);
						r = c->get_geometry_rect();
						col = c->get_color();
					} else if (type == Cyberiada::elementComment) {
						const Cyberiada::Comment* c = static_cast<const Cyberiada::Comment*>(element);
						r = c->get_geometry_rect();
						col = c->get_color();
					} else {
						const Cyberiada::ElementCollection* c = static_cast<const Cyberiada::ElementCollection*>(element);
						r = c->get_geometry_rect();
						col = c->get_color();
					}

					QtProperty* rect_group_prop = constructProperty(propGroupRect);
					geom_group_prop->addSubProperty(rect_group_prop);
                    rectManager->setValue(rect_group_prop, QRectF(r.x, r.y, r.width, r.height));

					QtProperty* color_prop = constructProperty(propColor);
					stringManager->setValue(color_prop, QString(col.c_str()));
					geom_group_prop->addSubProperty(color_prop);
					
				} else if (type == Cyberiada::elementInitial || type == Cyberiada::elementFinal ||
						   type == Cyberiada::elementTerminate ||
						   type == Cyberiada::elementShallowHistory || type == Cyberiada::elementDeepHistory || type == Cyberiada::elementEntryPoint || type == Cyberiada::elementExitPoint) {
					const Cyberiada::Vertex* v = static_cast<const Cyberiada::Vertex*>(element);
					QtProperty* point_group_prop = constructProperty(propGroupPoint);
					geom_group_prop->addSubProperty(point_group_prop);
					pointManager->setValue(point_group_prop, QPointF(v->get_geometry_point().x,
																	 v->get_geometry_point().y));
				}
			}
		}
	}

    updating = false;
}

bool CyberiadaSMPropertiesWidget::isMark(const std::string& parameter)
{
	return parameter == CYBERIADA_ARCH_RECORD_LEVEL || parameter == CYBERIADA_ARCH_RECORD_TIME;
}

QtProperty* CyberiadaSMPropertiesWidget::archRow(QtProperty* group, const QString& name, const QString& value)
{
	QtProperty* p = constructProperty(propArchString, name);
	stringManager->setValue(p, value);
	group->addSubProperty(p);
	p->setEnabled(false);
	return p;
}

void CyberiadaSMPropertiesWidget::addContextRows(QtProperty* row, const PlatformComponent& component, const QString& owner)
{
	for (const PlatformEvent& event : component.events) {
		archRow(row, owner + event.name, tr("event"))->setToolTip(event.description);
	}
	for (const PlatformMethod& method : component.methods) {
		// a module's object is named as the module, an instance's by its id
		const QString prefix = owner.isEmpty() && method.object ? component.name + "." : owner;
		archRow(row, prefix + method.signature(), method.returns.isEmpty() ? tr("method") :
		        tr("method, returns %1").arg(method.returns))->setToolTip(method.description);
	}
}

QtProperty* CyberiadaSMPropertiesWidget::addInstanceRow(QtProperty* group, const ContextInstance& instance)
{
	// "button, pin 7": the type and the values, as the sync writes them
	QString value = instance.type;
	for (const QPair<QString, QString>& v : instance.values) value += ", " + v.first + " " + v.second;
	QtProperty* row = archRow(group, instance.id, value);
	row->setToolTip(instance.title.isEmpty() ? instance.driver.description : instance.title);
	addContextRows(row, instance.driver, instance.id + ".");
	return row;
}

void CyberiadaSMPropertiesWidget::addContextProperties()
{
	const PlatformDescription platform = ExecutionContext::platformOf(model->rootDocument(), model->baseFile());
	if (!platform.readable) return;
	QtProperty* group = constructProperty(propArchGroup, tr("Execution Context", "Property name"));
	QList<QtProperty*> closed;
	for (const PlatformComponent& module : platform.modules) {
		QtProperty* row = archRow(group, module.name, module.inputEvents ? tr("module, events typed in") : tr("module"));
		row->setToolTip(module.description);
		addContextRows(row, module, QString());
		closed << row;
	}
	if (model->isArchitecture()) {
		const ArchLayout* layout = scene ? scene->archLayout() : nullptr;
		const ArchNets* nets = scene ? scene->archNets() : nullptr;
		if (layout && nets) {
			for (const ContextInstance& i : ExecutionContext::ofArchitecture(platform, *layout, *nets).instances()) {
				closed << addInstanceRow(group, i);
			}
		}
	} else {
		const Cyberiada::LocalDocument* document = model->rootDocument();
		const Cyberiada::ConstStateMachineList machines = document->get_state_machines();
		for (const Cyberiada::StateMachine* machine : machines) {
			// the parts are of a machine: a row a machine when there are several
			QtProperty* owner = machines.size() < 2 ? group :
				archRow(group, QString::fromStdString(machine->get_name()), tr("state machine"));
			for (const ContextInstance& i : ExecutionContext::ofProgram(platform, machine).instances()) {
				closed << addInstanceRow(owner, i);
			}
		}
	}
	addProperty(group);
	// the events and the methods are opened when needed
	for (QtProperty* row : closed) {
		for (QtBrowserItem* item : items(row)) setExpanded(item, false);
	}
}

void CyberiadaSMPropertiesWidget::addArchRect(const ArchElementPlace& place)
{
	QtProperty* group = constructProperty(propGroupGeometry);
	addProperty(group);
	QtProperty* rect = constructProperty(propGroupRect);
	group->addSubProperty(rect);
	rectManager->setValue(rect, QRectF(place.center, place.size));
	// X, Y, Width, Height: a power or ground symbol has one size
	const QList<QtProperty*> rows = rect->subProperties();
	for (QtProperty* size : rows.mid(2)) size->setEnabled(!place.symbolOnly());
}

void CyberiadaSMPropertiesWidget::archTextRow(QtProperty* group, const QString& label, const QString& value,
                                              ArchEdit::Kind kind, const QString& name)
{
	QtProperty* p = archRow(group, label, value);
	p->setEnabled(true);
	archEdits.insert(p, ArchEdit{ kind, name, value, QStringList() });
}

void CyberiadaSMPropertiesWidget::archListRow(QtProperty* group, const QString& label, const QString& value,
                                              ArchEdit::Kind kind, const QString& name, const QStringList& values,
                                              const QStringList& names)
{
	QStringList choices = values, texts = names;
	// a value of the file that is not listed stays to see
	if (!choices.contains(value)) {
		choices << value;
		texts << value;
	}
	QtProperty* p = enumManager->addProperty(label);
	enumManager->setEnumNames(p, texts);
	enumManager->setValue(p, choices.indexOf(value));
	group->addSubProperty(p);
	archEdits.insert(p, ArchEdit{ kind, name, value, choices });
}

void CyberiadaSMPropertiesWidget::addParameterRow(QtProperty* group, const QString& label,
                                                  const PlatformParameter& parameter, const QString* value,
                                                  ArchEdit::Kind kind, const QString& name, bool edited)
{
	const bool usual = !value && parameter.hasDefault;
	const QString text = value ? *value : parameter.defaultValue;
	const QString shown = usual ? tr("%1 (default)").arg(label) : label;
	if (!edited) {
		archRow(group, shown, text)->setToolTip(parameter.description);
	} else if (parameter.choices.isEmpty()) {
		archTextRow(group, shown, text, kind, name);
	} else {
		// the first entry is none, the default then
		QStringList names = QStringList() << (parameter.hasDefault ? tr("default: %1").arg(parameter.defaultValue) : QString());
		archListRow(group, shown, value ? *value : QString(), kind, name,
		            QStringList() << QString() << parameter.choices, names << parameter.choices);
	}
}

void CyberiadaSMPropertiesWidget::addPortRows(QtProperty* group, const ArchElementPlace& owner,
                                              const ArchPortPlace& port)
{
	if (port.known) {
		archRow(group, tr("Kind", "Property name"), port.definition.kind);
		if (!port.definition.alias.isEmpty()) archRow(group, tr("Alias", "Property name"), port.definition.alias);
		if (port.definition.number >= 0) {
			archRow(group, tr("Number", "Property name"), QString::number(port.definition.number));
		}
		if (!port.definition.capabilities.isEmpty()) {
			archRow(group, tr("Capabilities", "Property name"), port.definition.capabilities.join(", "));
		}
	}
	const ArchNets* nets = scene ? scene->archNets() : nullptr;
	const int net = nets ? nets->portNet(QString::fromStdString(owner.element->get_id()), port.name) : -1;
	archRow(group, tr("Net", "Property name"), net >= 0 ? nets->members(net).join(", ") : QString());
}

void CyberiadaSMPropertiesWidget::addPinProperties(const ArchElementPlace& board, const QString& pin)
{
	for (const ArchPortPlace& port : board.ports) {
		if (port.name != pin) continue;
		QtProperty* group = constructProperty(propArchGroup, tr("Pin", "Property name"));
		archRow(group, tr("ID", "Property name"), pin);
		archRow(group, tr("Board", "Property name"), QString::fromStdString(board.element->get_id()));
		addPortRows(group, board, port);
		addProperty(group);
	}
}

void CyberiadaSMPropertiesWidget::addPartProperties(const ArchElementPlace& place, const QString& id)
{
	const QList<QtProperty*> before = archEdits.keys();
	addPartRows(place, id);
	if (!place.owner) return;
	for (QtProperty* p : archEdits.keys()) {
		if (before.contains(p)) continue;
		p->setEnabled(false);
		archEdits.remove(p);
	}
}

void CyberiadaSMPropertiesWidget::addPartRows(const ArchElementPlace& place, const QString& id)
{
	const BoardPart* part = BoardPart::find(place.parts, id);
	const BoardHardware* hardware = BoardHardware::find(place.hardware, id);
	if (!part && !hardware) {
		addPinProperties(place, id);
		return;
	}
	const PlatformDescription& platform = scene->archLayout()->platform();
	const bool builtin = !part || part->kind == BoardPart::Builtin;
	const bool port = part && part->kind == BoardPart::Port;
	const QString type = part ? part->type : hardware->type;
	const PlatformComponent* component = builtin ? platform.component(id) : platform.driver(type);
	const PlatformParameter* pin = port && component ? component->pin() : nullptr;

	QtProperty* group = constructProperty(propArchGroup, builtin ? tr("Component", "Property name")
	                                      : port ? tr("Port of the Board", "Property name") : tr("Timer", "Property name"));
	if (builtin) archRow(group, tr("ID", "Property name"), id);
	else archTextRow(group, tr("ID", "Property name"), id, ArchEdit::Id, QString());
	if (part) archTextRow(group, tr("Title", "Property name"), part->title, ArchEdit::Title, QString());
	if (hardware) archRow(group, tr("Hardware", "Property name"), hardware->title);
	if (pin) {
		// what the pin can do and the port may do, the pins of the use that are free
		const QString board = QString::fromStdString(place.element->get_id());
		const Cyberiada::Document* document = model->rootDocument();
		QStringList uses, names, pins;
		for (const PlatformComponent& driver : platform.drivers) {
			if (!driver.pin() ||
			    !ArchEditor::pinProblem(document, platform, board, driver, part->pin(), id).isEmpty()) continue;
			uses << driver.name;
			names << BoardPart::useTitle(driver.name);
		}
		for (const ElementPort& p : place.definition.ports) {
			if (ArchEditor::pinProblem(document, platform, board, *component, p.name, id).isEmpty()) pins << p.name;
		}
		archListRow(group, tr("Use", "Property name"), type, ArchEdit::Parameter, CYBERIADA_ARCH_RECORD_TYPE, uses, names);
		archListRow(group, tr("Pin", "Property name"), part->pin(), ArchEdit::Parameter, BoardPart::PIN, pins, pins);
	} else {
		archRow(group, tr("Element Type", "Property name"), type);
	}
	archRow(group, tr("Board", "Property name"), QString::fromStdString(place.element->get_id()));
	if (builtin) archRow(group, tr("Used", "Property name"), part ? tr("yes") : tr("no"));
	if (part) {
		archTextRow(group, tr("Description", "Property name"), part->description, ArchEdit::Parameter,
		            CYBERIADA_ARCH_RECORD_DESCRIPTION);
	}
	addProperty(group);

	// the values of the file, then what the component has more; the platform gives those of its own
	// instance
	QtProperty* parameters = constructProperty(propArchGroup, tr("Parameters", "Property name"));
	const PlatformInstance* instance = builtin ? platform.instance(id) : nullptr;
	for (const QPair<QString, QString>& v : part ? part->values : NamedValues()) {
		if (pin && v.first == BoardPart::PIN) continue;
		const PlatformParameter* parameter = component ? component->parameter(v.first) : nullptr;
		if (parameter) addParameterRow(parameters, v.first, *parameter, &v.second, ArchEdit::Parameter, v.first, true);
		else archTextRow(parameters, v.first, v.second, ArchEdit::Parameter, v.first);
	}
	for (const PlatformParameter& parameter : component ? component->parameters : QList<PlatformParameter>()) {
		const bool given = instance && std::any_of(instance->values.begin(), instance->values.end(),
			[&parameter](const QPair<QString, QString>& v) { return v.first == parameter.name; });
		if (given || &parameter == pin || (part && !part->value(parameter.name).isEmpty())) continue;
		addParameterRow(parameters, parameter.name, parameter, nullptr, ArchEdit::Parameter, parameter.name, part);
	}
	if (!parameters->subProperties().isEmpty()) addProperty(parameters);

	// the settings of the platform every such port shares: the period of the PWM
	QtProperty* shared = constructProperty(propArchGroup, tr("Every %1", "Property name").arg(BoardPart::useTitle(type)));
	const Cyberiada::ArchElement* board = static_cast<const Cyberiada::ArchElement*>(place.element);
	for (const QString& setting : port && component ? component->settings : QStringList()) {
		QString owner, name;
		const PlatformComponent* module = BoardPart::split(setting, &owner, &name) ? platform.component(owner) : nullptr;
		const PlatformParameter* parameter = module ? module->parameter(name) : nullptr;
		if (!parameter) continue;
		const std::string record = setting.toStdString();
		const QString value = board->has_record(record) ? QString::fromStdString(board->get_record(record)) : QString();
		addParameterRow(shared, name, *parameter, board->has_record(record) ? &value : nullptr, ArchEdit::Setting, setting, true);
	}
	if (!shared->subProperties().isEmpty()) addProperty(shared);

	if (component) {
		QtProperty* programs = constructProperty(propArchGroup, tr("In the Programs", "Property name"));
		if (builtin && platform.module(id)) {
			QtProperty* row = archRow(programs, id, tr("module"));
			row->setToolTip(component->description);
			addContextRows(row, *component, QString());
		} else {
			const ExecutionContext context = ExecutionContext::ofArchitecture(platform, *scene->archLayout(), *scene->archNets());
			if (const ContextInstance* i = context.instance(id)) addInstanceRow(programs, *i);
		}
		addProperty(programs);
	}
}

void CyberiadaSMPropertiesWidget::addArchProperties(QtProperty* element_group)
{
	const ArchLayout* layout = scene ? scene->archLayout() : nullptr;
	const ArchNets* nets = scene ? scene->archNets() : nullptr;
	// a row is read-only unless it is an edit (docs/ARCH.md, The properties)
	auto row = [this](QtProperty* group, const QString& name, const QString& value) {
		return archRow(group, name, value);
	};
	auto edit = [this](QtProperty* p, ArchEdit::Kind kind, const QString& name, const QString& value) {
		p->setEnabled(true);
		archEdits.insert(p, ArchEdit{ kind, name, value, QStringList() });
	};
	auto text = [&](QtProperty* group, const QString& label, const QString& value, ArchEdit::Kind kind,
	                const QString& name) {
		edit(row(group, label, value), kind, name, value);
	};
	auto netText = [nets](int net) {
		return nets && net >= 0 ? nets->members(net).join(", ") : QString();
	};
	QString id = QString::fromStdString(element->get_id());
	if (QtProperty* idRow = findQtProperty(element_group, findPropertyStruct(propID).propName)) {
		if (element->get_type() == Cyberiada::elementArchElement) edit(idRow, ArchEdit::Id, QString(), id);
		else idRow->setEnabled(false);
	}
	// the common rows: the type, and the name, which only a level edits (an element's is its id)
	if (QtProperty* typeRow = findQtProperty(element_group, findPropertyStruct(propType).propName)) {
		typeRow->setEnabled(false);
	}
	if (QtProperty* nameRow = findQtProperty(element_group, findPropertyStruct(propName).propName)) {
		if (element->get_type() == Cyberiada::elementLevel) {
			edit(nameRow, ArchEdit::LevelName, QString(), QString::fromStdString(element->get_name()));
		} else {
			nameRow->setEnabled(false);
		}
	}
	switch (element->get_type()) {
	case Cyberiada::elementArchElement: {
		const ArchElementPlace* place = layout ? layout->element(id) : nullptr;
		QString type = QString::fromStdString(static_cast<const Cyberiada::ArchElement*>(element)->get_element_type());
		// of an implementing circuit: the records of the block diagram, read-only (EDIT-ARCH-39)
		const bool owned = place && place->owner;
		const Cyberiada::ArchElement* arch = owned ? place->owner : static_cast<const Cyberiada::ArchElement*>(element);
		auto text = [&](QtProperty* group, const QString& label, const QString& value, ArchEdit::Kind kind,
		                const QString& name) {
			QtProperty* p = row(group, label, value);
			if (!owned) edit(p, kind, name, value);
			return p;
		};
		row(element_group, tr("Element Type", "Property name"), type);
		row(element_group, tr("Definition", "Property name"),
		    place && place->known ? place->definition.file : tr("unknown type"));
		if (owned) {
			row(element_group, tr("Drawn From", "Property name"), QFileInfo(place->ownerFile).fileName())
				->setToolTip(tr("The block diagram owns the title, the parameters and the settings: "
				                "Document > Open the Block Diagram to change them"));
		}
		text(element_group, tr("Title", "Property name"), QString::fromStdString(arch->get_title()), ArchEdit::Title,
		     QString());
		// a board runs a program (ARCH-extension 4.3)
		QString run = QString::fromStdString(arch->get_run());
		if (place && place->known && place->definition.kind == "board") {
			text(element_group, tr("Run", "Property name"), run, ArchEdit::Run, QString());
		} else if (!run.isEmpty()) {
			row(element_group, tr("Run", "Property name"), run);
		}
		// another architecture: of a system its description, of any other a link
		if (arch->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE) ||
		    (place && place->known && place->definition.kind != "virtual")) {
			text(element_group, tr("Architecture", "Property name"),
			     QString::fromStdString(arch->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)
			                                ? arch->get_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE) : std::string()),
			     ArchEdit::Architecture, QString());
		}
		if (place && !place->reference.levelText().isEmpty()) {
			row(element_group, tr("Level", "Property name"), place->reference.levelText());
		}
		// the stored values; a default shown with its row marked, a required one marked
		QtProperty* parameters = constructProperty(propArchGroup, tr("Parameters", "Property name"));
		QSet<QString> listed;
		if (place && place->known) {
			for (const ElementParameter& parameter : place->definition.parameters) {
				listed.insert(parameter.name);
				std::string name = parameter.name.toStdString();
				bool stored = arch->has_record(name);
				QString value = stored ? QString::fromStdString(arch->get_record(name)) : QString();
				QString defaultText;
				if (!parameter.defaultValue.isUndefined() && !parameter.defaultValue.isNull()) {
					defaultText = parameter.defaultValue.toVariant().toString();
					if (!parameter.unit.isEmpty()) defaultText += " " + parameter.unit;
				}
				QString label = parameter.name;
				if (!stored && !defaultText.isEmpty()) label = tr("%1 (default)").arg(parameter.name);
				else if (!stored && parameter.required) label = tr("%1 (required)").arg(parameter.name);
				if (parameter.choices.isEmpty()) {
					text(parameters, label, stored ? value : defaultText, ArchEdit::Parameter, parameter.name);
					continue;
				}
				// a choice list: the first entry is none, the default then
				QStringList choices = QStringList() << QString() << parameter.choices;
				if (stored && !parameter.choices.contains(value)) choices << value;
				QStringList names = choices;
				names[0] = defaultText.isEmpty() ? QString() : tr("default: %1").arg(defaultText);
				if (owned) {
					text(parameters, label, stored ? value : defaultText, ArchEdit::Parameter, parameter.name);
					continue;
				}
				QtProperty* p = enumManager->addProperty(label);
				enumManager->setEnumNames(p, names);
				enumManager->setValue(p, stored ? choices.indexOf(value) : 0);
				parameters->addSubProperty(p);
				archEdits.insert(p, ArchEdit{ ArchEdit::Parameter, parameter.name, value, choices });
			}
		}
		static const char* const reserved[] = { CYBERIADA_ARCH_RECORD_TYPE, CYBERIADA_ARCH_RECORD_NAME,
		                                        CYBERIADA_ARCH_RECORD_DESCRIPTION, CYBERIADA_ARCH_RECORD_RUN,
		                                        CYBERIADA_ARCH_RECORD_ARCHITECTURE };
		for (const char* r : reserved) listed.insert(r);
		// the built-in settings of a board (serial.baud) and the records the definition lacks
		for (const Cyberiada::Record& record : arch->get_records()) {
			QString name = QString::fromStdString(record.name);
			if (listed.contains(name)) continue;
			// a part has its own rows
			QString part, field;
			if (place && BoardPart::split(name, &part, &field) && BoardPart::find(place->parts, part)) continue;
			text(parameters, name, QString::fromStdString(record.value), ArchEdit::Parameter, name);
		}
		if (!parameters->subProperties().isEmpty()) addProperty(parameters);
		if (place && !place->ports.isEmpty()) {
			QtProperty* ports = constructProperty(propArchGroup, tr("Ports", "Property name"));
			for (const ArchPortPlace& port : place->ports) {
				QString value = port.known ? port.definition.kind : QString();
				QString net = netText(nets ? nets->portNet(id, port.name) : -1);
				if (nets && nets->wired(id, port.name)) value += (value.isEmpty() ? "" : ", ") + tr("net: %1").arg(net);
				row(ports, port.label(), value);
			}
			addProperty(ports);
		}
		// the instance the programs use (EDIT-ARCH-12)
		const PlatformDescription platform = ExecutionContext::platformOf(model->rootDocument(), model->baseFile());
		const PlatformComponent* driver = platform.readable ? platform.driver(type) : nullptr;
		if (place && nets && driver) {
			QtProperty* programs = constructProperty(propArchGroup, tr("In the Programs", "Property name"));
			addInstanceRow(programs, ExecutionContext::instanceOf(*driver, *place,
			                                                      BoardPins(*layout, *nets, platform)));
			addProperty(programs);
		}
		QString reason = place ? place->reference.reason() : QString();
		if (place && place->system() && place->reference.state == ArchReference::None) {
			reason = tr("the system has no architecture");
		}
		if (place && (!place->known || !place->definition.findings.isEmpty() || !reason.isEmpty())) {
			QtProperty* findings = constructProperty(propArchGroup, tr("Findings", "Property name"));
			if (!place->known) {
				row(findings, "ARCH-9", tr("the type %1 is not in the element library").arg(type));
			}
			for (const ElementFinding& finding : place->definition.findings) {
				row(findings, finding.rule, finding.message);
			}
			if (!reason.isEmpty()) row(findings, "ARCH-16", reason);
			addProperty(findings);
		}
		if (place) addArchRect(*place);
		break;
	}
	case Cyberiada::elementPort: {
		QString owner = element->get_parent() ? QString::fromStdString(element->get_parent()->get_id()) : QString();
		QString name = QString::fromStdString(element->get_name());
		const ArchPortPlace* port = layout ? layout->port(owner, name) : nullptr;
		row(element_group, tr("Element", "Property name"), owner);
		const ArchElementPlace* place = layout ? layout->element(owner) : nullptr;
		if (place && port) addPortRows(element_group, *place, *port);
		break;
	}
	case Cyberiada::elementJunction:
		row(element_group, tr("Net", "Property name"), netText(nets ? nets->junctionNet(id) : -1));
		break;
	case Cyberiada::elementLevel: {
		const Cyberiada::Level* level = static_cast<const Cyberiada::Level*>(element);
		text(element_group, tr("Kind", "Property name"), QString::fromStdString(level->get_level_kind()),
		     ArchEdit::LevelKind, CYBERIADA_ARCH_RECORD_LEVEL);
		text(element_group, tr("Time", "Property name"), QString::fromStdString(level->get_time()),
		     ArchEdit::LevelTime, CYBERIADA_ARCH_RECORD_TIME);
		if (const ArchElementPlace* place = layout ? layout->element(id) : nullptr) addArchRect(*place);
		break;
	}
	case Cyberiada::elementConnection: {
		const Cyberiada::Connection* connection = static_cast<const Cyberiada::Connection*>(element);
		const ArchWirePlace* wire = layout ? layout->wire(id) : nullptr;
		text(element_group, tr("Source", "Property name"), model->connectionEndName(connection->source_element_id()),
		     ArchEdit::WireSource, QString());
		text(element_group, tr("Target", "Property name"), model->connectionEndName(connection->target_element_id()),
		     ArchEdit::WireTarget, QString());
		row(element_group, tr("Label", "Property name"), QString::fromStdString(connection->get_label()));
		row(element_group, tr("Kind", "Property name"), wire && wire->dataLink ? tr("data link") : tr("wire"));
		row(element_group, tr("Net", "Property name"), netText(nets ? nets->connectionNet(id) : -1));
		break;
	}
	default:
		break;
	}
}

void CyberiadaSMPropertiesWidget::updateElement()
{
    // a timer's rows are made again after each edit
    if (model->isArchitecture() && archRowsOf != QString::fromStdString(element->get_id()) &&
        element->get_type() == Cyberiada::elementArchElement) return;
    updating = true;

    Cyberiada::ElementType type = element->get_type();

    QtProperty* element_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupElement).propName);
    QtProperty* element_type_prop = findQtProperty(element_group_prop, findPropertyStruct(propType).propName);
    enumManager->setValue(element_type_prop, type);

    if (type == Cyberiada::elementRoot) {
        const Cyberiada::LocalDocument* doc = model->rootDocument();
        MY_ASSERT(doc);

        QtProperty* doc_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupDocument).propName);

        QtProperty* format_type_prop = findQtProperty(doc_group_prop, findPropertyStruct(propFormat).propName);
        enumManager->setValue(format_type_prop, doc->get_file_format());

        QtProperty* meta_group_prop = findQtProperty(doc_group_prop, findPropertyStruct(propGroupMeta).propName);
        QtProperty* standard_version_prop = findQtProperty(meta_group_prop, findPropertyStruct(propMetaStandardVersion).propName);
        stringManager->setValue(standard_version_prop, QString(doc->meta().standard_version.c_str()));

        // QtProperty* bounding_group_prop = constructProperty(propGroupBoundingRect);
        // Cyberiada::Rect r = doc->get_bound_rect();
        // rectManager->setValue(bounding_group_prop, QRectF(r.x, r.y, r.width, r.height));

        for (std::vector<std::pair<Cyberiada::String, Cyberiada::String>>::const_iterator i = doc->meta().strings.begin();
             i != doc->meta().strings.end();
             i++) {
            if (i->first == CYBERIADA_META_GEOMETRY || (model->isArchitecture() && isMark(i->first))) continue;
            QtProperty* platform_string_prop = findQtProperty(meta_group_prop, i->first.c_str());
            // the description is a multiline row (EDIT-TEXT-10); refresh its own manager
            if (i->first == METAINFORMATION_KEY_DESCRIPTION) {
                multilineStringManager->setValue(platform_string_prop, i->second.c_str());
            } else {
                stringManager->setValue(platform_string_prop, i->second.c_str());
            }
        }

        QtProperty* transition_order_prop = findQtProperty(meta_group_prop, findPropertyStruct(propMetaTransitionOrder).propName);
        enumManager->setValue(transition_order_prop, int(doc->meta().transition_order));
        QtProperty* event_propagation_prop = findQtProperty(meta_group_prop, findPropertyStruct(propMetaEventPropagation).propName);
        enumManager->setValue(event_propagation_prop, int(doc->meta().event_propagation));
        QtProperty* geometry_prop = findQtProperty(meta_group_prop, findPropertyStruct(propMetaGeometry).propName);
        enumManager->setValue(geometry_prop, int(doc->meta().get_geometry()));

    } else {
        QtProperty* element_id_prop = findQtProperty(element_group_prop, findPropertyStruct(propID).propName);
        stringManager->setValue(element_id_prop, QString(element->get_id().c_str()));

        if (QtProperty* collapsed_prop = findQtProperty(element_group_prop, findPropertyStruct(propCollapsed).propName)) {
            boolManager->setValue(collapsed_prop, CyberiadaSMModel::isCollapsed(element));
        }

        if (type == Cyberiada::elementTransition) {
            const Cyberiada::Transition* trans = static_cast<const Cyberiada::Transition*>(element);
            MY_ASSERT(trans);
            QtProperty* trans_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupTransition).propName);

            QtProperty* element_source_prop = findQtProperty(trans_group_prop, findPropertyStruct(propSource).propName);
            enumManager->setValue(element_source_prop, getElementNumber(listSource,
                                                                        model->idToElement(trans->source_element_id().c_str())));

            QtProperty* element_target_prop = findQtProperty(trans_group_prop, findPropertyStruct(propTarget).propName);
            enumManager->setValue(element_target_prop, getElementNumber(listTarget,
                                                                        model->idToElement(trans->target_element_id().c_str())));

            QtProperty* action_group_prop = findQtProperty(trans_group_prop, findPropertyStruct(propGroupAction).propName);

            QtProperty* trigger_prop = findQtProperty(action_group_prop, findPropertyStruct(propTrigger).propName);
            stringManager->setValue(trigger_prop, QString(trans->get_action().get_trigger().c_str()));

            QtProperty* guard_prop = findQtProperty(action_group_prop, findPropertyStruct(propGuard).propName);
            stringManager->setValue(guard_prop, QString(trans->get_action().get_guard().c_str()));

            QtProperty* behavior_prop = findQtProperty(action_group_prop, findPropertyStruct(propBehavior).propName);
            multilineStringManager->setValue(behavior_prop, QString(trans->get_action().get_behavior().c_str()));

            if (trans->has_geometry()) {
                QtProperty* geom_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupGeometry).propName);
                if (geom_group_prop == nullptr) {
                    geom_group_prop = constructProperty(propGroupGeometry);
                    addProperty(geom_group_prop);
                }

                if (trans->has_geometry_source_point()) {
                    QtProperty* spoint_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupSourcePoint).propName);
                    if (spoint_group_prop == nullptr) {
                        spoint_group_prop = constructProperty(propGroupSourcePoint);
                        geom_group_prop->addSubProperty(spoint_group_prop);
                    }
                    // TODO always shows QPointF(0, 0)
                    // qDebug() << pointManager->value(spoint_group_prop);
                    pointManager->setValue(spoint_group_prop, QPointF(trans->get_source_point().x,
                                                                      trans->get_source_point().y));
                }
                if (trans->has_geometry_target_point()) {
                    QtProperty* tpoint_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupTargetPoint).propName);
                    if (tpoint_group_prop == nullptr) {
                        tpoint_group_prop = constructProperty(propGroupTargetPoint);
                        geom_group_prop->addSubProperty(tpoint_group_prop);
                    }
                    // qDebug() << pointManager->value(tpoint_group_prop);
                    pointManager->setValue(tpoint_group_prop, QPointF(trans->get_target_point().x,
                                                                      trans->get_target_point().y));
                }
                if (trans->has_geometry_label_point()) {
                    QtProperty* lpoint_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupLabelPoint).propName);
                    if (lpoint_group_prop == nullptr) {
                        lpoint_group_prop = constructProperty(propGroupLabelPoint);
                        disableRow(lpoint_group_prop);
                        geom_group_prop->addSubProperty(lpoint_group_prop);
                    }
                    pointManager->setValue(lpoint_group_prop, QPointF(trans->get_label_point().x,
                                                                      trans->get_label_point().y));
                }
                if (trans->has_geometry_label_rect()) {
                    QtProperty* lrect_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupLabelRect).propName);
                    if (lrect_group_prop == nullptr) {
                        lrect_group_prop = constructProperty(propGroupLabelRect);
                        geom_group_prop->addSubProperty(lrect_group_prop);
                    }
                    const Cyberiada::Rect& lr = trans->get_label_rect();
                    rectManager->setValue(lrect_group_prop, QRectF(lr.x, lr.y, lr.width, lr.height));
                }
                if (trans->has_polyline()) {
                    QtProperty* poly_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupPolyline).propName);
                    if (poly_group_prop == nullptr) {
                        poly_group_prop = constructProperty(propGroupPolyline);
                        geom_group_prop->addSubProperty(poly_group_prop);
                    }
                    const Cyberiada::Polyline& pl = trans->get_geometry_polyline();
                    int index = 0;
                    for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
                        QtProperty* point_prop = findQtProperty(poly_group_prop, findPropertyStruct(propGroupPoint).propName, index);
                        if (point_prop == nullptr) {
                            point_prop = constructProperty(propGroupPoint);
                            poly_group_prop->addSubProperty(point_prop);
                        }
                        pointManager->setValue(point_prop, QPointF(i->x, i->y));
                        index ++;
                    }
                }

                QtProperty* color_prop = findQtProperty(geom_group_prop, findPropertyStruct(propColor).propName);
                if (color_prop == nullptr) {
                    color_prop = constructProperty(propColor);
                    geom_group_prop->addSubProperty(color_prop);
                }
                stringManager->setValue(color_prop, QString(trans->get_color().c_str()));
            }

        } else {
            QtProperty* element_name_prop = findQtProperty(element_group_prop, findPropertyStruct(propName).propName);
            stringManager->setValue(element_name_prop, QString(element->get_name().c_str()));

            if (type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState) {
                const Cyberiada::State* state = static_cast<const Cyberiada::State*>(element);
                if (state->has_actions()) {
                    QtProperty* actions_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupActions).propName);
                    if (actions_group_prop == nullptr) {
                        actions_group_prop = constructProperty(propGroupActions);
                        addProperty(actions_group_prop);
                    }
                    const std::vector<Cyberiada::Action>& actions = state->get_actions();
                    int index = 0;
                    for (std::vector<Cyberiada::Action>::const_iterator i = actions.begin(); i != actions.end(); i++) {
                        const Cyberiada::Action& a = *i;

                        QtProperty* action_prop = findQtProperty(actions_group_prop, findPropertyStruct(propGroupAction).propName, index);
                        if (action_prop == nullptr) {
                            action_prop = constructProperty(propGroupAction);
                            actions_group_prop->addSubProperty(action_prop);
                        }

                        QtProperty* action_type_prop = findQtProperty(action_prop, findPropertyStruct(propActionType).propName);
                        if (action_type_prop == nullptr) {
                            action_type_prop = constructProperty(propActionType);
                            action_prop->addSubProperty(action_type_prop);
                        }
                        enumManager->setValue(action_type_prop, a.get_type());

                        if (a.get_type() == Cyberiada::actionTransition) {
                            QtProperty* trigger_prop = findQtProperty(action_prop, findPropertyStruct(propTrigger).propName);
                            if (trigger_prop == nullptr) {
                                trigger_prop = constructProperty(propTrigger);
                                action_prop->addSubProperty(trigger_prop);
                            }
                            stringManager->setValue(trigger_prop, QString(a.get_trigger().c_str()));

                            QtProperty* guard_prop = findQtProperty(action_prop, findPropertyStruct(propGuard).propName);
                            if (guard_prop == nullptr) {
                                guard_prop = constructProperty(propGuard);
                                action_prop->addSubProperty(guard_prop);
                            }
                            stringManager->setValue(guard_prop, QString(a.get_guard().c_str()));
                        }

                        QtProperty* behavior_prop = findQtProperty(action_prop, findPropertyStruct(propBehavior).propName);
                        if (behavior_prop == nullptr) {
                            behavior_prop = constructProperty(propBehavior);
                            action_prop->addSubProperty(behavior_prop);
                        }
                        multilineStringManager->setValue(behavior_prop, QString(a.get_behavior().c_str()));

                        index ++;
                    }
                }
            } else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
                const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(element);

                QtProperty* comment_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupComment).propName);

                QtProperty* body_prop = findQtProperty(comment_group_prop, findPropertyStruct(propBody).propName);
                multilineStringManager->setValue(body_prop, QString(comment->get_body().c_str()));

                QtProperty* markup_prop = findQtProperty(comment_group_prop, findPropertyStruct(propMarkup).propName);
                stringManager->setValue(markup_prop, QString(comment->get_markup().c_str()));

                // a subject added, removed or reshaped takes other rows: the view is
                // rebuilt after the change that reported it (its row may be the sender)
                if (subjectsShape(comment) != builtSubjectsShape) {
                    builtSubjectsShape = subjectsShape(comment);
                    scheduleRebuild();
                } else if (comment->has_subjects()) {
                    QtProperty* subjects_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupSubjects).propName);
                    if (subjects_group_prop == nullptr) {
                        subjects_group_prop = constructProperty(propGroupSubjects);
                        addProperty(subjects_group_prop);
                    }
                    const std::vector<Cyberiada::CommentSubject>& subjects = comment->get_subjects();
                    int subject_index = 0;
                    for (std::vector<Cyberiada::CommentSubject>::const_iterator i = subjects.begin(); i != subjects.end(); i++, subject_index++) {
                        const Cyberiada::CommentSubject& cs = *i;

                        QtProperty* subject_prop = findQtProperty(subjects_group_prop, findPropertyStruct(propGroupSubject).propName,
                                                                  subject_index);
                        if (subject_prop == nullptr) {
                            subject_prop = constructProperty(propGroupSubject);
                            subjects_group_prop->addSubProperty(subject_prop);
                        }

                        QtProperty* cs_type_prop = findQtProperty(subject_prop, findPropertyStruct(propSubjectType).propName);
                        if (cs_type_prop == nullptr) {
                            cs_type_prop = constructProperty(propSubjectType);
                            subject_prop->addSubProperty(cs_type_prop);
                        }
                        enumManager->setValue(cs_type_prop, cs.get_type());

                        QtProperty* cs_target_prop = findQtProperty(subject_prop, findPropertyStruct(propSubjectTarget).propName);
                        if (cs_target_prop == nullptr) {
                            cs_target_prop = constructProperty(propSubjectTarget);
                            subject_prop->addSubProperty(cs_target_prop);
                        }
                        enumManager->setValue(cs_target_prop, getElementNumber(listSubject, cs.get_element()));

                        if (cs.get_type() != Cyberiada::commentSubjectElement) {
                            QtProperty* fragment_prop = findQtProperty(subject_prop, findPropertyStruct(propFragment).propName);
                            if (fragment_prop == nullptr) {
                                fragment_prop = constructProperty(propFragment);
                                subject_prop->addSubProperty(fragment_prop);
                            }
                            multilineStringManager->setValue(fragment_prop, cs.get_fragment().c_str());
                        }

                        if (cs.has_geometry()) {
                            QtProperty* geom_group_prop = findQtProperty(subject_prop, findPropertyStruct(propGroupGeometry).propName);
                            if (geom_group_prop == nullptr) {
                                geom_group_prop = constructProperty(propGroupGeometry);
                                subject_prop->addSubProperty(geom_group_prop);
                            }

                            if (cs.has_geometry_source_point()) {
                                QtProperty* spoint_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupSourcePoint).propName);
                                if (spoint_group_prop == nullptr) {
                                    spoint_group_prop = constructProperty(propGroupSourcePoint);
                                    geom_group_prop->addSubProperty(spoint_group_prop);
                                }
                                pointManager->setValue(spoint_group_prop, QPointF(cs.get_geometry_source_point().x,
                                                                                  cs.get_geometry_source_point().y));
                            }
                            if (cs.has_geometry_target_point()) {
                                QtProperty* tpoint_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupTargetPoint).propName);
                                if (tpoint_group_prop == nullptr) {
                                    tpoint_group_prop = constructProperty(propGroupTargetPoint);
                                    geom_group_prop->addSubProperty(tpoint_group_prop);
                                }
                                pointManager->setValue(tpoint_group_prop, QPointF(cs.get_geometry_target_point().x,
                                                                                  cs.get_geometry_target_point().y));
                            }
                            if (cs.has_polyline()) {
                                QtProperty* poly_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupPolyline).propName);
                                if (poly_group_prop == nullptr) {
                                    poly_group_prop = constructProperty(propGroupPolyline);
                                    geom_group_prop->addSubProperty(poly_group_prop);
                                }
                                const Cyberiada::Polyline& pl = cs.get_geometry_polyline();
                                int index = 0;
                                for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
                                    QtProperty* point_prop = findQtProperty(poly_group_prop, findPropertyStruct(propGroupPoint).propName, index);
                                    if (point_prop == nullptr) {
                                        point_prop = constructProperty(propGroupPoint);
                                        poly_group_prop->addSubProperty(point_prop);
                                    }
                                    pointManager->setValue(point_prop, QPointF(i->x, i->y));
                                    index ++;
                                }
                            }
                        }
                    }
                }
            }

            if (element->has_geometry()) {
                QtProperty* geom_group_prop = findQtProperty(nullptr, findPropertyStruct(propGroupGeometry).propName);
                if (geom_group_prop == nullptr) {
                    geom_group_prop = constructProperty(propGroupGeometry);
                    addProperty(geom_group_prop);
                }

                if (type == Cyberiada::elementSM ||
                    type == Cyberiada::elementSimpleState || type == Cyberiada::elementCompositeState ||
                    type == Cyberiada::elementComment || type == Cyberiada::elementChoice) {

                    Cyberiada::Color col;
                    Cyberiada::Rect r;
                    if (type == Cyberiada::elementChoice) {
                        const Cyberiada::ChoicePseudostate* c = static_cast<const Cyberiada::ChoicePseudostate*>(element);
                        r = c->get_geometry_rect();
                        col = c->get_color();
                    } else if (type == Cyberiada::elementComment) {
                        const Cyberiada::Comment* c = static_cast<const Cyberiada::Comment*>(element);
                        r = c->get_geometry_rect();
                        col = c->get_color();
                    } else {
                        const Cyberiada::ElementCollection* c = static_cast<const Cyberiada::ElementCollection*>(element);
                        r = c->get_geometry_rect();
                        col = c->get_color();
                    }

                    QtProperty* rect_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupRect).propName);
                    if (rect_group_prop == nullptr) {
                        rect_group_prop = constructProperty(propGroupRect);
                        geom_group_prop->addSubProperty(rect_group_prop);
                    }
                    rectManager->setValue(rect_group_prop, QRectF(r.x, r.y, r.width, r.height));

                    QtProperty* color_prop = findQtProperty(geom_group_prop, findPropertyStruct(propColor).propName);
                    if (color_prop == nullptr) {
                        color_prop = constructProperty(propColor);
                        geom_group_prop->addSubProperty(color_prop);
                    }
                    stringManager->setValue(color_prop, QString(col.c_str()));

                } else if (type == Cyberiada::elementInitial || type == Cyberiada::elementFinal ||
                           type == Cyberiada::elementTerminate ||
                           type == Cyberiada::elementShallowHistory || type == Cyberiada::elementDeepHistory || type == Cyberiada::elementEntryPoint || type == Cyberiada::elementExitPoint) {
                    const Cyberiada::Vertex* v = static_cast<const Cyberiada::Vertex*>(element);
                    QtProperty* point_group_prop = findQtProperty(geom_group_prop, findPropertyStruct(propGroupPoint).propName);
                    if (point_group_prop == nullptr) {
                        point_group_prop = constructProperty(propGroupPoint);
                        geom_group_prop->addSubProperty(point_group_prop);
                    }
                    pointManager->setValue(point_group_prop, QPointF(v->get_geometry_point().x,
                                                                     v->get_geometry_point().y));
                }
            }
        }
    }

    updating = false;
}
	
QtProperty* CyberiadaSMPropertiesWidget::constructProperty(CyberiadaPropertyName prop, const QString& alt_name)
{
	MY_ASSERT(element);
	Cyberiada::ElementType type = element->get_type();
	
	const CyberiadaProperty& p = findPropertyStruct(prop);
	
	QtProperty* new_property = NULL;
	
	switch(p.editor) {
	case propEditorActionType:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, actionTypesEnumNames);		
		enumManager->setEnumIcons(new_property, actionTypesEnumIcons);
		break;
	case propEditorColor:
		new_property = stringManager->addProperty(p.propName);
		break;
	case propEditorDate:
		new_property = dateManager->addProperty(p.propName);
		break;
	case propEditorElementType:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, elementTypesEnumNames);		
		enumManager->setEnumIcons(new_property, elementTypesEnumIcons);
		break;
	case propEditorEventPropagation:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, eventPropagationEnumNames);
		break;
	case propEditorFlag:
		new_property = boolManager->addProperty(p.propName);
		break;
	case propEditorFormatType:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, formatTypesEnumNames);		
		enumManager->setEnumIcons(new_property, formatTypesEnumIcons);		
		break;
	case propEditorGroup:
		new_property = groupManager->addProperty(alt_name.isEmpty() ? p.propName : alt_name);
		break;
	case propEditorPointGroup:
		new_property = pointManager->addProperty(p.propName);
		break;
	case propEditorRectGroup: {
		new_property = rectManager->addProperty(p.propName);
		// the sub-rows are X, Y, Width, Height in the manager order
		QList<QtProperty*> sub = new_property->subProperties();
		rectManager->subDoublePropertyManager()->setMinimum(sub.at(2), ELEMENT_MIN_SIZE);
		rectManager->subDoublePropertyManager()->setMinimum(sub.at(3), ELEMENT_MIN_SIZE);
		break;
	}
	case propEditorSourceElementLink:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, generateElementNames(listSource));		
		enumManager->setEnumIcons(new_property, generateElementIcons(listSource));
		break;
		break;
	case propEditorTransitionOrder:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, transitionOrderEnumNames);
		break;
	case propEditorGeometryDeclaration:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, geometryDeclarationEnumNames);
		break;
	case propEditorSubjectElementLink:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, generateElementNames(listSubject));
		enumManager->setEnumIcons(new_property, generateElementIcons(listSubject));
		break;
	case propEditorString:
		if (alt_name.isEmpty()) {
			new_property = stringManager->addProperty(p.propName);
		} else {
			new_property = stringManager->addProperty(alt_name);
		}
		break;
	case propEditorMultilineString:
		// a behaviour or a comment body: edited through the multiline dialog (EDIT-TEXT-10)
		new_property = multilineStringManager->addProperty(alt_name.isEmpty() ? p.propName : alt_name);
		break;
	case propEditorSubjectType:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, subjectTypesEnumNames);		
		enumManager->setEnumIcons(new_property, subjectTypesEnumIcons);
		break;
	case propEditorTargetElementLink:
		new_property = enumManager->addProperty(p.propName);
		enumManager->setEnumNames(new_property, generateElementNames(listTarget));		
		enumManager->setEnumIcons(new_property, generateElementIcons(listTarget));
		break;
	default:
		MY_ASSERT(false);
	}

	return new_property;
}

CyberiadaSMPropertiesWidget::CyberiadaProperty& CyberiadaSMPropertiesWidget::findPropertyStruct(CyberiadaPropertyName prop)
{
    for(QVector<CyberiadaSMPropertiesWidget::CyberiadaProperty>::iterator i = cProperties.begin(); i != cProperties.end(); i++) {
		if (i->name == prop) {
			return *i;
		}
	}
    return cProperties.first();
}

CyberiadaSMPropertiesWidget::CyberiadaProperty& CyberiadaSMPropertiesWidget::findPropertyStruct(const QString& prop_name,
																								const QString& alt_name)
{
    for(QVector<CyberiadaSMPropertiesWidget::CyberiadaProperty>::iterator i = cProperties.begin(); i != cProperties.end(); i++) {
		if (alt_name.isEmpty() && i->propName == prop_name ||
			i->propName == alt_name) {
			return *i;
		}
	}
    return cProperties.first();
}

CyberiadaSMPropertiesWidget::CyberiadaProperty& CyberiadaSMPropertiesWidget::findProperty(const QtProperty* p)
	
{
    for(QVector<CyberiadaSMPropertiesWidget::CyberiadaProperty>::iterator i = cProperties.begin(); i != cProperties.end(); i++) {
		if (i->propName == p->propertyName()) {
			return *i;
		}
	}
    return cProperties.first();
}

QtProperty* CyberiadaSMPropertiesWidget::findQtProperty(QtProperty* root, const QString& prop_name,
                                                        int index) {
    if (prop_name.isEmpty())
        return nullptr;
    if (index < 0)
        return nullptr;

    int count = 0;
    if (root == nullptr) {
        for (QtProperty* prop : properties()) {
            if (prop->propertyName() == prop_name) {
                if (count == index) return prop;
                count ++;
            }
        }
        return nullptr;
    }

    for (QtProperty* child : root->subProperties()) {
        if (child->propertyName() == prop_name) {
            if (count == index) {
                return child;
            }
            count ++;
        }
    }
    return nullptr;
}

QtProperty *CyberiadaSMPropertiesWidget::getPropertyParent(QtProperty *property)
{
    if (!property)
        return nullptr;

    const auto browserItems = items(property);
    if (browserItems.isEmpty()) return nullptr;

    QtBrowserItem* item = browserItems.first();
    QtBrowserItem* parentItem = item->parent();

    if (parentItem) return parentItem->property();

    return nullptr;
}

int CyberiadaSMPropertiesWidget::getPropertyIndex(QtProperty* property) {

    QList<QtProperty*> siblings;
    QtProperty* parent = getPropertyParent(property);
    if (parent) {
        siblings = parent->subProperties();
    } else {
        siblings = properties();
    }

    QString name = property->propertyName();
    int counter = 0;

    for (QtProperty* p : siblings) {
        if (p->propertyName() == name) {
            if (p == property) {
                return counter;
            }
            counter++;
        }
    }

    return -1;
}

Cyberiada::ConstElementList CyberiadaSMPropertiesWidget::getAllElements(ElementListKind kind) const
{
	MY_ASSERT(model);
	const Cyberiada::Document* doc = model->rootDocument();
	MY_ASSERT(doc);
	// an architecture has no machine and no transitions: only the subjects of its comments
	if (const Cyberiada::Architecture* arch = doc->get_architecture()) {
		if (kind != listSubject) return Cyberiada::ConstElementList();
		return arch->find_elements_by_types(CyberiadaSMModel::archSubjectTypes());
	}
	const Cyberiada::StateMachine* sm = doc->get_parent_sm(element);
	MY_ASSERT(sm);
	Cyberiada::ConstElementList list;
	switch (kind) {
	case listSource:
		list = sm->find_elements_by_types({Cyberiada::elementSimpleState,
										   Cyberiada::elementCompositeState,
										   Cyberiada::elementSubmachineState,
										   Cyberiada::elementInitial,
										   Cyberiada::elementChoice,
										   Cyberiada::elementShallowHistory,
										   Cyberiada::elementDeepHistory});
		break;
	case listTarget:
		list = sm->find_elements_by_types({Cyberiada::elementSimpleState,
										   Cyberiada::elementCompositeState,
										   Cyberiada::elementSubmachineState,
										   Cyberiada::elementFinal,
										   Cyberiada::elementChoice,
										   Cyberiada::elementTerminate,
										   Cyberiada::elementShallowHistory,
										   Cyberiada::elementDeepHistory});
		break;
	default:
		// the standard allows every element but the document and the state machine
		list = sm->find_elements_by_types({Cyberiada::elementSimpleState,
										   Cyberiada::elementCompositeState,
										   Cyberiada::elementSubmachineState,
										   Cyberiada::elementComment,
										   Cyberiada::elementFormalComment,
										   Cyberiada::elementInitial,
										   Cyberiada::elementFinal,
										   Cyberiada::elementChoice,
										   Cyberiada::elementTerminate,
										   Cyberiada::elementShallowHistory,
										   Cyberiada::elementDeepHistory,
										   Cyberiada::elementTransition});
		break;
	}

	// entry/exit endpoint direction is the mirror of the container (UML / PNST 984):
	// on a submachine connector an entry is a target and an exit a source; standalone
	// in a machine the rule is reversed.
	Cyberiada::ConstElementList points = sm->find_elements_by_types({Cyberiada::elementEntryPoint,
																	 Cyberiada::elementExitPoint});
	for (Cyberiada::ConstElementList::const_iterator i = points.begin(); i != points.end(); ++i) {
		const Cyberiada::Element* e = *i;
		const Cyberiada::Element* par = e->get_parent();
		bool connector = par && par->get_type() == Cyberiada::elementSubmachineState;
		bool isEntry = e->get_type() == Cyberiada::elementEntryPoint;
		bool asSource = (isEntry != connector);
		if (kind == listSource) {
			if (asSource) list.push_back(e);
		} else if (kind == listTarget) {
			if (!asSource) list.push_back(e);
		} else {
			list.push_back(e);
		}
	}
	return list;
}

QStringList CyberiadaSMPropertiesWidget::generateElementNames(ElementListKind kind) const
{
	Cyberiada::ConstElementList elements = getAllElements(kind);
	QStringList result;
	for (Cyberiada::ConstElementList::const_iterator i = elements.begin(); i != elements.end(); i++) {
		const Cyberiada::Element* e = *i;
		MY_ASSERT(e);
		// a port is named with its element, as in the wires (uno.D7)
		QString name = e->get_type() == Cyberiada::elementPort ? model->connectionEndName(e->get_id()) :
			QString(e->get_name().c_str());
		if (name.isEmpty()) {
			name = QString("[") + e->get_id().c_str() + "]";
		}
		result << name;
	}
	return result;
}

QMap<int, QIcon> CyberiadaSMPropertiesWidget::generateElementIcons(ElementListKind kind) const
{
	Cyberiada::ConstElementList elements = getAllElements(kind);
	QMap<int, QIcon> result;
	int index = 0;
	for (Cyberiada::ConstElementList::const_iterator i = elements.begin(); i != elements.end(); i++, index++) {
		const Cyberiada::Element* e = *i;
		MY_ASSERT(e);
		result[index] = model->getElementIcon(e->get_type());
	}
	return result;
}

int CyberiadaSMPropertiesWidget::getElementNumber(ElementListKind kind, const Cyberiada::Element* elem) const
{
	MY_ASSERT(elem);
	Cyberiada::ConstElementList elements = getAllElements(kind);
	int index = 0;
	for (Cyberiada::ConstElementList::const_iterator i = elements.begin(); i != elements.end(); i++, index++) {
		const Cyberiada::Element* e = *i;
		MY_ASSERT(e);
		if (e == elem) return index;
	}
	// the element is not a valid choice for this list (e.g. an ill-formed
	// endpoint): show no selection rather than crash the property panel
	return -1;
}

const Cyberiada::Element *CyberiadaSMPropertiesWidget::getElementByNumber(ElementListKind kind, int index) const
{
    Cyberiada::ConstElementList elements = getAllElements(kind);
    if (index < 0 || index >= elements.size()) return nullptr;
    return elements.at(index);
}
