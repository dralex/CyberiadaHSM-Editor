/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The architecture reading tests (docs/ARCH.md, stage 3)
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

#include <QtTest>
#include <QDir>
#include <QTemporaryDir>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolTip>
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_comment_item.h"
#include "cyberiadasm_editor_subject_item.h"
#include "cyberiadasm_properties_widget.h"
#include "dialogs/new_port_dialog.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "arch_router.h"
#include "element_library.h"
#include "platform_catalog.h"
#include "document_mode.h"
#include "settings_manager.h"
#include "fontmanager.h"

// a point read back from a stored parent-relative rect can carry a sub-pixel frame remainder,
// stable across a save-reopen but below the thousandth the geometry is drawn to; compare to it
static bool nearPoint(const QPointF& a, const QPointF& b, double eps = 1e-3) {
	return qAbs(a.x() - b.x()) < eps && qAbs(a.y() - b.y()) < eps;
}
static bool nearRoute(const QPolygonF& a, const QPolygonF& b, double eps = 1e-3) {
	if (a.size() != b.size()) return false;
	for (int i = 0; i < a.size(); i++) if (!nearPoint(a[i], b[i], eps)) return false;
	return true;
}
// a board grows its height to the rows of its pin labels through live font metrics; the host
// FreeType rasterises glyph heights a touch differently, so the grown block's centre and every
// wire point derived from it drift up to ~1px across machines (a pinned font does not fix this -
// the growth is an accumulated QFontMetricsF::height()). compare those against this tolerance,
// far below the 25px grid a real layout regression moves by.
static const double ARCH_GROWTH_EPS = 2.0;

// arch-links: uno (a board in a level) with D2, GND and USB stored, ok wired to D2 through j1
// and to GND, a data link d1 from uno.USB to robot.USB with its polyline, a comment
class TestArch: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void cleanupTestCase();
	void test_modes();
	void test_layout_elements();
	void test_layout_ports();
	void test_layout_routes();
	void test_near_wires_data();
	void test_near_wires();
	void test_layout_fit();
	void test_text_fit_data();
	void test_text_fit();
	void test_moved_segments();
	void test_routings();
	void test_nets();
	void test_power_nets();
	void test_items();
	void test_highlight();
	void test_compact_pins();
	void test_tooltips();
	void test_properties();
	void test_parameters();
	void test_open_file();
	void test_editor_rules();
	void test_editor();
	void test_editor_drags();
	void test_rewire();
	void test_wire_handles();
	void test_drag_preview();
	void test_junction_double_click();
	void test_junction_icon();
	void test_grid();
	void test_resize();
	void test_resize_zones();
	void test_resize_every_block_data();
	void test_resize_every_block();
	void test_property_edits();
	void test_every_item();
	void test_link_properties();
	void test_link_handles();
	void test_references();
	void test_reference_edits();
	void test_reference_changed();
	void test_timers();
	void test_timer_gestures();
	void test_timer_properties();
	void test_components();
	void test_port_gestures();
	void test_port_properties();
	void test_port_dialog();
	void test_platform_changed();
	void test_views();
	void test_view_links();
	void test_view_outlines();
	void test_view_edits();
	void test_view_selection();

private:
	QGraphicsItem* item(const char* id);
	// the value of the first row of the name under the selected element
	QString row(const QString& name);
	QtProperty* property(const QString& name);
	CyberiadaSMModel* model;
	CyberiadaSMEditorScene* scene;
	CyberiadaSMPropertiesWidget* view;
};

QGraphicsItem* TestArch::item(const char* id)
{
	return scene->getMap().value(id);
}

QtProperty* TestArch::property(const QString& name)
{
	QList<QtProperty*> pending = view->properties();
	while (!pending.isEmpty()) {
		QtProperty* p = pending.takeFirst();
		pending << p->subProperties();
		if (p->propertyName() == name && p->subProperties().isEmpty()) return p;
	}
	return nullptr;
}

QString TestArch::row(const QString& name)
{
	QList<QtProperty*> pending = view->properties();
	while (!pending.isEmpty()) {
		QtProperty* p = pending.takeFirst();
		pending << p->subProperties();
		// a group of the same name is not a row
		if (p->propertyName() == name && !p->subProperties().isEmpty()) continue;
		if (p->propertyName() == name) return p->valueText();
	}
	return QString("(no row %1)").arg(name);
}

void TestArch::initTestCase()
{
	// measure the geometry in the bundled font the editor draws with, so the
	// metrics are the same on every machine (not the system Courier fallback)
	FontManager::instance().loadBundledFont();
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
	model = new CyberiadaSMModel(this);
	scene = new CyberiadaSMEditorScene(model, this);
	view = new CyberiadaSMPropertiesWidget();
	view->setModel(model);
	view->setScene(scene);
	QVERIFY(model->loadDocument("diagrams/arch-links.graphml"));
	scene->loadScene();
	QVERIFY(scene->archLayout());
	QVERIFY(scene->archNets());
}

void TestArch::cleanupTestCase()
{
	SettingsManager::instance().setCompactPins(false);
	delete view;
}

void TestArch::test_modes()
{
	// the architecture edits are taken, the state machine ones refused; no other mode
	QVERIFY(model->isArchitecture());
	QVERIFY(!model->readOnly());
	QVERIFY(!model->readOnlyDocument());
	QVERIFY(model->machineReadOnly());
	QVERIFY(!model->newState(model->rootDocument()->get_architecture(), "Idle"));
	QCOMPARE(scene->toolMode(), QString(MODE_ARCH));
	QVERIFY(scene->hasTool(ToolType::Select));
	QVERIFY(scene->hasTool(ToolType::Pan));
	QVERIFY(scene->hasTool(ToolType::Zoom));
	QVERIFY(!scene->hasTool(ToolType::NewState));
	QVERIFY(!scene->hasTool(ToolType::Transition));
	QVERIFY(!scene->hasTool(ToolType::NewFormalComment));
	// its own tools and the informal comment (EDIT-ARCH-3); none of them in HSM
	QVERIFY(scene->hasTool(ToolType::NewComment));
	QVERIFY(scene->hasTool(ToolType::ArchWire));
	QVERIFY(scene->hasTool(ToolType::ArchJunction));
	QVERIFY(scene->hasTool(ToolType::ArchLevel));
	QVERIFY(scene->hasTool(ToolType::ArchElement));
	QVERIFY(!modeHasTool(MODE_HSM, ToolType::ArchWire));
	QVERIFY(!modeHasTool(MODE_FA, ToolType::ArchElement));
	// the scene moves the items through ArchEditor: no item moves itself
	QVERIFY(!(item("uno")->flags() & QGraphicsItem::ItemIsMovable));
	QVERIFY(item("uno")->flags() & QGraphicsItem::ItemIsSelectable);
}

void TestArch::test_layout_elements()
{
	const ArchLayout* layout = scene->archLayout();
	const ArchElementPlace* uno = layout->element("uno");
	QVERIFY(uno);
	QVERIFY(uno->known);
	QVERIFY(uno->stored);
	QCOMPARE(uno->definition.kind, QString("board"));
	// the level's child: centre-relative to the level, the scene point the sum
	// (the grown board's centre carries the cross-machine font-growth drift)
	QVERIFY(nearPoint(uno->center, QPointF(-90, 0), ARCH_GROWTH_EPS));
	QVERIFY(nearPoint(uno->scene, QPointF(230, 130), ARCH_GROWTH_EPS));
	// the file's width; the height grown to the labels of the bottom pins (A4 / SDA)
	QCOMPARE(uno->size.width(), 420.0);
	QVERIFY(uno->size.height() > 180);
	const ArchElementPlace* robot = layout->element("robot");
	QVERIFY(robot);
	QCOMPARE(robot->title, QString("Robot computer"));
	QVERIFY(!layout->element("nothing"));
}

void TestArch::test_layout_ports()
{
	const ArchLayout* layout = scene->archLayout();
	// a stored port at its point, relative to the element centre, on the border
	const ArchPortPlace* usb = layout->port("uno", "USB");
	QVERIFY(usb);
	QVERIFY(usb->port);
	QVERIFY(nearPoint(usb->pos, QPointF(210, 0)));
	QCOMPARE(usb->side, QString("right"));
	QString element, name;
	QVERIFY(layout->portOf("uno:USB", &element, &name));
	QCOMPARE(element, QString("uno"));
	QCOMPARE(name, QString("USB"));
	QCOMPARE(layout->storedPort("uno:USB"), usb);
	// a virtual pin of the definition, on the side of its header
	const ArchPortPlace* d0 = layout->port("uno", "D0");
	QVERIFY(d0);
	QVERIFY(!d0->port);
	QVERIFY(d0->known);
	QCOMPARE(d0->side, QString("top"));
	QCOMPARE(d0->pos.y(), -layout->element("uno")->size.height() / 2);
	QCOMPARE(d0->definition.number, 0);
	// the alias is drawn after the name, the name stays the key
	const ArchPortPlace* a4 = layout->port("uno", "A4");
	QVERIFY(a4);
	QCOMPARE(a4->label(), QString("A4 / SDA"));
	QCOMPARE(d0->label(), QString("D0"));
	QVERIFY(!layout->port("uno", "A4 / SDA"));
	// every port lies on the border of its element
	for (const ArchElementPlace& place : layout->elements()) {
		QRectF r(QPointF(-place.size.width() / 2, -place.size.height() / 2), place.size);
		for (const ArchPortPlace& port : place.ports) {
			bool onBorder = qFuzzyCompare(port.pos.x(), r.left()) || qFuzzyCompare(port.pos.x(), r.right()) ||
				qFuzzyCompare(port.pos.y(), r.top()) || qFuzzyCompare(port.pos.y(), r.bottom());
			QVERIFY2(onBorder, qPrintable(QString::fromStdString(place.element->get_id()) + "." + port.name));
		}
	}
}

void TestArch::test_layout_routes()
{
	const ArchLayout* layout = scene->archLayout();
	// the stored polyline is relative to the source port
	const ArchWirePlace* d1 = layout->wire("d1");
	QVERIFY(d1);
	QVERIFY(d1->stored);
	QVERIFY(d1->dataLink);
	QPolygonF expected;
	expected << QPointF(440, 130) << QPointF(600, 130) << QPointF(600, 120) << QPointF(760, 120);
	// ends on uno.USB, on the grown board's side: carries the font-growth drift
	QVERIFY(nearRoute(d1->route, expected, ARCH_GROWTH_EPS));
	// a drawn route: one bend, vertical first from a port on the top of the grown block
	const ArchWirePlace* w1 = layout->wire("w1");
	QVERIFY(w1);
	QVERIFY(!w1->stored);
	QVERIFY(!w1->dataLink);
	expected.clear();
	expected << QPointF(135, 309.5) << QPointF(135, 290) << QPointF(180, 290);
	QVERIFY(nearRoute(w1->route, expected, ARCH_GROWTH_EPS));
	// the stored wire to j1 runs along its last segment: a branch dot where they meet
	QCOMPARE(w1->branches.size(), 1);
	QVERIFY(nearPoint(w1->branches.first(), QPointF(135, 290), ARCH_GROWTH_EPS));
	// no drawn route crosses a block
	for (const ArchWirePlace& wire : layout->wires()) {
		if (wire.stored) continue;
		for (const ArchElementPlace& place : layout->elements()) {
			if (place.element->get_type() != Cyberiada::elementArchElement) continue;
			QRectF block(place.scene - QPointF(place.size.width() / 2, place.size.height() / 2), place.size);
			QRectF inside = block.adjusted(1, 1, -1, -1);
			for (int i = 1; i < wire.route.size(); i++) {
				QLineF segment(wire.route[i - 1], wire.route[i]);
				bool crosses = false;
				const int samples = 16;
				for (int s = 0; s <= samples; s++) crosses |= inside.contains(segment.pointAt(double(s) / samples));
				QVERIFY2(!crosses, qPrintable(QString::fromStdString(wire.connection->get_id()) + " " +
											  QString::fromStdString(place.element->get_id())));
			}
		}
	}
	// every route runs from its source to its target
	for (const ArchWirePlace& wire : layout->wires()) {
		QPointF from, to;
		QVERIFY(layout->endPoint(QString::fromStdString(wire.connection->source_element_id()), &from));
		QVERIFY(layout->endPoint(QString::fromStdString(wire.connection->target_element_id()), &to));
		QCOMPARE(wire.route.first(), from);
		QCOMPARE(wire.route.last(), to);
	}
	QCOMPARE(layout->junction("j1"), QPointF(180, 290));
	QCOMPARE(layout->junctionIds(), QStringList() << "j1");
}

// the wires of two nets never run nearer than half a track, nor touch at a bend: they would look
// joined
void TestArch::test_near_wires_data()
{
	QTest::addColumn<QString>("file");
	QTest::newRow("circuit") << "projects/series/circuit-arch.graphml";
	// a part over another, the wires of the two leads between them
	QTest::newRow("leads") << "diagrams/arch-leads.graphml";
}

void TestArch::test_near_wires()
{
	QFETCH(QString, file);
	const double near = 4;
	const double tolerance = 0.01;
	CyberiadaSMModel circuit(nullptr);
	CyberiadaSMEditorScene canvas(&circuit, nullptr);
	QVERIFY(circuit.loadDocument(file));
	canvas.loadScene();
	const QList<ArchWirePlace> wires = canvas.archLayout()->wires();
	QVERIFY(!wires.isEmpty());
	auto rect = [](const QPolygonF& route, int i) { return QRectF(route[i - 1], route[i]).normalized(); };
	for (const ArchWirePlace& wire : wires) {
		const std::string id = wire.connection->get_id();
		for (const ArchWirePlace& other : wires) {
			if (canvas.archNets()->connectionNet(QString::fromStdString(id)) ==
				canvas.archNets()->connectionNet(QString::fromStdString(other.connection->get_id()))) continue;
			for (int b = 1; b < other.route.size(); b++) {
				const QRectF run = rect(other.route, b);
				const QRectF touched = run.adjusted(-tolerance, -tolerance, tolerance, tolerance);
				for (const QPointF& corner : wire.route) QVERIFY2(!touched.contains(corner), id.c_str());
				for (int a = 1; a < wire.route.size(); a++) {
					const QRectF own = rect(wire.route, a);
					const bool row = own.height() < tolerance;
					if (row != (run.height() < tolerance)) continue;
					const double apart = row ? qAbs(own.top() - run.top()) : qAbs(own.left() - run.left());
					const double along = row ? qMin(own.right(), run.right()) - qMax(own.left(), run.left())
											 : qMin(own.bottom(), run.bottom()) - qMax(own.top(), run.top());
					QVERIFY2(apart > near - tolerance || along < tolerance, id.c_str());
				}
			}
		}
	}
}

