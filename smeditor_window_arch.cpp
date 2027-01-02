/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The window side of an architecture: the tools, Delete, Rename, New Architecture
 * (docs/ARCH.md, Editing)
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

#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QSharedPointer>
#include <QSignalBlocker>
#include <QSvgRenderer>
#include <QToolButton>
#include <QUndoStack>
#include <QWidgetAction>
#include <algorithm>
#include <functional>

#include "smeditor_window.h"
#include "arch_edit.h"
#include "arch_reference.h"
#include "dialogs/new_port_dialog.h"
#include "dialogs/new_project_dialog.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_subject_item.h"
#include "cyberiadasm_model.h"
#include "document_mode.h"
#include "element_library.h"
#include "execution_context.h"
#include "gesture_log.h"
#include "project_files.h"
#include "project_model.h"
#include "project_root.h"
#include "scheme_sync.h"
#include "implicit_architecture.h"
#include "dialogs/create_architecture_dialog.h"
#include "dialogs/schemes_dialog.h"

static const int ICON_SIZE = 24;
static const double ICON_PEN = 2;
static const double ICON_DOT = 3.5;
// the symbol drawn inside the icon
static const double ICON_INSET = 2;
static const char* const KIND_VIRTUAL = "virtual";

enum class ArchIcon { Wire, Junction, Level, Board, Block };

static QColor iconColor()
{
    return qApp->palette().color(QPalette::WindowText);
}

static QIcon archIcon(ArchIcon kind)
{
    QPixmap pixmap(ICON_SIZE, ICON_SIZE);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    QColor color = iconColor();
    p.setPen(QPen(color, ICON_PEN));
    const double s = ICON_SIZE;
    switch (kind) {
    case ArchIcon::Wire:
        p.drawPolyline(QPolygonF() << QPointF(s * 0.1, s * 0.25) << QPointF(s * 0.5, s * 0.25)
                                   << QPointF(s * 0.5, s * 0.75) << QPointF(s * 0.9, s * 0.75));
        break;
    case ArchIcon::Junction:
        p.drawLine(QPointF(s * 0.1, s * 0.5), QPointF(s * 0.9, s * 0.5));
        p.drawLine(QPointF(s * 0.5, s * 0.5), QPointF(s * 0.5, s * 0.9));
        p.setBrush(color);
        p.drawEllipse(QPointF(s * 0.5, s * 0.5), ICON_DOT, ICON_DOT);
        break;
    case ArchIcon::Level:
        p.drawRect(QRectF(s * 0.1, s * 0.2, s * 0.8, s * 0.6));
        p.setBrush(color);
        p.drawRect(QRectF(s * 0.1, s * 0.2, s * 0.4, s * 0.15));
        break;
    case ArchIcon::Board:
        p.drawRect(QRectF(s * 0.2, s * 0.2, s * 0.6, s * 0.6));
        for (double x = 0.3; x < 0.8; x += 0.2) {
            p.drawLine(QPointF(s * x, s * 0.05), QPointF(s * x, s * 0.2));
            p.drawLine(QPointF(s * x, s * 0.8), QPointF(s * x, s * 0.95));
        }
        break;
    case ArchIcon::Block:
        p.drawRect(QRectF(s * 0.15, s * 0.25, s * 0.7, s * 0.5));
        break;
    }
    return QIcon(pixmap);
}

// the symbol of the definition in the text color of the palette, else a block
static QIcon elementIcon(const ElementDefinition& definition)
{
    QSvgRenderer* symbol = ElementLibrary::instance().symbol(definition);
    if (!symbol || !symbol->isValid()) {
        return archIcon(definition.kind == ELEMENT_KIND_BOARD ? ArchIcon::Board : ArchIcon::Block);
    }
    QPixmap pixmap(ICON_SIZE, ICON_SIZE);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    symbol->render(&p, QRectF(ICON_INSET, ICON_INSET, ICON_SIZE - 2 * ICON_INSET, ICON_SIZE - 2 * ICON_INSET));
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pixmap.rect(), iconColor());
    return QIcon(pixmap);
}

static QString elementTitle(const ElementDefinition& definition)
{
    QString title = ElementLibrary::instance().text(definition, definition.title);
    return title.isEmpty() ? definition.id : title;
}

