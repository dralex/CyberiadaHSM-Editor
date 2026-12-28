/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The dialog Calibrate...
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


#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardItemModel>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "calibration_dialog.h"
#include "record_plot.h"
#include "record_series.h"
#include "si_units.h"

// no value
static const QString NO_VALUE = QString(QChar(0x2013));
// the size of a plot and the widths of the columns, in characters
static const int PLOT_WIDTH = 60;
static const int PLOT_HEIGHT = 16;
static const int RECORD_WIDTH = 32;
static const int VALUE_WIDTH = 18;
static const int RESULT_WIDTH = 30;
// the rows of the tables seen at once
static const int POINT_ROWS = 6;
static const int RESULT_ROWS = 3;
// the points the curve of a law is drawn by
static const int CURVE_POINTS = 100;
static const int DEVIATION_DIGITS = 2;
// the colours of the plot of the law: the line, the points, the checks
enum { colorLaw = 0, colorPoints, colorChecks };

static QTreeWidget* makeTable(const QString& name, int rows, QWidget* parent)
{
    QTreeWidget* table = new QTreeWidget(parent);
    table->setObjectName(name);
    table->setRootIsDecorated(false);
    table->setAllColumnsShowFocus(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setMinimumHeight((rows + 1) * table->header()->sizeHint().height() + 2 * table->frameWidth());
    return table;
}

CalibrationDialog::CalibrationDialog(const QSharedPointer<CalibrationSource>& source, const QString& quantity,
                                     const QString& record, QWidget* parent):
    QDialog(parent), m_source(source)
{
    setObjectName("calibrationDialog");
    setWindowTitle(quantity.isEmpty() ? tr("Calibration") : tr("Calibration of %1").arg(quantity));
    const int character = fontMetrics().averageCharWidth(), line = fontMetrics().lineSpacing();

    m_laws = new QComboBox(this);
    m_laws->setObjectName("calibrationLaw");
    QLabel* lawLabel = new QLabel(tr("&Law"), this);
    lawLabel->setBuddy(m_laws);
    m_find = new QHBoxLayout;
    QHBoxLayout* top = new QHBoxLayout;
    top->addWidget(lawLabel);
    top->addWidget(m_laws, 1);
    top->addWidget(new QLabel(tr("Find"), this));
    top->addLayout(m_find);

    m_records = new QComboBox(this);
    m_records->setObjectName("calibrationRecord");
    QLabel* recordLabel = new QLabel(tr("&Record"), this);
    recordLabel->setBuddy(m_records);
    m_column = new QComboBox(this);
    m_column->setObjectName("calibrationColumn");
    m_columnLabel = new QLabel(tr("&Shown"), this);
    m_columnLabel->setBuddy(m_column);
    QHBoxLayout* second = new QHBoxLayout;
    second->addWidget(recordLabel);
    second->addWidget(m_records, 1);
    second->addWidget(m_columnLabel);
    second->addWidget(m_column);

    QSplitter* plots = new QSplitter(Qt::Horizontal, this);
    m_recordPlot = new RecordPlot(plots);
    m_recordPlot->setObjectName("calibrationRecordPlot");
    m_recordPlot->setSelecting(true);
    m_recordPlot->setEmptyText(tr("No record has the columns of the law"));
    m_lawPlot = new RecordPlot(plots);
    m_lawPlot->setObjectName("calibrationLawPlot");
    m_lawPlot->setEmptyText(tr("The points with a reference are drawn here"));
    for (RecordPlot* plot : { m_recordPlot, m_lawPlot }) plot->setMinimumSize(PLOT_WIDTH * character, PLOT_HEIGHT * line);

    m_from = new QSpinBox(this);
    m_from->setObjectName("calibrationFrom");
    m_to = new QSpinBox(this);
    m_to->setObjectName("calibrationTo");
    for (QSpinBox* box : { m_from, m_to }) box->setSpecialValueText(NO_VALUE);
    m_mean = new QLabel(this);
    m_mean->setObjectName("calibrationMean");
    m_add = new QPushButton(tr("&Add Point"), this);
    m_add->setObjectName("calibrationAdd");
    m_remove = new QPushButton(tr("Remo&ve Point"), this);
    m_remove->setObjectName("calibrationRemove");
    QLabel* rowsLabel = new QLabel(tr("Ro&ws"), this);
    rowsLabel->setToolTip(tr("Drag over the plot of the record while the input is steady"));
    rowsLabel->setBuddy(m_from);
    QHBoxLayout* stretch = new QHBoxLayout;
    stretch->addWidget(rowsLabel);
    stretch->addWidget(m_from);
    stretch->addWidget(new QLabel(NO_VALUE, this));
    stretch->addWidget(m_to);
    stretch->addWidget(m_mean, 1);
    stretch->addWidget(m_add);
    stretch->addWidget(m_remove);

    m_points = makeTable("calibrationPoints", POINT_ROWS, this);
    m_results = makeTable("calibrationResults", RESULT_ROWS, this);
    m_results->setHeaderLabels(QStringList() << tr("Quantity") << tr("Now") << tr("Found"));
    m_results->setColumnWidth(resultNow, RESULT_WIDTH * character);
    m_status = new QLabel(this);
    m_status->setObjectName("calibrationStatus");
    m_status->setWordWrap(true);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_apply = buttons->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
    m_apply->setObjectName("calibrationApply");

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(second);
    layout->addWidget(plots, 1);
    layout->addLayout(stretch);
    layout->addWidget(m_points);
    layout->addWidget(m_results);
    layout->addWidget(m_status);
    layout->addWidget(buttons);

    // the laws, the unusable ones gray
    int first = -1;
    for (int i = 0; i < m_source->laws().size(); i++) {
        const CalibrationLaw& law = m_source->laws().at(i);
        if (!quantity.isEmpty() && !law.measured.contains(quantity)) continue;
        const QString page = law.law.place.heading.isEmpty() ? QString() : " " + QString(QChar(0x00B7)) + " " + law.law.place.heading;
        m_laws->addItem(law.law.tex + (law.problem.isEmpty() ? page : " " + NO_VALUE + " " + law.problem), i);
        const int row = m_laws->count() - 1;
        m_laws->setItemData(row, law.problem.isEmpty() ? law.law.tex + page : law.problem, Qt::ToolTipRole);
        if (!law.problem.isEmpty()) qobject_cast<QStandardItemModel*>(m_laws->model())->item(row)->setEnabled(false);
        else if (first < 0) first = i;
    }
    Calibration before;
    const bool continued = !quantity.isEmpty() && m_source->previous(quantity, &before);
    const int law = continued ? m_source->law(before.law.law.tex) : -1;
    const bool usable = law >= 0 && m_laws->findData(law) >= 0 && m_source->laws().at(law).problem.isEmpty();
    m_filling = true;
    if (usable) {
        m_calibration.points = before.points;
        m_calibration.law.reference = before.law.reference;
        setLaw(law, before.found);
    } else if (first >= 0) {
        setLaw(first, m_source->laws().at(first).proposed(quantity));
    } else {
        // no gray one looks chosen
        m_laws->setCurrentIndex(-1);
        m_calibration.law.problem = m_laws->count() ? tr("no law can be used: the list of the laws tells why")
                                  : quantity.isEmpty() ? tr("the ontology has no law")
                                                       : tr("the ontology has no law that finds %1").arg(quantity);
    }
    m_filling = false;
    fillRecords(m_source->nameOf(record));
    fillPoints();
    calculate();

    connect(m_laws, QOverload<int>::of(&QComboBox::activated), this, &CalibrationDialog::lawChosen);
    connect(m_records, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CalibrationDialog::recordChosen);
    connect(m_column, QOverload<int>::of(&QComboBox::activated), this, &CalibrationDialog::drawRecord);
    for (QSpinBox* box : { m_from, m_to }) {
        connect(box, QOverload<int>::of(&QSpinBox::valueChanged), this, &CalibrationDialog::stretchChanged);
    }
    connect(m_recordPlot, &RecordPlot::stretchDragged, this, [this](double from, double to) {
        // the rows under the stretch
        const int rows = shownTable().rows, first = qMax(1, int(std::ceil(from))), last = qMin(rows, int(std::floor(to)));
        if (first <= last) select(first, last);
    });
    connect(m_add, &QPushButton::clicked, this, &CalibrationDialog::addPoint);
    connect(m_remove, &QPushButton::clicked, this, &CalibrationDialog::removePoint);
    connect(m_points, &QTreeWidget::currentItemChanged, this, &CalibrationDialog::pointShown);
    connect(m_points, &QTreeWidget::itemChanged, this, &CalibrationDialog::pointEdited);
    connect(m_points, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) { m_points->editItem(item, pointReference); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void CalibrationDialog::keyPressEvent(QKeyEvent* event)
{
    // Return ends the cell of a reference, it does not apply
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) event->accept();
    else if (event->key() == Qt::Key_Delete && m_points->hasFocus()) removePoint();
    else QDialog::keyPressEvent(event);
}

QString CalibrationDialog::unitText(const QString& id) const
{
    const QString unit = m_calibration.units.value(id);
    return unit == UNIT_ONE ? QString() : unit;
}

QString CalibrationDialog::titleOf(const QString& id) const
{
    return unitText(id).isEmpty() ? id : id + ", " + unitText(id);
}

CalibrationTable CalibrationDialog::shownTable() const
{
    return m_tables.value(m_records->currentIndex());
}

// ---------------------------------------------------------------------------- the law

void CalibrationDialog::lawChosen()
{
    const int law = m_laws->currentData().toInt();
    if (m_source->laws().at(law).law.key() == m_calibration.law.law.key()) return;
    const QString record = shownTable().record;
    setLaw(law, m_source->laws().at(law).proposed());
    fillRecords(record);
    fillPoints();
    calculate();
}

void CalibrationDialog::setLaw(int law, const QStringList& found)
{
    const QList<CalibrationPoint> points = m_calibration.points;
    const QString reference = m_calibration.law.reference;
    m_calibration = Calibration(m_source->laws().at(law), m_source->description().model);
    m_calibration.found = found;
    m_laws->setCurrentIndex(m_laws->findData(law));
    for (CalibrationPoint p : points) {
        // the means of a record that is gone are kept while they are enough
        QString error;
        CalibrationPoint measured = p;
        if (m_source->measure(m_calibration.law, &measured, &error)) {
            p = measured;
        } else if (!std::all_of(m_calibration.law.observed.begin(), m_calibration.law.observed.end(),
                                [&p](const QString& id) { return p.observed.contains(id); })) {
            continue;
        }
        // the readings are of another quantity
        if (reference != m_calibration.law.reference) p.hasReference = false;
        m_calibration.points << p;
    }
    qDeleteAll(m_found);
    m_found.clear();
    for (const QString& id : m_calibration.law.measured) {
        QCheckBox* box = new QCheckBox(id, this);
        box->setObjectName("calibrationFind_" + id);
        box->setChecked(found.contains(id));
        connect(box, &QCheckBox::toggled, this, [this]() {
            m_calibration.found.clear();
            for (int i = 0; i < m_found.size(); i++) {
                if (m_found.at(i)->isChecked()) m_calibration.found << m_calibration.law.measured.at(i);
            }
            calculate();
        });
        m_find->addWidget(box);
        m_found << box;
    }
}

// ---------------------------------------------------------------------------- the record

void CalibrationDialog::fillRecords(const QString& record)
{
    m_filling = true;
    m_records->clear();
    m_column->clear();
    m_tables = m_calibration.law.law.tex.isEmpty() ? QList<CalibrationTable>() : m_source->tables(m_calibration.law);
    for (const CalibrationTable& t : m_tables) {
        QString text = m_source->label(t.record);
        if (t.table > 1) text += " " + tr("(table %1)").arg(t.table);
        m_records->addItem(text);
        m_records->setItemData(m_records->count() - 1, t.record, Qt::ToolTipRole);
        if (t.record == record && shownTable().record != record) m_records->setCurrentIndex(m_records->count() - 1);
    }
    for (const QString& id : m_calibration.law.observed) m_column->addItem(titleOf(id), id);
    m_columnLabel->setVisible(m_column->count() > 1);
    m_column->setVisible(m_column->count() > 1);
    m_records->setEnabled(!m_tables.isEmpty());
    m_filling = false;
    recordChosen();
}

void CalibrationDialog::recordChosen()
{
    if (m_filling) return;
    m_filling = true;
    const int rows = shownTable().rows;
    for (QSpinBox* box : { m_from, m_to }) {
        box->setRange(0, rows);
        box->setValue(0);
        box->setEnabled(rows > 0);
    }
    m_filling = false;
    drawRecord();
    stretchChanged();
}

void CalibrationDialog::drawRecord()
{
    const CalibrationTable shown = shownTable();
    PlotOptions options;
    options.y = m_column->currentData().toString();
    QList<PlotSource> sources;
    PlotSource source;
    source.id = shown.record;
    source.name = m_records->currentText();
    source.record = m_source->record(shown.record);
    source.table = shown.table;
    if (source.record) sources << source;
    m_recordPlot->setPlot(Plot::make(sources, options, m_source->description().model));
}

void CalibrationDialog::select(int from, int to)
{
    m_filling = true;
    m_from->setValue(from);
    m_to->setValue(to);
    m_filling = false;
    stretchChanged();
}

void CalibrationDialog::stretchChanged()
{
    if (m_filling) return;
    const CalibrationTable shown = shownTable();
    // the edges are between the rows
    auto stretchOf = [](int from, int to) { return RecordPlot::Stretch(from - 0.5, to + 0.5); };
    QList<RecordPlot::Stretch> stretches;
    for (const CalibrationPoint& p : m_calibration.points) {
        if (p.record == shown.record && p.table == shown.table) stretches << stretchOf(p.from, p.to);
    }
    CalibrationPoint point;
    point.record = shown.record;
    point.table = shown.table;
    point.from = m_from->value();
    point.to = m_to->value();
    const bool selected = point.from > 0 && point.to >= point.from;
    m_recordPlot->setStretches(stretches, selected ? stretchOf(point.from, point.to) : RecordPlot::Stretch());
    QString error;
    const bool measured = selected && m_source->measure(m_calibration.law, &point, &error);
    QStringList means;
    for (const QString& id : m_calibration.law.observed) {
        if (!measured) break;
        const CalibrationMean mean = point.observed.value(id);
        means << QString("%1 = %2 %3").arg(id, CalibrationResult::text(mean.mean, mean.error()), unitText(id)).trimmed();
    }
    m_mean->setText(measured ? means.join(", ") : selected ? error : tr("drag over the plot to select steady rows"));
    m_add->setEnabled(measured);
}

// ---------------------------------------------------------------------------- the points

void CalibrationDialog::fillPoints()
{
    m_filling = true;
    m_points->clear();
    QStringList titles;
    titles << tr("Record") << tr("Rows") << titleOf(m_calibration.law.reference)
           << tr("Deviation") + (unitText(m_calibration.law.reference).isEmpty() ? QString() : ", " + unitText(m_calibration.law.reference));
    for (const QString& id : m_calibration.law.observed) titles << titleOf(id);
    m_points->setColumnCount(titles.size());
    m_points->setHeaderLabels(titles);
    // the observed ones before the reference typed in
    for (int i = 0; i < m_calibration.law.observed.size(); i++) {
        m_points->header()->moveSection(m_points->header()->visualIndex(pointObserved + i), pointReference + i);
    }
    const int character = fontMetrics().averageCharWidth();
    for (int c = 0; c < titles.size(); c++) m_points->setColumnWidth(c, (c == pointRecord ? RECORD_WIDTH : VALUE_WIDTH) * character);
    for (const CalibrationPoint& p : m_calibration.points) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_points);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
        item->setText(pointRecord, m_source->label(p.record) + (p.table > 1 ? " " + tr("(table %1)").arg(p.table) : QString()));
        item->setToolTip(pointRecord, p.record);
        item->setText(pointRows, QString("%1-%2").arg(p.from).arg(p.to));
        for (int i = 0; i < m_calibration.law.observed.size(); i++) {
            const CalibrationMean mean = p.observed.value(m_calibration.law.observed.at(i));
            item->setText(pointObserved + i, CalibrationResult::text(mean.mean, mean.error()));
            item->setToolTip(pointObserved + i, tr("%1 rows, deviation %2").arg(mean.count).arg(mean.deviation));
        }
    }
    m_filling = false;
}

