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

#ifndef CYBERIADA_PROPERTIES_WIDGET
#define CYBERIADA_PROPERTIES_WIDGET

#include <qttreepropertybrowser.h>
#include <qtpropertymanager.h>
#include <qteditorfactory.h>
#include <QVector>
#include <QMap>
#include <QWidget>

#include "cyberiadasm_model.h"

class CyberiadaSMEditorScene;
struct BoardPart;
struct ArchElementPlace;
struct ArchPortPlace;
struct PlatformParameter;
class MultilineEditorFactory;
struct CodeLanguage;
struct ContextInstance;
struct PlatformComponent;

class CyberiadaSMPropertiesWidget: public QtTreePropertyBrowser {
Q_OBJECT

public:
	CyberiadaSMPropertiesWidget(QWidget *parent = NULL);
	~CyberiadaSMPropertiesWidget();

	void                     setModel(CyberiadaSMModel* model);
	// a text tab is active: no model, no rows (EDIT-MODE-15)
	void                     detachModel();
	// the scene supplies the graphics item for an element so a geometry edit can
	// clamp to content and re-base the nested states, as the border drag does
	void                     setScene(CyberiadaSMEditorScene* scene);

	// open the multiline editor for a behaviour or a comment body row and write
	// the result back to the model through the row's manager (EDIT-TEXT-10)
	void                     editMultilineProperty(QtProperty* property);
	// open the fragment dialog for a subject's Fragment row (EDIT-TOOL-16)
	void                     editFragmentProperty(QtProperty* property, const CodeLanguage* language);
	// an editable row of an architecture (docs/ARCH.md, The properties): a text is committed
	// when its line is left, a choice when it is chosen; each one ArchEditor edit
	bool                     isArchEditRow(QtProperty* property) const { return archEdits.contains(property); }
	void                     commitArchEdit(QtProperty* property, const QString& text);
	// the reason of the last refused edit of an architecture, shown at the cursor
	QString                  lastArchError() const { return archError; }
	// the rebuild after the change in hand: the changed row may be the sender
	void                     scheduleRebuild();

public slots:
	void                     slotElementSelected(const QModelIndex& index);
    void                     slotModelDataChanged(const QModelIndex & topLeft, const QModelIndex & bottomRight);
	void slotModelAboutToBeReset();
	// the element of the view goes with a removed subtree: the view is emptied
	void slotRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last);
	void                     slotPropertyChanged(QtProperty* property);
	void                     slotReadOnlyChanged(bool on);
	void                     slotCurrentItemChanged(QtBrowserItem* item);

protected:
	// the document metainformation: add a standard parameter or remove a free-form one
	void                     contextMenuEvent(QContextMenuEvent* event) override;

