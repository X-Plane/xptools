#include "WED_SearchTable.qt.h"
#include "WED_DialogUtils.qt.h"

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScopedValueRollback>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

#define MAX_COLUMN_CHARS	40		// a wider one can be made so by hand

class WED_SearchTable::Filter : public QSortFilterProxyModel {
public:
	Filter(int search_columns, QObject * parent) : QSortFilterProxyModel(parent), mColumns(search_columns)
	{
		setSortCaseSensitivity(Qt::CaseInsensitive);
	}

	void	Search(const QString& text)
	{
		beginFilterChange();
		mWords = text.simplified().split(' ', Qt::SkipEmptyParts);
		endFilterChange(Direction::Rows);
	}

	bool	IsSearching(void) const		{ return !mWords.isEmpty(); }

	QVariant	data(const QModelIndex& at, int role) const override
	{
		if (role != Qt::DisplayRole && role != Qt::ToolTipRole) return QSortFilterProxyModel::data(at, role);
		const QString text = QSortFilterProxyModel::data(at, Qt::DisplayRole).toString();		// numbers too: the view would put commas in them
		if (role == Qt::DisplayRole) return text.simplified();
		return WED_TextTip(text);
	}

protected:
	bool	filterAcceptsRow(int row, const QModelIndex& parent) const override
	{
		if (mWords.isEmpty()) return true;
		for (int column = 0; column < mColumns; ++column)
		{
			const QString text = sourceModel()->index(row, column, parent).data().toString();
			for (const QString& word : mWords)
				if (text.contains(word, Qt::CaseInsensitive)) return true;
		}
		return false;
	}

	bool	lessThan(const QModelIndex& left, const QModelIndex& right) const override
	{
		const bool empty = left.data().toString().isEmpty();
		if (empty != right.data().toString().isEmpty())
			return empty == (sortOrder() == Qt::DescendingOrder);		// always last. Qt swaps the two when it sorts downwards.
		return QSortFilterProxyModel::lessThan(left, right);
	}

private:
	int			mColumns;
	QStringList	mWords;
};

class SearchList : public QTreeView {
public:
	SearchList(QLineEdit * search) : mSearch(search) { }

	bool	plain = false;				// the double-click: doubleClicked comes for each button and with any key held
	bool	in_key = false;				// one is being handled right now

	void	keyboardSearch(const QString& text) override			// Qt would select the next row that begins with it
	{
		if (text.trimmed().isEmpty()) return;						// Space, which has selected the current row
		mSearch->setFocus();
		mSearch->insert(text);
	}

protected:
	void	keyPressEvent(QKeyEvent * e) override
	{
		QScopedValueRollback now(in_key, true);
		QTreeView::keyPressEvent(e);
	}
	void	mouseDoubleClickEvent(QMouseEvent * e) override
	{
		plain = e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier;
		QTreeView::mouseDoubleClickEvent(e);
	}

private:
	QLineEdit *	mSearch;
};

WED_SearchTable::WED_SearchTable(const QStringList& titles, int search_columns, QWidget * parent) : QWidget(parent),
	mSearch(new QLineEdit), mList(new SearchList(mSearch)), mCount(new QLabel), mRows(new QStandardItemModel(this)), mFilter(new Filter(search_columns, this))
{
	mSearch->setObjectName("search");
	mSearch->setPlaceholderText("Search");
	mSearch->setClearButtonEnabled(true);

	mRows->setHorizontalHeaderLabels(titles);
	mFilter->setSourceModel(mRows);

	mList->setObjectName("list");
	mList->setModel(mFilter);
	mList->setRootIsDecorated(false);
	mList->setUniformRowHeights(true);
	mList->setAllColumnsShowFocus(true);
	mList->setAlternatingRowColors(true);
	mList->setSelectionMode(QAbstractItemView::ExtendedSelection);
	mList->setEditTriggers(QAbstractItemView::NoEditTriggers);
	mList->sortByColumn(0, Qt::AscendingOrder);
	mList->setSortingEnabled(true);

	mCount->setObjectName("count");

	QVBoxLayout * column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->addWidget(mSearch);
	column->addWidget(mList);
	column->addWidget(mCount);
	setFocusProxy(mSearch);
	QObject::connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, mSearch, [this] { mSearch->setFocus(Qt::ShortcutFocusReason); });

	QObject::connect(mSearch, &QLineEdit::textChanged, this, [this](const QString& text)
	{
		// Qt would keep and drop the same rows by itself. But it goes through the whole selection for each group of rows that comes or goes:
		// with tens of thousands selected that took 10 seconds for one letter.
		mSearching = true;
		const vector<int> selected = Selected();
		mList->clearSelection();
		mFilter->Search(text);
		Mark(selected);
		mSearching = false;
		if (Selected() != selected)	Changed(true);
		else						ShowCount();
		QItemSelectionModel * marked = mList->selectionModel();
		if (marked->hasSelection()) mList->scrollTo(marked->isSelected(mList->currentIndex()) ? mList->currentIndex() : QModelIndex(marked->selection().first().topLeft()));
	});
	QObject::connect(mList->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { if (!mSearching) Changed(false); });
	// Not activated: where the desktop opens files with one click, that comes with the first one, so nobody could select several. For Return
	// the dialog has a default button.
	QObject::connect(mList, &QTreeView::doubleClicked, this, [this](const QModelIndex& at)
	{
		if (static_cast<SearchList *>(mList)->plain && mList->selectionModel()->isSelected(at) && chosen) chosen();
	});
	Changed(false);
}

