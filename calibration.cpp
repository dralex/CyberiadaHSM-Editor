/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The quantities of a law found from the records and the readings of a reference (docs/DATA.md,
 * The calibration)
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

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVector>

#include "calibration.h"
#include "cyberiada_constants.h"
#include "data_edit.h"
#include "si_units.h"
#include "tex_symbol.h"

namespace {

const char* const FORMAT = "Cyberiada-Calibration-0.1";
const char* const FORMAT_NAME = "Cyberiada-Calibration-";
const char* const FILE_NAME = "calibration-";
const char* const FILE_TIME = "yyyy-MM-dd-HHmmss";
const char* const DATA_FOLDER = "data";
// of two calibrations of one second
const int    FIRST_COPY = 2;
// the digits of an uncertainty; its value has the same last one
const int    UNCERTAINTY_DIGITS = 2;
// those of a value without an uncertainty, of a stored number
const int    VALUE_DIGITS = 6;
const int    STORED_DIGITS = 15;
// a direction left by the others smaller than this part of a column tells nothing apart
const double SAME_DIRECTION = 1e-9;
// a scatter smaller than this part of the values is the rounding of the calculation
const double NO_SCATTER = 1e-12;
// a value written and read again
const double SAME_VALUE = 1e-9;
const int    INDENT = 4;

SiUnit baseOf(const SiUnit& unit)
{
    SiUnit base;
    base.dimension = unit.dimension;
    return base;
}

QString stored(double value)
{
    return QString::number(value, 'g', STORED_DIGITS);
}

// the last digit kept, after the point; negative before it
int placesOf(double uncertainty)
{
    return UNCERTAINTY_DIGITS - 1 - int(std::floor(std::log10(uncertainty)));
}

double rounded(double value, int places)
{
    const double power = std::pow(10.0, places);
    // no -0
    return std::round(value * power) / power + 0.0;
}

QString quoted(const QString& text)
{
    // of an array of one text
    QString json = QString::fromUtf8(QJsonDocument(QJsonArray() << text).toJson(QJsonDocument::Compact));
    return json.mid(1, json.size() - 2);
}

QString membersOf(const QMap<QString, double>& values)
{
    QStringList list;
    for (auto v = values.begin(); v != values.end(); ++v) list << quoted(v.key()) + ": " + stored(v.value());
    return "{" + list.join(", ") + "}";
}

QString relative(const QString& file, const QString& path)
{
    return QFileInfo(file).absoluteDir().relativeFilePath(path);
}

} // namespace

// ---------------------------------------------------------------------------- the law

bool CalibrationLaw::isLinear(const QStringList& found, QString* error) const
{
    QSet<QString> unknown;
    for (const QString& id : found) unknown << ids.key(id);
    return expression.isLinear(unknown, error);
}

QStringList CalibrationLaw::quantities() const
{
    QStringList list = ids.values();
    if (!reference.isEmpty()) list << reference;
    return list;
}

QStringList CalibrationLaw::proposed(const QString& quantity) const
{
    QString error;
    if (isLinear(measured, &error)) return measured;
    if (measured.contains(quantity)) return QStringList(quantity);
    return measured.mid(0, 1);
}

double CalibrationMean::error() const
{
    return count > 0 ? deviation / std::sqrt(double(count)) : 0;
}

QString CalibrationResult::text() const
{
    return text(value, hasUncertainty ? uncertainty : 0);
}

QString CalibrationResult::text(double value, double uncertainty)
{
    if (uncertainty <= 0) return QString::number(value, 'g', VALUE_DIGITS);
    const int places = qMax(0, placesOf(uncertainty));
    return QString::number(value, 'f', places) + u8" \u00B1 " + QString::number(uncertainty, 'f', places);
}

QString CalibrationResult::fullText() const
{
    return unit == UNIT_ONE ? text() : text() + " " + unit;
}

// ---------------------------------------------------------------------------- the fit

Calibration::Calibration(const CalibrationLaw& law, const DataModel& model): law(law), found(law.proposed())
{
    for (const QString& id : law.quantities()) {
        const DataQuantity* q = model.quantity(id);
        if (q) units.insert(id, q->unit);
    }
}

double Calibration::toBase(const QString& id, double value) const
{
    const SiUnit unit = SiUnit::read(units.value(id));
    return unit.convert(value, baseOf(unit));
}

