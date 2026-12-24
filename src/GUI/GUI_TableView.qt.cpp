#include "GUI_TableView.qt.h"
#include "GUI_Defs.h"
#include "GUI_Resources.h"
#include "GUI_TableModel.qt.h"
#include "GUI_TextTable.h"
#include "XQtKeys.qt.h"
#include "XQtPanelKeys.qt.h"
#include "XWin.qt.h"

#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <optional>

#define ICON_MARGIN	3
#define ICON_STEP	20

// One step of the indent is as wide as the triangle
static int	IndentStep(const QWidget * view)
{
	return view->style()->pixelMetric(QStyle::PM_TreeViewIndentation, nullptr, view);
}

static QRect	TriangleRect(const QWidget * view, const QRect& cell, int indent)
{
	const int step = IndentStep(view);
	return QRect(cell.left() + indent * step, cell.top(), step, cell.height());
}

// Each function that calls WED has one, see XWin.qt.h
class KeepWindow {
public:
	explicit KeepWindow(QWidget * w)	{ if (XWinQtImpl * im = XQt_WindowAround(w)) mKeep.emplace(im); }
private:
	std::optional<XWinQtKeep>	mKeep;
};

/************************************************************************************************************
 * DRAWING
 ************************************************************************************************************/

class CellDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	void	paint(QPainter * painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		QModelRoleData d[] = { QModelRoleData(Qt::DisplayRole), QModelRoleData(Qt::DecorationRole), QModelRoleData(GUI_TableModel::IndentRole),
			QModelRoleData(GUI_TableModel::CanDiscloseRole), QModelRoleData(GUI_TableModel::IsOpenRole), QModelRoleData(GUI_TableModel::SelectedRole) };
		index.multiData(d);
		const QString text = d[0].data().toString(), icons = d[1].data().toString();
		const int indent = d[2].data().toInt();
		const bool can_open = d[3].data().toBool(), is_open = d[4].data().toBool(), selected = d[5].data().toBool();
		const int shift = (indent + (can_open || is_open)) * IndentStep(option.widget);

		QStyleOptionViewItem opt(option);
		opt.index = index;
		opt.state.setFlag(QStyle::State_Selected, selected);
		opt.state.setFlag(QStyle::State_HasFocus, false);		// Qt's current cell means nothing here
		opt.text = text;
		opt.features.setFlag(QStyleOptionViewItem::HasDisplay, !text.isEmpty());
		if (shift)
		{
			// An empty icon moves the text. The style still draws the background of the whole cell.
			opt.features |= QStyleOptionViewItem::HasDecoration;
			opt.decorationSize = QSize(shift, 1);
		}
		painter->save();
		painter->setClipRect(option.rect, Qt::IntersectClip);
		QStyle * style = option.widget->style();
		style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, option.widget);

		if (can_open || is_open)
		{
			QStyleOptionViewItem branch(opt);
			branch.rect = TriangleRect(option.widget, option.rect, indent);
			branch.state |= QStyle::State_Children;
			branch.state.setFlag(QStyle::State_Open, is_open);
			style->drawPrimitive(QStyle::PE_IndicatorBranch, &branch, painter, option.widget);
		}

		painter->setRenderHint(QPainter::SmoothPixmapTransform);
		int x = option.rect.left() + shift + ICON_MARGIN;
		for (const QString& name : icons.split(',', Qt::SkipEmptyParts))
		{
			const QPixmap& icon = Icon(name);
			painter->drawPixmap(x, option.rect.top() + (option.rect.height() - icon.height()) / 2, icon);
			x += ICON_STEP;
		}
		painter->restore();
	}

	// For QHeaderView::ResizeToContents
	QSize	sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		QModelRoleData d[] = { QModelRoleData(Qt::DisplayRole), QModelRoleData(Qt::DecorationRole), QModelRoleData(GUI_TableModel::IndentRole),
			QModelRoleData(GUI_TableModel::CanDiscloseRole), QModelRoleData(GUI_TableModel::IsOpenRole) };
		index.multiData(d);
		const int shift = (d[2].data().toInt() + (d[3].data().toBool() || d[4].data().toBool())) * IndentStep(option.widget);
		const int icons = int(d[1].data().toString().split(',', Qt::SkipEmptyParts).size());
		QStyleOptionViewItem opt(option);
		opt.text = d[0].data().toString();
		opt.features.setFlag(QStyleOptionViewItem::HasDisplay, !opt.text.isEmpty());
		const QSize text = option.widget->style()->sizeFromContents(QStyle::CT_ItemViewItem, &opt, QSize(), option.widget);
		return QSize(shift + max(text.width(), icons ? icons * ICON_STEP + 2 * ICON_MARGIN : 0), text.height());
	}