void TestArch::test_layout_fit()
{
	const ArchLayout* layout = scene->archLayout();
	ArchMetrics metrics = ArchElementItem::metrics();
	// a stored block is drawn at its stored size; the texts fit into it, so a font change
	// moves nothing (EDIT-ARCH-31). The fit computation that a bake or an edit runs is checked
	// on a fitToText layout, so it holds against the host fonts on any toolchain.
	for (const ArchElementPlace& place : layout->elements()) {
		QCOMPARE(place.size, place.fileSize);
	}
	const ArchLayout fit(model->rootDocument(), metrics, true);
	for (const ArchElementPlace& place : fit.elements()) {
		if (place.element->get_type() != Cyberiada::elementArchElement || place.symbolOnly()) continue;
		QVERIFY(place.size.width() >= metrics.titleWidth(QString::fromStdString(place.element->get_id())));
	}
	// ok: its symbol kept readable under the title band when fitted
	const ArchElementPlace* ok = fit.element("ok");
	QVERIFY(ok);
	QVERIFY(ok->size.height() >= metrics.titleBand + metrics.symbolArea);
	// the note's stored height holds its text when fitted; its top is the file's
	const ArchCommentPlace* note = layout->comment("cNote");
	const ArchCommentPlace* fitNote = fit.comment("cNote");
	QVERIFY(note && fitNote);
	QCOMPARE(note->size.width(), note->fileSize.width());
	QVERIFY(fitNote->size.height() >= CyberiadaSMEditorCommentItem::textHeight(fitNote->comment, fitNote->size.width()));
	QCOMPARE(note->rect().top(), note->center.y() - note->fileSize.height() / 2);
	// a narrow block does not become a much wider one for the names of its ports
	CyberiadaSMModel divider(nullptr), leds(nullptr);
	QVERIFY(divider.loadDocument("diagrams/arch-min.graphml"));
	const ArchLayout min(divider.rootDocument(), metrics, true);
	const ArchElementPlace* narrow = min.element("R2");
	QVERIFY(narrow && !narrow->names);
	// a stored size is serialized to whole thousandths, so the fit is matched within that
	QVERIFY(qAbs(narrow->size.width() - metrics.symbolArea) < 0.01);
	QCOMPARE(narrow->size.height(), 80.0);
	// the LEDs: the names beside the symbol on the line of the ports, the color over them
	QVERIFY(leds.loadDocument("diagrams/arch-semaphore.graphml"));
	const ArchLayout semaphore(leds.rootDocument(), metrics, true);
	const ArchElementPlace* led = semaphore.element("led_green");
	QVERIFY(led && led->names);
	QVERIFY(qAbs(led->size.width() - (2 * metrics.portWidth("cathode") + metrics.symbolArea)) < 0.01);
	QCOMPARE(led->size.height(), 80.0);
	QCOMPARE(ArchElementItem::symbolRect(*led).center(), QPointF(0, semaphore.port("led_green", "anode")->pos.y()));
	// the level holds its board and its title
	const ArchElementPlace* level = layout->element("lScenario");
	const ArchElementPlace* uno = layout->element("uno");
	const ArchElementPlace* fitLevel = fit.element("lScenario");
	const ArchElementPlace* fitUno = fit.element("uno");
	QVERIFY(level && uno && fitLevel && fitUno);
	QRectF band(level->scene - QPointF(level->size.width() / 2, level->size.height() / 2), level->size);
	QRectF board(uno->scene - QPointF(uno->size.width() / 2, uno->size.height() / 2), uno->size);
	QVERIFY(band.contains(board));
	QRectF fitBand(fitLevel->scene - QPointF(fitLevel->size.width() / 2, fitLevel->size.height() / 2), fitLevel->size);
	QRectF fitBoard(fitUno->scene - QPointF(fitUno->size.width() / 2, fitUno->size.height() / 2), fitUno->size);
	QVERIFY(fitBoard.top() - fitBand.top() >= metrics.levelTitle(*fitLevel).height());
}

void TestArch::test_text_fit_data()
{
	test_resize_every_block_data();
}

// EDIT-ARCH-4: at every width of every block: the size it is drawn with, once stored, stays; its
// symbol crosses neither the names of the lone side ports nor the parameter lines
void TestArch::test_text_fit()
{
	QFETCH(QString, file);
	CyberiadaSMModel edited(nullptr);
	QVERIFY(edited.loadDocument(file));
	const ArchMetrics metrics = ArchElementItem::metrics();
	const ArchLayout layout(edited.rootDocument(), metrics);
	// the symbols leave an eighth of their squares blank, the lines their spacing
	const double blank = 8, spacing = 2;
	for (const ArchElementPlace& drawn : layout.elements()) {
		if (drawn.element->get_type() != Cyberiada::elementArchElement || drawn.symbolOnly()) continue;
		const QString id = QString::fromStdString(drawn.element->get_id());
		const bool board = drawn.known && drawn.definition.kind == "board";
		for (int width = 10; width <= 400; width += 13) {
			for (double height : { 40., 80., 110. }) {
				const QSizeF size = layout.fit(id, QSizeF(width, height));
				QCOMPARE(layout.fit(id, size), size);
				QVERIFY(size.width() >= width && size.height() >= height);
			}
		}
		if (board) continue;
		const QRectF symbol = ArchElementItem::symbolRect(drawn);
		QVERIFY2(symbol.width() >= 0, qPrintable(id));
		const double in = symbol.width() / blank + spacing;
		for (const ArchPortPlace& port : drawn.ports) {
			if (port.side != "left" && port.side != "right") continue;
			const QRectF name = ArchPortItem::portRect(port.pos, port.side, port.name, ArchPortItem::style(drawn, port));
			QVERIFY2(!name.intersects(symbol.adjusted(0, in, 0, -in)), qPrintable(id + "." + port.name));
		}
	}
}

// EDIT-ARCH-22: the wires are routed for a changed drawing only, whoever lays it out
void TestArch::test_routings()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-voltmeter.graphml"));
	canvas.loadScene();
	ArchEditor editor(&edited, ArchElementItem::metrics());
	auto routes = [&canvas]() {
		QList<QPolygonF> result;
		for (const ArchWirePlace& wire : canvas.archLayout()->wires()) result.append(wire.route);
		return result;
	};
	const QList<QPolygonF> opened = routes();
	QVERIFY(!opened.isEmpty());
	QString error;
	// a move: the editor's layout finds the routes of the canvas, the new canvas routes once
	int count = ArchRouter::routings();
	QVERIFY2(editor.move("socket15", QPointF(45, 473), nullptr, &error), qPrintable(error));
	QCOMPARE(ArchRouter::routings() - count, 1);
	const QList<QPolygonF> moved = routes();
	QVERIFY(moved != opened);
	// the texts that keep the sizes
	count = ArchRouter::routings();
	QVERIFY2(editor.renameElement("socket15", "socket16", &error), qPrintable(error));
	QVERIFY2(editor.setParameter("R1", "tolerance", "1%", &error), qPrintable(error));
	QCOMPARE(routes(), moved);
	// the undo and the redo of the last edits
	while (edited.undoStack()->canUndo()) edited.undoStack()->undo();
	QCOMPARE(routes(), opened);
	while (edited.undoStack()->canRedo()) edited.undoStack()->redo();
	QCOMPARE(routes(), moved);
	QCOMPARE(ArchRouter::routings(), count);
}

void TestArch::test_nets()
{
	const ArchNets* nets = scene->archNets();
	// the connections and the junction join; named by the first member in the document
	int d2 = nets->portNet("uno", "D2");
	QVERIFY(d2 >= 0);
	QCOMPARE(nets->portNet("ok", "1"), d2);
	QCOMPARE(nets->junctionNet("j1"), d2);
	QCOMPARE(nets->connectionNet("w1"), d2);
	QCOMPARE(nets->connectionNet("w2"), d2);
	QCOMPARE(nets->members(d2).first(), QString("uno.D2"));
	QVERIFY(nets->members(d2).contains("ok.1"));
	QVERIFY(nets->wired("uno", "D2"));
	QVERIFY(nets->wired("ok", "1"));
	// the data link joins its ports
	QCOMPARE(nets->portNet("robot", "USB"), nets->portNet("uno", "USB"));
	QCOMPARE(nets->connectionNet("d1"), nets->portNet("uno", "USB"));
	// a port of no connection is a net of its own
	int d0 = nets->portNet("uno", "D0");
	QVERIFY(d0 >= 0);
	QVERIFY(d0 != d2);
	QCOMPARE(nets->members(d0), QStringList() << "uno.D0");
	QVERIFY(!nets->wired("uno", "D0"));
	QCOMPARE(nets->portNet("uno", "NOPE"), -1);
}

void TestArch::test_power_nets()
{
	const ArchNets* nets = scene->archNets();
	// the board's ground pins are one net, its power pins one per voltage
	QCOMPARE(nets->portNet("uno", "GND"), nets->portNet("ok", "2"));
	QCOMPARE(nets->portNet("uno", "IOREF"), nets->portNet("uno", "5V"));
	QVERIFY(nets->portNet("uno", "3V3") != nets->portNet("uno", "5V"));
	QVERIFY(nets->portNet("uno", "5V") != nets->portNet("uno", "GND"));
}

void TestArch::test_items()
{
	// the items nest as the document: the level, its element, the stored ports
	QGraphicsItem* level = item("lScenario");
	QGraphicsItem* uno = item("uno");
	QGraphicsItem* usb = item("uno:USB");
	QVERIFY(level && uno && usb);
	QCOMPARE(level->type(), int(CyberiadaSMEditorAbstractItem::ArchLevelType));
	QCOMPARE(uno->type(), int(CyberiadaSMEditorAbstractItem::ArchElementType));
	QCOMPARE(usb->type(), int(CyberiadaSMEditorAbstractItem::ArchPortType));
	QCOMPARE(item("j1")->type(), int(CyberiadaSMEditorAbstractItem::ArchJunctionType));
	QCOMPARE(item("d1")->type(), int(CyberiadaSMEditorAbstractItem::ArchWireType));
	QCOMPARE(uno->parentItem(), level);
	QCOMPARE(usb->parentItem(), uno);
	// the grown board's position carries the cross-machine font-growth drift
	QVERIFY(nearPoint(uno->pos(), QPointF(-90, 0), ARCH_GROWTH_EPS));
	QVERIFY(nearPoint(usb->scenePos(), QPointF(440, 130), ARCH_GROWTH_EPS));
	// the wires over the elements, the junctions over the wires
	QVERIFY(item("d1")->zValue() > uno->zValue());
	QVERIFY(item("j1")->zValue() > item("w1")->zValue());
}

void TestArch::test_highlight()
{
	// a selected port, wire or junction highlights its net; an element does not
	scene->clearSelection();
	QCOMPARE(scene->archHighlightNet(), -1);
	item("j1")->setSelected(true);
	QCOMPARE(scene->archHighlightNet(), scene->archNets()->portNet("uno", "D2"));
	scene->clearSelection();
	item("d1")->setSelected(true);
	QCOMPARE(scene->archHighlightNet(), scene->archNets()->portNet("robot", "USB"));
	scene->clearSelection();
	item("uno")->setSelected(true);
	QCOMPARE(scene->archHighlightNet(), -1);
	scene->clearSelection();
}

void TestArch::test_compact_pins()
{
	// View > Compact pins hides the unwired pins of a board, never a device's
	ArchElementItem* uno = dynamic_cast<ArchElementItem*>(item("uno"));
	ArchElementItem* ok = dynamic_cast<ArchElementItem*>(item("ok"));
	QVERIFY(uno && ok);
	const ArchLayout* layout = scene->archLayout();
	const ArchPortPlace* d0 = layout->port("uno", "D0");
	const ArchPortPlace* d2 = layout->port("uno", "D2");
	ArchPortPlace unwired = *layout->port("ok", "1");
	unwired.name = "2";
	SettingsManager::instance().setCompactPins(false);
	QVERIFY(uno->portDrawn(*d0));
	SettingsManager::instance().setCompactPins(true);
	QVERIFY(!uno->portDrawn(*d0));
	QVERIFY(uno->portDrawn(*d2));
	QVERIFY(ok->portDrawn(unwired));
	SettingsManager::instance().setCompactPins(false);
	QVERIFY(uno->portDrawn(*d0));
}

void TestArch::test_tooltips()
{
	// a board pin: its number, capabilities and net
	QString tip = item("uno:D2")->toolTip();
	QVERIFY2(tip.startsWith("uno.D2\n"), qPrintable(tip));
	QVERIFY2(tip.contains("2: digital"), qPrintable(tip));
	QVERIFY2(tip.contains("net: uno.D2, "), qPrintable(tip));
}

void TestArch::test_properties()
{
	view->slotElementSelected(model->elementToIndex(model->idToElement("uno")));
	QCOMPARE(row("Element Type"), QString("arduino-uno-r3"));
	QVERIFY(row("Definition").endsWith("arduino-uno-r3.json"));
	QCOMPARE(row("Run"), QString("main.graphml"));
	// the ports by their labels
	QCOMPARE(row("A4 / SDA"), QString("pin"));
	// a record the definition has no parameter for is listed as stored
	view->slotElementSelected(model->elementToIndex(model->idToElement("robot")));
	QCOMPARE(row("colour"), QString("red"));
	QCOMPARE(row("Architecture"), QString("robot.graphml"));
	view->slotElementSelected(model->elementToIndex(model->idToElement("uno:USB")));
	QCOMPARE(row("Element"), QString("uno"));
	QCOMPARE(row("Kind"), QString("usb"));
	QCOMPARE(row("Net"), QString("uno.USB, robot.USB"));
	view->slotElementSelected(model->elementToIndex(model->idToElement("d1")));
	QCOMPARE(row("Source"), QString("uno.USB"));
	QCOMPARE(row("Target"), QString("robot.USB"));
	QCOMPARE(row("Label"), QString("CSV"));
	QCOMPARE(row("Kind"), QString("data link"));
	view->slotElementSelected(model->elementToIndex(model->idToElement("w3")));
	QCOMPARE(row("Kind"), QString("wire"));
	view->slotElementSelected(model->elementToIndex(model->idToElement("lScenario")));
	QCOMPARE(row("Kind"), QString("scenario"));
	QCOMPARE(row("Time"), QString("10 ms"));
}

void TestArch::test_parameters()
{
	// arch-min: R1 stores R, its tolerance is the default; in15 is a virtual pin
	CyberiadaSMModel other(this);
	CyberiadaSMEditorScene otherScene(&other);
	QVERIFY(other.loadDocument("diagrams/arch-min.graphml"));
	otherScene.loadScene();
	view->setModel(&other);
	view->setScene(&otherScene);
	view->slotElementSelected(other.elementToIndex(other.idToElement("R1")));
	QCOMPARE(row("R"), QString("22 kOhm"));
	// a default: the row marked, its value shown to be edited
	QCOMPARE(row("tolerance (default)"), QString("5 %"));
	view->slotElementSelected(other.elementToIndex(other.idToElement("socket15")));
	QCOMPARE(row("U_max"), QString("16 V"));
	view->setModel(model);
	view->setScene(scene);
}

void TestArch::test_open_file()
{
	// the run chip and the architecture/ of an element, resolved against the document
	ArchElementItem* uno = dynamic_cast<ArchElementItem*>(item("uno"));
	ArchElementItem* robot = dynamic_cast<ArchElementItem*>(item("robot"));
	QVERIFY(uno && robot);
	QRectF run = uno->runRect();
	QVERIFY(!run.isNull());
	QCOMPARE(uno->fileAt(run.center()), QString("main.graphml"));
	QCOMPARE(uno->fileAt(QPointF(run.left() - 1, run.center().y())), QString());
	QCOMPARE(robot->fileAt(QPointF()), QString("robot.graphml"));
	// the link icons: the program in the chip, the architecture at the right end of the title
	// band, which otherwise renames (EDIT-ARCH-18)
	QCOMPARE(uno->links().size(), 1);
	QCOMPARE(uno->links().first().kind, ArchLink::Program);
	QCOMPARE(uno->links().first().area, run);
	QVERIFY(run.contains(uno->links().first().icon));
	QCOMPARE(robot->links().size(), 1);
	ArchLink link = robot->links().first();
	QCOMPARE(link.kind, ArchLink::Architecture);
	ArchLink found;
	QVERIFY(robot->linkAt(link.icon.center(), &found));
	QCOMPARE(found.file, QString("robot.graphml"));
	QCOMPARE(robot->fileAt(link.icon.center()), QString("robot.graphml"));
	QPointF band(link.icon.left() - link.icon.width(), link.icon.center().y());
	QVERIFY(!robot->linkAt(band, &found));
	QCOMPARE(robot->fileAt(band), QString());
	QCOMPARE(scene->archLinkAt(robot->mapToScene(link.icon.center())), QString("robot.graphml"));
	QCOMPARE(scene->archLinkAt(robot->mapToScene(QPointF())), QString());
	ArchElementItem* ok = dynamic_cast<ArchElementItem*>(item("ok"));
	QVERIFY(ok && ok->links().isEmpty());
	QSignalSpy opened(scene, &CyberiadaSMEditorScene::openFileRequested);
	scene->requestOpenFile("robot.graphml");
	QCOMPARE(opened.count(), 1);
	QCOMPARE(opened.first().first().toString(), QFileInfo("diagrams/robot.graphml").absoluteFilePath());
}

