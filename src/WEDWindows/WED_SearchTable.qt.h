#ifndef WED_SearchTable_H
#define WED_SearchTable_H

#include <QVariant>
#include <QWidget>
#include <functional>

class QLabel;
class QLineEdit;
class QStandardItemModel;
class QTreeView;

// A list with a search field above it and the number of selected rows below, while searching also of those found. Its children are named "search", "list" and "count".
// Letters typed in the list go to the search field, and so does Ctrl+F.
class WED_SearchTable : public QWidget {
public:

	explicit				WED_SearchTable(const QStringList& titles, int search_columns, QWidget * parent = nullptr);		// it searches the first ones

	void					SetRows(const vector<QVariantList>& rows);		// numbers sort as numbers. Clears search and selection, and resets the header
																				// (hidden columns, widths), except for the order that the rows are sorted in.
	QStandardItemModel *	Rows(void)		{ return mRows; }				// to change cells. For more or fewer rows use SetRows.
	QLineEdit *				Search(void)	{ return mSearch; }
	QTreeView *				List(void)		{ return mList; }				// sorts, and shows only what is found: its rows aren't those of Rows()

	vector<int>				Selected(void) const;							// rows of Rows(), ascending, whatever the order on the screen
	void					Select(const vector<int>& rows);				// clears the search first
	bool					IsInKey(void) const;							// for `changed`: a key that was pressed in the list has done it

	std::function<void(bool by_search)>	changed;		// the selection. by_search: only because the search hid rows. Can be empty.
	std::function<void(void)>			chosen;			// a double-click on a selected row, with the left button and no key held. Can be empty.

private:

	class Filter;

	void					Mark(const vector<int>& rows);					// selects those of them that are shown, and no others
	void					Changed(bool by_search);
	void					ShowCount(void);

	QLineEdit *				mSearch;
	QTreeView *				mList;
	QLabel *				mCount;
	QStandardItemModel *	mRows;
	Filter *				mFilter;
	bool					mSearching = false;			// the search is changing right now
};

#endif /* WED_SearchTable_H */