void CyberiadaSMEditorWindow::initArchTools()
{
    struct Tool {
        QAction** action;
        ToolType tool;
        ArchIcon icon;
        QString text;
        QString tip;
        const char* name;
    };
    const Tool tools[] = {
        { &actionArchWire, ToolType::ArchWire, ArchIcon::Wire, tr("Wire"),
          tr("Wire: click a port or a junction, the bends, then a port, a junction or a wire"), "actionArchWire" },
        { &actionArchJunction, ToolType::ArchJunction, ArchIcon::Junction, tr("Junction"),
          tr("Junction: click a wire"), "actionArchJunction" },
        { &actionArchLevel, ToolType::ArchLevel, ArchIcon::Level, tr("Level"),
          tr("Level: drag a band across the elements"), "actionArchLevel" },
    };
    for (const Tool& t : tools) {
        QAction* a = new QAction(archIcon(t.icon), t.text, this);
        a->setObjectName(t.name);
        a->setToolTip(t.tip);
        a->setCheckable(true);
        a->setVisible(false);
        toolGroup->addAction(a);
        toolActMap[t.tool] = a;
        toolTips.insert(a, t.tip);
        // before Comment: Wire, Junction, Level, Comment (docs/ARCH.md, Editing)
        elementToolBar->insertAction(actionNewComment, a);
        *t.action = a;
    }

    // More...: every type of the library, with a search
    archMoreMenu = new QMenu(this);
    archMoreSearch = new QLineEdit(archMoreMenu);
    archMoreSearch->setPlaceholderText(tr("Search"));
    archMoreSearch->setClearButtonEnabled(true);
    QWidgetAction* search = new QWidgetAction(archMoreMenu);
    search->setDefaultWidget(archMoreSearch);
    archMoreMenu->addAction(search);
    auto filterMore = [this](const QString& text) {
        for (QAction* a : archMoreMenu->actions()) {
            if (qobject_cast<QWidgetAction*>(a)) continue;
            a->setVisible(current && scene()->hasArchElement(a->data().toString()) &&
                          (text.isEmpty() || a->text().contains(text, Qt::CaseInsensitive)));
        }
    };
    connect(archMoreSearch, &QLineEdit::textChanged, this, filterMore);
    connect(archMoreMenu, &QMenu::aboutToShow, this, [this, filterMore]() {
        archMoreSearch->clear();
        filterMore(QString());
        archMoreSearch->setFocus();
    });
    actionArchMore = new QAction(tr("More..."), this);
    actionArchMore->setObjectName("actionArchMore");
    actionArchMore->setToolTip(tr("More elements of the library"));
    actionArchMore->setMenu(archMoreMenu);
    actionArchMore->setVisible(false);
    elementToolBar->addAction(actionArchMore);
    if (QToolButton* button = qobject_cast<QToolButton*>(elementToolBar->widgetForAction(actionArchMore))) {
        button->setPopupMode(QToolButton::InstantPopup);
    }

    // File > New > Architecture..., after the automaton; on the main toolbar the last of the
    // new documents (EDIT-UI-10)
    actionNewArchitecture = new QAction(QIcon(":/Icons/images/document-new-arch.png"), tr("Architecture..."), this);
    actionNewArchitecture->setObjectName("actionNewArchitecture");
    actionNewArchitecture->setToolTip(tr("New architecture"));
    QList<QAction*> news = menuNew->actions();
    int fa = news.indexOf(actionNewFA);
    menuNew->insertAction(fa >= 0 && fa + 1 < news.size() ? news.at(fa + 1) : nullptr, actionNewArchitecture);
    mainToolBar->insertAction(actionOpen, actionNewArchitecture);
    connect(actionNewArchitecture, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotNewArchitecture);
}

void CyberiadaSMEditorWindow::rebuildArchElementTools()
{
    QStringList ids = ElementLibrary::instance().ids();
    if (ids == archElementIds && !archElementActions.isEmpty()) return;
    archElementIds = ids;
    for (QAction* a : archElementActions.keys()) {
        toolGroup->removeAction(a);
        elementToolBar->removeAction(a);
        delete a;
    }
    archElementActions.clear();
    for (QAction* s : archSeparators) {
        elementToolBar->removeAction(s);
        delete s;
    }
    archSeparators.clear();
    for (QAction* a : archMoreMenu->actions()) {
        if (!qobject_cast<QWidgetAction*>(a)) {
            archMoreMenu->removeAction(a);
            delete a;
        }
    }
    // the boards and the system, the virtual elements, the devices and the passive elements
    // (EDIT-ARCH-3)
    QList<const ElementDefinition*> groups[3];
    for (const QString& id : ids) {
        const ElementDefinition* d = ElementLibrary::instance().definition(id);
        if (!d || !d->readable) continue;
        int group = d->kind == ELEMENT_KIND_BOARD || d->kind == ELEMENT_KIND_SYSTEM ? 0 : (d->kind == KIND_VIRTUAL ? 1 : 2);
        groups[group].append(d);
    }
    for (const QList<const ElementDefinition*>& group : groups) {
        if (group.isEmpty()) continue;
        archSeparators << elementToolBar->insertSeparator(actionArchMore);
        for (const ElementDefinition* d : group) {
            QIcon icon = elementIcon(*d);
            QString title = elementTitle(*d);
            QAction* a = new QAction(icon, title, this);
            a->setObjectName("actionArchElement-" + d->id);
            a->setToolTip(title + " (" + d->id + ")");
            a->setCheckable(true);
            toolGroup->addAction(a);
            elementToolBar->insertAction(actionArchMore, a);
            archElementActions.insert(a, d->id);
            QAction* entry = archMoreMenu->addAction(icon, title + " (" + d->id + ")");
            entry->setData(d->id);
            connect(entry, &QAction::triggered, this, [this, a]() {
                a->trigger();
                // the tool in hand is in the toolbar
                showArchElementTools(true);
            });
        }
    }
}