void TestArch::test_editor_rules()
{
	double value = 0;
	QString text;
	QVERIFY(ArchEditor::quantity("22 kOhm", "Ohm", &value, &text));
	QCOMPARE(value, 22000.0);
	QCOMPARE(text, QString("22 kOhm"));
	QVERIFY(ArchEditor::quantity("4.7kOhm", "Ohm", &value, &text));
	QCOMPARE(text, QString("4.7 kOhm"));
	QVERIFY(ArchEditor::quantity("10", "Ohm", &value, &text));
	QCOMPARE(text, QString("10 Ohm"));
	// a prefix alone is no unit; metres are not milli-
	QVERIFY(!ArchEditor::quantity("22 k", "Ohm", &value, &text));
	QVERIFY(!ArchEditor::quantity("22 V", "Ohm", &value, &text));
	QVERIFY(ArchEditor::quantity("5 m", "m", &value, &text));
	QCOMPARE(value, 5.0);
	QVERIFY(ArchEditor::quantity("5 mm", "m", &value, &text));
	QCOMPARE(value, 0.005);
	QVERIFY(ArchEditor::quantity("1ms", "s", &value, &text));
	QCOMPARE(text, QString("1 ms"));
	QVERIFY(ArchEditor::quantity("10", "", &value, &text));
	QVERIFY(!ArchEditor::quantity("10k", "", &value, &text));
	// ARCH-10
	QVERIFY(ArchEditor::wirable("pin", "power"));
	QVERIFY(ArchEditor::wirable("pin", "junction"));
	QVERIFY(ArchEditor::wirable("ground", "ground"));
	QVERIFY(!ArchEditor::wirable("power", "ground"));
	QVERIFY(!ArchEditor::wirable("usb", "pin"));
	QVERIFY(!ArchEditor::wirable("usb", "junction"));
	QVERIFY(ArchEditor::wirable("usb", "usb"));
	QVERIFY(ArchEditor::wirable("power", "power", "5 V", "5V"));
	QVERIFY(!ArchEditor::wirable("power", "power", "5 V", "3.3 V"));
	QVERIFY(ArchEditor::wirable("", "usb"));
	QVERIFY(ArchEditor::wirable("any", "usb"));
	QVERIFY(ArchEditor::wirable("ground", "any"));
	QVERIFY(ArchEditor::formalName("key1"));
	QVERIFY(!ArchEditor::formalName("1key"));
	QVERIFY(!ArchEditor::formalName("a-b"));
	ArchWireEnd end;
	QVERIFY(ArchWireEnd::parse("uno.D7", &end));
	QCOMPARE(end.element, QString("uno"));
	QCOMPARE(end.port, QString("D7"));
	QVERIFY(ArchWireEnd::parse("j1", &end));
	QCOMPARE(end.junction, QString("j1"));
	QVERIFY(ArchWireEnd::parse("10.5,-20", &end));
	QVERIFY(end.atPoint);
	QCOMPARE(end.point, QPointF(10.5, -20));
	QVERIFY(!ArchWireEnd::parse("uno.", &end));
}

void TestArch::test_editor()
{
	CyberiadaSMModel edited(nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-min.graphml"));
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QCOMPARE(editor.proposedId("button"), QString("button1"));
	QCOMPARE(editor.proposedId("lcd1602-i2c"), QString("lcd1602_i2c1"));
	QString error;
	// a refusal changes nothing and gives its reason
	QVERIFY(!editor.renameElement("R1", "R2", &error));
	QCOMPARE(error, QString("the id 'R2' is taken"));
	QCOMPARE(edited.undoStack()->count(), 0);
	// a rename carries its ports and wires: one undo step
	QVERIFY(editor.renameElement("R1", "Rtop", &error));
	QCOMPARE(edited.undoStack()->count(), 1);
	QVERIFY(edited.idToElement("Rtop:1"));
	QVERIFY(!edited.idToElement("R1:1"));
	const Cyberiada::Connection* w1 = static_cast<const Cyberiada::Connection*>(edited.idToElement("w1"));
	QCOMPARE(QString::fromStdString(w1->target_element_id()), QString("Rtop:1"));
	// a junction of four wires goes with them; their unplaced ports too
	QVERIFY(editor.remove("j1", &error));
	QVERIFY(!edited.idToElement("w2") && !edited.idToElement("w5"));
	QVERIFY(!edited.idToElement("Rtop:2") && !edited.idToElement("in15:1"));
	QVERIFY(edited.idToElement("uno:A1"));
	QString made;
	QVERIFY(editor.newElement("led", "", nullptr, &error, &made));
	QCOMPARE(made, QString("led1"));
	QVERIFY(editor.setParameter("led1", "color", "red", &error));
	QVERIFY(!editor.setParameter("led1", "color", "purple", &error));
	QVERIFY(error.startsWith("'purple' is not one of"));
	QVERIFY(!editor.setRun("led1", "x.graphml", &error));
	QCOMPARE(edited.undoStack()->count(), 4);
	while (edited.undoStack()->canUndo()) edited.undoStack()->undo();
	QVERIFY(edited.idToElement("R1:1") && edited.idToElement("j1") && !edited.idToElement("led1"));
}

void TestArch::test_editor_drags()
{
	CyberiadaSMModel edited(nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-levels.graphml"));
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	// dropped into a band: the child of the level; out of the bands: the root's at the point
	QVERIFY(editor.drop("pc", QPointF(450, 330), &error));
	QCOMPARE(QString::fromStdString(edited.idToElement("pc")->get_parent()->get_id()), QString("lReaction"));
	QVERIFY(editor.drop("ok", QPointF(55, 600), &error));
	const Cyberiada::ArchElement* ok = static_cast<const Cyberiada::ArchElement*>(edited.idToElement("ok"));
	QCOMPARE(ok->get_parent()->get_type(), Cyberiada::elementArchitecture);
	QCOMPARE(QPointF(ok->get_geometry_rect().x, ok->get_geometry_rect().y), QPointF(55, 600));
	QCOMPARE(edited.undoStack()->count(), 2);
	// a level: its kind a formal name, its time a quantity of seconds
	QVERIFY(editor.setParameter("lScenario", "level", "planning", &error));
	QVERIFY(editor.setParameter("lScenario", "time", "2s", &error));
	const Cyberiada::Level* level = static_cast<const Cyberiada::Level*>(edited.idToElement("lScenario"));
	QCOMPARE(QString::fromStdString(level->get_level_kind()), QString("planning"));
	QCOMPARE(QString::fromStdString(level->get_time()), QString("2 s"));
	QVERIFY(!editor.setParameter("lScenario", "time", "fast", &error));
	QCOMPARE(error, QString("'fast' is not a time (10 ms)"));
	QVERIFY(!editor.setParameter("lScenario", "level", "two words", &error));
	QVERIFY(!editor.setParameter("lScenario", "colour", "red", &error));
	QCOMPARE(edited.undoStack()->count(), 4);
	// a comment in a band is its child
	QString made;
	QVERIFY(editor.newComment(QPointF(560, 0), "note", &error, &made));
	QCOMPARE(QString::fromStdString(edited.idToElement(made)->get_parent()->get_id()), QString("lScenario"));

	// a segment moves across itself, its neighbours stretching
	CyberiadaSMModel wired(nullptr);
	QVERIFY(wired.loadDocument("diagrams/arch-min.graphml"));
	ArchEditor wiring(&wired, ArchElementItem::metrics());
	QVERIFY(!wiring.moveSegment("w3", 7, QPointF(10, 0), &error));
	QCOMPARE(error, QString("the wire 'w3' has no such segment"));
	// along itself: nothing to do
	QVERIFY(wiring.moveSegment("w3", 0, QPointF(10, 0), &error));
	QCOMPARE(wired.undoStack()->count(), 0);
	QVERIFY(wiring.moveSegment("w3", 1, QPointF(10, 7), &error));
	ArchLayout after(wired.rootDocument(), ArchElementItem::metrics());
	QVERIFY(after.wire("w3")->stored);
	QCOMPARE(after.wire("w3")->route, QPolygonF() << QPointF(245, 80) << QPointF(225, 80)
	                                              << QPointF(225, 172.5) << QPointF(227, 172.5));
	QCOMPARE(wired.undoStack()->count(), 1);

	// an end segment: the ports stay, pinned; the bends dropped again in one step (EDIT-ARCH-29)
	CyberiadaSMModel lights(nullptr);
	QVERIFY(lights.loadDocument("diagrams/arch-semaphore.graphml"));
	ArchEditor lighting(&lights, ArchElementItem::metrics());
	const QString through = "R3:2-board:D4";
	QVERIFY(lighting.moveSegment(through, 0, QPointF(0, 37.5), &error));
	ArchLayout jog(lights.rootDocument(), ArchElementItem::metrics());
	const QPolygonF route = jog.wire(through)->route;
	QCOMPARE(route.size(), 5);
	// the start sits on the top of the grown board: carries the font-growth drift
	QVERIFY(nearPoint(route[0], QPointF(270, -147.5), ARCH_GROWTH_EPS));
	QVERIFY(nearPoint(route[1], QPointF(282, -147.5), ARCH_GROWTH_EPS));
	QVERIFY(nearPoint(route[2], QPointF(282, -110), ARCH_GROWTH_EPS));
	QVERIFY(lighting.moveSegment(through, 2, QPointF(0, -37.5), &error));
	ArchLayout back(lights.rootDocument(), ArchElementItem::metrics());
	QCOMPARE(back.wire(through)->route.size(), 3);
	QVERIFY(!lighting.routeAgain(QStringList() << through << "board:D2-R1:2", &error));
	QCOMPARE(error, QString("the wire 'board:D2-R1:2' has no stored bends"));
	QVERIFY(lighting.routeAgain(QStringList() << through << "R2:2-board:D3", &error));
	ArchLayout routed(lights.rootDocument(), ArchElementItem::metrics());
	QVERIFY(!routed.wire(through)->stored && !routed.wire("R2:2-board:D3")->stored);
	QCOMPARE(lights.undoStack()->count(), 3);
}

// EDIT-ARCH-9, EDIT-ARCH-28: the geometry of the dragged segments and of the covered bends
void TestArch::test_moved_segments()
{
	const QPointF right(1, 0), left(-1, 0), top(0, -1), none;
	auto line = [](const QList<QPointF>& points) { return QPolygonF(points.toVector()); };
	// out of a right port back through its block, then down into a top one
	const QPolygonF back = line({ { 270, -147.5 }, { -82, -147.5 }, { -82, -50 } });
	const QPolygonF jog = line({ { 270, -147.5 }, { 282, -147.5 }, { 282, -110 }, { -82, -110 }, { -82, -50 } });
	QCOMPARE(ArchRouter::moved(back, 0, QPointF(0, 37.5), right, top), jog);
	// into line again: the bends are dropped
	QCOMPARE(ArchRouter::moved(jog, 2, QPointF(0, -37.5), right, top), back);
	// a straight wire: a stub at both ends, shorter between near ports
	QCOMPARE(ArchRouter::moved(line({ { 0, 0 }, { 90, 0 } }), 0, QPointF(0, 20), right, left),
	         line({ { 0, 0 }, { 12, 0 }, { 12, 20 }, { 78, 20 }, { 78, 0 }, { 90, 0 } }));
	QCOMPARE(ArchRouter::moved(line({ { 0, 0 }, { 18, 0 } }), 0, QPointF(0, 20), right, left),
	         line({ { 0, 0 }, { 6, 0 }, { 6, 20 }, { 12, 20 }, { 12, 0 }, { 18, 0 } }));
	// a junction, and a port the segment runs along the side of, turn at their points
	QCOMPARE(ArchRouter::moved(line({ { 0, 0 }, { 50, 0 }, { 50, 40 } }), 0, QPointF(0, 10), none, top),
	         line({ { 0, 0 }, { 0, 10 }, { 50, 10 }, { 50, 40 } }));
	QCOMPARE(ArchRouter::moved(line({ { 0, 0 }, { 0, -60 }, { 30, -60 } }), 0, QPointF(-15, 0), left, left),
	         line({ { 0, 0 }, { -15, 0 }, { -15, -60 }, { 30, -60 } }));

	// a bend in the block of its end goes out with its segment; clear of it, or past it, it stays
	const QRectF block(0, 0, 100, 60), other(200, 60, 100, 60);
	QCOMPARE(ArchRouter::uncovered(line({ { 100, 30 }, { 80, 30 }, { 80, 90 }, { 200, 90 } }), block, right, other, left),
	         line({ { 100, 30 }, { 112, 30 }, { 112, 90 }, { 200, 90 } }));
	QCOMPARE(ArchRouter::uncovered(line({ { 200, 90 }, { 100, 90 }, { 100, 30 } }), other, left, block, none),
	         line({ { 200, 90 }, { 100, 90 }, { 100, 30 } }));
	for (double x : { 103.0, -20.0 }) {
		const QPolygonF kept = line({ { 100, 30 }, { x, 30 }, { x, 90 }, { 200, 90 } });
		QCOMPARE(ArchRouter::uncovered(kept, block, right, other, left), kept);
	}
	// at the last end, the segment ending on the other port: a stub out of that one
	QCOMPARE(ArchRouter::uncovered(line({ { 150, -40 }, { 80, -40 }, { 80, 30 }, { 100, 30 } }), QRectF(150, -60, 40, 40),
	                               left, block, right),
	         line({ { 150, -40 }, { 112, -40 }, { 112, 30 }, { 100, 30 } }));

	QVERIFY(ArchRouter::through(back, QRectF(0, -170, 100, 60)));
	QVERIFY(!ArchRouter::through(back, QRectF(0, -147.5, 100, 60)));
}

// EDIT-ARCH-24: the end of a wire moved, one undo step; a port a comment links to is kept
void TestArch::test_rewire()
{
	CyberiadaSMModel edited(nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-min.graphml"));
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	auto wire = [&edited](const char* id) {
		return static_cast<const Cyberiada::Connection*>(edited.idToElement(id));
	};
	auto end = [](const QString& text) {
		ArchWireEnd e;
		ArchWireEnd::parse(text, &e);
		return e;
	};
	// the stored bends were those of the old route
	QVERIFY(editor.moveSegment("w3", 1, QPointF(10, 0), &error));
	QVERIFY(wire("w3")->has_polyline());
	QVERIFY2(editor.rewire("w3", false, end("R1.1"), &error), qPrintable(error));
	QCOMPARE(QString::fromStdString(wire("w3")->target_element_id()), QString("R1:1"));
	QVERIFY(!wire("w3")->has_geometry());
	// the port it left had its point pinned by the bends; one of no point goes with its last wire
	QVERIFY(edited.idToElement("R2:1"));
	QVERIFY(!editor.rewire("w1", true, end("j1"), &error));
	QCOMPARE(error, QString("'j1' and 'R1:1' are wired already"));
	QVERIFY(editor.rewire("w1", false, end("in15.1"), &error));
	QVERIFY(editor.rewire("w1", true, end("uno.D2"), &error));
	QVERIFY(!edited.idToElement("socket15:plus"));
	QCOMPARE(edited.undoStack()->count(), 4);
	// its own end: nothing to do
	QVERIFY(editor.rewire("w1", true, end("uno.D2"), &error));
	QCOMPARE(edited.undoStack()->count(), 4);
	while (edited.undoStack()->canUndo()) edited.undoStack()->undo();
	QCOMPARE(QString::fromStdString(wire("w1")->source_element_id()), QString("socket15:plus"));
	QCOMPARE(QString::fromStdString(wire("w3")->target_element_id()), QString("R2:1"));

	// a comment link holds the port
	Cyberiada::Comment* note = nullptr;
	QString made;
	QVERIFY(editor.newComment(QPointF(100, 400), "the input", &error, &made));
	note = static_cast<Cyberiada::Comment*>(edited.idToElement(made));
	note->add_subject(Cyberiada::CommentSubject(made.toStdString() + "-link", edited.idToElement("socket15:plus")));
	QVERIFY(editor.rewire("w1", true, end("uno.D2"), &error));
	QVERIFY(edited.idToElement("socket15:plus"));
	note = static_cast<Cyberiada::Comment*>(edited.idToElement(made));
	QCOMPARE(int(note->get_subjects().size()), 1);
}

static void mouse(CyberiadaSMEditorScene* scene, QEvent::Type type, const QPointF& at,
				  Qt::KeyboardModifiers mods = Qt::NoModifier)
{
	QGraphicsSceneMouseEvent event(type);
	event.setScenePos(at);
	event.setModifiers(mods);
	event.setButton(type == QEvent::GraphicsSceneMouseMove ? Qt::NoButton : Qt::LeftButton);
	event.setButtons(type == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton : Qt::LeftButton);
	QApplication::sendEvent(scene, &event);
}

static void drag(CyberiadaSMEditorScene* scene, const QPointF& from, const QPointF& to,
				 Qt::KeyboardModifiers mods = Qt::NoModifier)
{
	mouse(scene, QEvent::GraphicsSceneMousePress, from, mods);
	mouse(scene, QEvent::GraphicsSceneMouseMove, (from + to) / 2, mods);
	mouse(scene, QEvent::GraphicsSceneMouseMove, to, mods);
	mouse(scene, QEvent::GraphicsSceneMouseRelease, to, mods);
}

// EDIT-ARCH-24: the handles of the wire selected alone, over its ports; a port under no handle is
// the port's, though its wires are drawn over it
void TestArch::test_wire_handles()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-min.graphml"));
	canvas.loadScene();
	auto wire = [&canvas](const char* id) { return dynamic_cast<ArchWireItem*>(canvas.getMap().value(id)); };
	auto ends = [&canvas](const char* id) {
		const QPolygonF& route = canvas.archLayout()->wire(id)->route;
		return QPair<QPointF, QPointF>(route.first(), route.last());
	};
	bool source = false;
	QVERIFY(!wire("w6")->handlesShown());
	canvas.archSelect(QStringList() << "w6");
	QVERIFY(wire("w6")->handlesShown());
	QVERIFY(wire("w6")->handleAt(ends("w6").first, &source) && source);
	QVERIFY(wire("w6")->handleAt(ends("w6").second + QPointF(ARCH_PORT_HIT, 0), &source) && !source);
	QVERIFY(!wire("w6")->handleAt(ends("w6").second + QPointF(0, 2 * ARCH_PORT_HIT), &source));
	canvas.archSelect(QStringList() << "w6" << "w1");
	QVERIFY(!wire("w6")->handlesShown());
	// the document is not edited: no handles
	edited.setReadOnlyFlag(true);
	canvas.archSelect(QStringList() << "w6");
	QVERIFY(!wire("w6")->handlesShown());
	edited.setReadOnlyFlag(false);

	// with no wire selected a press on a wired port is the port's and slides it
	canvas.clearSelection();
	QPointF gnd = ends("w6").second;
	mouse(&canvas, QEvent::GraphicsSceneMousePress, gnd);
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, gnd);
	QCOMPARE(canvas.selectedItems(), QList<QGraphicsItem*>() << canvas.getMap().value("uno:GND"));
	drag(&canvas, gnd, gnd + QPointF(0, 15));
	QCOMPARE(ends("w6").second, gnd + QPointF(0, 15));
	QCOMPARE(edited.undoStack()->count(), 1);
	// with its wire selected the handle is dragged: onto a pin, then off any end
	QPointF pin = canvas.archLayout()->element("uno")->scene + canvas.archLayout()->port("uno", "A0")->pos;
	canvas.archSelect(QStringList() << "w6");
	drag(&canvas, ends("w6").second, pin);
	const Cyberiada::Connection* w6 = static_cast<const Cyberiada::Connection*>(edited.idToElement("w6"));
	QCOMPARE(QString::fromStdString(w6->target_element_id()), QString("uno:A0"));
	QCOMPARE(edited.undoStack()->count(), 2);
	QVERIFY(wire("w6")->handlesShown());
	drag(&canvas, ends("w6").second, QPointF(200, 600));
	QCOMPARE(edited.undoStack()->count(), 2);
	QVERIFY(wire("w6")->handlesShown());
	// refused with its reason: a USB connector, its own other end
	QSignalSpy refused(&canvas, &CyberiadaSMEditorScene::archEditRefused);
	drag(&canvas, ends("w6").second, canvas.archLayout()->element("uno")->scene +
		 canvas.archLayout()->port("uno", "USB")->pos);
	drag(&canvas, ends("w6").second, ends("w6").first);
	QCOMPARE(refused.count(), 2);
	QCOMPARE(edited.undoStack()->count(), 2);
	// Esc drops the gesture
	mouse(&canvas, QEvent::GraphicsSceneMousePress, ends("w6").second);
	mouse(&canvas, QEvent::GraphicsSceneMouseMove, gnd);
	QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
	QApplication::sendEvent(&canvas, &escape);
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, gnd);
	QCOMPARE(edited.undoStack()->count(), 2);
}

