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

#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMap>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

#include "data_model.h"
#include "ontology_symbols.h"
#include "project_files.h"
#include "record.h"
#include "record_store.h"
#include "tex_expression.h"

class DataEdit;

// A law of the ontology with the quantities of its symbols
struct CalibrationLaw {
    OntologyLaw            law;
    // why it cannot be used, empty when it can
    QString                problem;
    // the ids: of the symbol on the left, typed in; of those read in a record; of those that may be found
    QString                reference;
    QStringList            observed;
    QStringList            measured;
    // the values of the constants of the right side that have one, in their units
    QMap<QString, double>  values;
    TexExpression          expression;
    // of the symbols, as they are compared
    QHash<QString, QString> ids;

    // of all its symbols
    QStringList            quantities() const;
    // the law is linear in the quantities; false with the reason
    bool                   isLinear(const QStringList& found, QString* error) const;
    // what is found at first, for the quantity the calibration is of, if any
    QStringList            proposed(const QString& quantity = QString()) const;
};

// the values of a column over the rows of a point
struct CalibrationMean {
    double mean = 0;
    // of the sample; 0 for less than two values
    double deviation = 0;
    int    count = 0;

    // the standard error of the mean
    double error() const;
};

// rows of a record the points of a law are taken from
struct CalibrationTable {
    QString record;
    // from 1
    int     table = 1;
    int     rows = 0;
};

struct CalibrationPoint {
    // as a source names it: [<store>/]<id>
    QString                        record;
    // both from 1, the rows of the table
    int                            table = 1;
    int                            from = 0;
    int                            to = 0;
    // a point that is not used is a check
    bool                           used = true;
    QMap<QString, CalibrationMean> observed;
    bool                           hasReference = false;
    double                         reference = 0;
    // of the reference from the law, after a fit
    bool                           hasDeviation = false;
    double                         deviation = 0;
};

struct CalibrationResult {
    QString id;
    double  value = 0;
    bool    hasUncertainty = false;
    double  uncertainty = 0;
    QString unit;

    // the digits of a value its uncertainty tells
    static QString text(double value, double uncertainty);
    // as the cell of the table takes it: 4.8826 \u00B1 0.0018
    QString text() const;
    // with the unit, when it has one
    QString fullText() const;
};

// The values are in the units of the quantities, the fit is in the base ones. No GUI
class Calibration {
    Q_DECLARE_TR_FUNCTIONS(Calibration)
public:
    Calibration() = default;
    Calibration(const CalibrationLaw& law, const DataModel& model);

    // of a text; false for a file of another format or a broken one
    static bool         read(const QString& text, Calibration* calibration, QString* error);
    // the text tells the format, of any version, or the name of the file is of one
    static bool         isCalibration(const QString& text, const QString& file);
    // of an id as the file keeps it, converted to the unit
    static bool         isSame(double value, const QString& unit, double kept, const QString& keptUnit);
    const CalibrationResult* result(const QString& id) const;
    // file: where it will be, description: the data description
    QString             text(const QString& file, const QString& description) const;

    // the least squares over the used points; false with the reason in problem()
    bool                fit();
    const QString&      problem() const { return m_problem; }
    // what the user is to know of the result
    QStringList         notices() const;
    // the reference by the law, after a fit; nothing for no value there
    bool                calculated(const QMap<QString, double>& observed, double* value) const;
    // the value, the uncertainty and the source of the quantities
    static bool         apply(DataEdit& edit, const QList<CalibrationResult>& results, const QString& source);

    CalibrationLaw           law;
    QStringList              found;
    QList<CalibrationPoint>  points;
    QList<CalibrationResult> results;
    // the known values the result is for
    QMap<QString, double>    known;
    QMap<QString, QString>   units;

private:
    bool                fail(const QString& problem);
    double              toBase(const QString& id, double value) const;
    double              fromBase(const QString& id, double value) const;
    // the known and the observed values by the symbols, in the base units
    QHash<QString, double> values(const QMap<QString, double>& observed) const;

    QString             m_problem;
    // in the base units, not rounded
    QMap<QString, double> m_exact;
};

// What a calibration is made of: the laws of the pages, the records of the stores
class CalibrationSource {
    Q_DECLARE_TR_FUNCTIONS(CalibrationSource)
public:
    typedef QList<QSharedPointer<RecordStore>> Stores;

    // files: with the data of the project read
    CalibrationSource(const ProjectFiles& files, const ProjectDataFile& description, const Stores& stores);

    const ProjectDataFile&       description() const { return m_description; }
    const QList<CalibrationLaw>& laws() const { return m_laws; }
    // by the text of the formula or by the symbol on its left when one usable law has it; -1 for none
    int                          law(const QString& tex) const;
    // as a source names them, the newest first
    const QStringList&           records() const { return m_records; }
    // a name with its store, as the Records tab has it, too
    QString                      nameOf(const QString& record) const;
    // with its rows; nullptr for none
    const Record*                record(const QString& name);
    // "12-13 14:30:05", with the program
    QString                      label(const QString& name) const;
    // the tables with a column of every observed quantity of the law
    QList<CalibrationTable>      tables(const CalibrationLaw& law) const;
    // the means of the observed quantities over the rows; false with the reason
    bool                         measure(const CalibrationLaw& law, CalibrationPoint* point, QString* error);
    // the calibration the source of a quantity names; false for none
    bool                         previous(const QString& quantity, Calibration* calibration) const;
    // a new file beside the records
    QString                      newFile(const CalibrationLaw& law, const QDateTime& time) const;

private:
    void                         readLaws(ProjectFiles& files);

    ProjectDataFile              m_description;
    Stores                       m_stores;
    QList<CalibrationLaw>        m_laws;
    QStringList                  m_records;
    QHash<QString, Record>       m_read;
    // the quantities the records have a column of
    QSet<QString>                m_recorded;
    QString                      m_folder;
};

#endif
