/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The ontology pages compared with the data descriptions (docs/DATA.md)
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

#ifndef ONTOLOGY_SYMBOLS_H
#define ONTOLOGY_SYMBOLS_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

#include "markdown_importer.h"
#include "markdown_tools.h"
#include "project_files.h"

class DataEdit;

// a number the text gives a symbol: $T$ = 10 ms
struct OntologyValue {
    // as written, with a point
    QString text;
    double  number = 0;
    // after the point
    int     decimals = 0;
    // of the format, empty for an unknown one
    QString unit;
    QString file;
    int     line = 0;
};

// a place of the pages
struct OntologyPlace {
    QString file;
    // from 1
    int     line = 0;
    int     column = 0;
    // of the section, empty above the first heading
    QString heading;
    QString anchor;

    bool    isValid() const { return !file.isEmpty(); }
};

// a symbol the pages introduce: alone in a formula, or equal to a number there
struct OntologySymbol {
    // as written first
    QString              tex;
    QString              key;
    OntologyPlace        place;
    QList<OntologyValue> values;
    // a formula has it alone on its left
    bool                 law = false;
};

// $U = k N + b$: a formula with one symbol on its left and others on its right
struct OntologyLaw {
    // the whole formula and its right side, as written
    QString       tex;
    QString       right;
    QString       symbol;
    OntologyPlace place;

    QString       key() const;
};

// a difference between the pages and a data description
struct OntologyRow {
    enum Change { section, value, symbol, gone, added };

    Change        change = section;
    // the data description; of a new quantity the first one
    QString       file;
    QString       label;
    // of the quantity, the proposed one of a new
    QString       id;
    // as shown, empty for nothing
    QString       now;
    QString       next;
    // where the pages have it; invalid for gone
    OntologyPlace place;
    // why it cannot be applied, empty when it can
    QString       problem;
    // what is written: the value as its cell takes it, and of a new quantity the rest
    QString       number;
    QString       tex;
    QString       title;
    QString       kind;
    QString       unit;

    // the name of the change
    QString       changeText() const;
    // the section, the file above the first heading
    QString       sectionText() const;
    QString       message() const;
    // before the review
    bool          ticked() const { return change == section && problem.isEmpty(); }

    Q_DECLARE_TR_FUNCTIONS(OntologyRow)
};

// What the ontology pages of a project say of the quantities, and the rows that compare them with
// the data descriptions. No GUI; the pages are read once
class OntologySymbols {
    Q_DECLARE_TR_FUNCTIONS(OntologySymbols)
public:
    // of the `ontology` of a quantity
    struct Link {
        enum State { none, noFile, notMarkdown, noHeading, noSymbol, good };
        State   state = none;
        QString file;
        // the lines of the section with its subsections; 0: to the end
        int     first = 1;
        int     last = 0;
    };

    explicit OntologySymbols(ProjectFiles& files): files(files) { }

    // the pages are read again
    void                  clear();
    // in the order of the pages
    const QList<OntologySymbol>& symbols();
    // in the order of the pages, each once
    const QList<OntologyLaw>& laws();
    Link                  link(const QString& description, const DataQuantity& quantity);

    // the symbols that no quantity has; none while a description cannot be read
    QList<OntologySymbol> undescribed(const QList<ProjectDataFile>& descriptions);
    // the changes, then the new quantities
    QList<OntologyRow>    rows(const QList<ProjectDataFile>& descriptions);

    // a text that is no JSON tells nothing of its quantities
    static bool           isReadable(const DataModel& model) { return !model.format().isEmpty() || !model.quantities().isEmpty(); }
    // the `ontology` of a quantity of the description
    static QString        target(const OntologyPlace& place, const QString& description);
    // what a new quantity lacks; empty for nothing
    static QString        missing(const OntologyRow& row);
    // the rows written into the description they are of; false with the reason in edit.error()
    static bool           apply(DataEdit& edit, const QList<OntologyRow>& rows, const QString& description);

private:
    struct Formula {
        QString tex;
        int     end;
        int     line;
        int     column;
    };
    struct Page {
        QString                file;
        QString                text;
        QList<MarkdownHeading> headings;
        QVector<Formula>       formulas;
    };

    const Page&           page(const QString& file);
    OntologyPlace         placeOf(const Page& page, const Formula& formula) const;
    const OntologySymbol* symbol(const QString& key);
    // where the pages introduce it, else use it
    OntologyPlace         find(const QString& tex);
    void                  quantityRows(const ProjectDataFile& description, const DataQuantity& quantity, QList<OntologyRow>* rows);
    bool                  valueRow(const DataQuantity& quantity, const Link& link, OntologyRow* row);
    // gone and the only new symbol of its section: the symbol has another letter
    void                  renamed(const QList<ProjectDataFile>& descriptions, QList<OntologyRow>* rows, QList<OntologySymbol>* fresh);
    static bool           isInside(const Link& link, const OntologyPlace& place);

    ProjectFiles&         files;
    QHash<QString, Page>  pages;
    QList<OntologySymbol> m_symbols;
    QList<OntologyLaw>    m_laws;
    bool                  m_read = false;
};

#endif