double Calibration::fromBase(const QString& id, double value) const
{
    const SiUnit unit = SiUnit::read(units.value(id));
    return baseOf(unit).convert(value, unit);
}

QHash<QString, double> Calibration::values(const QMap<QString, double>& observed) const
{
    QHash<QString, double> values;
    for (auto id = law.ids.begin(); id != law.ids.end(); ++id) {
        if (observed.contains(id.value())) values.insert(id.key(), toBase(id.value(), observed.value(id.value())));
        else if (known.contains(id.value())) values.insert(id.key(), toBase(id.value(), known.value(id.value())));
    }
    return values;
}

bool Calibration::fail(const QString& problem)
{
    m_problem = problem;
    results.clear();
    m_exact.clear();
    return false;
}

bool Calibration::fit()
{
    m_problem.clear();
    results.clear();
    m_exact.clear();
    known.clear();
    for (CalibrationPoint& p : points) p.hasDeviation = false;
    if (!law.problem.isEmpty()) return fail(law.problem);
    if (found.isEmpty()) return fail(tr("choose what to find"));
    for (const QString& id : law.ids) {
        if (found.contains(id) || law.observed.contains(id)) continue;
        if (!law.values.contains(id)) return fail(tr("%1 has no value").arg(id));
        known.insert(id, law.values.value(id));
    }

    // a column per found quantity, a row per point
    QStringList symbols;
    for (const QString& id : found) symbols << law.ids.key(id);
    const int size = found.size();
    QVector<QVector<double>> columns(size);
    QVector<double> rest;
    double squares = 0;
    for (const CalibrationPoint& p : points) {
        QMap<QString, double> observed;
        for (auto m = p.observed.begin(); m != p.observed.end(); ++m) observed.insert(m.key(), m.value().mean);
        LinearForm form;
        QString error;
        if (!law.expression.calculate(values(observed), &form, &error)) return fail(error);
        if (!p.used || !p.hasReference) continue;
        for (int i = 0; i < size; i++) columns[i] << form.parts.value(symbols.at(i));
        const double reference = toBase(law.reference, p.reference);
        rest << reference - form.constant;
        squares += reference * reference;
    }
    const int count = rest.size();
    if (count < size) return fail(tr("the points needed: %1, ready: %2").arg(size).arg(count));

    // the columns made orthogonal one by one: columns = q r
    auto dot = [](const QVector<double>& a, const QVector<double>& b) {
        double sum = 0;
        for (int i = 0; i < a.size(); i++) sum += a.at(i) * b.at(i);
        return sum;
    };
    QVector<QVector<double>> r(size, QVector<double>(size, 0));
    QVector<double> projection(size, 0);
    for (int j = 0; j < size; j++) {
        QVector<double>& column = columns[j];
        const double length = std::sqrt(dot(column, column));
        for (int i = 0; i < j; i++) {
            r[i][j] = dot(columns.at(i), column);
            for (int k = 0; k < count; k++) column[k] -= r[i][j] * columns.at(i).at(k);
        }
        r[j][j] = std::sqrt(dot(column, column));
        if (r[j][j] <= length * SAME_DIRECTION) return fail(tr("the points do not tell %1").arg(found.join(", ")));
        for (double& value : column) value /= r[j][j];
        projection[j] = dot(column, rest);
        for (int k = 0; k < count; k++) rest[k] -= projection[j] * column.at(k);
    }
    // the inverse of r, then the values and the squares of their errors
    QVector<QVector<double>> inverse(size, QVector<double>(size, 0));
    for (int j = 0; j < size; j++) {
        inverse[j][j] = 1 / r[j][j];
        for (int i = j - 1; i >= 0; i--) {
            double sum = 0;
            for (int k = i + 1; k <= j; k++) sum += r[i][k] * inverse[k][j];
            inverse[i][j] = -sum / r[i][i];
        }
    }
    const double left = dot(rest, rest);
    const bool scattered = count > size && std::sqrt(left) > NO_SCATTER * std::sqrt(squares);
    for (int i = 0; i < size; i++) {
        CalibrationResult result;
        result.id = found.at(i);
        result.unit = units.value(result.id);
        const double value = dot(inverse.at(i), projection);
        m_exact.insert(result.id, value);
        result.value = fromBase(result.id, value);
        if (scattered) {
            result.hasUncertainty = true;
            result.uncertainty = fromBase(result.id, std::sqrt(dot(inverse.at(i), inverse.at(i)) * left / (count - size)));
            const int places = placesOf(result.uncertainty);
            result.value = rounded(result.value, places);
            result.uncertainty = rounded(result.uncertainty, places);
        } else {
            result.value = QString::number(result.value, 'g', VALUE_DIGITS).toDouble();
        }
        results << result;
    }
    for (CalibrationPoint& p : points) {
        QMap<QString, double> observed;
        for (auto m = p.observed.begin(); m != p.observed.end(); ++m) observed.insert(m.key(), m.value().mean);
        double value = 0;
        if (!p.hasReference || !calculated(observed, &value)) continue;
        p.hasDeviation = true;
        p.deviation = p.reference - value;
    }
    return true;
}

