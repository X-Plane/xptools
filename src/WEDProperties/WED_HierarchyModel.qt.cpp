#include "WED_HierarchyModel.qt.h"
#include "IHasResource.h"
#include "WED_AirportSign.h"
#include "WED_Archive.h"
#include "WED_DialogUtils.qt.h"
#include "WED_SignWidget.qt.h"
#include "WED_ToolUtils.h"

#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QStyle>
#include <QWidget>
#include <algorithm>

#define MIME_TYPE	"application/x-wed-hierarchy"

/************************************************************************************************************
 * WHAT IT ASKS THE DOCUMENT
 ************************************************************************************************************/

static bool	Matches(WED_Thing * thing, const QString& search)
{
	string text;
	thing->GetName(text);
	if (QString::fromStdString(text).contains(search, Qt::CaseInsensitive)) return true;
	text.clear();
	if (IHasResource * resource = dynamic_cast<IHasResource *>(thing))	resource->GetResource(text);
	else if (IHasAttr * attr = dynamic_cast<IHasAttr *>(thing))			attr->GetResource(text);		// taxiways and airport lines
	// With these two one can look for "^Red Line$" without finding "Wide Red Line"
	return QString::fromStdString("^" + text + "$").contains(search, Qt::CaseInsensitive);
}

static int	NameProperty(const WED_Thing * thing)		{ return thing->FindProperty(WED_HierarchyModel::PropertyOf(WED_HierarchyModel::NameColumn)); }

enum { state_None = -1, state_Off, state_On, state_ByParent };		// None: it has no such property

static int	GetState(WED_Thing * thing, const char * property)
{
	auto get = [property](WED_Thing * t)
	{
		const int n = t->FindProperty(property);
		if (n == -1) return int(state_None);
		PropertyVal_t val;
		t->GetNthProperty(n, val);
		return int(val.int_val ? state_On : state_Off);
	};
	const int own = get(thing);
	if (own == state_Off)
		while ((thing = thing->GetParent()))
			if (get(thing) == state_On) return state_ByParent;
	return own;
}

/************************************************************************************************************
 * ICONS
 ************************************************************************************************************/

// x and y in 16ths of the size, which is PM_SmallIconSize. set: closed lock, struck eye. strength: of the color
static QPixmap	StateIcon(bool eye, bool set, double strength, int size, double scale, const QColor& color)
{
	QPixmap icon(QSize(size, size) * scale);
	icon.setDevicePixelRatio(scale);
	icon.fill(Qt::transparent);
	QPainter p(&icon);
	p.setRenderHint(QPainter::Antialiasing);
	p.scale(size / 16.0, size / 16.0);
	const QPen pen(color, 1.4, Qt::SolidLine, Qt::RoundCap);
	p.setPen(pen);
	QPainterPath path;
	if (eye)
	{
		path.moveTo(1.5, 8);
		path.quadTo(8, 0.5, 14.5, 8);
		path.quadTo(8, 15.5, 1.5, 8);
		p.drawPath(path);
		if (set)													// without the pupil, of which the gap would leave only specks
		{
			const QLineF stroke(3, 13.5, 13, 2.5);
			p.setCompositionMode(QPainter::CompositionMode_Clear);		// a gap round the stroke
			p.setPen(QPen(color, 4));
			p.drawLine(stroke);
			p.setCompositionMode(QPainter::CompositionMode_SourceOver);
			p.setPen(pen);
			p.drawLine(stroke);
		}
		else
		{
			p.setBrush(color);
			p.drawEllipse(QPointF(8, 8), 1.6, 1.6);
		}
	}
	else
	{
		const double aside = set ? 0 : 3;							// the shackle of an open lock
		path.moveTo(5 + aside, 7);
		path.lineTo(5 + aside, 5);
		path.arcTo(5 + aside, 2, 6, 6, 180, -180);
		if (set) path.lineTo(11, 7);
		p.drawPath(path);
		p.setBrush(color);
		p.drawRoundedRect(QRectF(3.5, 7.5, 9, 6.5), 1, 1);
	}
	// All at once. With QPainter::setOpacity what overlaps would be stronger, and the gap only half empty.
	p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
	p.fillRect(QRectF(0, 0, 16, 16), QColor::fromRgbF(0, 0, 0, strength));
	return icon;
}