QString CyberiadaSMEditorWindow::archPairFile()
{
    if (!current || current->isImplicit() || !current->model()->isArchitecture() || current->filePath().isEmpty()) {
        return QString();
    }
    const Cyberiada::Document* document = current->model()->rootDocument();
    const QString file = ProjectFiles::clean(current->filePath());
    if (archSchemeOf(document) == ArchScheme::Circuit) {
        const QString blocksFile = ProjectFiles::implementedFile(document, file);
        return QFileInfo(blocksFile).isFile() ? blocksFile : QString();
    }
    ProjectFiles files = projectFiles();
    return files.implementingCircuits(file).value(0);
}

void CyberiadaSMEditorWindow::updateSchemeActions()
{
    if (!actionOpenCircuit) return;
    const bool arch = current && current->model()->isArchitecture();
    const bool saved = arch && !current->isImplicit() && !current->filePath().isEmpty();
    const Cyberiada::Document* document = arch ? current->model()->rootDocument() : nullptr;
    const bool block = arch && archSchemeOf(document) == ArchScheme::Block;
    const bool pair = arch && !archPairFile().isEmpty();
    const bool implements = arch && !document->meta().get_string(ARCH_META_IMPLEMENTS).empty();
    actionOpenCircuit->setEnabled(pair && block);
    actionOpenBlockDiagram->setEnabled(pair && !block);
    actionSyncSchemes->setEnabled(pair);
    actionCreateCircuit->setEnabled(saved && block && !pair);
    actionCreateBlockDiagram->setEnabled(saved && !block && !implements && !current->model()->readOnly());
}

QList<SchemeRow> CyberiadaSMEditorWindow::schemeRows(QString* error)
{
    commitPendingEdit();
    if (!current || current->isImplicit() || !current->model()->isArchitecture() || current->filePath().isEmpty()) {
        *error = tr("the active tab is no saved architecture");
        return QList<SchemeRow>();
    }
    const Cyberiada::Document* document = current->model()->rootDocument();
    const bool block = archSchemeOf(document) == ArchScheme::Block;
    const QString file = ProjectFiles::clean(current->filePath()), pair = archPairFile();
    if (pair.isEmpty()) {
        *error = block ? tr("no circuit implements this block diagram") : tr("the circuit implements no block diagram");
        return QList<SchemeRow>();
    }
    const QString blocksFile = block ? file : pair, circuitFile = block ? pair : file;
    ProjectFiles files = projectFiles();
    const Cyberiada::Document* blocks = files.document(blocksFile, error);
    const Cyberiada::Document* circuit = blocks ? files.document(circuitFile, error) : nullptr;
    if (!circuit) return QList<SchemeRow>();
    QList<SchemeRow> rows = SchemeSync(blocks, blocksFile, circuit, circuitFile).rows();
    for (SchemeRow& r : rows) {
        const CyberiadaSMEditorDocument* tab = findDocument(r.file, false);
        const CyberiadaSMEditorDocument* other = r.toBlocks && r.kind == SchemeRow::newElement ? findDocument(r.other, false)
                                                                                               : nullptr;
        if (r.problem.isEmpty() && ((tab && tab->model()->readOnly()) || (other && other->model()->readOnly()))) {
            r.problem = tr("the tab is read-only");
        }
    }
    return rows;
}

bool CyberiadaSMEditorWindow::applySchemes(const QList<SchemeRow>& rows, QString* error)
{
    commitPendingEdit();
    QPointer<EditorDocument> before(active);
    QStringList problems;
    for (const QString& file : SchemeSync::files(rows)) {
        QString problem;
        if (!openFile(file, &problem) || !current) {
            problems << tr("Cannot open %1:\n%2").arg(file, problem);
            continue;
        }
        SchemeSync::apply(current->model(), file, ArchElementItem::metrics(), rows, &problems);
    }
    // the tab it was asked in stays in front
    if (before) setCurrentDocument(before.data());
    if (!problems.isEmpty() && error) *error = problems.join('\n');
    return problems.isEmpty();
}