private:

	const QPixmap&	Icon(const QString& name) const			// empty if there is none
	{
		auto i = mIcons.find(name);
		if (i == mIcons.end())
		{
			i = mIcons.insert({ name, QPixmap() }).first;
			if (GUI_Resource res = GUI_LoadResource(name.toUtf8().constData()))
			{
				const char * begin = GUI_GetResourceBegin(res);
				i->second.loadFromData((const uchar *) begin, uint(GUI_GetResourceEnd(res) - begin));
				GUI_UnloadResource(res);
			}
		}
		return i->second;
	}

	mutable std::map<QString, QPixmap>	mIcons;
};

/************************************************************************************************************
 * VIEW
 ************************************************************************************************************/

GUI_TableView::GUI_TableView(QWidget * parent) : QTableView(parent)
{
	setItemDelegate(new CellDelegate(this));
	setSelectionMode(NoSelection);
	setEditTriggers(NoEditTriggers);
	setTabKeyNavigation(false);
	setWordWrap(false);
	horizontalHeader()->hide();
	verticalHeader()->hide();
	verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
	SetRowHeight();
}

GUI_TableModel *	GUI_TableView::Model(void) const
{
	return dynamic_cast<GUI_TableModel *>(model());
}

GUI_TextTableProvider *	GUI_TableView::Cells(void) const
{
	GUI_TableModel * m = Model();
	return m ? m->Provider() : nullptr;
}

void	GUI_TableView::SetRowHeight(void)
{
	QStyleOptionViewItem opt;
	initViewItemOption(&opt);
	opt.features |= QStyleOptionViewItem::HasDisplay;
	opt.text = "X";
	verticalHeader()->setDefaultSectionSize(style()->sizeFromContents(QStyle::CT_ItemViewItem, &opt, QSize(), this).height() + 1);	// 1 for the grid
}

bool	GUI_TableView::event(QEvent * e)
{
	switch(e->type()) {
	case QEvent::StyleChange:
	case QEvent::FontChange:
		SetRowHeight();
		break;
	case QEvent::Hide:					// the release will not come any more
	case QEvent::WindowDeactivate:
		EndSelecting();
		break;
	default:
		break;
	}
	return QTableView::event(e);
}

bool	GUI_TableView::viewportEvent(QEvent * e)
{
	if (e->type() != QEvent::ToolTip || !on_tip) return QTableView::viewportEvent(e);
	KeepWindow keep(this);
	QHelpEvent * h = static_cast<QHelpEvent *>(e);
	const QModelIndex cell = indexAt(h->pos());
	string tip;
	if (Cells() && cell.isValid() && on_tip(cell.column(), Model()->Flip(cell.row()), tip) && !tip.empty())
		QToolTip::showText(h->globalPos(), QString::fromStdString(tip), viewport(), visualRect(cell));
	else
		QToolTip::hideText();
	return true;
}

