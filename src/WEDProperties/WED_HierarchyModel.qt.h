#ifndef WED_HierarchyModel_H
#define WED_HierarchyModel_H

#include "WED_PropertyEdit.h"
#include <QAbstractItemModel>
#include <QIcon>
#include <QItemSelection>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

class	IResolver;
class	QWidget;
class	WED_Archive;
class	WED_Thing;

// All things that WED_IsFolder lets one see, as a snapshot of IDs. WED changes the tree first and tells later, so between two calls
// of Fill an ID can be of something that is gone: then its row is empty.
class WED_HierarchyModel : public QAbstractItemModel {
public:
	enum { NameColumn, LockColumn, HideColumn, ColumnCount };

					WED_HierarchyModel(WED_Archive * archive, IResolver * resolver, QWidget * view);	// view: its parent, and for its colors and scale. Is empty until Fill.

	bool			Fill(const QString& search);			// false if it is as before. Else the model was reset.
	bool			IsSearching(void) const				{ return !mSearch.isEmpty(); }
	void			Detach(void);						// from WED. Shows nothing from then on, and calls none of the functions below any more. Has no rows once nothing is being written.
	static const char *	PropertyOf(int column);			// that the column shows

	int				GetID(const QModelIndex& at) const	{ return at.isValid() ? int(at.internalId()) : mWorld; }	// the world's for an invalid one, 0 without a document
	WED_Thing *		GetThing(const QModelIndex& at) const;	// null if it is gone
	bool			GetName(const QModelIndex& at, WED_PropertyCell& out) const;	// false if it is gone or has none
	QModelIndex		Find(int id, int column = NameColumn) const;	// invalid if it has no row, and for the world
	bool			HasRow(int id) const				{ return id != mWorld && GetRow(id); }		// not for the world
	bool			IsFolder(int id) const				{ const Row * r = GetRow(id); return r && r->folder; }
	bool			CanSelect(int id) const				{ const Row * r = GetRow(id); return r && r->hit && id != mWorld; }		// not a folder that a search lists only for what is in it: the rest of that is hidden
	vector<int>		GetFolders(void) const;				// without the world, in no order
	QItemSelection	GetRows(const set<int>& ids) const;	// as few ranges as possible, over all columns. Skips what has no row.
	set<int>		GetIDs(const QItemSelection& rows) const;	// the other way round. Without what can't be selected: Qt's ranges can go over that.

	// They can close the document's window, so nothing here is touched after a call.
	std::function<void(int id, const string& name)>		on_rename;
	std::function<bool(int row, int parent)>			can_drop;		// parent: an ID. row: as in canDropMimeData
	std::function<bool(int row, int parent)>			on_drop;

	QModelIndex		index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
	QModelIndex		parent(const QModelIndex& at) const override;
	int				rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int				columnCount(const QModelIndex& parent = QModelIndex()) const override	{ return ColumnCount; }
	QVariant		data(const QModelIndex& at, int role = Qt::DisplayRole) const override;
	bool			setData(const QModelIndex& at, const QVariant& value, int role = Qt::EditRole) override;
	Qt::ItemFlags	flags(const QModelIndex& at) const override;
	QStringList		mimeTypes(void) const override;
	QMimeData *		mimeData(const QModelIndexList& rows) const override;
	bool			canDropMimeData(const QMimeData * data, Qt::DropAction action, int row, int column, const QModelIndex& parent) const override;
	bool			dropMimeData(const QMimeData * data, Qt::DropAction action, int row, int column, const QModelIndex& parent) override;
	Qt::DropActions	supportedDropActions(void) const override	{ return Qt::MoveAction; }
	// No removeRows, in case someone goes back to Qt's startDrag: that wants to remove the rows that were dragged, but WED has moved them already. Qt's own does nothing.

private:

	struct Row {
		int				parent;
		int				row;
		vector<int>		kids;
		bool			folder;
		bool			hit;					// of the search. Without one all are.
		bool operator==(const Row&) const = default;
	};
	typedef std::unordered_map<int, Row>	RowMap;

	const Row *		GetRow(int id) const				{ auto i = mRows.find(id); return i == mRows.end() ? nullptr : &i->second; }
	bool			Collect(WED_Thing * thing, int parent, int row, RowMap& rows) const;	// false if the search finds nothing in it
	QIcon			GetIcon(int column, int state) const;

	WED_Archive *	mArchive;						// both null after Detach
	IResolver *		mResolver;
	QWidget *		mView;
	QString			mSearch;
	int				mWorld;
	RowMap			mRows;							// with the world
	mutable std::map<std::tuple<int, int, int, double, QRgb, QRgb>, QIcon>	mIcons;	// by the arguments of GetIcon, size, scale and colors
};

#endif