// In a selected row they are stronger, as the pale ones could hardly be seen there, and in the color that the name has. The styles of Windows draw a
// selected row of a tree on a pale ground, with the color of the other names. QWindows11Style is one of them.
QIcon	WED_HierarchyModel::GetIcon(int column, int state) const
{
	const int size = mView->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, mView);
	const double scale = mView->devicePixelRatioF();
	const QPalette& palette = mView->palette();
	const QColor color = palette.color(QPalette::Text);
	const QColor selected = mView->style()->inherits("QWindowsVistaStyle") ? color :
		palette.color(mView->hasFocus() && mView->isActiveWindow() ? QPalette::Active : QPalette::Inactive, QPalette::HighlightedText);
	QIcon& icon = mIcons[{ column, state, size, scale, color.rgba(), selected.rgba() }];
	if (icon.isNull())
	{
		auto draw = [&](double strength, const QColor& c) { return StateIcon(column == HideColumn, state != state_Off, strength, size, scale, c); };
		icon.addPixmap(draw(state == state_On ? 1 : state == state_ByParent ? 0.5 : 0.25, color));
		icon.addPixmap(draw(state == state_On ? 1 : state == state_ByParent ? 0.7 : 0.45, selected), QIcon::Selected);
	}
	return icon;
}

/************************************************************************************************************
 * MODEL
 ************************************************************************************************************/

WED_HierarchyModel::WED_HierarchyModel(WED_Archive * archive, IResolver * resolver, QWidget * view)
	: QAbstractItemModel(view), mArchive(archive), mResolver(resolver), mView(view), mWorld(0)
{
}

const char *	WED_HierarchyModel::PropertyOf(int column)
{
	return column == LockColumn ? "Locked" : column == HideColumn ? "Hidden" : "Name";
}

bool	WED_HierarchyModel::Fill(const QString& search)
{
	mSearch = search;
	WED_Thing * world = mResolver ? WED_GetWorld(mResolver) : nullptr;
	RowMap rows;
	rows.reserve(mRows.size());
	if (world) Collect(world, 0, 0, rows);
	if (rows == mRows) return false;
	beginResetModel();
	mWorld = world ? world->GetID() : 0;
	mRows = std::move(rows);
	endResetModel();
	return true;
}

void	WED_HierarchyModel::Detach(void)
{
	mArchive = nullptr;
	mResolver = nullptr;
	WED_AfterWriting([model = QPointer<WED_HierarchyModel>(this)] { if (model) model->Fill(""); });		// a view can still use its editor
}

bool	WED_HierarchyModel::Collect(WED_Thing * thing, int parent, int row, RowMap& rows) const
{
	Row r = { parent, row, {}, WED_IsFolder(thing), !parent || !IsSearching() || Matches(thing, mSearch) };		// the world always stays
	const int id = thing->GetID(), count = r.folder ? thing->CountChildren() : 0;
	for (int n = 0; n < count; ++n)
	{
		WED_Thing * kid = thing->GetNthChild(n);
		if (Collect(kid, id, r.kids.size(), rows)) r.kids.push_back(kid->GetID());
	}
	if (r.kids.empty() && !r.hit) return false;
	rows.emplace(id, std::move(r));
	return true;
}

WED_Thing *	WED_HierarchyModel::GetThing(const QModelIndex& at) const
{
	return at.isValid() && mArchive ? dynamic_cast<WED_Thing *>(mArchive->Fetch(GetID(at))) : nullptr;
}

bool	WED_HierarchyModel::GetName(const QModelIndex& at, WED_PropertyCell& out) const
{
	WED_Thing * thing = GetThing(at);
	return thing && WED_ReadProperty(thing, PropertyOf(NameColumn), out);
}

QModelIndex	WED_HierarchyModel::Find(int id, int column) const
{
	const Row * r = id == mWorld ? nullptr : GetRow(id);
	return r ? createIndex(r->row, column, quintptr(id)) : QModelIndex();
}

vector<int>	WED_HierarchyModel::GetFolders(void) const
{
	vector<int> folders;
	for (auto& [id, r] : mRows)
		if (r.folder && id != mWorld) folders.push_back(id);
	return folders;
}

QItemSelection	WED_HierarchyModel::GetRows(const set<int>& ids) const
{
	std::map<int, vector<int> > by_parent;
	for (int id : ids)
		if (HasRow(id)) by_parent[GetRow(id)->parent].push_back(GetRow(id)->row);
	QItemSelection found;
	for (auto& [id, rows] : by_parent)
	{
		const QModelIndex parent = Find(id);
		std::sort(rows.begin(), rows.end());
		for (size_t first = 0, next; first < rows.size(); first = next)
		{
			for (next = first + 1; next < rows.size() && rows[next] == rows[next - 1] + 1; ) ++next;
			found.append(QItemSelectionRange(index(rows[first], 0, parent), index(rows[next - 1], ColumnCount - 1, parent)));
		}
	}
	return found;
}

set<int>	WED_HierarchyModel::GetIDs(const QItemSelection& rows) const
{
	set<int> ids;
	for (const QItemSelectionRange& range : rows)
		for (int row = range.top(); row <= range.bottom(); ++row)
			if (const int id = GetID(index(row, 0, range.parent())); CanSelect(id)) ids.insert(id);
	return ids;
}