// EDIT-ARCH-30: the preview of a drag is black on the canvas at any zoom
void TestArch::test_drag_preview()
{
	SettingsManager& settings = SettingsManager::instance();
	const bool mode = settings.getSnapMode();
	settings.overrideSnapMode(false);
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-semaphore.graphml"));
	canvas.loadScene();
	const QPointF by(0, -20);
	const double step = 1;         // of the points looked at along the line
	const int dark = 64;           // a grey line is lighter
	const double dashes = 0.5;     // of the line at least, the rest are its gaps
	// the share of the dark points of the line from a to b, the canvas drawn at the zoom
	auto share = [&canvas, step, dark](const QPointF& a, const QPointF& b, double zoom) {
		const QRectF area = QRectF(a, b).normalized().adjusted(-10, -10, 10, 10);
		QImage image((area.size() * zoom).toSize(), QImage::Format_RGB32);
		image.fill(Qt::white);
		QPainter painter(&image);
		canvas.render(&painter, QRectF(image.rect()), area);
		painter.end();
		const QLineF line((a - area.topLeft()) * zoom, (b - area.topLeft()) * zoom);
		int found = 0, all = 0;
		for (double at = 0; at < line.length(); at += step, all++) {
			if (qGray(image.pixel(line.pointAt(at / line.length()).toPoint())) < dark) found++;
		}
		return double(found) / all;
	};
	const QPointF from = canvas.archLayout()->sceneRect("led_red").center();
	const QRectF moved = canvas.archLayout()->sceneRect("led_red").translated(by);
	const double zooms[] = { 1, 0.5, 2 };
	for (double zoom : zooms) QVERIFY(share(moved.topLeft(), moved.topRight(), zoom) < dashes);
	mouse(&canvas, QEvent::GraphicsSceneMousePress, from);
	mouse(&canvas, QEvent::GraphicsSceneMouseMove, from + by);
	for (double zoom : zooms) QVERIFY(share(moved.topLeft(), moved.topRight(), zoom) > dashes);
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, from);
	// a segment of a wire
	const QString id = "R3:2-board:D4";
	const QPolygonF route = canvas.archLayout()->wire(id)->route;
	int longest = 0;
	for (int i = 0; i + 1 < route.size(); i++) {
		if (QLineF(route[i], route[i + 1]).length() > QLineF(route[longest], route[longest + 1]).length()) longest = i;
	}
	const QPointF a = route[longest] + by, b = route[longest + 1] + by;
	QCOMPARE(a.y(), b.y());
	canvas.archSelect(QStringList() << id);
	const QPointF press = (a + b) / 2 - by;
	mouse(&canvas, QEvent::GraphicsSceneMousePress, press);
	mouse(&canvas, QEvent::GraphicsSceneMouseMove, press + by);
	for (double zoom : zooms) QVERIFY(share(a, b, zoom) > dashes);
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, press);
	settings.overrideSnapMode(mode);
}

// EDIT-ARCH-10: a double click removes a junction of two wires alone, joining them
void TestArch::test_junction_double_click()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-min.graphml"));
	canvas.loadScene();
	auto doubleClick = [&canvas](const QPointF& at) {
		mouse(&canvas, QEvent::GraphicsSceneMousePress, at);
		mouse(&canvas, QEvent::GraphicsSceneMouseRelease, at);
		mouse(&canvas, QEvent::GraphicsSceneMouseDoubleClick, at);
		mouse(&canvas, QEvent::GraphicsSceneMouseRelease, at);
	};
	auto wires = [&edited]() { return edited.rootDocument()->find_elements_by_type(Cyberiada::elementConnection).size(); };
	auto wire = [&edited](const char* id) { return static_cast<const Cyberiada::Connection*>(edited.idToElement(id)); };
	QSignalSpy refused(&canvas, &CyberiadaSMEditorScene::archEditRefused);
	// of four wires: refused with its reason, seen after the button is up, nothing changed
	const size_t before = wires();
	QGraphicsView window(&canvas);
	window.resize(700, 500);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	const QPoint j1 = window.mapFromScene(canvas.archLayout()->junction("j1"));
	QTest::mouseClick(window.viewport(), Qt::LeftButton, Qt::NoModifier, j1);
	QMouseEvent second(QEvent::MouseButtonDblClick, j1, window.viewport()->mapToGlobal(j1), Qt::LeftButton,
	                   Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(window.viewport(), &second);
	QTest::mouseRelease(window.viewport(), Qt::LeftButton, Qt::NoModifier, j1);
	QCOMPARE(refused.count(), 1);
	QVERIFY(QToolTip::isVisible());
	QCOMPARE(QToolTip::text(), refused.first().first().toString());
	QToolTip::hideText();
	QCOMPARE(refused.first().first().toString(), QString("only a junction of two wires is joined into one, 'j1' has 4"));
	QVERIFY(edited.idToElement("j1"));
	QCOMPARE(wires(), before);
	QCOMPARE(edited.undoStack()->count(), 0);
	// a wire broken in two and joined again: one undo step, the first wire kept and selected
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error, made;
	const QPolygonF route = canvas.archLayout()->wire("w6")->route;
	const QPointF at = (route[0] + route[1]) / 2;
	const std::string target = wire("w6")->target_element_id();
	QVERIFY(editor.newJunction(at, &error, &made));
	QCOMPARE(wires(), before + 1);
	// another tool and a read-only document leave it
	canvas.setCurrentTool(ToolType::Pan);
	doubleClick(at);
	canvas.setCurrentTool(ToolType::Select);
	edited.setReadOnlyFlag(true);
	doubleClick(at);
	edited.setReadOnlyFlag(false);
	QVERIFY(edited.idToElement(made));
	doubleClick(at);
	QCOMPARE(refused.count(), 1);
	QVERIFY(!edited.idToElement(made));
	QCOMPARE(wires(), before);
	QCOMPARE(wire("w6")->source_element_id(), std::string("R2:2"));
	QCOMPARE(wire("w6")->target_element_id(), target);
	QCOMPARE(canvas.selectedItems(), QList<QGraphicsItem*>() << canvas.getMap().value("w6"));
	QCOMPARE(edited.undoStack()->count(), 2);
	edited.undoStack()->undo();
	QVERIFY(edited.idToElement(made));
	// one wire left at it: not removed, and no other element or wire is joined
	QVERIFY(editor.remove("w6", &error));
	QVERIFY(!editor.joinWires(made, &error));
	QCOMPARE(error, QString("only a junction of two wires is joined into one, '%1' has 1").arg(made));
	QVERIFY(!editor.joinWires("R1", &error) && !editor.joinWires("w1", &error));
	QCOMPARE(error, QString("no junction 'w1'"));
}

// EDIT-ARCH-21: a junction has an icon of its own in the tree and in the Properties
void TestArch::test_junction_icon()
{
	const QSize size(16, 16);
	auto image = [this, size](Cyberiada::ElementType type) { return model->getElementIcon(type).pixmap(size).toImage(); };
	const QImage junction = image(Cyberiada::elementJunction);
	QVERIFY(!junction.isNull());
	QVERIFY(junction != image(Cyberiada::elementChoice));
	// the dot in the middle, nothing above it
	QVERIFY(qAlpha(junction.pixel(junction.rect().center())) > 200);
	QCOMPARE(qAlpha(junction.pixel(junction.width() / 2, 0)), 0);
	const QModelIndex index = model->elementToIndex(model->idToElement("j1"));
	QCOMPARE(model->data(index, Qt::DecorationRole).value<QIcon>().pixmap(size).toImage(), junction);
}

// EDIT-ARCH-23: what is dropped with snap on lies on the grid and is drawn there
void TestArch::test_grid()
{
	SettingsManager& settings = SettingsManager::instance();
	const bool mode = settings.getSnapMode();
	settings.overrideSnapMode(true);
	const double grid = settings.getGridSpacing();
	auto onGrid = [grid](double v) { return qAbs(v / grid - qRound(v / grid)) * grid < 0.01; };
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-hsmbox.graphml"));
	canvas.loadScene();
	auto place = [&canvas](const QString& id) { return *canvas.archLayout()->element(id); };
	// every block in turn, beside and over the neighbours grown to their texts
	const QPointF moves[] = { QPointF(37, 61), QPointF(-83, 140), QPointF(64, -52) };
	QStringList ids;
	for (const ArchElementPlace& p : canvas.archLayout()->elements()) ids << QString::fromStdString(p.element->get_id());
	for (const QString& id : ids) {
		for (const QPointF& by : moves) {
			const QPointF from = place(id).scene;
			canvas.clearSelection();
			drag(&canvas, from, from + by);
			ArchElementPlace after = place(id);
			QPointF at = after.symbolOnly() ? after.scene + after.ports.first().pos
			                                : after.scene - QPointF(after.size.width() / 2, after.size.height() / 2);
			QVERIFY2(onGrid(at.x()) && onGrid(at.y()), qPrintable(id));
		}
	}
	// Alt keeps the point
	const QPointF from = place("display").scene;
	drag(&canvas, from, from + QPointF(13, 7), Qt::AltModifier);
	QCOMPARE(place("display").scene, from + QPointF(13, 7));
	settings.overrideSnapMode(mode);
}

