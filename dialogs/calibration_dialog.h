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

#ifndef CYBERIADA_CALIBRATION_DIALOG
#define CYBERIADA_CALIBRATION_DIALOG

#include <QDialog>
#include <QSharedPointer>
#include <QStringList>

#include "calibration.h"

class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;
class RecordPlot;

// Calibrate... (EDIT-DATA-18, 19): a law, the stretches of the records with the readings of a
// reference, what is found
class CalibrationDialog: public QDialog {
Q_OBJECT
public:
    enum PointColumn { pointRecord = 0, pointRows, pointReference, pointDeviation, pointObserved };
    enum ResultColumn { resultQuantity = 0, resultNow, resultNew, resultColumns };

    // quantity: the calibration is of, its laws alone are offered and its last calibration is
    // continued; empty for all. record: shown first, as a source names it
    CalibrationDialog(const QSharedPointer<CalibrationSource>& source, const QString& quantity, const QString& record,
                      QWidget* parent = nullptr);

    const Calibration& calibration() const { return m_calibration; }
    // the ticked quantities
    QStringList     chosen() const;

    QComboBox*      laws() const { return m_laws; }
    QComboBox*      records() const { return m_records; }
    QTreeWidget*    points() const { return m_points; }
    QTreeWidget*    results() const { return m_results; }
    RecordPlot*     recordPlot() const { return m_recordPlot; }
    RecordPlot*     lawPlot() const { return m_lawPlot; }
    QLabel*         status() const { return m_status; }
    QList<QCheckBox*> found() const { return m_found; }
    QPushButton*    addButton() const { return m_add; }
    QPushButton*    applyButton() const { return m_apply; }
    void            select(int from, int to);

protected:
    void            keyPressEvent(QKeyEvent* event) override;

private slots:
    void            lawChosen();
    void            recordChosen();
    void            stretchChanged();
    void            addPoint();
    void            removePoint();
    void            pointShown();
    void            pointEdited(QTreeWidgetItem* item, int column);

private:
    void            setLaw(int law, const QStringList& found);
    void            fillRecords(const QString& record);
    void            fillPoints();
    void            drawRecord();
    void            drawLaw();
    // the fit, then all that follows from it
    void            calculate();
    void            showPoint(int row);
    QString         unitText(const QString& id) const;
    QString         titleOf(const QString& id) const;
    CalibrationTable shownTable() const;

    QSharedPointer<CalibrationSource> m_source;
    Calibration     m_calibration;
    QList<CalibrationTable> m_tables;
    QComboBox*      m_laws;
    QHBoxLayout*    m_find;
    QList<QCheckBox*> m_found;
    QComboBox*      m_records;
    QLabel*         m_columnLabel;
    // of several observed quantities
    QComboBox*      m_column;
    RecordPlot*     m_recordPlot;
    RecordPlot*     m_lawPlot;
    QSpinBox*       m_from;
    QSpinBox*       m_to;
    QLabel*         m_mean;
    QPushButton*    m_add;
    QPushButton*    m_remove;
    QTreeWidget*    m_points;
    QTreeWidget*    m_results;
    QLabel*         m_status;
    QPushButton*    m_apply;
    // the widgets are being filled, nothing was edited
    bool            m_filling = false;
};

#endif