bool CyberiadaSMEditorWindow::createScheme(ArchScheme scheme, const QString& file, bool link, QString* error,
                                           QString* notice)
{
    commitPendingEdit();
    if (!current || current->isImplicit() || !current->model()->isArchitecture()) {
        *error = tr("the active tab is no architecture");
        return false;
    }
    if (current->filePath().isEmpty()) {
        *error = tr("Save the architecture first: the new file names it.");
        return false;
    }
    CyberiadaSMEditorDocument* origin = current;
    const QString source = ProjectFiles::clean(origin->filePath());
    const Cyberiada::Document* document = origin->model()->rootDocument();
    const ArchScheme own = archSchemeOf(document);
    if (scheme == ArchScheme::Circuit && (own != ArchScheme::Block || !archPairFile().isEmpty())) {
        *error = own != ArchScheme::Block ? tr("a circuit is made of a block diagram")
                                         : tr("a circuit implements the block diagram already");
        return false;
    }
    if (scheme == ArchScheme::Block && (own != ArchScheme::Circuit || !document->meta().get_string(ARCH_META_IMPLEMENTS).empty() ||
                                        origin->model()->readOnly())) {
        *error = own != ArchScheme::Circuit ? tr("a block diagram is made of a circuit")
                 : origin->model()->readOnly() ? tr("the circuit is read-only: it gets implements/")
                                               : tr("the circuit implements a block diagram already");
        return false;
    }
    const QString path = file.isEmpty() ? SchemeSync::defaultFile(source, scheme) : ProjectFiles::clean(file);
    *error = ImplicitArchitecture::fileProblem(path);
    if (!error->isEmpty()) return false;
    CyberiadaSMModel model(nullptr);
    QList<SchemeRow> rows;
    QStringList problems;
    const bool made = scheme == ArchScheme::Circuit
        ? SchemeSync::createCircuit(&model, ArchElementItem::metrics(), document, source, path, error, &problems)
        : SchemeSync::createBlockDiagram(&model, ArchElementItem::metrics(), document, source, path, &rows, error,
                                         &problems);
    if (!made) return false;
    try {
        model.saveAsDocument(path, Cyberiada::formatCyberiada10);
    } catch (const Cyberiada::Exception& e) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(path), QString(e.str().c_str()));
        return false;
    }
    // the file is there: what fails after it is a notice
    if (scheme == ArchScheme::Block) SchemeSync::implementBy(origin->model(), ArchElementItem::metrics(), source, path, rows, &problems);
    QString reason;
    const QString name = QString::fromStdString(model.rootDocument()->get_name());
    if (link && project().isValid() &&
        !linkArchitecture(path, name, source, &reason, ProjectRole::architecture, scheme == ArchScheme::Circuit)) {
        problems << tr("The link is not added to %1: %2").arg(PROJECT_FILE, reason);
    }
    *notice = problems.join('\n');
    if (!openFile(path, error)) return false;
    updateProject();
    return true;
}

void CyberiadaSMEditorWindow::slotSyncSchemes()
{
    QString error;
    const QList<SchemeRow> rows = schemeRows(&error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Sync Schemes"), error);
        return;
    }
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Sync Schemes"), tr("The block diagram and the circuit agree."));
        return;
    }
    SchemesDialog dialog(rows, this);
    if (dialog.exec() != QDialog::Accepted) return;
    if (!applySchemes(dialog.chosen(), &error)) QMessageBox::warning(this, tr("Sync Schemes"), error);
}

void CyberiadaSMEditorWindow::slotCreateScheme(ArchScheme scheme)
{
    commitPendingEdit();
    if (!current) return;
    const QString title = scheme == ArchScheme::Circuit ? tr("Create Circuit") : tr("Create Block Diagram");
    if (current->filePath().isEmpty()) {
        QMessageBox::information(this, title, tr("Save the architecture first: the new file names it."));
        return;
    }
    const QString source = ProjectFiles::clean(current->filePath());
    CreateArchitectureDialog dialog(title, scheme == ArchScheme::Circuit ? tr("Block diagram:") : tr("Circuit:"), source,
                                    SchemeSync::defaultFile(source, scheme), project().folder(), this);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error, notice;
    if (!createScheme(scheme, dialog.file(), dialog.link(), &error, &notice)) QMessageBox::warning(this, title, error);
    else if (!notice.isEmpty()) QMessageBox::warning(this, title, notice);
}

void CyberiadaSMEditorWindow::slotArchCircuit(const QString& element, const QStringList& ports, const QPointF& at)
{
    const QString circuit = archPairFile();
    if (circuit.isEmpty()) {
        current->scene()->archRefused(tr("no circuit implements this block diagram"), at);
        return;
    }
    QString error;
    if (!openFile(circuit, &error)) {
        QMessageBox::warning(this, tr("Open"), error);
        return;
    }
    const ArchLayout* layout = current ? current->scene()->archLayout() : nullptr;
    const ArchNets* nets = current ? current->scene()->archNets() : nullptr;
    if (!layout || !nets || !layout->element(element)) return;
    const BoardPins pins(*layout, *nets, layout->platform());
    QStringList parts, wires;
    for (const QString& port : ports) {
        const QList<BoardPins::Joined> joined = pins.joined(element, port);
        for (const BoardPins::Joined& j : joined) {
            for (const QString& part : j.through) {
                if (!parts.contains(part)) parts << part;
            }
        }
        const int own = joined.isEmpty() ? -1 : joined.first().net;
        for (const ArchWirePlace& wire : layout->wires()) {
            const QString id = QString::fromStdString(wire.connection->get_id());
            if (own >= 0 && nets->connectionNet(id) == own && !wires.contains(id)) wires << id;
        }
    }
    current->scene()->archSelect(parts.isEmpty() ? wires : parts);
}