// EDIT-ARCH-28: the rects changed by ArchEditor and by the Properties
void TestArch::test_resize()
{
	CyberiadaSMModel edited(this);
	CyberiadaSMEditorScene canvas(&edited);
	QVERIFY(edited.loadDocument("diagrams/arch-semaphore.graphml"));
	canvas.loadScene();
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	auto rect = [&canvas](const char* id) { return canvas.archLayout()->sceneRect(id); };
	auto port = [&canvas](const char* id) { return canvas.archLayout()->storedPort(id)->pos; };
	// the bend in the way of the block goes a clearance out of it, the next one stays
	const QRectF led = rect("led_green").adjusted(0, 0, 60, 20);
	QVERIFY(editor.resize("led_green", led, &error));
	QCOMPARE(rect("led_green"), led);
	const double out = led.right() + ArchRouter::clearance();
	// the route ends on the snapped port, within the thousandth the layout snaps to
	const QPolygonF resizedRoute = canvas.archLayout()->wire("n1-ledGreen:cathode")->route;
	const QPolygonF wantRoute = QPolygonF() << QPointF(75, -225) << QPointF(out, -225)
	                                        << QPointF(out, -297.5) << QPointF(led.right(), -297.5);
	QCOMPARE(resizedRoute.size(), wantRoute.size());
	for (int i = 0; i < resizedRoute.size(); i++) {
		// a bend on the top of a grown block carries the cross-machine font-growth drift
		QVERIFY2(qAbs(resizedRoute[i].x() - wantRoute[i].x()) < ARCH_GROWTH_EPS &&
		         qAbs(resizedRoute[i].y() - wantRoute[i].y()) < ARCH_GROWTH_EPS, qPrintable(QString::number(i)));
	}
	QCOMPARE(edited.undoStack()->count(), 1);
	// the same rect: nothing to do
	QVERIFY(editor.resize("led_green", rect("led_green"), &error));
	QCOMPARE(edited.undoStack()->count(), 1);
	// the least size; a port of a side of its own keeps its distance from the corner
	const double above = port("R3:1").y() + rect("R3").height() / 2;
	QVERIFY(editor.resize("R3", QRectF(rect("R3").topLeft(), QSizeF(1, 1)), &error));
	QCOMPARE(rect("R3").size(), canvas.archLayout()->fit("R3", QSizeF()));
	QCOMPARE(rect("R3").topLeft(), QPointF(150, -200));
	QVERIFY(rect("R3").height() > above);
	QCOMPARE(port("R3:1").y() + rect("R3").height() / 2, above);
	// the pins of a board at their shares of its side
	const double share = port("board:D3").x() / rect("board").width();
	QVERIFY(editor.resize("board", rect("board").adjusted(0, 0, 200, 0), &error));
	QVERIFY(qAbs(port("board:D3").x() / rect("board").width() - share) < 0.0001);
	// neither a junction nor a wire nor a symbol of one size
	QVERIFY(!editor.resize("n0", QRectF(0, 0, 50, 50), &error));
	QCOMPARE(error, QString("'n0' is not resized"));
	QVERIFY(editor.newElement("ground", "gnd", nullptr, &error));
	QVERIFY(!editor.resize("gnd", QRectF(0, 0, 50, 50), &error));
	QCOMPARE(error, QString("the symbol 'gnd' has one size"));

	// the Properties: the rect as drawn, round its centre
	view->setModel(&edited);
	view->setScene(&canvas);
	auto select = [&](const char* id) { view->slotElementSelected(edited.elementToIndex(edited.idToElement(id))); };
	auto set = [this](const QString& name, double value) {
		QtProperty* p = property(name);
		dynamic_cast<QtDoublePropertyManager*>(p->propertyManager())->setValue(p, value);
		QCoreApplication::processEvents();
	};
	select("led_red");
	const QPointF center = rect("led_red").center();
	set("Width", 300);
	QCOMPARE(rect("led_red").size(), QSizeF(300, 80));
	QCOMPARE(rect("led_red").center(), center);
	select("led_red");
	set("X", 400);
	QCOMPARE(rect("led_red").center(), QPointF(400, center.y()));
	// a size too small is the least one
	select("led_red");
	set("Height", 12);
	QCOMPARE(rect("led_red").size(), canvas.archLayout()->fit("led_red", QSizeF(300, 12)));
	select("gnd");
	QVERIFY(property("X")->isEnabled() && !property("Width")->isEnabled() && !property("Height")->isEnabled());
	view->setModel(model);
	view->setScene(scene);
}

// EDIT-ARCH-28: the zones the cursor shows and the press takes
void TestArch::test_resize_zones()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-links.graphml"));
	canvas.loadScene();
	const int right = CyberiadaSMEditorAbstractItem::Right, bottom = CyberiadaSMEditorAbstractItem::Bottom;
	for (const char* id : { "robot", "lScenario", "cNote" }) {
		const QRectF r = canvas.archLayout()->sceneRect(id);
		const QPointF off(5, 5);
		QCOMPARE(canvas.archResizeSides(id, r.bottomRight() + off), right | bottom);
		QCOMPARE(canvas.archResizeSides(id, r.bottomRight() - off), right | bottom);
		QCOMPARE(canvas.archResizeSides(id, QPointF(r.right(), r.top() + 20)), right);
		QCOMPARE(canvas.archResizeSides(id, QPointF(r.left() + 20, r.bottom())), bottom);
		// the other borders move it
		QCOMPARE(canvas.archResizeSides(id, QPointF(r.left(), r.top() + 20)), 0);
		QCOMPARE(canvas.archResizeSides(id, r.bottomRight() + 2 * off), 0);
	}
	// a port takes the press
	const ArchElementPlace ok = *canvas.archLayout()->element("ok");
	QCOMPARE(canvas.archResizeSides("ok", ok.scene + canvas.archLayout()->port("ok", "2")->pos), 0);
	canvas.setCurrentTool(ToolType::ArchWire);
	QCOMPARE(canvas.archResizeSides("robot", canvas.archLayout()->sceneRect("robot").bottomRight()), 0);
	canvas.setCurrentTool(ToolType::Select);
	edited.setReadOnlyFlag(true);
	QCOMPARE(canvas.archResizeSides("robot", canvas.archLayout()->sceneRect("robot").bottomRight()), 0);
}

void TestArch::test_resize_every_block_data()
{
	QTest::addColumn<QString>("file");
	for (const char* name : { "min", "levels", "links", "voltmeter", "hsmbox", "systems", "instrument", "semaphore" }) {
		QTest::newRow(name) << QString("diagrams/arch-%1.graphml").arg(name);
	}
}

// EDIT-ARCH-28: every block, band and note larger and down to its least size: the corner kept, the
// ports on their sides, the other items and the content of a band where they were, one undo step
void TestArch::test_resize_every_block()
{
	QFETCH(QString, file);
	CyberiadaSMModel edited(nullptr);
	QVERIFY(edited.loadDocument(file));
	auto layout = [&edited]() { return ArchLayout(edited.rootDocument(), ArchElementItem::metrics()); };
	const ArchLayout loaded = layout();
	QStringList ids;
	for (const ArchElementPlace& p : loaded.elements()) {
		if (!p.symbolOnly()) ids << QString::fromStdString(p.element->get_id());
	}
	for (const Cyberiada::Element* e : edited.rootDocument()->find_elements_by_type(Cyberiada::elementComment)) {
		if (loaded.comment(QString::fromStdString(e->get_id()))) ids << QString::fromStdString(e->get_id());
	}
	auto near = [](const QPointF& a, const QPointF& b) { return QLineF(a, b).length() < 0.01; };
	for (const QString& id : ids) {
		for (const QPointF& by : { QPointF(35, 20), QPointF(-5000, -5000) }) {
			const ArchLayout before = layout();
			const QRectF from = before.sceneRect(id);
			const ArchElementPlace* place = before.element(id);
			const ArchCommentPlace* note = before.comment(id);
			const QPointF parent = place ? place->scene - place->center : note->scene - note->center;
			const QRectF asked(from.topLeft(), from.size() + QSizeF(by.x(), by.y()));
			const QSizeF size = before.fit(id, asked.size());
			const int steps = edited.undoStack()->count();
			ArchEditor editor(&edited, ArchElementItem::metrics());
			QString error;
			QVERIFY2(editor.resize(id, asked.translated(-parent), &error), qPrintable(id + ": " + error));
			QCOMPARE(edited.undoStack()->count(), steps + (QRectF(from.topLeft(), size) == from ? 0 : 1));
			const ArchLayout after = layout();
			const QRectF to = after.sceneRect(id);
			QVERIFY2(near(to.topLeft(), from.topLeft()), qPrintable(id));
			QVERIFY2(near(to.bottomRight(), from.topLeft() + QPointF(size.width(), size.height())), qPrintable(id));
			if (place) {
				for (const ArchPortPlace& p : place->ports) {
					// a block of no stored point faces its wires
					if (!p.port || !p.port->has_geometry()) continue;
					QVERIFY2(after.port(id, p.name)->side == p.side, qPrintable(id + "." + p.name));
				}
			}
			if (!place || place->element->get_type() != Cyberiada::elementLevel) continue;
			for (const ArchElementPlace& p : before.elements()) {
				const QString other = QString::fromStdString(p.element->get_id());
				if (p.element->get_parent() != place->element) continue;
				QVERIFY2(near(after.sceneRect(other).topLeft(), before.sceneRect(other).topLeft()), qPrintable(other));
			}
		}
	}
	// as it was read
	while (edited.undoStack()->canUndo()) edited.undoStack()->undo();
	const ArchLayout restored = layout();
	for (const QString& id : ids) QCOMPARE(restored.sceneRect(id), loaded.sceneRect(id));
}

void TestArch::test_property_edits()
{
	CyberiadaSMModel other(this);
	CyberiadaSMEditorScene otherScene(&other);
	QVERIFY(other.loadDocument("diagrams/arch-min.graphml"));
	otherScene.loadScene();
	view->setModel(&other);
	view->setScene(&otherScene);
	auto select = [&](const char* id) { view->slotElementSelected(other.elementToIndex(other.idToElement(id))); };
	auto record = [&](const char* id, const char* name) {
		const Cyberiada::ArchElement* e = static_cast<const Cyberiada::ArchElement*>(other.idToElement(id));
		return QString::fromStdString(e->get_record(name));
	};
	select("R1");
	// the type, the definition and the ports read-only; the values edited (docs/ARCH.md)
	QVERIFY(!property("Element Type")->isEnabled());
	QVERIFY(!property("Definition")->isEnabled());
	QVERIFY(view->isArchEditRow(property("R")) && property("R")->isEnabled());
	QVERIFY(view->isArchEditRow(property("tolerance (default)")));
	QVERIFY(view->isArchEditRow(property("ID")));
	// the common rows: the name of an element is its id, its type the kind of the item
	QVERIFY(!property("Name")->isEnabled() && !view->isArchEditRow(property("Name")));
	QVERIFY(!property("Type")->isEnabled());
	// a value: posted, one undo step, the text normalized
	view->commitArchEdit(property("R"), "4.7kOhm");
	QCoreApplication::processEvents();
	QCOMPARE(record("R1", "R"), QString("4.7 kOhm"));
	QCOMPARE(other.undoStack()->count(), 1);
	// a refusal: the reason, nothing changed
	select("R1");
	view->commitArchEdit(property("R"), "22 V");
	QCoreApplication::processEvents();
	QCOMPARE(view->lastArchError(), QString("'22 V' is not a number of Ohm"));
	QCOMPARE(record("R1", "R"), QString("4.7 kOhm"));
	QCOMPARE(other.undoStack()->count(), 1);
	// the id renames the element
	select("R1");
	view->commitArchEdit(property("ID"), "Rtop");
	QCoreApplication::processEvents();
	QVERIFY(other.idToElement("Rtop") && !other.idToElement("R1"));
	// a junction keeps the id of the library
	select("j1");
	QVERIFY(!property("ID")->isEnabled());
	// the ends of a wire (EDIT-ARCH-24)
	select("w6");
	QVERIFY(view->isArchEditRow(property("Source")) && property("Target")->valueText() == "uno.GND");
	view->commitArchEdit(property("Target"), "uno.D7");
	QCoreApplication::processEvents();
	QCOMPARE(QString::fromStdString(static_cast<const Cyberiada::Connection*>(other.idToElement("w6"))
	                                    ->target_element_id()), QString("uno:D7"));
	select("w6");
	view->commitArchEdit(property("Target"), "uno.USB");
	QCoreApplication::processEvents();
	QCOMPARE(view->lastArchError(), QString("a usb is not wired to a pin (ARCH-10)"));
	select("w6");
	view->commitArchEdit(property("Target"), "");
	QCoreApplication::processEvents();
	QCOMPARE(view->lastArchError(), QString("'' is not an end of a wire: <id>.<port> or a junction"));
	QCOMPARE(other.undoStack()->count(), 3);
	// the metainformation as in HSM, beside the level of the diagram
	view->slotElementSelected(other.documentIndex());
	QtStringPropertyManager* strings = dynamic_cast<QtStringPropertyManager*>(property("platform")->propertyManager());
	QVERIFY(strings);
	strings->setValue(property("platform"), "microbit-v1");
	QCOMPARE(QString::fromStdString(other.rootDocument()->meta().get_string(CYBERIADA_META_PLATFORM)),
	         QString("microbit-v1"));
	other.undoStack()->undo();
	QCOMPARE(QString::fromStdString(other.rootDocument()->meta().get_string(CYBERIADA_META_PLATFORM)),
	         QString("ArduinoUno"));
	// a choice list: the value of the entry chosen
	ArchEditor editor(&other, ArchElementItem::metrics());
	QString error;
	QVERIFY(editor.newElement("led", "led1", nullptr, &error));
	select("led1");
	QVERIFY(view->isArchEditRow(property("color")));
	view->commitArchEdit(property("color"), "red");
	QCoreApplication::processEvents();
	QCOMPARE(record("led1", "color"), QString("red"));
	QCOMPARE(other.undoStack()->count(), 5);

	// a level: one name row, edited, beside its kind and time
	CyberiadaSMModel levels(this);
	CyberiadaSMEditorScene levelsScene(&levels);
	QVERIFY(levels.loadDocument("diagrams/arch-levels.graphml"));
	levelsScene.loadScene();
	view->setModel(&levels);
	view->setScene(&levelsScene);
	view->slotElementSelected(levels.elementToIndex(levels.idToElement("lScenario")));
	int names = 0;
	QList<QtProperty*> pending = view->properties();
	while (!pending.isEmpty()) {
		QtProperty* p = pending.takeFirst();
		pending << p->subProperties();
		if (p->propertyName() == "Name") names++;
	}
	QCOMPARE(names, 1);
	QVERIFY(view->isArchEditRow(property("Name")) && view->isArchEditRow(property("Time")));
	view->commitArchEdit(property("Name"), "Sequencer");
	QCoreApplication::processEvents();
	QCOMPARE(QString::fromStdString(levels.idToElement("lScenario")->get_name()), QString("Sequencer"));
	view->setModel(model);
	view->setScene(scene);
}

// every element of every example selected: its rows built, then read again after a change; every
// item clicked
void TestArch::test_every_item()
{
	const QStringList files = QDir("diagrams").entryList(QStringList() << "arch-*.graphml");
	QVERIFY(files.size() > 1);
	for (const QString& file : files) {
		CyberiadaSMModel opened(nullptr);
		CyberiadaSMEditorScene canvas(&opened, nullptr);
		QVERIFY2(opened.loadDocument("diagrams/" + file), qPrintable(file));
		canvas.loadScene();
		view->setModel(&opened);
		view->setScene(&canvas);
		QList<QModelIndex> pending;
		pending << opened.documentIndex();
		while (!pending.isEmpty()) {
			QModelIndex index = pending.takeFirst();
			for (int i = 0; i < opened.rowCount(index); i++) pending << opened.index(i, 0, index);
			view->slotElementSelected(index);
			QVERIFY2(!view->properties().isEmpty(), qPrintable(file));
			emit opened.dataChanged(index, index);
		}
		QList<QPointF> points;
		for (QGraphicsItem* i : canvas.items()) points << i->sceneBoundingRect().center();
		for (const QPointF& p : points) {
			mouse(&canvas, QEvent::GraphicsSceneMousePress, p);
			mouse(&canvas, QEvent::GraphicsSceneMouseRelease, p);
		}
		QVERIFY2(opened.undoStack()->count() == 0, qPrintable(file));
		view->setModel(model);
		view->setScene(scene);
	}
}