void	GUI_TableView::Press(QMouseEvent * e, bool is_double)
{
	KeepWindow keep(this);
	if (e->button() != Qt::LeftButton) return;
#if APL
	if (e->modifiers() & Qt::MetaModifier) return;			// Control: a right click
#endif
	EndSelecting();											// its release was lost
	mGesture = idle;
	const QPoint where = e->position().toPoint();
	QModelIndex cell = indexAt(where);
	if (!Cells() || !cell.isValid()) return;
	int x = cell.column(), y = Model()->Flip(cell.row());
	const bool same = x == mLastPress[0] && y == mLastPress[1];		// Qt allows some distance, so it can be another cell
	mLastPress[0] = x;
	mLastPress[1] = y;
	if (is_double && same)
	{
		if (Cells()->DoubleClickCell(x, y)) return;
		cell = indexAt(where);
		if (!Cells() || !cell.isValid()) return;
		x = cell.column();
		y = Model()->Flip(cell.row());
	}

	GUI_CellContent c{};
	if (!Model()->GetContent(cell, c)) return;
	const QRect triangle = TriangleRect(this, visualRect(cell), c.indent_level);
	if (c.can_disclose && triangle.contains(where))
	{
		mGesture = on_triangle;
		mFrom[0] = x;
		mFrom[1] = y;
		return;
	}

	const int flags = XQt_MapModifiers(e->modifiers()) & (gui_ShiftFlag | gui_ControlFlag);
	if (!c.can_select || (c.is_selected && !flags)) return;
	int from_x = x, from_y = y;
	bool clear = !flags;
	int x1, y1, x2, y2;
	if ((flags & gui_ShiftFlag) && Cells()->SelectGetExtent(x1, y1, x2, y2))
	{
		from_x = x < (x1 + x2) / 2 ? x2 : x1;
		from_y = y < (y1 + y2) / 2 ? y2 : y1;
		clear = true;
	}
	StartSelecting(clear, flags & gui_ControlFlag, from_x, from_y, x, y);
}

void	GUI_TableView::mouseMoveEvent(QMouseEvent * e)
{
	KeepWindow keep(this);
	if (e->buttons() & Qt::LeftButton) DragTo(e->position().toPoint());
}

void	GUI_TableView::mouseReleaseEvent(QMouseEvent * e)
{
	KeepWindow keep(this);
	if (e->button() != Qt::LeftButton) return;
	const QPoint where = e->position().toPoint();
	if (mGesture == selecting)
	{
		DragTo(where);
		EndSelecting();
	}
	else if (mGesture == on_triangle)
	{
		mGesture = idle;
		const QModelIndex cell = indexAt(where);
		GUI_CellContent c{};
		if (!Cells() || !Model()->GetContent(cell, c) || !c.can_disclose) return;
		const int x = cell.column(), y = Model()->Flip(cell.row());
		if (x != mFrom[0] || y != mFrom[1] || !TriangleRect(this, visualRect(cell), c.indent_level).contains(where)) return;
		if (XQt_MapModifiers(e->modifiers()) & (gui_OptionAltFlag | gui_ControlFlag))
			Cells()->SelectDisclose(c.is_disclosed ? 0 : 1, 0);
		else
			Cells()->ToggleDisclose(x, y);
		viewport()->update();
	}
}

void	GUI_TableView::keyPressEvent(QKeyEvent * e)
{
	KeepWindow keep(this);
	if (mGesture == selecting) return;
	if (Cells())
	{
		QScrollBar * bar = verticalScrollBar();
		switch(e->key()) {
		case Qt::Key_Left:
		case Qt::Key_Right:
		case Qt::Key_Up:
		case Qt::Key_Down:		Arrow(e->key(), XQt_MapModifiers(e->modifiers()));		return;
		case Qt::Key_PageUp:	bar->triggerAction(QAbstractSlider::SliderPageStepSub);	return;
		case Qt::Key_PageDown:	bar->triggerAction(QAbstractSlider::SliderPageStepAdd);	return;
		case Qt::Key_Home:		bar->triggerAction(QAbstractSlider::SliderToMinimum);	return;
		case Qt::Key_End:		bar->triggerAction(QAbstractSlider::SliderToMaximum);	return;
		}
	}
	XQt_PassKeyToWindow(this, e);			// also letters, with which Qt would search the list
}

