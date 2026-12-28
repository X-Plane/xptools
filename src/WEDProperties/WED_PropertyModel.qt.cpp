#include "WED_PropertyModel.qt.h"
#include "WED_Archive.h"
#include "WED_DialogUtils.qt.h"
#include "WED_EnumSystem.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_SignWidget.qt.h"
#include "WED_Thing.h"
#include "WED_ToolUtils.h"
#include "XWin.qt.h"

#include <QLocale>
#include <QPointer>
#include <algorithm>
#include <cmath>
#include <optional>

WED_PropertyModel::WED_PropertyModel(WED_Archive * archive, IResolver * resolver, QWidget * view)
	: QAbstractTableModel(view), mArchive(archive), mResolver(resolver), mView(view)
{
}

void	WED_PropertyModel::Collect(vector<int>& ids, vector<string>& names) const
{
	if (!mResolver) return;
	vector<WED_Thing *> things;
	WED_GetSelectionInOrder(mResolver, things);
	ids.reserve(things.size());
	for (WED_Thing * t : things) ids.push_back(t->GetID());
	names = WED_PropertyNames(things);
}

bool	WED_PropertyModel::WouldChange(void) const
{
	vector<int> ids;
	vector<string> names;
	Collect(ids, names);
	return ids != mIDs || names != mNames;
}

void	WED_PropertyModel::Fill(void)
{
	vector<int> ids;
	vector<string> names;
	Collect(ids, names);
	if (ids == mIDs && names == mNames) return;
	beginResetModel();
	mIDs.swap(ids);
	mNames.swap(names);
	endResetModel();
}

void	WED_PropertyModel::Detach(void)
{
	mArchive = nullptr;
	mResolver = nullptr;
	WED_AfterWriting([model = QPointer<WED_PropertyModel>(this)] { if (model) model->Fill(); });		// a view can still use its editor
}

QModelIndex	WED_PropertyModel::Find(int id, const string& name) const
{
	const auto column = std::find(mIDs.begin(), mIDs.end(), id);
	const auto row = std::find(mNames.begin(), mNames.end(), name);
	return column == mIDs.end() || row == mNames.end() ? QModelIndex() : index(int(row - mNames.begin()), int(column - mIDs.begin()));
}

WED_Thing *	WED_PropertyModel::Fetch(int column) const
{
	return mArchive ? dynamic_cast<WED_Thing *>(mArchive->Fetch(mIDs[column])) : nullptr;
}

WED_Thing *	WED_PropertyModel::GetThing(const QModelIndex& at) const
{
	return at.isValid() ? Fetch(at.column()) : nullptr;
}

bool	WED_PropertyModel::GetCell(const QModelIndex& at, WED_PropertyCell& out) const
{
	WED_Thing * thing = GetThing(at);
	return thing && WED_ReadProperty(thing, mNames[at.row()], out);
}

QVariant	WED_PropertyModel::data(const QModelIndex& at, int role) const
{
	if (role != Qt::DisplayRole && role != Qt::DecorationRole && role != Qt::EditRole && role != Qt::ToolTipRole && role != Qt::AccessibleTextRole && role != Qt::CheckStateRole && role != Qt::ForegroundRole) return QVariant();
	WED_PropertyCell cell;
	if (!GetCell(at, cell)) return QVariant();
	if (role == Qt::ForegroundRole) return cell.can_edit ? QVariant() : QVariant(WED_PaleText(mView));
	const bool yes_no = cell.info.prop_kind == prop_Bool;
	if (role == Qt::CheckStateRole)
		return yes_no ? QVariant(int(cell.val.int_val ? Qt::Checked : cell.inherited ? Qt::PartiallyChecked : Qt::Unchecked)) : QVariant();
	if (yes_no) return QVariant();
	if (role == Qt::DisplayRole || role == Qt::DecorationRole)
	{
		QPixmap picture;
		const int height = mView->fontMetrics().height();
		if (cell.info.prop_kind == prop_EnumSet && cell.info.domain == LinearFeature)	picture = WED_LinePicture(cell.val.set_val, height + 4, mView->devicePixelRatioF());
		else if (cell.info.prop_kind == prop_TaxiSign)									picture = WED_SignPicture(cell.val.string_val, height, mView->devicePixelRatioF());
		if (!picture.isNull()) return role == Qt::DecorationRole ? QVariant(picture) : QVariant();
	}
	if (role == Qt::DecorationRole) return QVariant();
	const QString text = QString::fromStdString(WED_PropertyText(GetThing(at), cell, role != Qt::EditRole));
	return role == Qt::ToolTipRole ? WED_TextTip(text) : QVariant(text);
}

