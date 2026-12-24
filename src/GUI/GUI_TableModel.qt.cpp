#include "GUI_TableModel.qt.h"
#include "GUI_Messages.h"
#include "GUI_TextTable.h"

GUI_TableModel::GUI_TableModel(GUI_TextTableProvider * cells, GUI_TableGeometry * size, GUI_Broadcaster * source, QObject * parent) :
	QAbstractTableModel(parent), mCells(cells), mSize(size)
{
	source->AddListener(this);
}

void	GUI_TableModel::Detach(void)
{
	beginResetModel();
	mCells = nullptr;
	mSize = nullptr;
	endResetModel();
}

int		GUI_TableModel::rowCount(const QModelIndex& parent) const
{
	return mSize && !parent.isValid() ? mSize->GetRowCount() : 0;
}

int		GUI_TableModel::columnCount(const QModelIndex& parent) const
{
	return mSize && !parent.isValid() ? mSize->GetColCount() : 0;
}

bool	GUI_TableModel::GetContent(const QModelIndex& index, GUI_CellContent& c) const
{
	if (!index.isValid() || index.row() >= rowCount() || index.column() >= columnCount()) return false;
	mCells->GetCellContent(index.column(), Flip(index.row()), c);
	return true;
}

QVariant	GUI_TableModel::data(const QModelIndex& index, int role) const
{
	QModelRoleData d(role);
	multiData(index, d);
	return d.data();
}

void	GUI_TableModel::multiData(const QModelIndex& index, QModelRoleDataSpan roles) const
{
	GUI_CellContent c{};			// providers don't set all of it
	enum { not_asked, none, valid } state = not_asked;
	for (QModelRoleData& d : roles)
	{
		d.clearData();
		switch(d.role()) {
		case Qt::DisplayRole:
		case Qt::ToolTipRole:
		case Qt::DecorationRole:
		case IndentRole:
		case CanDiscloseRole:
		case IsOpenRole:
		case SelectedRole:
			break;
		default:
			continue;
		}
		if (state == not_asked) state = GetContent(index, c) ? valid : none;
		if (state == none) continue;
		switch(d.role()) {
		case Qt::DisplayRole:
		case Qt::ToolTipRole:
			if (!c.string_is_resource && c.content_type != gui_Cell_Disclose && c.content_type != gui_Cell_CheckBox)
				d.setData(QString::fromStdString(c.text_val));
			break;
		case Qt::DecorationRole:
			if (c.string_is_resource) d.setData(QString::fromStdString(c.text_val));		// can be several, with commas between them
			break;
		case IndentRole:		d.setData(c.indent_level);			break;
		case CanDiscloseRole:	d.setData(c.can_disclose != 0);		break;
		case IsOpenRole:		d.setData(c.is_disclosed != 0);		break;
		case SelectedRole:		d.setData(c.is_selected != 0);		break;
		}
	}
}

void	GUI_TableModel::ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam)
{
	if (!mCells) return;
	switch(inMsg) {
	case GUI_TABLE_CONTENT_RESIZED:
		beginResetModel();
		endResetModel();
		break;
	case GUI_TABLE_CONTENT_CHANGED:
		{
			const int rows = rowCount(), cols = columnCount();
			if (rows > 0 && cols > 0) emit dataChanged(index(0, 0), index(rows - 1, cols - 1));
		}
		break;
	}
}