private:
	// clear and rebuild the property tree for the current element (row set changed)
	void                     rebuildProperties();

	CyberiadaSMModel*        model;
	// the editor factories are unset: the document is read-only
	bool                     editorsOff = false;
	CyberiadaSMEditorScene*  scene = nullptr;
	Cyberiada::Element*      element;
	QString                     builtSubjectsShape;
    bool                     updating;
    // the free-form metainformation rows, mapped to their canonical parameter key
    QMap<QtProperty*, QString> metaStringKeys;
    struct ArchEdit {
        enum Kind { Id, Title, Parameter, Setting, Run, Architecture, LevelName, LevelKind, LevelTime, Mark,
                    WireSource, WireTarget, Implements } kind;
        // the parameter; of a setting of the board shown with its part, <component>.<parameter>; of a
        // mark, the level of the whole diagram: level or time
        QString name;
        // as shown
        QString value;
        // a choice row: the values of its entries, the first one none (the default)
        QStringList choices;
    };
    QMap<QtProperty*, ArchEdit> archEdits;
    QString                  archError;
    // a row of an architecture: shown, edited only when archEdits has it
    QtProperty*              archRow(QtProperty* group, const QString& name, const QString& value);
    static bool              isMark(const std::string& parameter);
    void                     applyArchEdit(ArchEdit::Kind kind, const QString& id, const QString& name,
                                           const QString& value);
    // the rect row of an element, a level or a comment: the centre and the size
    void                     setArchRect(const QRectF& rect);
    // what the rows of archEdits are of: the element, else the selected timer of it, <board>.<id>
    QString                  archRowsOf;
    // the selected timer of the element, its rows instead of those of the board
    bool                     addSelectedPart();
    // the rows of a timer (EDIT-ARCH-32)
    // of a component of the board, a timer, a port or a free pin
    // of a board drawn from a block diagram read-only (EDIT-ARCH-39)
    void                     addPartProperties(const ArchElementPlace& board, const QString& part);
    void                     addPartRows(const ArchElementPlace& board, const QString& part);
    void                     addPinProperties(const ArchElementPlace& board, const QString& pin);
    // the rows of a port of an element after its owner
    void                     addPortRows(QtProperty* group, const ArchElementPlace& owner, const ArchPortPlace& port);
    // a value edited as a text or in a list; values: of the entries, as the names when there are none
    void                     archTextRow(QtProperty* group, const QString& label, const QString& value, ArchEdit::Kind kind,
                                         const QString& name);
    void                     archListRow(QtProperty* group, const QString& label, const QString& value, ArchEdit::Kind kind,
                                         const QString& name, const QStringList& values, const QStringList& names);
    // a parameter of a component: stored, the default or none
    void                     addParameterRow(QtProperty* group, const QString& label, const PlatformParameter& parameter,
                                             const QString* value, ArchEdit::Kind kind, const QString& name, bool edited);
    // the drawn rect of an element or a level (EDIT-ARCH-28)
    void                     addArchRect(const ArchElementPlace& place);
    void                     finishArchEdit(bool ok, const QString& id, const QString& error);


	enum CyberiadaPropertyName {
		propActionType,
		propBehavior,
		propBody,
		propColor,
		propFormat,
		propFragment,
		propGroupAction,
		propGroupActions,
		propGroupComment,
        // propGroupBoundingRect,
		propGroupDocument,
		propGroupElement,
		propGroupGeometry,
		propGroupLabelPoint,
		propGroupLabelRect,
		propGroupMeta,
		propGroupPoint,
		propGroupPolyline,
		propGroupRect,
		propGroupSourcePoint,
		propGroupSubject,
		propGroupSubjects,
		propGroupTargetPoint,
		propGroupTransition,
		propGuard,
		propID,
		propMarkup,
		propMetaEventPropagation,
		propMetaGeometry,
		propMetaStandardVersion,
		propMetaString,
		propMetaMultilineString,
		// an architecture: the rows named by their content (docs/ARCH.md, The properties)
		propArchGroup,
		propArchString,
		propCollapsed,
		propMetaTransitionOrder,
		propName,
		propSource,
		propSubmachineRef,
		propSubjectTarget,
		propSubjectType,
		propTarget,
		propTrigger,
		propType,
	};

	enum CyberiadaPropertyEditor {
		propEditorActionType,
		propEditorColor,
		propEditorDate,
		propEditorElementType,
		propEditorEventPropagation,
		propEditorFlag,
		propEditorFormatType,
		propEditorGeometryDeclaration,
		propEditorGroup,
		propEditorPointGroup,
		propEditorPolylineGroup,
		propEditorRectGroup,
		propEditorSourceElementLink,
		propEditorString,
		propEditorMultilineString,
		propEditorSubjectElementLink,
		propEditorSubjectType,
		propEditorTargetElementLink,
		propEditorTransitionOrder,
	};

	// the element lists offered by the link properties
	enum ElementListKind {
		listSource,                                   // the transition source
		listTarget,                                   // the transition target
		listSubject,                                  // the comment subject
	};
	
	struct CyberiadaProperty {
		CyberiadaPropertyName   name;
		CyberiadaPropertyEditor editor;
		QString                 propName;
		QString                 metaName;
	};

    QVector<CyberiadaProperty>  cProperties;

	QtGroupPropertyManager*     groupManager;
	QtStringPropertyManager*    stringManager;
	// the multiline rows (a behaviour, a comment body) edited through a dialog
	QtStringPropertyManager*    multilineStringManager;
	QtEnumPropertyManager*      enumManager;
	QtPointFPropertyManager*    pointManager;
	QtRectFPropertyManager*     rectManager;
	QtDateTimePropertyManager*  dateManager;
	QtBoolPropertyManager*      boolManager;
	
	QStringList                 elementTypesEnumNames;
	QMap<int, QIcon>            elementTypesEnumIcons;
	QStringList                 actionTypesEnumNames;
	QMap<int, QIcon>            actionTypesEnumIcons;	
	QStringList                 subjectTypesEnumNames;
	QMap<int, QIcon>            subjectTypesEnumIcons;	
	QStringList                 formatTypesEnumNames;
	QMap<int, QIcon>            formatTypesEnumIcons;	
	QStringList                 transitionOrderEnumNames;
	QStringList                 eventPropagationEnumNames;
	QStringList                 geometryDeclarationEnumNames;
	
	QtLineEditFactory*          lineEditFactory;
	MultilineEditorFactory*     multilineEditFactory;
    QtEnumEditorFactory*        enumEditorFactory;
    // QtDateTimeEditorFactory*    dateTimeEditorFactory;
    QtCheckBoxFactory*          checkBoxFactory;
    QtDoubleSpinBoxFactory*     doubleSpinBoxFactory;

	void                        clearProperties();
	void                        newElement(Cyberiada::Element* new_element);
	// the rows of an element, a port, a junction, a level or a connection
	void                        addArchProperties(QtProperty* element_group);
	// what the programs see (EDIT-PROJ-13): read-only, the events and the methods closed
	void                        addContextProperties();
	QtProperty*                 addInstanceRow(QtProperty* group, const ContextInstance& instance);
	// the events and the methods of a module or an instance, named with their owner
	void                        addContextRows(QtProperty* row, const PlatformComponent& component, const QString& owner);
    void                        updateElement();
	// the string value of a row, read from its own manager (string or multiline)
	QString                     propertyString(QtProperty* property) const;
	QtProperty*                 constructProperty(CyberiadaPropertyName prop, const QString& alt_name = "");
	CyberiadaProperty&          findPropertyStruct(CyberiadaPropertyName prop);
	CyberiadaProperty&          findPropertyStruct(const QString& propName, const QString& alt_name = "");
    CyberiadaProperty&          findProperty(const QtProperty*);