void CyberiadaSMEditorWindow::updateArchTools(const QString& mode, bool readOnly)
{
    bool arch = mode == MODE_ARCH;
    actionRouteAgain->setEnabled(arch && !readOnly && !bentWires().isEmpty());
    // the first document comes before the tools
    if (!actionArchMore) return;
    if (arch) rebuildArchElementTools();
    // the HSM tools give way to the architecture ones, and back (docs/ARCH.md, Editing)
    for (auto i = toolActMap.constBegin(); i != toolActMap.constEnd(); i++) {
        bool archTool = !modeHasTool(MODE_HSM, i.key());
        i.value()->setVisible(arch ? scene()->hasTool(i.key()) : !archTool);
    }
    for (QAction* a : archElementActions.keys()) a->setEnabled(arch && !readOnly);
    showArchElementTools(arch);
    actionArchMore->setVisible(arch);
    actionArchMore->setEnabled(arch && !readOnly);
}

void CyberiadaSMEditorWindow::showArchElementTools(bool arch)
{
    PlatformDescription platform;
    QSet<QString> used;
    if (arch) {
        const Cyberiada::LocalDocument* document = model()->rootDocument();
        platform = ExecutionContext::platformOf(document, model()->baseFile());
        for (const Cyberiada::Element* e : document->find_elements_by_type(Cyberiada::elementArchElement)) {
            used.insert(QString::fromStdString(static_cast<const Cyberiada::ArchElement*>(e)->get_element_type()));
        }
    }
    for (auto i = archElementActions.constBegin(); i != archElementActions.constEnd(); i++) {
        const ElementDefinition* d = ElementLibrary::instance().definition(i.value());
        bool shown = !platform.readable || used.contains(i.value()) || i.key()->isChecked() || !d ||
            d->kind == KIND_VIRTUAL || d->kind == ELEMENT_KIND_SYSTEM || d->id == platform.board ||
            platform.driver(d->id);
        // a block diagram has no circuit elements (EDIT-ARCH-38)
        i.key()->setVisible(arch && shown && scene()->hasArchElement(i.value()));
    }
    for (QAction* s : archSeparators) s->setVisible(arch);
}

bool CyberiadaSMEditorWindow::archDeleteSelected(QString* error)
{
    if (!current || !model()->isArchitecture()) {
        *error = "not an architecture";
        return false;
    }
    const QString selected = scene()->selectedArchPart();
    if (!selected.isEmpty()) {
        QString board, part;
        ArchEditor editor(model(), ArchElementItem::metrics());
        if (!editor.partOf(selected, &board, &part)) {
            // a gray one
            *error = "the board does not use " + selected;
            return false;
        }
        if (!editor.remove(selected, error)) return false;
        scene()->archSelect(QStringList() << board);
        return true;
    }
    QStringList ids = scene()->selectedIds();
    // the selected comment links, the last one of a comment first: the indices before it stay
    QList<QPair<int, QString>> links;
    for (QGraphicsItem* item : scene()->selectedItems()) {
        if (CyberiadaSMEditorSubjectItem* link = dynamic_cast<CyberiadaSMEditorSubjectItem*>(item)) {
            links.append(qMakePair(link->getIndex(), QString::fromStdString(link->getComment()->get_id())));
        }
    }
    std::sort(links.begin(), links.end(), std::greater<QPair<int, QString>>());
    if (ids.isEmpty() && links.isEmpty()) {
        *error = "nothing is selected";
        return false;
    }
    // the refusals of ArchEditor::remove first: a refusal changes nothing
    for (const QString& id : ids) {
        Cyberiada::Element* e = model()->idToElement(id);
        if (e && e->get_type() == Cyberiada::elementPort) {
            *error = "a port goes with its element and its wires";
            return false;
        }
        if (e && e->get_type() == Cyberiada::elementFormalComment) {
            *error = "the metainformation is not deleted";
            return false;
        }
    }
    ArchEditor editor(model(), ArchElementItem::metrics());
    int before = model()->undoStack()->count();
    model()->beginUndoStep(tr("Delete"));
    bool ok = true;
    for (const QPair<int, QString>& link : links) {
        model()->deleteCommentSubject(model()->elementToIndex(model()->idToElement(link.second)), link.first);
    }
    for (const QString& id : ids) {
        // gone with an element deleted before it
        if (!model()->idToElement(id)) continue;
        if (!editor.remove(id, error)) {
            ok = false;
            break;
        }
    }
    model()->endUndoStep();
    if (!ok && model()->undoStack()->count() > before) model()->undoStack()->undo();
    return ok;
}