void CalibrationDialog::addPoint()
{
    CalibrationPoint p;
    p.record = shownTable().record;
    p.table = shownTable().table;
    p.from = m_from->value();
    p.to = m_to->value();
    QString error;
    if (!m_source->measure(m_calibration.law, &p, &error)) return;
    m_calibration.points << p;
    fillPoints();
    calculate();
    // the reading is typed at once
    QTreeWidgetItem* item = m_points->topLevelItem(m_calibration.points.size() - 1);
    m_points->setCurrentItem(item);
    m_points->setFocus();
    m_points->editItem(item, pointReference);
}

void CalibrationDialog::removePoint()
{
    const int row = m_points->indexOfTopLevelItem(m_points->currentItem());
    if (row < 0) return;
    m_calibration.points.removeAt(row);
    fillPoints();
    calculate();
    if (!m_calibration.points.isEmpty()) m_points->setCurrentItem(m_points->topLevelItem(qMin(row, m_calibration.points.size() - 1)));
}

void CalibrationDialog::pointShown()
{
    const int row = m_points->indexOfTopLevelItem(m_points->currentItem());
    m_remove->setEnabled(row >= 0);
    if (m_filling || row < 0) return;
    const CalibrationPoint p = m_calibration.points.at(row);
    for (int i = 0; i < m_tables.size(); i++) {
        if (m_tables.at(i).record != p.record || m_tables.at(i).table != p.table) continue;
        m_records->setCurrentIndex(i);
        select(p.from, p.to);
    }
}

