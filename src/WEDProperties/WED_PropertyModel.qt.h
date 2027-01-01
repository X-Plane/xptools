#ifndef WED_PropertyModel_H
#define WED_PropertyModel_H

#include "WED_PropertyEdit.h"
#include <QAbstractTableModel>
#include <QLocale>
#include <string>
#include <vector>

class	IResolver;
class	QWidget;
class	WED_Archive;

// The selected objects as columns, their properties as rows. Keeps IDs and names; values are read when Qt asks. An ID can be of
// something that is gone: then its column is empty.
class WED_PropertyModel : public QAbstractTableModel {
public:
	enum { AllRole = Qt::UserRole };					// setData only: for all columns. An invalid QVariant means the value that is there, also if it can't be edited there.

					WED_PropertyModel(WED_Archive * archive, IResolver * resolver, QWidget * view);	// view: its parent, and for the size of pictures. Is empty until Fill.

	bool			WouldChange(void) const;			// Fill would reset it
	bool			Fill(void);							// false if it is as before, then it does nothing. Not while WED_IsWriting().
	void			Detach(void);						// from WED. All cells are empty from then on, and it has no columns once nothing is being written.

	int				GetID(int column) const				{ return mIDs[column]; }
	const string&	GetName(int row) const				{ return mNames[row]; }
	QModelIndex		Find(int id, const string& name) const;		// invalid if it has no such column or row
	bool			GetCell(const QModelIndex& at, WED_PropertyCell& out) const;	// false if it is empty
	WED_Thing *		GetThing(const QModelIndex& at) const;		// for the length of one call. Null if it is gone.

	int				rowCount(const QModelIndex& parent = QModelIndex()) const override		{ return parent.isValid() ? 0 : int(mNames.size()); }
	int				columnCount(const QModelIndex& parent = QModelIndex()) const override	{ return parent.isValid() ? 0 : int(mIDs.size()); }
	QVariant		data(const QModelIndex& at, int role = Qt::DisplayRole) const override;
	// A string for texts and numbers, an int for choices and roads, a QVariantList of ints for sets: with EditRole. For yes/no a check state, with
	// CheckStateRole. Each also with AllRole. True if something has another value then. False can also mean that another write asks something just now:
	// look at WED_IsWriting() first, and never take false for saved. What comes next is a message of the document, and no dataChanged: in the write
	// the document can close, and views fill this again.
	bool			setData(const QModelIndex& at, const QVariant& value, int role = Qt::EditRole) override;
	Qt::ItemFlags	flags(const QModelIndex& at) const override;
	QVariant		headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:

	void			Collect(vector<int>& ids, vector<string>& names) const;
	WED_Thing *		Fetch(int column) const;

	WED_Archive *	mArchive;							// both null after Detach
	IResolver *		mResolver;
	QWidget *		mView;
	vector<int>		mIDs;
	vector<string>	mNames;
};

QLocale		WED_NumberLocale(void);						// how numbers are typed and read: with a point, and without separators of thousands

#endif