void CyberiadaSMEditorWindow::slotArchRename(const QString& id)
{
    // the batch renames by its verb (rename-element, set-title)
    if (qApp->property("batchMode").toBool()) return;
    if (!current || !model()->isArchitecture() || model()->readOnly()) return;
    Cyberiada::Element* element = model()->idToElement(id);
    QString board, part;
    const bool owned = !element && ArchEditor(model(), ArchElementItem::metrics()).partOf(id, &board, &part);
    if (!element && !owned) return;
    // the platform names its components
    const ArchElementPlace* place = owned && scene()->archLayout() ? scene()->archLayout()->element(board) : nullptr;
    if (place && BoardHardware::find(place->hardware, part)) return;
    bool level = element && element->get_type() == Cyberiada::elementLevel;
    QString title = level ? tr("Rename Level") : tr("Rename");
    QString value = level ? QString::fromStdString(element->get_name()) : owned ? part : id;
    for (;;) {
        bool ok = false;
        QString text = QInputDialog::getText(this, title, level ? tr("Name:") : tr("Id:"), QLineEdit::Normal,
                                             value, &ok).trimmed();
        if (!ok || text == value) return;
        ArchEditor editor(model(), ArchElementItem::metrics());
        QString error;
        if (level ? editor.setTitle(id, text, &error) : editor.renameElement(id, text, &error)) {
            scene()->archSelect(QStringList() << (level ? id : owned ? BoardPart::path(board, text) : text));
            return;
        }
        // asked again with the reason (EDIT-ARCH-13)
        QMessageBox::warning(this, title, error);
        value = text;
    }
}

// a gray part of a board was double clicked (EDIT-ARCH-33): a component is added at once, a port and
// a timer are asked about
void CyberiadaSMEditorWindow::slotArchNewPart(const QString& board, const QString& component, const QString& pin)
{
    if (!current || !model()->isArchitecture() || model()->readOnly()) return;
    commitPendingEdit();
    ArchEditor editor(model(), ArchElementItem::metrics());
    if (!pin.isEmpty()) {
        archNewPort(board, pin);
        return;
    }
    BoardPart part;
    QString error;
    if (!component.isEmpty()) {
        part.type = component;
        if (editor.newPart(board, part, &error)) scene()->archSelect(QStringList() << BoardPart::path(board, component));
        else slotArchEditRefused(error);
        return;
    }
    const QStringList types = scene()->archPartTypes();
    if (types.isEmpty()) return;
    part.type = types.first();
    if (types.size() > 1) {
        QMenu menu;
        for (const QString& type : types) menu.addAction(type);
        const QAction* chosen = menu.exec(QCursor::pos());
        if (!chosen) return;
        part.type = types.at(menu.actions().indexOf(const_cast<QAction*>(chosen)));
    }
    part.id = editor.proposedId(part.type);
    for (;;) {
        bool ok = false;
        part.id = QInputDialog::getText(this, tr("New Timer"), tr("Id:"), QLineEdit::Normal, part.id, &ok).trimmed();
        if (!ok) return;
        if (editor.newPart(board, part, &error)) {
            scene()->archSelect(QStringList() << BoardPart::path(board, part.id));
            return;
        }
        // asked again with the reason, as of a rename
        QMessageBox::warning(this, tr("New Timer"), error);
    }
}

void CyberiadaSMEditorWindow::archNewPort(const QString& board, const QString& pin)
{
    const ArchLayout* layout = scene()->archLayout();
    const ArchElementPlace* place = layout->element(board);
    if (!place) return;
    const PlatformDescription platform = layout->platform();
    QList<PortUse> uses;
    for (const PlatformComponent& driver : platform.drivers) {
        // what the pin cannot do at all is not listed
        if (!driver.pin() || !place->definition.port(pin)->capabilities.contains(driver.pin()->capability)) continue;
        uses << PortUse{ driver.name, BoardPart::useTitle(driver.name), driver.description,
                         ArchEditor::pinProblem(model()->rootDocument(), platform, board, driver, pin) };
    }
    if (uses.isEmpty()) {
        slotArchEditRefused(tr("the platform %1 has no port for the pin %2").arg(platform.id, pin));
        return;
    }
    const QStringList users = BoardPins::users(*layout, *scene()->archNets(), platform, board, pin);
    ArchEditor editor(model(), ArchElementItem::metrics());
    auto create = [&](const QString& id, const QString& type, QString* error) {
        BoardPart port;
        port.id = id;
        port.type = type;
        port.values << qMakePair(QString(BoardPart::PIN), pin);
        return editor.newPart(board, port, error);
    };
    NewPortDialog dialog(place->definition.portLabel(pin), editor.proposedPortId(pin), uses,
                         users.isEmpty() ? QString() : tr("The pin is of %1 too: a program may use both.").arg(users.join(", ")),
                         create, this);
    if (dialog.exec() == QDialog::Accepted) scene()->archSelect(QStringList() << BoardPart::path(board, dialog.id()));
}

void CyberiadaSMEditorWindow::slotArchSystem(const QString& type, const QPointF& point, double grid)
{
    if (!current || !model()->isArchitecture() || model()->readOnly()) return;
    QString title = tr("The Architecture of the System");
    QString own = model()->documentPath();
    if (own.isEmpty()) {
        QMessageBox::information(this, title, tr("Save the architecture first: the reference to "
                                                 "another one is relative to its file."));
        return;
    }
    QString file = QFileDialog::getOpenFileName(this, title, QFileInfo(own).absolutePath(),
                                                tr("CyberiadaML graph (*.graphml)") + ";;" + tr("All files (*)"),
                                                nullptr, QFileDialog::DontUseNativeDialog);
    if (file.isEmpty()) return;
    ArchEditor editor(model(), ArchElementItem::metrics());
    QString error, made;
    if (editor.newElement(type, editor.proposedId(type), &point, &error, &made, file, grid)) {
        scene()->archSelect(QStringList() << made);
    } else {
        QMessageBox::warning(this, title, error);
    }
}