void CalibrationDialog::pointEdited(QTreeWidgetItem* item, int column)
{
    if (m_filling) return;
    CalibrationPoint& p = m_calibration.points[m_points->indexOfTopLevelItem(item)];
    QString refused;
    if (column == pointRecord) {
        p.used = item->checkState(pointRecord) == Qt::Checked;
    } else if (column == pointReference) {
        const QString text = item->text(pointReference).trimmed();
        double value = 0;
        if (text.isEmpty()) p.hasReference = false;
        else if (!Record::number(text, &value)) refused = tr("not a number: %1").arg(text);
        else {
            p.reference = value;
            p.hasReference = true;
        }
    }
    calculate();
    if (!refused.isEmpty()) m_status->setText(refused);
}

// ---------------------------------------------------------------------------- the result

QStringList CalibrationDialog::chosen() const
{
    QStringList list;
    for (int i = 0; i < m_calibration.results.size(); i++) {
        if (m_results->topLevelItem(i)->checkState(resultQuantity) == Qt::Checked) list << m_calibration.results.at(i).id;
    }
    return list;
}

void CalibrationDialog::calculate()
{
    const bool ok = m_calibration.fit();
    m_filling = true;
    for (int i = 0; i < m_calibration.points.size(); i++) showPoint(i);
    m_results->clear();
    for (const CalibrationResult& r : m_calibration.results) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_results);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(resultQuantity, Qt::Checked);
        item->setText(resultQuantity, r.id);
        const DataQuantity* q = m_source->description().model.quantity(r.id);
        CalibrationResult now;
        now.unit = r.unit;
        if (q && q->hasValue) {
            now.value = q->value;
            now.hasUncertainty = q->hasUncertainty;
            now.uncertainty = q->uncertainty;
        }
        item->setText(resultNow, q && q->hasValue ? now.fullText() : NO_VALUE);
        item->setText(resultNew, r.fullText());
    }
    m_filling = false;
    m_status->setText(ok ? m_calibration.notices().join('\n') : m_calibration.problem());
    m_apply->setEnabled(ok);
    m_remove->setEnabled(m_points->currentItem());
    drawLaw();
    stretchChanged();
}