// EDIT-ARCH-25: the links of a comment in the Properties
void TestArch::test_link_properties()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-links.graphml"));
	canvas.loadScene();
	view->setModel(&edited);
	view->setScene(&canvas);
	view->slotElementSelected(edited.elementToIndex(edited.idToElement("cNote")));
	auto rows = [this](const char* name) {
		QList<QtProperty*> found, pending = view->properties();
		while (!pending.isEmpty()) {
			QtProperty* p = pending.takeFirst();
			pending << p->subProperties();
			if (p->propertyName() == name) found << p;
		}
		return found;
	};
	auto subject = [&edited](int i) {
		return static_cast<const Cyberiada::Comment*>(edited.idToElement("cNote"))->get_subjects().at(size_t(i));
	};
	QList<QtProperty*> targets = rows("Subject Target");
	QCOMPARE(targets.size(), 5);
	QtEnumPropertyManager* m = dynamic_cast<QtEnumPropertyManager*>(targets.first()->propertyManager());
	QVERIFY(m);
	const QStringList names = m->enumNames(targets.first());
	// the elements, the stored ports, the junction, the level and the connections; no comment
	QCOMPARE(names, QStringList() << "Scenario" << "uno" << "uno.D2" << "uno.GND" << "uno.USB" << "robot"
			 << "robot.USB" << "ok" << "ok.1" << "ok.2" << "[j1]" << "[w1]" << "[w2]" << "[w3]" << "[d1]");
	const QStringList shown = QStringList() << "robot" << "uno.USB" << "[j1]" << "[d1]" << "Scenario";
	for (int i = 0; i < shown.size(); i++) QCOMPARE(names.at(m->value(targets.at(i))), shown.at(i));
	m->setValue(targets.at(0), names.indexOf("uno.D2"));
	QCOMPARE(subject(0).get_element()->get_id(), std::string("uno:D2"));
	QCOMPARE(edited.undoStack()->count(), 1);
	QCoreApplication::sendPostedEvents();
	// a name fragment starts with the whole name; there is no data to take one from
	m->setValue(rows("Subject Type").at(4), int(Cyberiada::commentSubjectName));
	QCOMPARE(subject(4).get_fragment(), std::string("Scenario"));
	QCoreApplication::sendPostedEvents();
	m->setValue(rows("Subject Type").at(1), int(Cyberiada::commentSubjectData));
	QCOMPARE(int(subject(1).get_type()), int(Cyberiada::commentSubjectElement));
	QCoreApplication::sendPostedEvents();
	QCOMPARE(edited.undoStack()->count(), 2);
	// the body and the rect: the note is drawn anew, its links follow
	QtStringPropertyManager* texts = dynamic_cast<QtStringPropertyManager*>(rows("Body").first()->propertyManager());
	QVERIFY(texts);
	const double height = canvas.archLayout()->comment("cNote")->size.height();
	texts->setValue(rows("Body").first(), QString("a long line of the note ").repeated(20));
	QCoreApplication::sendPostedEvents();
	QVERIFY(canvas.archLayout()->comment("cNote")->size.height() > height);
	QtRectFPropertyManager* rects = nullptr;
	QtProperty* rect = nullptr;
	for (QtProperty* p : rows("Rect")) {
		if (QtRectFPropertyManager* r = dynamic_cast<QtRectFPropertyManager*>(p->propertyManager())) { rects = r; rect = p; }
	}
	QVERIFY(rects);
	const QPointF before = canvas.archLayout()->comment("cNote")->scene;
	rects->setValue(rect, rects->value(rect).translated(40, 100));
	QCoreApplication::sendPostedEvents();
	QCOMPARE(canvas.archLayout()->comment("cNote")->scene, before + QPointF(40, 100));
	QCOMPARE(canvas.getMap().value("cNote")->scenePos(), before + QPointF(40, 100));
	// neither another comment nor the metainformation
	const Cyberiada::Comment* note = static_cast<const Cyberiada::Comment*>(edited.idToElement("cNote"));
	QVERIFY(!edited.subjectAllowed(note, edited.idToElement("nMeta"), Cyberiada::commentSubjectElement, QString()));
	QVERIFY(!edited.subjectAllowed(note, edited.rootDocument()->get_architecture(), Cyberiada::commentSubjectElement,
								   QString()));
	view->setModel(model);
	view->setScene(scene);
}

// EDIT-ARCH-25: the handles of a link over a block: the link moves, the block does not
void TestArch::test_link_handles()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument("diagrams/arch-links.graphml"));
	canvas.loadScene();
	auto subject = [&edited]() {
		return static_cast<const Cyberiada::Comment*>(edited.idToElement("cNote"))->get_subjects().at(0);
	};
	auto end = [&canvas]() {
		QPainterPath path = canvas.subjectLinks("cNote").first()->path();
		return path.pointAtPercent(1);
	};
	auto select = [&canvas]() {
		canvas.clearSelection();
		canvas.subjectLinks("cNote").first()->setSelected(true);
	};
	auto place = [&canvas](const char* id) { return *canvas.archLayout()->element(id); };
	const QPointF robot = place("robot").scene, uno = place("uno").scene, ok = place("ok").scene;
	// along the border of its block
	const QPointF corner = robot + QPointF(place("robot").size.width() / 2, place("robot").size.height() / 2);
	select();
	drag(&canvas, end(), corner - QPointF(10, 0));
	QCOMPARE(end(), corner - QPointF(10, 0));
	QCOMPARE(place("robot").scene, robot);
	QCOMPARE(edited.undoStack()->count(), 1);
	// onto another block
	select();
	drag(&canvas, end(), ok);
	QCOMPARE(subject().get_element()->get_id(), std::string("ok"));
	QCOMPARE(place("robot").scene, robot);
	QCOMPARE(place("ok").scene, ok);
	// onto a wire: the foot on its route
	const QPolygonF route = canvas.archLayout()->wire("w3")->route;
	const QPointF middle = (route.at(route.size() - 2) + route.last()) / 2;
	select();
	drag(&canvas, end(), middle);
	QCOMPARE(subject().get_element()->get_id(), std::string("w3"));
	QVERIFY(QLineF(end(), middle).length() < 1);
	// onto a pin the document does not store: its block
	select();
	drag(&canvas, end(), uno + canvas.archLayout()->port("uno", "D12")->pos);
	QCOMPARE(subject().get_element()->get_id(), std::string("uno"));
	QCOMPARE(place("uno").scene, uno);
	// the end is written from the place of its target: the same after a reload
	const QPointF last = end();
	QTemporaryDir folder;
	QVERIFY(folder.isValid());
	const QString file = folder.filePath("links.graphml");
	edited.saveAsDocument(file, Cyberiada::formatCyberiada10);
	CyberiadaSMModel reopened(nullptr);
	CyberiadaSMEditorScene again(&reopened, nullptr);
	QVERIFY(reopened.loadDocument(file));
	again.loadScene();
	QVERIFY(QLineF(again.subjectLinks("cNote").first()->path().pointAtPercent(1), last).length() < 1);
	// a press on the dot a link ends on is the port's and the junction's
	for (const char* id : { "uno:USB", "j1" }) {
		const QPointF dot = canvas.getMap().value(id)->scenePos();
		mouse(&canvas, QEvent::GraphicsSceneMousePress, dot);
		mouse(&canvas, QEvent::GraphicsSceneMouseRelease, dot);
		QCOMPARE(canvas.selectedItems(), QList<QGraphicsItem*>() << canvas.getMap().value(id));
	}
	// undone step by step: the document as read
	while (edited.undoStack()->canUndo()) edited.undoStack()->undo();
	QCOMPARE(subject().get_element()->get_id(), std::string("robot"));
	QVERIFY(!subject().has_geometry_target_point());
}

void TestArch::test_references()
{
	// the systems of arch-references, one of each state of its architecture (EDIT-ARCH-19)
	CyberiadaSMModel other(this);
	CyberiadaSMEditorScene otherScene(&other);
	QVERIFY(other.loadDocument("diagrams/arch-references.graphml"));
	otherScene.loadScene();
	const ArchLayout* layout = otherScene.archLayout();
	auto state = [layout](const char* id) { return layout->element(id)->reference.state; };
	QCOMPARE(state("s1"), ArchReference::Read);
	QCOMPARE(state("missing"), ArchReference::Missing);
	QCOMPARE(state("broken"), ArchReference::Unreadable);
	QCOMPARE(state("machine"), ArchReference::Foreign);
	QCOMPARE(state("loop"), ArchReference::Cycle);
	QCOMPARE(state("empty"), ArchReference::None);
	QCOMPARE(state("R1"), ArchReference::None);
	// the ports: the kind of the inner net, the half of the diagram
	const ArchPortPlace* vcc = layout->port("s1", "vcc");
	QVERIFY(vcc && vcc->known);
	QCOMPARE(vcc->definition.kind, QString("power"));
	QCOMPARE(vcc->definition.voltage, QString("5 V"));
	QCOMPARE(vcc->definition.title, QString("Output"));
	QCOMPARE(vcc->side, QString("right"));
	QCOMPARE(layout->port("s1", "gnd")->definition.kind, QString("ground"));
	QCOMPARE(layout->port("s1", "spare")->definition.kind, QString("any"));
	QCOMPARE(layout->port("s1", "spare")->side, QString("left"));
	// name/ of the element, else the name of its document; a link of another element names nothing
	QCOMPARE(layout->element("s1")->caption(), QString::fromUtf8("s1 · Supply"));
	QCOMPARE(layout->element("s2")->caption(), QString::fromUtf8("s2 · Second supply"));
	QCOMPARE(layout->element("pc1")->caption(), QString::fromUtf8("pc1 · Computer"));
	QVERIFY(!layout->port("pc1", "probe"));
	// the stored port of a system that was not read stays, known to nobody
	const ArchPortPlace* data = layout->port("missing", "data");
	QVERIFY(data && data->port && !data->known);
	// each system has its own supply: the wires alone join its nets
	const ArchNets* nets = otherScene.archNets();
	QVERIFY(nets->portNet("s1", "gnd") != nets->portNet("s2", "gnd"));
	QVERIFY(nets->portNet("s1", "vcc") != nets->portNet("s2", "vcc"));
	QCOMPARE(nets->portNet("s1", "vcc"), nets->portNet("R1", "1"));
	// the icon says why it was not read
	ArchElementItem* missing = dynamic_cast<ArchElementItem*>(otherScene.getMap().value("missing"));
	ArchElementItem* s1 = dynamic_cast<ArchElementItem*>(otherScene.getMap().value("s1"));
	QVERIFY(missing && s1);
	QCOMPARE(s1->links().size(), 1);
	QVERIFY(s1->links().first().reason.isEmpty());
	QCOMPARE(missing->links().first().reason, QString("there is no such file"));
	// the Properties: the reference, its findings, the level of the diagram
	view->setModel(&other);
	view->setScene(&otherScene);
	auto select = [&](const char* id) { view->slotElementSelected(other.elementToIndex(other.idToElement(id))); };
	select("missing");
	QCOMPARE(row("Architecture"), QString("no-such-file.graphml"));
	QCOMPARE(row("ARCH-16"), QString("there is no such file"));
	select("empty");
	QCOMPARE(row("ARCH-16"), QString("the system has no architecture"));
	select("s1");
	QCOMPARE(row("ARCH-16"), QString("(no row ARCH-16)"));
	QCOMPARE(row("Level"), QString("(no row Level)"));
	select("pc1");
	QCOMPARE(row("Level"), QString::fromUtf8("scenario · 10 ms"));
	view->setModel(model);
	view->setScene(scene);
}

void TestArch::test_reference_edits()
{
	CyberiadaSMModel other(this);
	CyberiadaSMEditorScene otherScene(&other);
	QVERIFY(other.loadDocument("diagrams/arch-systems.graphml"));
	otherScene.loadScene();
	ArchEditor editor(&other, ArchElementItem::metrics());
	QString error, made;
	// an absolute file is kept relative to the document; the block and its file are one step
	QPointF at(350, 400);
	QVERIFY(editor.newElement("system", "third", &at, &error, &made,
	                          QFileInfo("diagrams/arch-supply.graphml").absoluteFilePath()));
	QCOMPARE(other.undoStack()->count(), 1);
	const Cyberiada::ArchElement* third = static_cast<const Cyberiada::ArchElement*>(other.idToElement("third"));
	QCOMPARE(QString::fromStdString(third->get_record("architecture")), QString("arch-supply.graphml"));
	QVERIFY(otherScene.archLayout()->port("third", "vcc"));
	// not itself, by any path
	QVERIFY(!editor.setArchitecture("third", QFileInfo("diagrams/arch-systems.graphml").absoluteFilePath(), &error));
	QVERIFY(!editor.setArchitecture("third", "../diagrams/arch-systems.graphml", &error));
	QCOMPARE(error, QString("an architecture is not a part of itself"));
	// a supply is wired by its kinds
	ArchWireEnd vcc, gnd, usb;
	QVERIFY(ArchWireEnd::parse("third.vcc", &vcc) && ArchWireEnd::parse("third.gnd", &gnd) &&
	        ArchWireEnd::parse("pc1.USB", &usb));
	QVERIFY(!editor.newWire(vcc, usb, QPolygonF(), &error));
	QVERIFY(!editor.newWire(vcc, gnd, QPolygonF(), &error));
	QCOMPARE(other.undoStack()->count(), 1);

	// the rows: the reference of any element but a symbol, the level of the whole diagram
	view->setModel(&other);
	view->setScene(&otherScene);
	view->slotElementSelected(other.elementToIndex(other.idToElement("pc2")));
	QVERIFY(view->isArchEditRow(property("Architecture")));
	view->commitArchEdit(property("Architecture"), "arch-instrument.graphml");
	QCoreApplication::processEvents();
	QCOMPARE(otherScene.archLayout()->element("pc2")->reference.state, ArchReference::Read);
	view->slotElementSelected(other.documentIndex());
	QVERIFY(view->isArchEditRow(property("Diagram Level")) && view->isArchEditRow(property("Diagram Time")));
	view->commitArchEdit(property("Diagram Level"), "planning");
	QCoreApplication::processEvents();
	// the document stays shown, its other rows as before
	QCOMPARE(row("Diagram Level"), QString("planning"));
	QCOMPARE(row("name"), QString("Laboratory"));
	QCOMPARE(QString::fromStdString(other.rootDocument()->meta().get_string("level")), QString("planning"));
	view->commitArchEdit(property("Diagram Time"), "soon");
	QCoreApplication::processEvents();
	QCOMPARE(view->lastArchError(), QString("'soon' is not a time (10 ms)"));
	// no bands beside it; removed, they are allowed again
	QVERIFY(!editor.newLevel("scenario", "10 ms", 600, 200, "Scenario", &error));
	view->commitArchEdit(property("Diagram Level"), "");
	QCoreApplication::processEvents();
	QVERIFY(editor.newLevel("scenario", "10 ms", 600, 200, "Scenario", &error));
	QVERIFY(!editor.setMark("level", "planning", &error));
	view->setModel(model);
	view->setScene(scene);

	// a document of no file has nothing to be relative to
	CyberiadaSMModel untitled(this);
	QVERIFY(untitled.newArchitecture("Untitled", QString()));
	ArchEditor first(&untitled, ArchElementItem::metrics());
	QVERIFY(!first.newElement("system", "s1", nullptr, &error, &made,
	                          QFileInfo("diagrams/arch-supply.graphml").absoluteFilePath()));
	QVERIFY(error.startsWith("save the architecture first"));
	QVERIFY(!untitled.idToElement("s1"));
}

void TestArch::test_reference_changed()
{
	// the document of a system written by another program: read again, the selection kept
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QVERIFY(QFile::copy("diagrams/arch-systems.graphml", dir.filePath("outer.graphml")));
	QString inner = dir.filePath("arch-instrument.graphml");
	QVERIFY(QFile::copy("diagrams/arch-instrument.graphml", inner));
	CyberiadaSMModel outer(this);
	CyberiadaSMEditorScene outerScene(&outer);
	QVERIFY(outer.loadDocument(dir.filePath("outer.graphml")));
	outerScene.loadScene();
	QVERIFY(outerScene.archLayout()->port("left", "probe"));
	QVERIFY(!outerScene.refreshArchReferences());
	CyberiadaSMModel edited(this);
	QVERIFY(edited.loadDocument(inner));
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	QVERIFY(editor.renameElement("probe", "voltage", &error));
	QVERIFY(editor.setMark("time", "20 ms", &error));
	edited.saveDocument();
	outerScene.archSelect(QStringList() << "left");
	QVERIFY(outerScene.refreshArchReferences());
	QCOMPARE(outerScene.selectedIds(), QStringList() << "left");
	QVERIFY(outerScene.archLayout()->port("left", "voltage"));
	QVERIFY(!outerScene.archLayout()->port("left", "probe"));
	QCOMPARE(outerScene.archLayout()->element("left")->reference.time, QString("20 ms"));
	// the file gone, and back
	QVERIFY(QFile::rename(inner, dir.filePath("away.graphml")));
	QVERIFY(outerScene.refreshArchReferences());
	QCOMPARE(outerScene.archLayout()->element("left")->reference.state, ArchReference::Missing);
	QVERIFY(!outerScene.refreshArchReferences());
	QVERIFY(QFile::rename(dir.filePath("away.graphml"), inner));
	QVERIFY(outerScene.refreshArchReferences());
	QCOMPARE(outerScene.archLayout()->element("right")->reference.state, ArchReference::Read);
}