QStringList CyberiadaSMEditorWindow::bentWires() const
{
    QStringList wires;
    for (QGraphicsItem* item : scene()->selectedItems()) {
        ArchWireItem* wire = dynamic_cast<ArchWireItem*>(item);
        if (wire && static_cast<const Cyberiada::Connection*>(wire->getElement())->has_polyline()) {
            wires << QString::fromStdString(wire->getElement()->get_id());
        }
    }
    return wires;
}

void CyberiadaSMEditorWindow::slotRouteAgain()
{
    commitPendingEdit();
    if (!current || !model()->isArchitecture() || model()->readOnly()) return;
    const QStringList wires = bentWires();
    if (wires.isEmpty()) return;
    QString error;
    if (!ArchEditor(model(), ArchElementItem::metrics()).routeAgain(wires, &error)) {
        slotArchEditRefused(error);
        return;
    }
    for (const QString& wire : wires) GestureLog::instance().logAction("route " + wire);
    scene()->archSelect(wires);
}

void CyberiadaSMEditorWindow::slotArchEditRefused(const QString& reason)
{
    // the scene shows it at the cursor; the log keeps it for the diagnosis
    GestureLog::instance().logGesture("# refused: " + reason);
}

void CyberiadaSMEditorWindow::addBoardItems(QComboBox* combo)
{
    for (const QString& id : ElementLibrary::instance().ids()) {
        const ElementDefinition* d = ElementLibrary::instance().definition(id);
        if (d && d->readable && d->kind == ELEMENT_KIND_BOARD) combo->addItem(elementIcon(*d), elementTitle(*d), id);
    }
}

bool CyberiadaSMEditorWindow::addPlatformItems(QComboBox* platforms, QComboBox* boards)
{
    PlatformCatalog& catalog = PlatformCatalog::instance();
    ElementLibrary& library = ElementLibrary::instance();
    for (const QString& id : catalog.ids()) {
        const PlatformDescription* p = catalog.platform(id);
        if (!p) continue;
        QString board = tr("no board");
        if (!p->board.isEmpty()) {
            const ElementDefinition* d = library.definition(p->board);
            board = d && d->readable ? elementTitle(*d) : p->board;
        }
        platforms->addItem(id + QString::fromUtf8(PLATFORM_BOARD_SEPARATOR) + board, id);
        platforms->setItemData(platforms->count() - 1, p->description, Qt::ToolTipRole);
    }
    // another platform may be typed, kept as text: an entry has an id
    platforms->setInsertPolicy(QComboBox::NoInsert);
    platforms->lineEdit()->setPlaceholderText(tr("(none)"));
    platforms->setCurrentIndex(-1);
    platforms->clearEditText();
    struct Board {
        QIcon   icon;
        QString title, id;
    };
    QList<Board> all;
    for (int i = 0; i < boards->count(); i++) {
        all << Board{ boards->itemIcon(i), boards->itemText(i), boards->itemData(i).toString() };
    }
    connect(platforms, &QComboBox::currentTextChanged, boards, [platforms, boards, all]() {
        const PlatformDescription* p = PlatformCatalog::instance().platform(NewProjectDialog::platform(platforms));
        const QString chosen = p ? p->board : boards->currentData().toString();
        // a list filled again chooses no platform
        const QSignalBlocker blocker(boards);
        boards->clear();
        for (const Board& board : all) {
            if (!p || board.id.isEmpty() || board.id == p->board) boards->addItem(board.icon, board.title, board.id);
        }
        // (none) when the library has not the board
        boards->setCurrentIndex(qMax(0, boards->findData(chosen)));
    });
    connect(boards, QOverload<int>::of(&QComboBox::currentIndexChanged), platforms, [platforms, boards]() {
        const QString board = boards->currentData().toString();
        if (board.isEmpty() || !NewProjectDialog::platform(platforms).isEmpty()) return;
        int found = -1;
        for (int i = 0; i < platforms->count(); i++) {
            const PlatformDescription* p = PlatformCatalog::instance().platform(platforms->itemData(i).toString());
            if (!p || p->board != board) continue;
            // two platforms of the board: the user chooses
            if (found >= 0) return;
            found = i;
        }
        if (found < 0) return;
        platforms->setCurrentIndex(found);
        // the index may be the one shown before the text was cleared
        platforms->setEditText(platforms->itemText(found));
    });
    return platforms->count() > 0;
}

QString CyberiadaSMEditorWindow::noPlatformsText()
{
    return tr("No platforms are described: switch on or install a plugin that brings them, such as HSM to C.");
}