public:
    // the row is the name of an element or of the document
    bool                        isNameProperty(QtProperty* property);
private:
    QtProperty*                 findQtProperty(QtProperty* root, const QString& prop_name, int index = 0);
    // the rows the subjects of a comment take: a change of it rebuilds the view
    static QString              subjectsShape(const Cyberiada::Comment* comment);
    QtProperty*                 getPropertyParent(QtProperty* property);
    int                         getPropertyIndex(QtProperty* property);
	Cyberiada::ConstElementList getAllElements(ElementListKind kind) const;
	QStringList                 generateElementNames(ElementListKind kind) const;
	QMap<int, QIcon>            generateElementIcons(ElementListKind kind) const;
	int                         getElementNumber(ElementListKind kind, const Cyberiada::Element* e) const;
    const Cyberiada::Element*   getElementByNumber(ElementListKind kind, int index) const;
};

// the editor of a multiline string row: a one-line preview and a button that
// opens the multiline dialog through the owning widget (EDIT-TEXT-10)
// the line edits of the string rows, a name watched for the typed replacements
class NameLineEditFactory: public QtLineEditFactory {
	Q_OBJECT
public:
	NameLineEditFactory(CyberiadaSMPropertiesWidget* owner, QObject* parent = NULL):
	    QtLineEditFactory(parent), owner(owner) {}
protected:
	QWidget* createEditor(QtStringPropertyManager* manager, QtProperty* property, QWidget* parent) override;
private:
	CyberiadaSMPropertiesWidget* owner;
};

class MultilineEditButton: public QWidget {
public:
	MultilineEditButton(CyberiadaSMPropertiesWidget* owner, QtStringPropertyManager* manager,
	                    QtProperty* property, QWidget* parent);
private:
	void                        refresh();
	CyberiadaSMPropertiesWidget* owner;
	QtStringPropertyManager*    manager;
	QtProperty*                 property;
	class QLineEdit*            preview;
};

// the factory wiring the multiline string manager to the button editor
class MultilineEditorFactory: public QtAbstractEditorFactory<QtStringPropertyManager> {
public:
	MultilineEditorFactory(CyberiadaSMPropertiesWidget* owner, QObject* parent = NULL):
	    QtAbstractEditorFactory<QtStringPropertyManager>(parent), owner(owner) {}
protected:
	void     connectPropertyManager(QtStringPropertyManager*) {}
	void     disconnectPropertyManager(QtStringPropertyManager*) {}
	QWidget* createEditor(QtStringPropertyManager* manager, QtProperty* property, QWidget* parent) {
		return new MultilineEditButton(owner, manager, property, parent);
	}
private:
	CyberiadaSMPropertiesWidget* owner;
};

#endif