void CalibrationDialog::showPoint(int row)
{
    const CalibrationPoint& p = m_calibration.points.at(row);
    QTreeWidgetItem* item = m_points->topLevelItem(row);
    // no tick before the reading
    if (p.hasReference) item->setCheckState(pointRecord, p.used ? Qt::Checked : Qt::Unchecked);
    else item->setData(pointRecord, Qt::CheckStateRole, QVariant());
    item->setText(pointReference, p.hasReference ? QString::number(p.reference) : QString());
    item->setText(pointDeviation, p.hasDeviation ? QString::number(p.deviation, 'g', DEVIATION_DIGITS) : QString());
}

void CalibrationDialog::drawLaw()
{
    // of one variable, else there is no axis for it
    const bool drawn = m_calibration.law.observed.size() == 1;
    m_lawPlot->setVisible(drawn);
    if (!drawn) return;
    const QString x = m_calibration.law.observed.first(), y = m_calibration.law.reference;
    const DataModel& model = m_source->description().model;
    auto axisOf = [this, &model](const QString& id) {
        PlotAxis axis;
        axis.key = id;
        axis.unit = unitText(id);
        if (const DataQuantity* q = model.quantity(id)) {
            axis.tex = q->tex;
            axis.title = q->title;
        }
        return axis;
    };
    Plot plot;
    plot.options.x = x;
    plot.options.y = y;
    plot.x = axisOf(x);
    plot.y = axisOf(y);
    PlotSeries law, points, checks;
    law.name = tr("the law");
    law.color = colorLaw;
    points.name = tr("the points");
    points.color = colorPoints;
    checks.name = tr("the checks");
    checks.color = colorChecks;
    points.isPoints = checks.isPoints = true;
    for (const CalibrationPoint& p : m_calibration.points) {
        if (p.hasReference) (p.used ? points : checks).add(QPointF(p.observed.value(x).mean, p.reference));
    }
    double from = 0, to = 0;
    bool first = true;
    for (const PlotSeries* s : { &points, &checks }) {
        if (!s->count) continue;
        from = first ? s->min.x() : qMin(from, s->min.x());
        to = first ? s->max.x() : qMax(to, s->max.x());
        first = false;
    }
    for (int i = 0; !first && i <= CURVE_POINTS; i++) {
        QMap<QString, double> observed;
        double value = 0;
        observed.insert(x, from + (to - from) * i / CURVE_POINTS);
        if (m_calibration.calculated(observed, &value)) law.add(QPointF(observed.value(x), value));
    }
    for (const PlotSeries& s : { law, points, checks }) {
        if (s.count) plot.series << s;
    }
    m_lawPlot->setPlot(plot);
}