// the ports of the file in the diagram by their new names; a tab with other edits stays unsaved
static bool renamePortsIn(CyberiadaSMEditorDocument* tab, const QString& outer, const QString& file,
                          const QHash<QString, QString>& names, QString* error)
{
    auto rename = [&](CyberiadaSMModel* model) {
        ArchEditor editor(model, ArchElementItem::metrics());
        return editor.renamePorts(renamedPortHolders(model->rootDocument(), outer, file, names), names, error);
    };
    if (tab) {
        if (!tab->isEditable()) {
            *error = CyberiadaSMEditorWindow::tr("the tab is read-only");
            return false;
        }
        const bool clean = tab->isClean() && tab->diskStatus() == EditorDocument::diskOk;
        return rename(tab->model()) && (!clean || tab->save(error));
    }
    CyberiadaSMModel model(nullptr);
    if (!model.loadDocument(outer)) {
        *error = model.loadError();
        return false;
    }
    if (!rename(&model)) return false;
    try {
        model.saveDocument();
    } catch (const Cyberiada::Exception& e) {
        *error = QString(e.str().c_str());
        return false;
    }
    return true;
}

void CyberiadaSMEditorWindow::renameOuterPorts(const QString& file, const QHash<QString, QString>& names)
{
    struct Outer {
        QString file;
        CyberiadaSMEditorDocument* tab;
    };
    QList<Outer> outers;
    QStringList seen;
    for (EditorDocument* tab : documents) {
        CyberiadaSMEditorDocument* doc = qobject_cast<CyberiadaSMEditorDocument*>(tab);
        if (!doc || !doc->hasFile() || doc->mode() != MODE_ARCH) continue;
        seen << QFileInfo(doc->filePath()).canonicalFilePath();
        if (renamedPortHolders(doc->model()->rootDocument(), doc->filePath(), file, names).isEmpty()) continue;
        outers << Outer{ doc->filePath(), doc };
    }
    const QString root = projectRoot(file);
    const ProjectModel project = root.isEmpty() ? ProjectModel() : ProjectModel::read(root);
    for (const ProjectEntry& entry : project.entries(ProjectRole::architecture)) {
        const QString path = QFileInfo(entry.file).canonicalFilePath();
        if (path.isEmpty() || seen.contains(path)) continue;
        seen << path;
        const QSharedPointer<Cyberiada::LocalDocument> saved = ProjectFiles::readDocument(path);
        if (!saved || renamedPortHolders(saved.data(), path, file, names).isEmpty()) continue;
        outers << Outer{ path, nullptr };
    }
    if (outers.isEmpty()) return;
    QStringList renames, files;
    for (auto i = names.constBegin(); i != names.constEnd(); ++i) renames << i.key() + " -> " + i.value();
    renames.sort();
    for (const Outer& outer : outers) files << QFileInfo(outer.file).fileName();
    const bool batch = qApp->property("batchMode").toBool();
    if (!batch && QMessageBox::question(this, tr("Renamed Ports"),
                                        tr("The ports of %1 have other names now: %2. Rename them in %3 too?")
                                            .arg(QFileInfo(file).fileName(), renames.join(", "), files.join(", ")),
                                        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) {
        return;
    }
    QStringList failed;
    for (const Outer& outer : outers) {
        QString error;
        const QString name = QFileInfo(outer.file).fileName();
        if (!renamePortsIn(outer.tab, outer.file, file, names, &error)) failed << name + ": " + error;
        else if (batch) fprintf(stderr, "ports renamed in %s: %s\n", qPrintable(name), qPrintable(renames.join(", ")));
    }
    if (failed.isEmpty()) return;
    const QString text = tr("The ports are not renamed:") + "\n" + failed.join("\n");
    if (batch) fprintf(stderr, "%s\n", qPrintable(text));
    else QMessageBox::warning(this, tr("Renamed Ports"), text);
}

void CyberiadaSMEditorWindow::slotNewArchitecture()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("New Architecture"));
    QFormLayout* form = new QFormLayout(&dialog);
    QComboBox* platform = new QComboBox(&dialog);
    platform->setObjectName("archPlatform");
    platform->setEditable(true);
    platform->setToolTip(tr("Empty for an architecture of other systems, which runs no program itself"));
    form->addRow(tr("Platform:"), platform);
    QComboBox* board = new QComboBox(&dialog);
    board->setObjectName("archBoard");
    board->addItem(tr("(none)"), QString());
    addBoardItems(board);
    if (!addPlatformItems(platform, board)) {
        QLabel* note = new QLabel(noPlatformsText(), &dialog);
        note->setObjectName("archNoPlatforms");
        note->setWordWrap(true);
        form->addRow(note);
    }
    form->addRow(tr("Board:"), board);
    // the block diagram first: the circuit implements it (EDIT-ARCH-43)
    QComboBox* scheme = new QComboBox(&dialog);
    scheme->setObjectName("archScheme");
    scheme->addItem(tr("Block diagram"), static_cast<int>(ArchScheme::Block));
    scheme->addItem(tr("Circuit"), static_cast<int>(ArchScheme::Circuit));
    form->addRow(tr("Scheme:"), scheme);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error;
    if (!newArchitectureDocument(NewProjectDialog::platform(platform), board->currentData().toString(), &error,
                                 static_cast<ArchScheme>(scheme->currentData().toInt()))) {
        QMessageBox::warning(this, tr("New Architecture"), error);
    }
}