void	WED_SearchTable::SetRows(const vector<QVariantList>& rows)
{
	mFilter->setSourceModel(nullptr);				// else it sorts in each row on its own. This also ends the selection, without a signal.
	mSearch->clear();
	mRows->removeRows(0, mRows->rowCount());
	for (const QVariantList& row : rows)
	{
		QList<QStandardItem *> items;
		for (const QVariant& value : row)
		{
			items << new QStandardItem;
			items.last()->setData(value, Qt::DisplayRole);
		}
		mRows->appendRow(items);
	}
	mFilter->setSourceModel(mRows);

	const int widest = MAX_COLUMN_CHARS * fontMetrics().averageCharWidth();
	for (int column = 0; column < mRows->columnCount(); ++column)
	{
		mList->resizeColumnToContents(column);
		if (mList->columnWidth(column) > widest) mList->setColumnWidth(column, widest);
	}
	Changed(false);
}

vector<int>	WED_SearchTable::Selected(void) const
{
	vector<int> rows;
	for (const QItemSelectionRange& range : mList->selectionModel()->selection())		// selectedRows() takes seconds if there are thousands of them
		for (int row = range.top(); row <= range.bottom(); ++row) rows.push_back(mFilter->mapToSource(mFilter->index(row, 0)).row());
	sort(rows.begin(), rows.end());
	return rows;
}

void	WED_SearchTable::Select(const vector<int>& rows)
{
	mSearch->clear();
	Mark(rows);
	if (rows.empty()) return;
	mList->selectionModel()->setCurrentIndex(mFilter->mapFromSource(mRows->index(rows[0], 0)), QItemSelectionModel::NoUpdate);
	mList->scrollTo(mList->currentIndex());
}

bool	WED_SearchTable::IsInKey(void) const
{
	return static_cast<SearchList *>(mList)->in_key;
}

void	WED_SearchTable::Mark(const vector<int>& rows)
{
	vector<int> shown;
	for (int row : rows)
		if (const QModelIndex at = mFilter->mapFromSource(mRows->index(row, 0)); at.isValid()) shown.push_back(at.row());
	sort(shown.begin(), shown.end());
	QItemSelection all;
	for (size_t n = 0, end; n < shown.size(); n = end)			// neighbours in one range
	{
		for (end = n + 1; end < shown.size() && shown[end] == shown[end - 1] + 1; ) ++end;
		all << QItemSelectionRange(mFilter->index(shown[n], 0), mFilter->index(shown[end - 1], 0));
	}
	mList->selectionModel()->select(all, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
}

void	WED_SearchTable::Changed(bool by_search)
{
	ShowCount();
	if (changed) changed(by_search);
}

void	WED_SearchTable::ShowCount(void)
{
	const QString found = mFilter->IsSearching() ? QString("%1 found, ").arg(mFilter->rowCount()) : QString();
	mCount->setText(found + QString("%1 of %2 selected").arg(Selected().size()).arg(mRows->rowCount()));
}