void	GUI_TableView::Arrow(int key, int flags)
{
	const bool sideways = key == Qt::Key_Left || key == Qt::Key_Right;
	if (sideways)
	{
		const int done = Cells()->SelectDisclose(key == Qt::Key_Right, flags & gui_OptionAltFlag);
		viewport()->update();
		if (done || !Cells()) return;
	}
	int x_min, y_min, x_max, y_max, x1, y1, x2, y2;
	if (!Cells()->SelectGetLimits(x_min, y_min, x_max, y_max)) return;
	const bool any = Cells()->SelectGetExtent(x1, y1, x2, y2);
	if (!any)
	{
		const bool last = key == Qt::Key_Left || key == Qt::Key_Up;
		x1 = x2 = last ? x_max : x_min;
		y1 = y2 = last ? y_max : y_min;
	}
	else
	{
		const bool extend = flags & gui_ShiftFlag;
		switch(key) {
		case Qt::Key_Left:		--x1;	if (!extend) x2 = x1;	break;
		case Qt::Key_Right:		++x2;	if (!extend) x1 = x2;	break;
		case Qt::Key_Up:		++y2;	if (!extend) y1 = y2;	break;
		case Qt::Key_Down:		--y1;	if (!extend) y2 = y1;	break;
		}
	}
	Reveal(qBound(x_min, key == Qt::Key_Left ? x1 : x2, x_max), qBound(y_min, key == Qt::Key_Down ? y1 : y2, y_max),
		sideways ? Qt::Horizontal : Qt::Vertical);
	StartSelecting(any, false, x1, y1, x2, y2);
	EndSelecting();
}

void	GUI_TableView::Reveal(int x, int y, Qt::Orientations directions)
{
	executeDelayedItemsLayout();			// or Qt goes by the old number of rows
	const int h = horizontalScrollBar()->value(), v = verticalScrollBar()->value();
	scrollTo(model()->index(Model()->Flip(y), x));
	if (!(directions & Qt::Horizontal))	horizontalScrollBar()->setValue(h);
	if (!(directions & Qt::Vertical))	verticalScrollBar()->setValue(v);
}

void	GUI_TableView::StartSelecting(bool clear, bool toggle, int from_x, int from_y, int to_x, int to_y)
{
	mGesture = selecting;
	mToggle = toggle;
	mFrom[0] = from_x;
	mFrom[1] = from_y;
	mAt[0] = to_x;
	mAt[1] = to_y;
	Cells()->SelectionStart(clear);
	SelectTo(to_x, to_y);
}

void	GUI_TableView::SelectTo(int x, int y)
{
	viewport()->update();
	int x1, y1, x2, y2;
	if (mGesture != selecting || !Cells() || !Cells()->SelectGetLimits(x1, y1, x2, y2)) return;
	x = qBound(x1, x, x2);
	y = qBound(y1, y, y2);
	const int from_x = qBound(x1, mFrom[0], x2), from_y = qBound(y1, mFrom[1], y2);
	Cells()->SelectRange(min(from_x, x), min(from_y, y), max(from_x, x), max(from_y, y), mToggle);
}

void	GUI_TableView::DragTo(const QPoint& where)
{
	if (mGesture != selecting || !Cells()) return;
	const int rows = model()->rowCount(), cols = model()->columnCount();
	if (rows == 0 || cols == 0) return;
	executeDelayedItemsLayout();
	int row = rowAt(where.y()), x = columnAt(where.x());		// also outside the visible part, but -1 outside the table
	if (row < 0)	row = where.y() < 0 ? 0 : rows - 1;
	if (x < 0)		x = where.x() < 0 ? 0 : cols - 1;
	const int y = Model()->Flip(row);
	if (x == mAt[0] && y == mAt[1]) return;
	mAt[0] = x;
	mAt[1] = y;
	Reveal(x, y, Qt::Horizontal | Qt::Vertical);
	SelectTo(x, y);
}

void	GUI_TableView::EndSelecting(void)
{
	if (mGesture != selecting) return;
	KeepWindow keep(this);
	mGesture = idle;
	if (Cells()) Cells()->SelectionEnd();
	viewport()->update();
}