QLocale	WED_NumberLocale(void)
{
	QLocale plain = QLocale::c();
	plain.setNumberOptions(QLocale::OmitGroupSeparator | QLocale::RejectGroupSeparator);		// else 1,234 is read as 1234
	return plain;
}

// The value for the property in this cell. False if it isn't one.
static bool	ReadValue(const QVariant& value, const WED_PropertyCell& cell, PropertyVal_t& out)
{
	bool ok = false;
	out.prop_kind = cell.info.prop_kind;
	switch (cell.info.prop_kind) {
	case prop_Int:
	case prop_Double:
		if (cell.info.prop_kind == prop_Int)	out.int_val = WED_NumberLocale().toInt(value.toString(), &ok);
		else									out.double_val = WED_NumberLocale().toDouble(value.toString(), &ok);
		return ok && std::isfinite(out.double_val);						// "nan" and "inf" are numbers for Qt
	case prop_String:
	case prop_TaxiSign:
	case prop_FilePath:
		if (value.typeId() != QMetaType::QString) return false;
		out.string_val = value.toString().toStdString();
		// Else a text that isn't valid UTF-8 would change if someone opens and closes its editor
		if (value.toString() == QString::fromStdString(cell.val.string_val)) out.string_val = cell.val.string_val;
		return true;
	case prop_Bool:
		out.int_val = value.toInt(&ok) == Qt::Checked;
		return ok && (out.int_val || value.toInt() == Qt::Unchecked);
	case prop_Enum:
	case prop_RoadType:
		if (value.typeId() != QMetaType::Int) return false;			// QVariant makes one of "52", 2.7 and true too
		out.int_val = value.toInt();
		return true;
	case prop_EnumSet:
		if (value.typeId() != QMetaType::QVariantList) return false;
		for (const QVariant& one : value.toList())
		{
			if (one.typeId() != QMetaType::Int) return false;
			out.set_val.insert(one.toInt());
		}
		return true;
	}
	return false;
}

bool	WED_PropertyModel::setData(const QModelIndex& at, const QVariant& value, int role)
{
	WED_PropertyCell cell;
	if (WED_IsWriting() || !GetCell(at, cell)) return false;
	if (role != AllRole && role != (cell.info.prop_kind == prop_Bool ? Qt::CheckStateRole : Qt::EditRole)) return false;
	PropertyVal_t val;
	if (role == AllRole && !value.isValid())	val = cell.val;
	else if (!ReadValue(value, cell, val))		return false;

	vector<WED_Thing *> things;
	if (role == AllRole)
	{
		things.reserve(mIDs.size());
		for (int column = 0; column < columnCount(); ++column)
			if (WED_Thing * t = Fetch(column)) things.push_back(t);
	}
	else things.push_back(GetThing(at));
	const string name = GetName(at.row());					// a copy, as this can be filled again in the write
	std::optional<XWinQtKeep> keep;							// the name of a runway can ask, and the window close meanwhile
	if (XWinQtImpl * im = XQt_WindowAround(mView)) keep.emplace(im);
	return WED_WriteProperty(things, name, val);
}

Qt::ItemFlags	WED_PropertyModel::flags(const QModelIndex& at) const
{
	WED_PropertyCell cell;
	if (!GetCell(at, cell)) return Qt::NoItemFlags;
	const Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
	return !cell.can_edit ? f : f | (cell.info.prop_kind == prop_Bool ? Qt::ItemIsUserCheckable : Qt::ItemIsEditable);
}

QVariant	WED_PropertyModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if ((role != Qt::DisplayRole && role != Qt::ToolTipRole) || section < 0 || section >= (orientation == Qt::Vertical ? rowCount() : columnCount())) return QVariant();
	string text;
	if (orientation == Qt::Vertical) text = GetName(section);
	else
	{
		WED_Thing * thing = Fetch(section);
		WED_PropertyCell cell;
		if (!thing || !WED_ReadProperty(thing, "Name", cell)) return QVariant();
		text = WED_PropertyText(thing, cell, false);
	}
	const QString all = QString::fromStdString(text);
	return role == Qt::ToolTipRole ? WED_TextTip(all) : QVariant(all);
}
