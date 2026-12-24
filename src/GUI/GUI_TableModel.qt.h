#ifndef GUI_TABLEMODEL_QT_H
#define GUI_TABLEMODEL_QT_H

// WED's table providers as a Qt model. Has Qt headers, so include it only in *.qt.* files.

#include "GUI_Listener.h"

#include <QAbstractTableModel>

class GUI_Broadcaster;
class GUI_TableGeometry;
class GUI_TextTableProvider;
struct GUI_CellContent;

// - `source` sends the GUI_TABLE_* messages, the content ones only after `size` knows the new number of rows. If a second object
//   sends some too, add this model to it as a listener.
// - `cells` and `size` can go first if Detach() is called before. The model never uses `source` again, so that can go at any time.
// - It keeps nothing of the provider: rowCount() and data() always ask.
class GUI_TableModel : public QAbstractTableModel, public GUI_Listener {
public:
	enum { IndentRole = Qt::UserRole, CanDiscloseRole, IsOpenRole, SelectedRole };	// text: DisplayRole; PNG names: DecorationRole

							GUI_TableModel(GUI_TextTableProvider * cells, GUI_TableGeometry * size, GUI_Broadcaster * source, QObject * parent);

	void					Detach(void);			// no rows from now on; for when the provider goes first
	GUI_TextTableProvider *	Provider(void) const	{ return mCells; }
	int						Flip(int row) const		{ return rowCount() - 1 - row; }	// provider rows count from the bottom, Qt rows from the top
	bool					GetContent(const QModelIndex& index, GUI_CellContent& c) const;	// false if there is no such cell (any more)

	int			rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int			columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant	data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
	void		multiData(const QModelIndex& index, QModelRoleDataSpan roles) const override;		// asks the provider once
	void		ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam) override;

private:

	GUI_TextTableProvider *	mCells;
	GUI_TableGeometry *		mSize;
};

#endif
