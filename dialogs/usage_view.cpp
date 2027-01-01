/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The use of the models on the Models page
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <QComboBox>
#include <QDate>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "llm_usage.h"
#include "plugin_registry.h"
#include "usage_view.h"

#define PRICE_TOKENS    1e6
#define COST_DIGITS     2
#define ROWS_SHOWN      7
#define WEEK_DAYS       7

namespace {

enum Column { columnName, columnRequests, columnInput, columnCached, columnOutput, columnCost, columnCount };
enum Period { periodToday, periodWeek, periodMonth, periodYear, periodAll };

QDate beginning(int period)
{
    const QDate today = QDate::currentDate();
    switch (period) {
    case periodToday: return today;
    case periodWeek: return today.addDays(1 - WEEK_DAYS);
    case periodMonth: return QDate(today.year(), today.month(), 1);
    case periodYear: return QDate(today.year(), 1, 1);
    default: return QDate();
    }
}

double costOf(const LlmSpent& spent, const LlmProfile& p)
{
    // without a price of its own the cache costs as the rest
    const double cached = p.priceCached > 0 ? p.priceCached : p.priceInput;
    return ((spent.input - spent.cached) * p.priceInput + spent.cached * cached + spent.output * p.priceOutput) /
        PRICE_TOKENS;
}

QString sourceName(const QString& source)
{
    if (source == LLM_USAGE_ASSISTANT) return UsageView::tr("Assistant");
    for (const PluginEntry& entry: PluginRegistry::instance().entries()) {
        if (entry.descriptor.id == source && entry.status != PluginEntry::statusShadowed) return entry.descriptor.name;
    }
    return source;
}

} // namespace

UsageView::UsageView(QWidget* parent): QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout* top = new QHBoxLayout();
    layout->addLayout(top);
    top->addWidget(new QLabel(tr("The use of the models"), this));
    m_period = new QComboBox(this);
    m_period->setObjectName("usagePeriodBox");
    m_period->addItems(QStringList() << tr("Today") << tr("The last 7 days") << tr("This month") << tr("This year")
                                     << tr("All the time"));
    m_period->setCurrentIndex(periodMonth);
    top->addWidget(m_period);
    top->addStretch(1);
    m_reset = new QPushButton(tr("Reset..."), this);
    m_reset->setObjectName("usageResetButton");
    m_reset->setAutoDefault(false);
    top->addWidget(m_reset);
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("usageTree");
    m_tree->setHeaderLabels(QStringList() << tr("Model") << tr("Requests") << tr("Tokens in") << tr("of them cached")
                                          << tr("Tokens out") << tr("Cost"));
    m_tree->headerItem()->setToolTip(columnCached, tr("The part of the input the server read from its cache"));
    m_tree->headerItem()->setToolTip(columnCost, tr("By the prices of the profile, in their currency"));
    m_tree->setSelectionMode(QAbstractItemView::NoSelection);
    m_tree->header()->setStretchLastSection(false);
    for (int i = 0; i < columnCount; i++) {
        m_tree->header()->setSectionResizeMode(i, i == columnName ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
        if (i != columnName) m_tree->headerItem()->setTextAlignment(i, Qt::AlignRight | Qt::AlignVCenter);
    }
    m_tree->setMinimumHeight(m_tree->fontMetrics().height() * ROWS_SHOWN);
    layout->addWidget(m_tree, 1);
    m_note = new QLabel(this);
    m_note->setObjectName("usageNote");
    m_note->setWordWrap(true);
    layout->addWidget(m_note);
    connect(m_period, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { fill(); });
    connect(m_reset, &QPushButton::clicked, this, &UsageView::reset);
}

void UsageView::setProfiles(const QList<LlmProfile>& profiles)
{
    m_profiles = profiles;
    fill();
}

const LlmProfile* UsageView::profileOf(const QString& server, const QString& model) const
{
    for (const LlmProfile& p: m_profiles) {
        if (p.hasPrices() && p.model == model && LlmUsage::serverOf(p.url) == server) return &p;
    }
    return nullptr;
}

// whole: every part of the sum has its price
void UsageView::setNumbers(QTreeWidgetItem* item, const LlmSpent& spent, double cost, bool known, bool whole)
{
    const QLocale locale;
    item->setText(columnRequests, locale.toString(spent.requests));
    item->setText(columnInput, locale.toString(spent.input));
    item->setText(columnCached, locale.toString(spent.cached));
    item->setText(columnOutput, locale.toString(spent.output));
    if (known) item->setText(columnCost, locale.toString(cost, 'f', COST_DIGITS) + (whole ? "" : "+"));
    for (int i = columnRequests; i < columnCount; i++) item->setTextAlignment(i, Qt::AlignRight | Qt::AlignVCenter);
}

void UsageView::fill()
{
    m_tree->clear();
    QList<LlmUsageRow> rows;
    const bool read = LlmUsage::list(beginning(m_period->currentIndex()), &rows);
    // by the server and the model, then by the asker
    QMap<QPair<QString, QString>, QMap<QString, LlmSpent>> models;
    for (const LlmUsageRow& r: rows) models[qMakePair(r.model, r.server)][r.source].add(r.spent);
    LlmSpent all;
    double cost = 0;
    bool known = false, whole = true;
    for (auto m = models.constBegin(); m != models.constEnd(); ++m) {
        const LlmProfile* p = profileOf(m.key().second, m.key().first);
        QTreeWidgetItem* item = new QTreeWidgetItem(m_tree);
        item->setText(columnName, tr("%1 at %2").arg(m.key().first, m.key().second));
        LlmSpent total;
        for (auto s = m.value().constBegin(); s != m.value().constEnd(); ++s) {
            QTreeWidgetItem* child = new QTreeWidgetItem(item);
            child->setText(columnName, sourceName(s.key()));
            setNumbers(child, s.value(), p ? costOf(s.value(), *p) : 0, p, true);
            total.add(s.value());
        }
        setNumbers(item, total, p ? costOf(total, *p) : 0, p, true);
        item->setExpanded(true);
        all.add(total);
        if (p) cost += costOf(total, *p);
        known = known || p;
        whole = whole && p;
    }
    if (!models.isEmpty()) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_tree);
        item->setText(columnName, tr("Total"));
        setNumbers(item, all, cost, known, whole);
        QFont bold = m_tree->font();
        bold.setBold(true);
        for (int i = 0; i < columnCount; i++) item->setFont(i, bold);
    }
    QStringList notes;
    if (!read) notes << tr("%1 cannot be read, nothing is counted").arg(LlmUsage::file());
    else if (models.isEmpty()) notes << tr("Nothing was asked in this time.");
    if (all.uncounted) notes << tr("The servers did not tell the tokens of %n request(s).", nullptr, int(all.uncounted));
    if (known && !whole) notes << tr("+: some models have no prices.");
    m_note->setText(notes.join(' '));
    m_note->setVisible(!notes.isEmpty());
    m_reset->setEnabled(!read || LlmUsage::hasRows());
}

void UsageView::reset()
{
    if (QMessageBox::question(this, tr("The use of the models"),
                              tr("Delete the statistics of all the models, of all the time?")) != QMessageBox::Yes) {
        return;
    }
    if (!LlmUsage::reset()) {
        QMessageBox::warning(this, tr("The use of the models"), tr("%1 cannot be deleted").arg(LlmUsage::file()));
    }
    fill();
}