#include "l4_runner.h"
static const char* const LAMP = "projects/timers/lamp-arch.graphml";

// the drawn blocks of the kind, in their order
static QList<ArchBoardBlock> blocksOf(const ArchElementItem* board, ArchBoardBlock::Kind kind)
{
	QList<ArchBoardBlock> found;
	for (const ArchBoardBlock& block : board->boardBlocks()) if (block.kind == kind) found << block;
	return found;
}

static void doubleClick(CyberiadaSMEditorScene* scene, const QPointF& at)
{
	mouse(scene, QEvent::GraphicsSceneMousePress, at);
	mouse(scene, QEvent::GraphicsSceneMouseRelease, at);
	mouse(scene, QEvent::GraphicsSceneMouseDoubleClick, at);
	mouse(scene, QEvent::GraphicsSceneMouseRelease, at);
}

// EDIT-ARCH-32: the row of the timers between the hardware and the program, the board grown for it
void TestArch::test_timers()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(LAMP));
	canvas.loadScene();
	auto board = [&canvas]() { return dynamic_cast<ArchElementItem*>(canvas.getMap().value("uno")); };
	auto ids = [&canvas]() {
		QStringList list;
		for (const BoardPart& part : canvas.archLayout()->element("uno")->parts) list << part.id;
		return list;
	};
	QCOMPARE(ids(), QStringList() << "blink" << "pause" << "idle");
	auto timers = [&board]() {
		QList<QRectF> rects;
		for (const ArchBoardBlock& block : blocksOf(board(), ArchBoardBlock::Timer)) rects << block.rect;
		return rects;
	};
	const QList<QRectF> chips = timers();
	QCOMPARE(chips.size(), 3);
	QVERIFY(chips[0].top() > blocksOf(board(), ArchBoardBlock::Hardware).first().rect.bottom());
	QVERIFY(chips[0].bottom() < board()->runRect().top());
	QVERIFY(chips[0].right() < chips[1].left() && chips[1].right() < chips[2].left());
	QCOMPARE(board()->blockAt(chips[1].center()).id, QString("pause"));
	QVERIFY(board()->blockAt(board()->runRect().center()).kind == ArchBoardBlock::None);

	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	BoardPart part;
	part.type = "countdown";
	part.id = "the_longest_name_of_a_timer";
	part.title = "Long";
	const QRectF before = canvas.archLayout()->sceneRect("uno");
	QVERIFY2(editor.newPart("uno", part, &error), qPrintable(error));
	const QRectF after = canvas.archLayout()->sceneRect("uno");
	QVERIFY(after.width() > before.width() && after.topLeft() == before.topLeft());
	QVERIFY(timers().last().right() < board()->mapFromScene(after.bottomRight()).x());
	// the records of a timer stay together, the title after the type
	const std::vector<Cyberiada::Record> records =
		static_cast<const Cyberiada::ArchElement*>(edited.idToElement("uno"))->get_records();
	QVERIFY(editor.setTitle("uno.pause", "A pause", &error));
	QStringList names;
	for (const Cyberiada::Record& r : static_cast<const Cyberiada::ArchElement*>(edited.idToElement("uno"))->get_records()) {
		names << QString::fromStdString(r.name);
	}
	QCOMPARE(names.size(), int(records.size()) + 1);
	QCOMPARE(names.indexOf("pause.name"), names.indexOf("pause.type") + 1);
	// the free name counts the timers and the elements
	QCOMPARE(editor.proposedId("countdown"), QString("countdown1"));
	part.id = "countdown1";
	QVERIFY(editor.newPart("uno", part, &error));
	QCOMPARE(editor.proposedId("countdown"), QString("countdown2"));
	// a board without timers is drawn as before
	for (const QString& id : ids()) QVERIFY(editor.remove("uno." + id, &error));
	QVERIFY(timers().isEmpty());
	QVERIFY(board()->runRect().top() < chips[0].bottom());
}

// EDIT-ARCH-32: the + and the selection of a timer, kept over an edit, gone with another one
void TestArch::test_timer_gestures()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(LAMP));
	canvas.loadScene();
	auto board = [&canvas]() { return dynamic_cast<ArchElementItem*>(canvas.getMap().value("uno")); };
	auto click = [&canvas](const QPointF& at) {
		mouse(&canvas, QEvent::GraphicsSceneMousePress, at);
		mouse(&canvas, QEvent::GraphicsSceneMouseRelease, at);
	};
	auto chip = [&](int i) { return board()->mapToScene(blocksOf(board(), ArchBoardBlock::Timer).at(i).rect.center()); };
	auto plus = [&]() { return board()->mapToScene(blocksOf(board(), ArchBoardBlock::NewTimer).first().rect.center()); };
	QSignalSpy asked(&canvas, &CyberiadaSMEditorScene::archPartRequested);
	QSignalSpy renamed(&canvas, &CyberiadaSMEditorScene::archRenameRequested);
	QCOMPARE(canvas.archPartTypes(), QStringList() << "countdown");

	click(chip(1));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.pause"));
	QCOMPARE(canvas.selectedIds(), QStringList() << "uno");
	QKeyEvent f2(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
	QApplication::sendEvent(&canvas, &f2);
	QCOMPARE(renamed.value(0).value(0).toString(), QString("uno.pause"));
	// the board itself again, then another element
	click(board()->mapToScene(QPointF(0, board()->runRect().bottom() + 20)));
	QCOMPARE(canvas.selectedArchPart(), QString());
	QCOMPARE(canvas.selectedIds(), QStringList() << "uno");
	click(chip(0));
	canvas.archSelect(QStringList() << "R1");
	QCOMPARE(canvas.selectedArchPart(), QString());
	// kept over an edit and its undo, gone with the timer
	canvas.archSelect(QStringList() << "uno.idle");
	QCOMPARE(canvas.selectedArchPart(), QString("uno.idle"));
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	QVERIFY(editor.setTitle("uno.idle", "Idle", &error));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.idle"));
	QVERIFY(editor.remove("uno.idle", &error));
	QCOMPARE(canvas.selectedArchPart(), QString());
	QCOMPARE(canvas.selectedIds(), QStringList() << "uno");

	// a click on the + selects the board alone, a double click adds; outside a batch the window asks
	// for the id: the document waits
	const int edits = edited.undoStack()->count();
	const QVariant batch = qApp->property("batchMode");
	qApp->setProperty("batchMode", false);
	click(plus());
	QCOMPARE(asked.count(), 0);
	QCOMPARE(canvas.selectedIds(), QStringList() << "uno");
	QCOMPARE(canvas.selectedArchPart(), QString());
	doubleClick(&canvas, plus());
	qApp->setProperty("batchMode", batch);
	QCOMPARE(asked.count(), 1);
	QCOMPARE(asked.first().value(0).toString(), QString("uno"));
	QCOMPARE(asked.first().value(1).toString() + asked.first().value(2).toString(), QString());
	// a double click on a timer renames it
	renamed.clear();
	doubleClick(&canvas, chip(0));
	QCOMPARE(renamed.value(0).value(0).toString(), QString("uno.blink"));
	QCOMPARE(edited.undoStack()->count(), edits);
	// not in a read-only tab, with another tool, in an export, of a platform without timers
	QVERIFY(canvas.archAddsParts());
	canvas.setCurrentTool(ToolType::ArchWire);
	QVERIFY(!canvas.archAddsParts());
	canvas.setCurrentTool(ToolType::Select);
	canvas.setCheckMarksShown(false);
	QVERIFY(!canvas.archAddsParts());
	canvas.setCheckMarksShown(true);
	edited.setReadOnlyFlag(true);
	QVERIFY(!canvas.archAddsParts());
	click(chip(0));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.blink"));
	edited.setReadOnlyFlag(false);
	edited.updateMetainformation(edited.documentIndex(), "platform", "Unknown");
	QCoreApplication::processEvents();
	QVERIFY(canvas.archPartTypes().isEmpty() && !canvas.archAddsParts());
}

// EDIT-ARCH-32: the Properties of the selected timer, its rows off those of the board
void TestArch::test_timer_properties()
{
	CyberiadaSMModel edited(this);
	CyberiadaSMEditorScene canvas(&edited);
	QVERIFY(edited.loadDocument(LAMP));
	canvas.loadScene();
	view->setModel(&edited);
	view->setScene(&canvas);
	auto show = [&](const QString& id) {
		canvas.archSelect(QStringList() << id);
		view->slotElementSelected(edited.elementToIndex(edited.idToElement("uno")));
	};
	show("uno");
	QCOMPARE(row("blink.type"), QString("(no row blink.type)"));
	QCOMPARE(row("ID"), QString("uno"));
	show("uno.blink");
	QCOMPARE(row("ID"), QString("blink"));
	QCOMPARE(row("Title"), QString("Blinking"));
	QCOMPARE(row("Element Type"), QString("countdown"));
	QCOMPARE(row("Board"), QString("uno"));
	QCOMPARE(row("blink.ELAPSED"), QString("event"));
	QVERIFY(!property("Element Type")->isEnabled());
	view->commitArchEdit(property("Title"), "The lamp blinks");
	QCoreApplication::processEvents();
	show("uno.blink");
	view->commitArchEdit(property("Description"), "half a second");
	QCoreApplication::processEvents();
	show("uno.blink");
	view->commitArchEdit(property("ID"), "flash");
	QCoreApplication::processEvents();
	QCOMPARE(canvas.selectedArchPart(), QString("uno.flash"));
	const Cyberiada::ArchElement* uno = static_cast<const Cyberiada::ArchElement*>(edited.idToElement("uno"));
	QCOMPARE(QString::fromStdString(uno->get_record("flash.name")), QString("The lamp blinks"));
	QCOMPARE(QString::fromStdString(uno->get_record("flash.description")), QString("half a second"));
	QCOMPARE(edited.undoStack()->count(), 3);
	// a refusal: the reason, nothing changed
	show("uno.flash");
	view->commitArchEdit(property("ID"), "R1");
	QCoreApplication::processEvents();
	QCOMPARE(view->lastArchError(), QString("the architecture has an element 'R1'"));
	QCOMPARE(edited.undoStack()->count(), 3);
	view->detachModel();
}

static const char* const GLOW = "projects/ports/glow-arch.graphml";

// EDIT-ARCH-33: the hardware blocks, gray until the system uses them
void TestArch::test_components()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(GLOW));
	canvas.loadScene();
	auto board = [&canvas]() { return dynamic_cast<ArchElementItem*>(canvas.getMap().value("uno")); };
	auto hardware = [&board](const QString& id) {
		for (const ArchBoardBlock& block : blocksOf(board(), ArchBoardBlock::Hardware)) if (block.id == id) return block;
		return ArchBoardBlock();
	};
	// the LED is free: its title; the serial port has the name of the programs; the ADC is of no
	// component: neither
	QCOMPARE(blocksOf(board(), ArchBoardBlock::Hardware).size(), 3);
	QVERIFY(!hardware("led13").used && hardware("led13").adds);
	QCOMPARE(hardware("led13").text, QString("LED"));
	QVERIFY(hardware("serial").used && !hardware("serial").adds);
	QCOMPARE(hardware("serial").text, QString("serial"));
	QVERIFY(!hardware(QString()).used && !hardware(QString()).adds);
	// a click selects a gray one too
	const QPointF led = board()->mapToScene(hardware("led13").rect.center());
	mouse(&canvas, QEvent::GraphicsSceneMousePress, led);
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, led);
	QCOMPARE(canvas.selectedArchPart(), QString("uno.led13"));
	QCOMPARE(edited.undoStack()->count(), 0);
	// outside a batch the window is told the component
	QSignalSpy asked(&canvas, &CyberiadaSMEditorScene::archPartRequested);
	QSignalSpy renamed(&canvas, &CyberiadaSMEditorScene::archRenameRequested);
	const QVariant batch = qApp->property("batchMode");
	qApp->setProperty("batchMode", false);
	doubleClick(&canvas, led);
	qApp->setProperty("batchMode", batch);
	QCOMPARE(asked.value(0), QVariantList() << "uno" << "led13" << QString());
	// the batch adds at once, one undo step; the block stays selected
	qApp->setProperty("batchMode", true);
	doubleClick(&canvas, led);
	qApp->setProperty("batchMode", batch);
	QCOMPARE(edited.undoStack()->count(), 1);
	QVERIFY(hardware("led13").used);
	QCOMPARE(hardware("led13").text, QString("led13"));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.led13"));
	// an added one has the name of the platform: no rename
	doubleClick(&canvas, board()->mapToScene(hardware("led13").rect.center()));
	QCOMPARE(renamed.count(), 0);
	QCOMPARE(edited.undoStack()->count(), 1);
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	QVERIFY(editor.remove("uno.serial", &error));
	QVERIFY(!hardware("serial").used);
	const Cyberiada::ArchElement* uno = static_cast<const Cyberiada::ArchElement*>(edited.idToElement("uno"));
	QVERIFY(!uno->has_record("serial.baud"));
	// a setting alone uses it, as the files before the records of the use
	QVERIFY(editor.setParameter("uno", "led13.activeLow", "1", &error));
	QVERIFY(hardware("led13").used);
}

// EDIT-ARCH-34: a port is selected, renamed and added by its pin, a wired one too
void TestArch::test_port_gestures()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(GLOW));
	canvas.loadScene();
	auto board = [&canvas]() { return dynamic_cast<ArchElementItem*>(canvas.getMap().value("uno")); };
	auto pin = [&](const char* name) {
		return board()->mapToScene(canvas.archLayout()->port("uno", name)->pos);
	};
	auto click = [&canvas](const QPointF& at) {
		mouse(&canvas, QEvent::GraphicsSceneMousePress, at);
		mouse(&canvas, QEvent::GraphicsSceneMouseRelease, at);
	};
	QSignalSpy asked(&canvas, &CyberiadaSMEditorScene::archPartRequested);
	QSignalSpy renamed(&canvas, &CyberiadaSMEditorScene::archRenameRequested);
	click(pin("D9"));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.heat"));
	// D5 is stored for its wire: its port still comes first
	click(pin("D5"));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.glow"));
	QCOMPARE(canvas.selectedIds(), QStringList() << "uno");
	// a free pin is selected by its name
	click(pin("A2"));
	QCOMPARE(canvas.selectedArchPart(), QString("uno.A2"));
	const QVariant batch = qApp->property("batchMode");
	qApp->setProperty("batchMode", false);
	doubleClick(&canvas, pin("A2"));
	QCOMPARE(asked.value(0), QVariantList() << "uno" << QString() << "A2");
	doubleClick(&canvas, pin("D5"));
	QCOMPARE(renamed.value(0).value(0).toString(), QString("uno.glow"));
	// a pin without a number takes no port
	doubleClick(&canvas, pin("GND"));
	qApp->setProperty("batchMode", batch);
	QCOMPARE(asked.count(), 1);
	// the pin shows the name of its port, the board has room for it
	const ArchPortPlace* a1 = canvas.archLayout()->port("uno", "A1");
	QCOMPARE(a1->uses, QStringList() << "in15");
	QVERIFY(a1->label().startsWith("A1") && a1->label().endsWith("in15"));
	// the wire stays when the port is removed
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	canvas.archSelect(QStringList() << "uno.glow");
	QVERIFY(editor.remove("uno.glow", &error));
	QVERIFY(edited.idToElement("w1"));
	QVERIFY(canvas.archLayout()->port("uno", "D5")->uses.isEmpty());
	QCOMPARE(canvas.selectedArchPart(), QString());
}