bool Calibration::calculated(const QMap<QString, double>& observed, double* value) const
{
    QHash<QString, double> all = values(observed);
    for (auto v = m_exact.begin(); v != m_exact.end(); ++v) all.insert(law.ids.key(v.key()), v.value());
    LinearForm form;
    QString error;
    if (m_exact.isEmpty() || !law.expression.calculate(all, &form, &error) || !form.isKnown()) return false;
    *value = fromBase(law.reference, form.constant);
    return true;
}

QStringList Calibration::notices() const
{
    QStringList list;
    if (results.isEmpty()) return list;
    if (!results.first().hasUncertainty) list << tr("no uncertainty: the points have no scatter around the law");
    if (std::none_of(points.begin(), points.end(), [](const CalibrationPoint& p) { return !p.used && p.hasDeviation; })) {
        list << tr("not checked: untick a point to check the law by it");
    }
    if (results.first().hasUncertainty) list << tr("the uncertainty is without the error of the reference instrument");
    return list;
}

bool Calibration::apply(DataEdit& edit, const QList<CalibrationResult>& results, const QString& source)
{
    for (const CalibrationResult& r : results) {
        if (!edit.setQuantity(r.id, "value", r.text()) || !edit.setQuantity(r.id, "source", source)) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------- the file

bool Calibration::isCalibration(const QString& text, const QString& file)
{
    const QFileInfo info(file);
    if (info.fileName().startsWith(FILE_NAME) && info.suffix() == "json") return true;
    return QJsonDocument::fromJson(text.toUtf8()).object().value("format").toString().startsWith(FORMAT_NAME);
}

bool Calibration::isSame(double value, const QString& unit, double kept, const QString& keptUnit)
{
    const SiUnit from = SiUnit::read(keptUnit), to = SiUnit::read(unit);
    if (unit != keptUnit && (!from.isValid() || !to.isValid() || from.dimension != to.dimension)) return false;
    const double was = unit == keptUnit ? kept : from.convert(kept, to);
    return qAbs(value - was) <= SAME_VALUE * qMax(qAbs(value), qAbs(was));
}

const CalibrationResult* Calibration::result(const QString& id) const
{
    for (const CalibrationResult& r : results) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

QString Calibration::text(const QString& file, const QString& description) const
{
    const QString in(INDENT, ' ');
    QStringList rows;
    for (const CalibrationPoint& p : points) {
        QStringList means;
        for (auto m = p.observed.begin(); m != p.observed.end(); ++m) {
            means << QString("%1: {\"mean\": %2, \"deviation\": %3, \"count\": %4}")
                     .arg(quoted(m.key()), stored(m.value().mean), stored(m.value().deviation)).arg(m.value().count);
        }
        QString row = in + in + QString("{\"record\": %1, \"table\": %2, \"rows\": [%3, %4], \"used\": %5,\n")
                      .arg(quoted(p.record)).arg(p.table).arg(p.from).arg(p.to).arg(p.used ? "true" : "false");
        row += in + in + " \"observed\": {" + means.join(", ") + "}";
        if (p.hasReference) row += ",\n" + in + in + " \"reference\": " + stored(p.reference);
        rows << row + "}";
    }
    QStringList values;
    for (const CalibrationResult& r : results) {
        QString value = quoted(r.id) + ": {\"value\": " + stored(r.value);
        if (r.hasUncertainty) value += ", \"uncertainty\": " + stored(r.uncertainty);
        values << in + in + value + ", \"unit\": " + quoted(r.unit) + "}";
    }
    QStringList names;
    for (auto u = units.begin(); u != units.end(); ++u) names << quoted(u.key()) + ": " + quoted(u.value());
    QString page = relative(file, law.law.place.file);
    if (!law.law.place.anchor.isEmpty()) page += '#' + law.law.place.anchor;
    return "{\n" + in + "\"format\": " + quoted(FORMAT) + ",\n" +
           in + "\"data\": " + quoted(relative(file, description)) + ",\n" +
           in + "\"law\": {\"tex\": " + quoted(law.law.tex) + ", \"ontology\": " + quoted(page) + "},\n" +
           in + "\"reference\": " + quoted(law.reference) + ",\n" +
           in + "\"points\": [\n" + rows.join(",\n") + "\n" + in + "],\n" +
           in + "\"known\": " + membersOf(known) + ",\n" +
           in + "\"found\": {\n" + values.join(",\n") + "\n" + in + "},\n" +
           in + "\"units\": {" + names.join(", ") + "}\n}\n";
}

bool Calibration::read(const QString& text, Calibration* calibration, QString* error)
{
    QJsonParseError json;
    const QJsonObject root = QJsonDocument::fromJson(text.toUtf8(), &json).object();
    if (json.error != QJsonParseError::NoError) {
        *error = json.errorString();
        return false;
    }
    if (root.value("format").toString() != FORMAT) {
        *error = tr("its format is not %1").arg(FORMAT);
        return false;
    }
    Calibration c;
    c.law.law.tex = root.value("law").toObject().value("tex").toString();
    c.law.reference = root.value("reference").toString();
    const QJsonObject units = root.value("units").toObject(), known = root.value("known").toObject(),
                      found = root.value("found").toObject();
    for (auto u = units.begin(); u != units.end(); ++u) c.units.insert(u.key(), u.value().toString());
    for (auto k = known.begin(); k != known.end(); ++k) c.known.insert(k.key(), k.value().toDouble());
    for (auto f = found.begin(); f != found.end(); ++f) {
        const QJsonObject o = f.value().toObject();
        CalibrationResult result;
        result.id = f.key();
        result.value = o.value("value").toDouble();
        result.hasUncertainty = o.contains("uncertainty");
        result.uncertainty = o.value("uncertainty").toDouble();
        result.unit = o.value("unit").toString();
        c.results << result;
        c.found << result.id;
    }
    for (const QJsonValue& value : root.value("points").toArray()) {
        const QJsonObject o = value.toObject();
        CalibrationPoint p;
        p.record = o.value("record").toString();
        p.table = o.value("table").toInt(1);
        p.from = o.value("rows").toArray().at(0).toInt();
        p.to = o.value("rows").toArray().at(1).toInt();
        p.used = o.value("used").toBool(true);
        p.hasReference = o.contains("reference");
        p.reference = o.value("reference").toDouble();
        const QJsonObject observed = o.value("observed").toObject();
        for (auto m = observed.begin(); m != observed.end(); ++m) {
            CalibrationMean mean;
            mean.mean = m.value().toObject().value("mean").toDouble();
            mean.deviation = m.value().toObject().value("deviation").toDouble();
            mean.count = m.value().toObject().value("count").toInt();
            p.observed.insert(m.key(), mean);
        }
        c.points << p;
    }
    if (c.law.law.tex.isEmpty() || c.results.isEmpty()) {
        *error = tr("it has no law or no result");
        return false;
    }
    *calibration = c;
    return true;
}

// ---------------------------------------------------------------------------- the source

CalibrationSource::CalibrationSource(const ProjectFiles& project, const ProjectDataFile& description, const Stores& stores):
    m_description(description), m_stores(stores)
{
    ProjectFiles files = project;
    const DataModel& model = description.model;
    m_folder = QFileInfo(description.file).absolutePath();
    QList<QPair<QString, QString>> times;
    for (int i = 0; i < stores.size(); i++) {
        for (const QString& id : stores.at(i)->ids()) {
            Record record;
            QString error;
            if (!stores.at(i)->read(id, &record, &error) || !record.rows()) continue;
            const QString name = i ? stores.at(i)->name() + "/" + id : id;
            for (const RecordTable& t : record.tables()) {
                for (const RecordMeaning& m : t.columns) {
                    if (m.isKnown() && t.rows) m_recorded << m.quantity;
                }
            }
            times << qMakePair(record.value(RECORD_STARTED), name);
            // read again when it is drawn
            record.forgetLines();
            m_read.insert(name, record);
        }
    }
    std::stable_sort(times.begin(), times.end(), [](const QPair<QString, QString>& a, const QPair<QString, QString>& b) {
        return QDateTime::fromString(a.first, Qt::ISODate) > QDateTime::fromString(b.first, Qt::ISODate);
    });
    for (const auto& t : times) m_records << t.second;

    QHash<QString, const DataQuantity*> symbols;
    QSet<QString> named;
    for (const DataQuantity& q : model.quantities()) {
        symbols.insert(texSymbolKey(q.tex), &q);
        named << texSymbolKey(q.tex);
    }
    OntologySymbols pages(files);
    for (const OntologyLaw& written : pages.laws()) {
        CalibrationLaw law;
        law.law = written;
        auto problem = [&law](const QString& text) {
            if (law.problem.isEmpty()) law.problem = text;
        };
        const DataQuantity* reference = symbols.value(texSymbolKey(written.symbol));
        if (reference) law.reference = reference->id;
        else problem(tr("%1 is no quantity").arg(written.symbol));
        QString error;
        if (!TexExpression::read(written.right, named, &law.expression, &error)) problem(error);
        for (const QString& symbol : law.expression.symbols()) {
            const DataQuantity* q = symbols.value(symbol);
            if (!q) {
                problem(tr("%1 is no quantity").arg(law.expression.written(symbol)));
                continue;
            }
            law.ids.insert(symbol, q->id);
            if (q->id == law.reference) problem(tr("%1 is on both sides").arg(q->tex));
            if (q->kind == DATA_KIND_OBSERVED) {
                law.observed << q->id;
                if (!m_recorded.contains(q->id)) problem(tr("no record has a column of %1").arg(q->id));
                continue;
            }
            if (q->computed()) problem(tr("%1 is computed by the programs: it has no value").arg(q->id));
            const ProjectFiles::Value value = files.value(description.file, *q);
            if (value.known) law.values.insert(q->id, value.number);
            if (q->kind == DATA_KIND_MEASURED) law.measured << q->id;
            else if (!value.known) problem(value.message.isEmpty() ? tr("%1 has no value").arg(q->id) : value.message);
        }
        for (const QString& id : law.quantities()) {
            const DataQuantity* q = model.quantity(id);
            if (q && !SiUnit::read(q->unit).isValid()) problem(tr("the unit of %1 is unknown").arg(id));
        }
        if (law.observed.isEmpty()) problem(tr("the law has no observed quantity"));
        if (law.measured.isEmpty()) problem(tr("the law has no measured quantity to find"));
        m_laws << law;
    }
}

int CalibrationSource::law(const QString& tex) const
{
    const QString key = texSymbolKey(tex);
    int found = -1;
    for (int i = 0; i < m_laws.size(); i++) {
        if (m_laws.at(i).law.key() == key) return i;
        if (texSymbolKey(m_laws.at(i).law.symbol) != key || !m_laws.at(i).problem.isEmpty()) continue;
        if (found >= 0) return -1;
        found = i;
    }
    return found;
}

QString CalibrationSource::nameOf(const QString& record) const
{
    // the store left out is the default one
    const QString store = m_stores.isEmpty() ? QString() : m_stores.first()->name() + "/";
    return !store.isEmpty() && record.startsWith(store) ? record.mid(store.size()) : record;
}

const Record* CalibrationSource::record(const QString& name)
{
    auto it = m_read.find(name);
    if (it == m_read.end()) return nullptr;
    if (it->entries().isEmpty()) {
        const int slash = name.indexOf('/');
        for (const QSharedPointer<RecordStore>& store : m_stores) {
            if (slash >= 0 && store->name() != name.left(slash)) continue;
            Record record;
            QString error;
            if (!store->read(name.mid(slash + 1), &record, &error)) return nullptr;
            *it = record;
            break;
        }
    }
    return &it.value();
}

QString CalibrationSource::label(const QString& name) const
{
    const auto it = m_read.constFind(name);
    if (it == m_read.constEnd()) return name;
    const QDateTime started = QDateTime::fromString(it->value(RECORD_STARTED), Qt::ISODate);
    return QFileInfo(it->value(RECORD_PROGRAM)).completeBaseName() + " " + started.toLocalTime().toString("MM-dd HH:mm:ss");
}

QList<CalibrationTable> CalibrationSource::tables(const CalibrationLaw& law) const
{
    QList<CalibrationTable> list;
    for (const QString& name : m_records) {
        const QList<RecordTable> tables = m_read.value(name).tables();
        for (int t = 0; t < tables.size(); t++) {
            QSet<QString> has;
            for (const RecordMeaning& m : tables.at(t).columns) has << m.quantity;
            const bool all = std::all_of(law.observed.begin(), law.observed.end(), [&has](const QString& id) { return has.contains(id); });
            if (!all || !tables.at(t).rows) continue;
            CalibrationTable table;
            table.record = name;
            table.table = t + 1;
            table.rows = tables.at(t).rows;
            list << table;
        }
    }
    return list;
}

bool CalibrationSource::measure(const CalibrationLaw& law, CalibrationPoint* point, QString* error)
{
    point->record = nameOf(point->record);
    const Record* record = this->record(point->record);
    if (!record) {
        *error = tr("no record %1").arg(point->record);
        return false;
    }
    const RecordTable* table = point->table > 0 && point->table <= record->tables().size() ?
                               &record->tables().at(point->table - 1) : nullptr;
    if (!table || point->from < 1 || point->to < point->from || point->to > table->rows) {
        *error = table ? tr("%1: the rows are 1-%2").arg(point->record).arg(table->rows)
                       : tr("%1: no table %2").arg(point->record).arg(point->table);
        return false;
    }
    point->observed.clear();
    for (const QString& id : law.observed) {
        int column = -1;
        for (int c = 0; c < table->columns.size() && column < 0; c++) {
            if (table->columns.at(c).quantity == id) column = c;
        }
        const DataQuantity* q = m_description.model.quantity(id);
        const SiUnit unit = SiUnit::read(q->unit);
        const SiUnit from = column < 0 ? SiUnit() : SiUnit::read(table->columns.at(column).unit);
        if (column < 0 || from.dimension != unit.dimension || !table->columns.at(column).scale) {
            *error = tr("%1 has no column of %2").arg(point->record, id);
            return false;
        }
        QVector<double> values;
        int at = 0, row = 0;
        for (const RecordEntry& e : record->entries()) {
            if (e.kind == RecordEntry::table) {
                at++;
                row = 0;
            }
            if (e.kind != RecordEntry::row || at != point->table || ++row < point->from || row > point->to) continue;
            double value = 0;
            if (!Record::number(e.fields.value(column), &value)) continue;
            values << from.convert(value / table->columns.at(column).scale, unit);
        }
        if (values.isEmpty()) {
            *error = tr("the rows have no values of %1").arg(id);
            return false;
        }
        CalibrationMean mean;
        mean.count = values.size();
        for (double v : values) mean.mean += v / mean.count;
        double squares = 0;
        for (double v : values) squares += (v - mean.mean) * (v - mean.mean);
        if (mean.count > 1) mean.deviation = std::sqrt(squares / (mean.count - 1));
        point->observed.insert(id, mean);
    }
    return true;
}

bool CalibrationSource::previous(const QString& quantity, Calibration* calibration) const
{
    const DataQuantity* q = m_description.model.quantity(quantity);
    if (!q || q->source.isEmpty()) return false;
    QString error;
    const QString text = ProjectFiles().text(ProjectFiles::beside(m_description.file, q->source));
    return Calibration::isCalibration(text, q->source) && Calibration::read(text, calibration, &error);
}

QString CalibrationSource::newFile(const CalibrationLaw& law, const QDateTime& time) const
{
    // the first store with files is the default one
    QString folder = m_folder + "/" + DATA_FOLDER;
    for (const DataStore& store : m_description.model.storesInUse()) {
        if (!store.path.isEmpty()) folder = QDir(m_folder).absoluteFilePath(store.path);
        break;
    }
    QString symbol = texSymbolName(law.law.symbol);
    if (symbol.isEmpty()) symbol = law.reference;
    const QString name = FILE_NAME + symbol + "-" + time.toString(FILE_TIME);
    QString file = name;
    for (int i = FIRST_COPY; QFileInfo::exists(QDir(folder).filePath(file + ".json")); i++) file = name + "-" + QString::number(i);
    return QDir(folder).filePath(file + ".json");
}