QModelIndex	WED_HierarchyModel::index(int row, int column, const QModelIndex& parent) const
{
	return hasIndex(row, column, parent) ? createIndex(row, column, quintptr(GetRow(GetID(parent))->kids[row])) : QModelIndex();
}

QModelIndex	WED_HierarchyModel::parent(const QModelIndex& at) const
{
	const Row * r = at.isValid() ? GetRow(GetID(at)) : nullptr;
	return r ? Find(r->parent) : QModelIndex();
}

int	WED_HierarchyModel::rowCount(const QModelIndex& parent) const
{
	const Row * r = parent.column() > 0 ? nullptr : GetRow(GetID(parent));
	return r ? int(r->kids.size()) : 0;
}

QVariant	WED_HierarchyModel::data(const QModelIndex& at, int role) const
{
	const bool is_name = at.column() == NameColumn;
	if (is_name && role == Qt::ForegroundRole && at.isValid() && !CanSelect(GetID(at)))		// only there to show where a hit is
		return WED_PaleText(mView);
	if (role != Qt::ToolTipRole && role != Qt::DecorationRole && !(is_name && (role == Qt::DisplayRole || role == Qt::EditRole))) return QVariant();
	WED_Thing * thing = GetThing(at);
	if (!thing) return QVariant();
	if (is_name)
	{
		const int n = NameProperty(thing);
		if (n == -1) return QVariant();
		PropertyVal_t name;									// not GetName: that of a taxi route on a runway is the runway's
		if (role == Qt::DecorationRole && thing->GetClass() != WED_AirportSign::sClass) return QVariant();
		thing->GetNthProperty(n, name);
		if (role == Qt::DecorationRole)
		{
			// Qt makes a row two pixels higher than its picture. So it is as high as the others, and signs don't touch each other.
			const QPixmap picture = WED_SignPicture(name.string_val, mView->fontMetrics().height() - 2, mView->devicePixelRatioF());
			return picture.isNull() ? QVariant() : QVariant(picture);
		}
		return QString::fromStdString(name.string_val);
	}
	const bool lock = at.column() == LockColumn;
	const int state = GetState(thing, PropertyOf(at.column()));
	if (state == state_None) return QVariant();
	if (role == Qt::DecorationRole) return GetIcon(at.column(), state);
	switch (state)
	{
	case state_On:			return QString(lock ? "Locked" : "Hidden");
	case state_ByParent:	return QString(lock ? "Locked by a group above it" : "Hidden by a group above it");
	default:				return QString(lock ? "Click to lock" : "Click to hide");
	}
}

bool	WED_HierarchyModel::setData(const QModelIndex& at, const QVariant& value, int role)
{
	if (!at.isValid() || at.column() != NameColumn || role != Qt::EditRole || !mArchive || !on_rename) return false;
	// Else a name that isn't valid UTF-8 would change if someone opens and closes its editor
	if (value.toString() != data(at, Qt::EditRole).toString()) on_rename(GetID(at), value.toString().toStdString());
	return true;
}

Qt::ItemFlags	WED_HierarchyModel::flags(const QModelIndex& at) const
{
	const Row * r = GetRow(GetID(at));
	if (!r) return Qt::NoItemFlags;
	Qt::ItemFlags f = r->folder ? Qt::ItemIsDropEnabled : Qt::NoItemFlags;
	if (!at.isValid()) return f;
	f |= Qt::ItemIsEnabled;									// also what can't be selected: it opens and closes
	if (r->hit) f |= Qt::ItemIsSelectable | Qt::ItemIsDragEnabled;
	if (at.column() != NameColumn) return f;			// Qt asks for all selected rows at each mouse move of a drag
	WED_Thing * thing = GetThing(at);
	if (!thing) return f;
	const int n = NameProperty(thing);
	if (n == -1) return f;
	PropertyInfo_t info;
	thing->GetNthPropertyInfo(n, info);
	return info.can_edit ? f | Qt::ItemIsEditable : f;
}

QStringList	WED_HierarchyModel::mimeTypes(void) const
{
	return { MIME_TYPE };
}

// Only says that it is the hierarchy: what moves is the document's selection
QMimeData *	WED_HierarchyModel::mimeData(const QModelIndexList&) const
{
	QMimeData * data = new QMimeData;
	data->setData(MIME_TYPE, QByteArray());
	return data;
}

bool	WED_HierarchyModel::canDropMimeData(const QMimeData * data, Qt::DropAction, int row, int, const QModelIndex& parent) const
{
	return mArchive && data->hasFormat(MIME_TYPE) && can_drop && can_drop(row, GetID(parent));
}

bool	WED_HierarchyModel::dropMimeData(const QMimeData * data, Qt::DropAction, int row, int, const QModelIndex& parent)
{
	return mArchive && data->hasFormat(MIME_TYPE) && on_drop && on_drop(row, GetID(parent));
}