// EDIT-ARCH-33, EDIT-ARCH-34: the Properties of a component, of a port and of a free pin
void TestArch::test_port_properties()
{
	CyberiadaSMModel edited(this);
	CyberiadaSMEditorScene canvas(&edited);
	QVERIFY(edited.loadDocument(GLOW));
	canvas.loadScene();
	view->setModel(&edited);
	view->setScene(&canvas);
	const char* board = "uno";
	auto show = [&](const QString& id) {
		canvas.archSelect(QStringList() << id);
		view->slotElementSelected(edited.elementToIndex(edited.idToElement(board)));
	};
	auto record = [&](const char* name) {
		const Cyberiada::ArchElement* e = static_cast<const Cyberiada::ArchElement*>(edited.idToElement(board));
		return e->has_record(name) ? QString::fromStdString(e->get_record(name)) : QString("-");
	};
	auto commit = [&](const char* name, const QString& value) {
		view->commitArchEdit(property(name), value);
		QCoreApplication::processEvents();
	};
	// the settings of a drawn component are its own rows, not those of the board
	show("uno");
	QCOMPARE(row("serial.baud"), QString("(no row serial.baud)"));
	show("uno.serial");
	QVERIFY(!property("ID")->isEnabled());
	QCOMPARE(row("ID"), QString("serial"));
	QCOMPARE(row("baud"), QString("9600"));
	commit("baud", "115200");
	QCOMPARE(record("serial.baud"), QString("115200"));
	// a gray one: told, not edited
	show("uno.led13");
	QCOMPARE(row("Element Type"), QString("led"));
	QCOMPARE(row("Title"), QString("(no row Title)"));
	QCOMPARE(row("led13.on()"), QString("method"));
	QVERIFY(!property("activeLow (default)")->isEnabled());

	// a port: the use by what the pin can do, the pins by the use, without the taken ones
	show("uno.in15");
	QCOMPARE(row("ID"), QString("in15"));
	QCOMPARE(row("Use"), QString("analog input"));
	QCOMPARE(row("Pin"), QString("A1"));
	QCOMPARE(row("in15.read()"), QString("method, returns int"));
	commit("Pin", "A0");
	QCOMPARE(record("in15.pin"), QString("A0"));
	show("uno.in15");
	commit("Use", "digital-in");
	QCOMPARE(record("in15.type"), QString("digital-in"));
	QCOMPARE(record("in15.name"), QString("The 15 V socket"));
	show("uno.in15");
	QCOMPARE(row("pull (default)"), QString("default: CYB_PULL_NONE"));
	commit("pull (default)", "CYB_PULL_UP");
	QCOMPARE(record("in15.pull"), QString("CYB_PULL_UP"));
	// the parameters of another use are gone with it
	show("uno.in15");
	commit("Use", "analog-in");
	QCOMPARE(record("in15.pull"), QString("-"));
	QCOMPARE(record("in15.pin"), QString("A0"));
	show("uno.in15");
	commit("Pin", "D2");
	QCOMPARE(record("in15.pin"), QString("A0"));
	QVERIFY(!view->lastArchError().isEmpty());

	// a free pin: what it is
	show("uno.A3");
	QCOMPARE(row("ID"), QString("A3"));
	QCOMPARE(row("Number"), QString("17"));
	QVERIFY(row("Capabilities").contains("analog"));

	// the period every PWM output of the micro:bit shares is a setting of its board
	board = "bit";
	QVERIFY(edited.loadDocument("projects/ports/pad-arch.graphml"));
	canvas.loadScene();
	show("bit.fan");
	QCOMPARE(row("pwmPeriodUs (default)"), QString("20000"));
	commit("pwmPeriodUs (default)", "2000");
	QCOMPARE(record("pins.pwmPeriodUs"), QString("2000"));
	show("bit.pump");
	QCOMPARE(row("pwmPeriodUs"), QString("2000"));
	view->detachModel();
}

// EDIT-ARCH-34: New Port: the uses the pin allows, a refusal told in the dialog
void TestArch::test_port_dialog()
{
	QList<PortUse> uses;
	uses << PortUse{ "digital-in", "digital input", "a level", "taken" } << PortUse{ "pwm-out", "PWM output", "a wave", QString() };
	QStringList asked;
	NewPortDialog dialog("D9", "d9", uses, "The pin is of lamp.anode too", [&asked](const QString& id, const QString& use, QString* error) {
		asked << id + " " + use;
		*error = id == "d9" ? "the name is taken" : QString();
		return error->isEmpty();
	});
	QCOMPARE(dialog.id(), QString("d9"));
	// the first one that can be; the other disabled
	QCOMPARE(dialog.use(), QString("pwm-out"));
	QVERIFY(!dialog.findChild<QAbstractButton*>("digital-in")->isEnabled());
	QCOMPARE(dialog.findChild<QLabel*>("portNote")->text(), QString("The pin is of lamp.anode too"));
	QPushButton* add = nullptr;
	for (QPushButton* button : dialog.findChildren<QPushButton*>()) if (button->text() == "Add") add = button;
	QVERIFY(add && add->isEnabled());
	add->click();
	QCOMPARE(dialog.errorText(), QString("the name is taken"));
	QCOMPARE(dialog.result(), int(QDialog::Rejected));
	QLineEdit* id = dialog.findChild<QLineEdit*>("portId");
	id->clear();
	QVERIFY(!add->isEnabled());
	id->setText(" motor ");
	add->click();
	QCOMPARE(dialog.result(), int(QDialog::Accepted));
	QCOMPARE(asked, QStringList() << "d9 pwm-out" << "motor pwm-out");
}

// EDIT-ARCH-33: another platform has another board and other components
void TestArch::test_platform_changed()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(GLOW));
	canvas.loadScene();
	auto components = [&canvas]() {
		QStringList ids;
		for (const BoardHardware& h : canvas.archLayout()->element("uno")->hardware) ids << h.id;
		return ids;
	};
	QCOMPARE(components(), QStringList() << "led13" << "serial" << QString());
	edited.updateMetainformation(edited.documentIndex(), "platform", "MicrobitV1");
	QCoreApplication::processEvents();
	QCOMPARE(components(), QStringList() << QString() << QString() << QString());
	QCOMPARE(canvas.archPartTypes(), QStringList());
	edited.undoStack()->undo();
	QCoreApplication::processEvents();
	QCOMPARE(components().first(), QString("led13"));
}

static const char* const VIEWS = "diagrams/arch-views.graphml";

// EDIT-ARCH-35, EDIT-ARCH-36: one document, one place of a block; what the Devices view leaves out
void TestArch::test_views()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(VIEWS));
	canvas.loadScene();
	QCOMPARE(canvas.archView(), ArchView::Circuit);
	QHash<QString, QRectF> blocks;
	for (const ArchElementPlace& place : canvas.archLayout()->elements()) {
		QVERIFY(!place.hidden);
		blocks.insert(QString::fromStdString(place.element->get_id()), QRectF(place.scene, place.size));
	}
	const QPolygonF bent = canvas.archLayout()->wire("ok:1-uno:D2")->route;
	QVERIFY(canvas.archLayout()->links().isEmpty());
	QSignalSpy changed(&canvas, &CyberiadaSMEditorScene::archViewChanged);
	canvas.setArchView(ArchView::Devices);
	canvas.setArchView(ArchView::Devices);
	QCOMPARE(changed.count(), 1);
	const ArchLayout* layout = canvas.archLayout();
	for (const ArchElementPlace& place : layout->elements()) {
		QCOMPARE(QRectF(place.scene, place.size), blocks.value(QString::fromStdString(place.element->get_id())));
	}
	// the circuit: its elements, the supplies, the wires on them
	for (const char* id : { "R1", "R4", "gnd", "probe", "power", "lamp:cathode-gnd:1", "R1:2-uno:D5", "ok:2-uno:GND",
							"display:VCC-uno:5V" }) {
		QVERIFY2(layout->hidden(id), id);
		QVERIFY2(!canvas.getMap().value(id) || !canvas.getMap().value(id)->isVisible(), id);
	}
	// the parts of the program stay, a port on the divider, a device on no pin, a data link too
	for (const char* id : { "uno", "lamp", "ok", "in15", "host", "spare", "alone", "ok:1-uno:D2", "display:SDA-uno:A4",
							"uno:USB-host:USB" }) {
		QVERIFY2(!layout->hidden(id), id);
		QVERIFY2(canvas.getMap().value(id) && canvas.getMap().value(id)->isVisible(), id);
	}
	QCOMPARE(layout->wire("ok:1-uno:D2")->route, bent);
	// the contacts: of a supply and free beside one the platform asks for hidden, a pin that powers
	// a device not
	auto contacts = [layout](const QString& id) {
		QStringList names;
		for (const ArchPortPlace& port : layout->element(id)->ports) if (!port.hidden) names << port.name;
		return names;
	};
	QCOMPARE(contacts("lamp"), QStringList() << "anode");
	QCOMPARE(contacts("ok"), QStringList() << "1");
	QCOMPARE(contacts("horn"), QStringList() << "IN" << "VCC");
	QCOMPARE(contacts("display"), QStringList() << "SDA" << "SCL");
	QVERIFY(contacts("uno").contains("D7"));
	QVERIFY(!contacts("uno").contains("GND"));
	QVERIFY(!contacts("uno").contains("5V"));
	canvas.setArchView(ArchView::Circuit);
	QCOMPARE(changed.count(), 2);
	QVERIFY(canvas.archLayout()->links().isEmpty());
	QVERIFY(!canvas.archLayout()->hidden("R1"));
	QCOMPARE(edited.undoStack()->count(), 0);
}

// EDIT-ARCH-36: the links computed from the circuit
void TestArch::test_view_links()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(VIEWS));
	canvas.loadScene();
	canvas.setArchView(ArchView::Devices);
	auto links = [&canvas]() {
		QStringList texts;
		for (const ArchNetLink& link : canvas.archLayout()->links()) {
			texts << link.from.text() + " " + link.to.text() + " " + link.through.join("+");
		}
		return texts;
	};
	QCOMPARE(links(), QStringList() << "lamp.anode uno.D5 R1" << "red.anode uno.D6 R2" << "green.anode uno.D6 R3"
			 << "in15.1 uno.A1 " << "alone.anode key.1 R6");
	// from a contact to the other one, orthogonal
	for (const ArchNetLink& link : canvas.archLayout()->links()) {
		QVERIFY(link.route.size() >= 2);
		for (int i = 1; i < link.route.size(); i++) {
			const QPointF step = link.route[i] - link.route[i - 1];
			QVERIFY(qAbs(step.x()) < 1e-3 || qAbs(step.y()) < 1e-3);
		}
	}
	// two of one pin part with a dot
	QCOMPARE(canvas.archLayout()->links()[1].branches.size() + canvas.archLayout()->links()[2].branches.size(), 1);
	// the circuit edited: the links follow
	ArchEditor editor(&edited, ArchElementItem::metrics());
	QString error;
	ArchWireEnd pin;
	QVERIFY(ArchWireEnd::parse("uno.D7", &pin));
	QVERIFY2(editor.rewire("R1:2-uno:D5", false, pin, &error), qPrintable(error));
	QCoreApplication::processEvents();
	QCOMPARE(links().first(), QString("lamp.anode uno.D7 R1"));
	edited.undoStack()->undo();
	QCoreApplication::processEvents();
	// a double click on one opens the Circuit view at what it passes; on one of no part at its wire
	auto middle = [&canvas](int index) {
		const QPolygonF route = canvas.archLayout()->links()[index].route;
		return (route[0] + route[1]) / 2;
	};
	doubleClick(&canvas, middle(0));
	QCOMPARE(canvas.archView(), ArchView::Circuit);
	QCOMPARE(canvas.selectedIds(), QStringList() << "R1");
	canvas.setArchView(ArchView::Devices);
	QVERIFY(canvas.selectedIds().isEmpty());
	doubleClick(&canvas, middle(3));
	QCOMPARE(canvas.selectedIds().size(), 1);
	QVERIFY(canvas.archLayout()->wire(canvas.selectedIds().first()));
}

// EDIT-ARCH-37: the room of the hidden blocks while something is placed
void TestArch::test_view_outlines()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(VIEWS));
	canvas.loadScene();
	const QPointF hidden = canvas.archLayout()->element("R4")->scene;
	// the outline at the border of a hidden block, the only dashed gray item
	auto outlined = [&canvas, hidden]() {
		for (QGraphicsItem* item : canvas.items()) {
			QGraphicsPathItem* path = dynamic_cast<QGraphicsPathItem*>(item);
			if (path && path->isVisible() && path->pen().style() == Qt::DashLine && path->path().boundingRect().contains(hidden)) {
				return true;
			}
		}
		return false;
	};
	canvas.setArchElementType("button");
	canvas.setCurrentTool(ToolType::ArchElement);
	QVERIFY(!outlined());
	canvas.setCurrentTool(ToolType::Select);
	canvas.setArchView(ArchView::Devices);
	QVERIFY(!outlined());
	canvas.setArchElementType("button");
	canvas.setCurrentTool(ToolType::ArchElement);
	QVERIFY(outlined());
	// none in an export
	canvas.setCheckMarksShown(false);
	QVERIFY(!outlined());
	canvas.setCheckMarksShown(true);
	QVERIFY(outlined());
	canvas.setCurrentTool(ToolType::Select);
	QVERIFY(!outlined());
	// a block dragged; none after the release
	const QPointF title = canvas.archLayout()->element("host")->scene - QPointF(0, 30);
	mouse(&canvas, QEvent::GraphicsSceneMousePress, title);
	QVERIFY(!outlined());
	mouse(&canvas, QEvent::GraphicsSceneMouseMove, title + QPointF(0, 40));
	QVERIFY(outlined());
	mouse(&canvas, QEvent::GraphicsSceneMouseRelease, title + QPointF(0, 40));
	QVERIFY(!outlined());
	QCOMPARE(edited.undoStack()->count(), 1);
}

// EDIT-ARCH-37: the tools and the edits of the Devices view
void TestArch::test_view_edits()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(VIEWS));
	canvas.loadScene();
	QVERIFY(canvas.hasTool(ToolType::ArchJunction));
	QVERIFY(canvas.hasArchElement("resistor"));
	// a tool the view has not gives way to Select
	canvas.setCurrentTool(ToolType::ArchJunction);
	canvas.setArchView(ArchView::Devices);
	QCOMPARE(canvas.getCurrentTool(), ToolType::Select);
	QVERIFY(!canvas.hasTool(ToolType::ArchJunction));
	QVERIFY(canvas.hasTool(ToolType::ArchWire));
	for (const char* type : { "resistor", "ground", "power", "socket" }) QVERIFY2(!canvas.hasArchElement(type), type);
	for (const char* type : { "led", "button", "pin", "boundary", "arduino-uno-r3" }) QVERIFY2(canvas.hasArchElement(type), type);
	// a block deleted with its circuit wires, the parts of the circuit left
	ArchEditor editor(&edited, ArchElementItem::metrics(), canvas.archView());
	QString error;
	QVERIFY2(editor.remove("lamp", &error), qPrintable(error));
	QCoreApplication::processEvents();
	QVERIFY(!edited.idToElement("lamp"));
	QVERIFY(!edited.idToElement("lamp:anode-R1:1"));
	QVERIFY(edited.idToElement("R1"));
	QCOMPARE(canvas.archLayout()->links().size(), 4);
	// the view is of the window: it stays after an undo
	edited.undoStack()->undo();
	QCoreApplication::processEvents();
	QCOMPARE(canvas.archView(), ArchView::Devices);
	QCOMPARE(canvas.archLayout()->links().size(), 5);
}

// EDIT-ARCH-35: a hidden item chosen elsewhere
void TestArch::test_view_selection()
{
	CyberiadaSMModel edited(nullptr);
	CyberiadaSMEditorScene canvas(&edited, nullptr);
	QVERIFY(edited.loadDocument(VIEWS));
	canvas.loadScene();
	canvas.setArchView(ArchView::Devices);
	// a drawn one opens nothing
	canvas.archReveal("lamp");
	QCOMPARE(canvas.archView(), ArchView::Devices);
	for (const char* id : { "R1", "R1:2", "R1:2-uno:D5" }) {
		canvas.setArchView(ArchView::Devices);
		canvas.archReveal(id);
		QVERIFY2(canvas.archView() == ArchView::Circuit, id);
	}
}

L4_TEST_MAIN("arch", TestArch)
#include "l4-arch.moc"
