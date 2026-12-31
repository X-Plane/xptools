#include "WED_HierarchyPanel.h"
#include "WED_HierarchyModel.qt.h"
#include "WED_Archive.h"
#include "WED_Globals.h"
#include "WED_Group.h"
#include "WED_GroupCommands.h"
#include "WED_Menus.h"
#include "WED_Messages.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyEdit.h"
#include "WED_RampPosition.h"
#include "WED_Runway.h"
#include "WED_TaxiRoute.h"
#include "WED_TaxiRouteNode.h"
#include "WED_ToolUtils.h"
#include "WED_TruckDestination.h"
#include "WED_TruckParkingLocation.h"
#include "GUI_QtFocus.qt.h"
#include "IDocPrefs.h"
#include "IGIS.h"
#include "IOperation.h"
#include "ISelection.h"
#include "XQtKeys.qt.h"
#include "XWin.qt.h"

#include <QBasicTimer>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDragMoveEvent>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPointer>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <QVBoxLayout>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

using std::vector;

#define CLOSED_PREF		"PropertyPane0/Closed"		// the name from when it was a property pane

/************************************************************************************************************
 * VIEW
 ************************************************************************************************************/

// Qt's own, except that a taxi sign has its picture in place of the code, which stays the text of its row for the search by letters, and the editor that the
// table of properties has for it. The keys that end an edit are Qt's: "for all" is only in the table.
class NameDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	static bool	GetSign(const QModelIndex& at, WED_PropertyCell& out)		// false for all else
	{
		return static_cast<const WED_HierarchyModel *>(at.model())->GetName(at, out) && out.info.prop_kind == prop_TaxiSign;
	}
	QWidget *	createEditor(QWidget * parent, const QStyleOptionViewItem& option, const QModelIndex& at) const override
	{
		WED_PropertyCell cell;
		if (!GetSign(at, cell)) return QStyledItemDelegate::createEditor(parent, option, at);
		QAbstractItemView * view = qobject_cast<QAbstractItemView *>(parent->parentWidget());		// we get its viewport
		return WED_PropertyDelegate::MakeEditor(parent, static_cast<const WED_HierarchyModel *>(at.model())->GetThing(at), cell, [view](bool save)
		{
			WED_AfterWriting([view, editor = QPointer<QWidget>(WED_GetCellEditor(view)), save] { if (editor && !editor->isHidden()) WED_EndCellEdit(view, save); }, true);
		});
	}
	void		setEditorData(QWidget * editor, const QModelIndex& at) const override
	{
		WED_PropertyCell cell;
		if (GetSign(at, cell))	WED_PropertyDelegate::SetEditor(editor, static_cast<const WED_HierarchyModel *>(at.model())->GetThing(at), cell);
		else					QStyledItemDelegate::setEditorData(editor, at);
	}
	void		setModelData(QWidget * editor, QAbstractItemModel * model, const QModelIndex& at) const override
	{
		WED_PropertyCell cell;
		PropertyVal_t typed;
		if (!GetSign(at, cell))										QStyledItemDelegate::setModelData(editor, model, at);
		else if (WED_PropertyDelegate::GetEditor(editor, cell, typed))	model->setData(at, QString::fromStdString(typed.string_val));
	}
	void		paint(QPainter * painter, const QStyleOptionViewItem& option, const QModelIndex& at) const override
	{
		QStyledItemDelegate::paint(painter, option, at);
		if (at.column() != WED_HierarchyModel::NameColumn || !(option.state & QStyle::State_HasFocus)) return;
		QStyleOptionViewItem drawn(option);
		initStyleOption(&drawn, at);
		WED_PictureOverFrame(painter, drawn);
	}
	void		updateEditorGeometry(QWidget * editor, const QStyleOptionViewItem& option, const QModelIndex& at) const override
	{
		WED_PropertyCell cell;
		if (GetSign(at, cell))	editor->setGeometry(option.rect);			// over the picture, not beside it
		else					QStyledItemDelegate::updateEditorGeometry(editor, option, at);
	}

protected:
	void		initStyleOption(QStyleOptionViewItem * option, const QModelIndex& at) const override
	{
		QStyledItemDelegate::initStyleOption(option, at);
		if (at.column() != WED_HierarchyModel::NameColumn || !(option->features & QStyleOptionViewItem::HasDecoration)) return;
		option->text.clear();
		option->features &= ~QStyleOptionViewItem::HasDisplay;		// else Qt makes the row two pixels higher than the text
		option->icon.addPixmap(at.data(Qt::DecorationRole).value<QPixmap>(), QIcon::Selected);		// else Qt mixes the color of the selection into it
	}
};

// Qt's tree, except that a click on the lock or the eye selects nothing, and that the document hears of a selection only when the left button or the key goes
// up: Qt selects at the press, and again with each move and each repeat.
class HierarchyView : public WED_EditView<QTreeView> {
public:

	std::function<void(bool by_key)>	on_select;		// tells the document. After each gesture of the left button, also one that leaves the tree's own selection as it was. And after a key that has changed it.
	std::function<void(void)>	on_delete;		// what the document has selected. That is what is marked by then.

	using QTreeView::scheduleDelayedItemsLayout;

	using WED_EditView<QTreeView>::edit;
	bool	edit(const QModelIndex& at, EditTrigger trigger, QEvent * e) override		// opens the popup of a sign too, however the edit begins, also at Tab from the row before
	{
		WED_PropertyCell cell;
		if (XWin::IsSynthetic() && at.isValid() && NameDelegate::GetSign(at, cell) && WED_IsReadableSign(cell)) return false;		// an agent that clicks or types gets no popup
		// Return on the Mac. If it is held, it would open again what it has just ended.
		if (trigger == EditKeyPressed && e && e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->isAutoRepeat()) return true;
		if (!WED_EditView::edit(at, trigger, e)) return false;
		if (WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(indexWidget(at))) popup->Open();
		return true;
	}

	bool	DropsBelowRow(void) const	{ return dropIndicatorPosition() == BelowItem; }	// while the model is asked about a drop: at the lower edge of a row
	bool	KeepsOthers(void) const		{ return mKeepOthers; }							// what is selected but can't be marked stays so
	Qt::KeyboardModifiers	ClickModifiers(void) const	{ return mModifiers; }		// for a slot of clicked: QGuiApplication's are of the last event, and a question may have come in between
	bool	Waits(void)					{ return (mHeld || mKeyHeld) && (mUntold = true); }		// for the release
	void	Settle(void)				// Does what the release would do, as that may never come: tells the document. What is marked is what the user sees.
	{
		const bool tell = mUntold || (mHeld && mSelects), key = mKeyHeld, by_key = key && !mHeld;
		mHeld = mKeyHeld = mUntold = mSelects = false;
		if (tell) on_select(by_key);
		if (key) mKeepOthers = false;
	}

protected:

	void	currentChanged(const QModelIndex& now, const QModelIndex& before) override
	{
		QTreeView::currentChanged(now, before);
		// After a click on an icon the keys that edit are for the row's name too
		if (now.column() > WED_HierarchyModel::NameColumn) selectionModel()->setCurrentIndex(now.siblingAtColumn(WED_HierarchyModel::NameColumn), QItemSelectionModel::NoUpdate);
	}
	QItemSelectionModel::SelectionFlags	selectionCommand(const QModelIndex& at, const QEvent * e) const override
	{
		if (!dynamic_cast<const QMouseEvent *>(e)) return QTreeView::selectionCommand(at, e);
		mSelects = true;
		return mOnIcon ? QItemSelectionModel::NoUpdate : QTreeView::selectionCommand(at, e);
	}
	void	mousePressEvent(QMouseEvent * e) override
	{
		if (IsSecondButton(e)) return;
		Begin(e);
		WED_EditView::mousePressEvent(e);
	}
	void	mouseDoubleClickEvent(QMouseEvent * e) override
	{
		if (IsOnIcon(e))								// the second of two quick clicks. Qt would open or close a folder.
		{
			mousePressEvent(e);
			return;
		}
		if (IsSecondButton(e)) return;
		Begin(e);
		WED_EditView::mouseDoubleClickEvent(e);
		if (WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(WED_GetCellEditor(this))) popup->Clicked(e->globalPosition(), e->timestamp());		// a third click does nothing
	}
	void	mouseMoveEvent(QMouseEvent * e) override
	{
		mHeld = e->buttons() & Qt::LeftButton;
		if (!e->buttons() || (mHeld && !mOnIcon)) QTreeView::mouseMoveEvent(e);		// from an icon it would draw a selection or drag, and Qt drags with any button
	}
	void	mouseReleaseEvent(QMouseEvent * e) override
	{
		if (IsSecondButton(e)) return;
		mModifiers = e->modifiers();
		WED_EditView::mouseReleaseEvent(e);
		End(e);
	}
	bool	event(QEvent * e) override
	{
		if (e->type() == QEvent::ShortcutOverride)			// comes before each key, also one of a menu
		{
			// A command must find what is marked. Other keys can come while the mouse draws. Qt's note of the buttons is wrong after some popups and drags, so it doesn't replace mHeld.
			const QKeyEvent * k = static_cast<QKeyEvent *>(e);
			const bool modifier = k->key() >= Qt::Key_Shift && k->key() <= Qt::Key_Alt;
			const bool command = !modifier && k->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
			if (!k->isAutoRepeat() && (command || !(QGuiApplication::mouseButtons() & Qt::LeftButton))) Settle();		// a repeat belongs to the key that is held
		}
		return QTreeView::event(e);
	}
	void	keyPressEvent(QKeyEvent * e) override
	{
		// Not with Alt or the like: an editor in here passes on what it can't use, as Alt+Delete. One that repeats may have begun in a text.
		if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && !(e->modifiers() & ~Qt::KeypadModifier))
		{
			if (!e->isAutoRepeat()) DeleteMarked();
			return;
		}
		if (!mHeld)											// else it is part of what the mouse does
		{
			mKeyHeld = true;
			mKeepOthers = e->modifiers() & Qt::ControlModifier;
		}
		QTreeView::keyPressEvent(e);
	}
	void	keyReleaseEvent(QKeyEvent * e) override
	{
		if (mKeyHeld && !e->isAutoRepeat()) Settle();
		QTreeView::keyReleaseEvent(e);
	}
	void	contextMenuEvent(QContextMenuEvent * e) override
	{
		XWinQtImpl * im = XQt_WindowAround(this);
		if (!im || mHeld || XWinQtLoop::IsRunning()) return;
		QMenu * menu = new QMenu(this);
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->addActions(actions());
		im->popup = menu;
		menu->popup(e->globalPos());
	}
	QPixmap	DragPicture(void)				// the name of what is dragged, the picture of a sign, or how many
	{
		const set<int> marked = Marked();
		const QModelIndex one = marked.size() == 1 ? Model()->Find(*marked.begin()) : QModelIndex();
		const QString text = one.isValid() ? one.data().toString() : QString("%1 objects").arg(marked.size());
		QLabel label(fontMetrics().elidedText(text, Qt::ElideRight, viewport()->width() / 2), this);
		label.setTextFormat(Qt::PlainText);
		if (const QPixmap sign = one.data(Qt::DecorationRole).value<QPixmap>(); !sign.isNull()) label.setPixmap(sign);
		label.setMargin(3);
		label.setAutoFillBackground(true);
		label.setBackgroundRole(QPalette::Highlight);
		label.setForegroundRole(QPalette::HighlightedText);
		label.adjustSize();
		return label.grab();
	}
	// Not Qt's own: that carries all marked rows in full width under the mouse, over the line that shows where they would go
	void	startDrag(Qt::DropActions) override
	{
		XWinQtImpl * im = XQt_WindowAround(this);
		if (!im) return;
		XWinQtKeep keep(im);
		SelectOnlyMarked();						// the drag gets the release
		if (!im->owner || Marked().empty()) return;
		const int beside = style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this);

		QDrag * drag = new QDrag(this);			// deletes itself
		drag->setMimeData(model()->mimeData({}));
		drag->setPixmap(DragPicture());
		drag->setHotSpot(QPoint(-beside, -beside / 2));
		{
			XWinQtLoop running;
			drag->exec(Qt::MoveAction);
		}
		XQtKeyTracker::Get().Clear();			// Qt keeps the keys of the drag to itself
		if (!im->owner) return;
		mOpenTimer.stop();						// else the next press, which also makes Qt ready to drag, opens a folder
		setDropIndicatorShown(false);			// else the next drag begins with the line of this one
	}
	void	dragMoveEvent(QDragMoveEvent * e) override
	{
		mDraggedTo = e->position().toPoint();
		mOpenTimer.start(700, this);
		setDropIndicatorShown(true);
		QTreeView::dragMoveEvent(e);
		if (e->isAccepted()) return;
		setDropIndicatorShown(false);			// Qt would leave the line at the last place that was allowed
		viewport()->update();
	}
	void	timerEvent(QTimerEvent * e) override		// A closed folder opens when a drag waits over it. Qt's autoExpandDelay asks QCursor, which stands still during a drag on Wayland.
	{
		if (e->timerId() != mOpenTimer.timerId())
		{
			QTreeView::timerEvent(e);
			return;
		}
		mOpenTimer.stop();
		if (state() == DraggingState) expand(indexAt(mDraggedTo));
	}
	void	focusOutEvent(QFocusEvent * e) override
	{
		Settle();
		QTreeView::focusOutEvent(e);
	}
	void	hideEvent(QHideEvent * e) override
	{
		Settle();
		QTreeView::hideEvent(e);
	}

private:

	void	Begin(QMouseEvent * e)
	{
		if (state() == DraggingState || state() == DragSelectingState) setState(NoState);	// The release before never came. A press on a triangle doesn't end that: Qt would drag from the old place, or not open the folder.
		if (mKeyHeld) Settle();
		// What counts is how it began: at its end Qt answers NoUpdate for a selection that was drawn
		mOnIcon = IsOnIcon(e);
		mKeepOthers = mOnIcon || e->modifiers() & Qt::ControlModifier;
		mSelects = false;
		mHeld = e->button() == Qt::LeftButton;
	}
	void	End(QMouseEvent * e)
	{
		if (e->button() == Qt::LeftButton) Settle();
		mKeepOthers = mSelects = false;
	}
	WED_HierarchyModel *	Model(void) const	{ return static_cast<WED_HierarchyModel *>(model()); }
	set<int>	Marked(void) const				{ return Model()->GetIDs(selectionModel()->selection()); }
	// Before a drag or Delete, as both take what the document has selected. What isn't marked goes out of that: nobody would see that it moves or goes.
	void	SelectOnlyMarked(void)
	{
		mKeepOthers = false;
		Settle();
		on_select(false);						// also if a shortcut has told the document already, but kept the others
	}
	void	DeleteMarked(void)
	{
		if (Marked().empty()) return;
		SelectOnlyMarked();
		on_delete();
	}
	bool	IsOnIcon(const QMouseEvent * e) const		{ return indexAt(e->position().toPoint()).column() > WED_HierarchyModel::NameColumn; }

	Qt::KeyboardModifiers	mModifiers;			// at the last release
	QBasicTimer		mOpenTimer;
	QPoint			mDraggedTo;
	bool			mOnIcon = false;			// the last press was on one
	bool			mKeepOthers = false;
	bool			mHeld = false;				// the left button is down, by the last event of the mouse
	bool			mKeyHeld = false;			// a key is down, and the button isn't
	bool			mUntold = false;			// the tree's selection has changed since then, and the document doesn't know
	mutable bool	mSelects = false;			// Qt has asked what this gesture selects. Not so for one on a folder's triangle.
};

/************************************************************************************************************
 * PANEL
 ************************************************************************************************************/

struct WED_HierarchyPanel::Widgets {
	QPointer<QWidget>				box;		// all are gone after XQt_Shutdown
	QLineEdit *						search;
	HierarchyView *					list;
	WED_HierarchyModel *			model;
	std::unique_ptr<GUI_QtFocus>	focus;		// goes with us, and with it the connections
};

// Not in a closed folder. QTreeView::scrollTo would open that.
static bool	CanScrollTo(const QTreeView * list, QModelIndex at)
{
	if (!at.isValid()) return false;
	while ((at = at.parent()).isValid())
		if (!list->isExpanded(at)) return false;
	return true;
}

static set<int>	SelectedIn(IResolver * resolver)
{
	vector<ISelectable *> things;
	WED_GetSelect(resolver)->GetSelectionVector(things);
	set<int> ids;
	for (ISelectable * t : things)
		if (t) ids.insert(t->GetSelectionID());
	return ids;
}

WED_HierarchyPanel::WED_HierarchyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver) :
	mParent(parent), mArchive(archive), mResolver(resolver), mWidgets(new Widgets), mSelected(SelectedIn(resolver)), mMarking(false), mCanDropKey(-1), mMissed(0)
{
	QWidget * box = mWidgets->box = new QWidget;
	mWidgets->search = new QLineEdit;
	mWidgets->search->setPlaceholderText("Search");
	mWidgets->search->setClearButtonEnabled(true);

	HierarchyView * list = mWidgets->list = new HierarchyView;
	mWidgets->model = new WED_HierarchyModel(archive, resolver, list);
	list->setModel(mWidgets->model);
	list->setItemDelegate(new NameDelegate(list));
	list->setHeaderHidden(true);
	list->setUniformRowHeights(true);
	list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list->setDragDropMode(QAbstractItemView::InternalMove);
	list->header()->setMinimumSectionSize(1);
	list->header()->setStretchLastSection(false);
	list->header()->setSectionResizeMode(QHeaderView::Fixed);
	list->header()->setSectionResizeMode(WED_HierarchyModel::NameColumn, QHeaderView::Stretch);
	const int icon = list->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, list);
	for (int column : { WED_HierarchyModel::LockColumn, WED_HierarchyModel::HideColumn }) list->header()->resizeSection(column, icon + 6);

	QVBoxLayout * column = new QVBoxLayout(box);
	column->setContentsMargins(4, 4, 4, 4);
	column->setSpacing(4);
	column->addWidget(mWidgets->search);
	column->addWidget(list);

	mWidgets->focus.reset(new GUI_QtFocus(parent, box));
	QPointer<QObject> alive(mWidgets->focus.get());			// the view lives longer than we
	list->on_select = [this, alive](bool by_key) { if (alive) Select(by_key); };
	list->on_delete = [alive, parent, list]
	{
		string name;
		int check = 0;
		if (!alive || !parent->DispatchCanHandleCommand(gui_Clear, name, check)) return;
		XWinQtKeep keep(XQt_WindowAround(list));
		parent->DispatchHandleCommand(gui_Clear);
	};
	mWidgets->model->on_rename = [this, alive](int id, const string& name) { if (alive) Rename(id, name); };
	mWidgets->model->can_drop = [this, alive](int row, int parent) { return alive && CanDrop(row, parent); };
	mWidgets->model->on_drop = [this, alive](int row, int parent) { return alive && Drop(row, parent); };
	window->AddPanel("hierarchy", "Hierarchy", xwin_panel_right, 0, box);
	XQt_SetPanelFocus(box, list);

	Update(false);
	MarkSelected();
	QObject::connect(mWidgets->search, &QLineEdit::textChanged, mWidgets->focus.get(), [this]
	{
		Update(true);
		MarkSelected();
		Reveal();
		for (QAction * a : mWidgets->list->actions()) a->setEnabled(!mWidgets->model->IsSearching());		// all is open then
	});
	QObject::connect(list, &QTreeView::expanded, mWidgets->focus.get(), [this, model = mWidgets->model](const QModelIndex& at)
	{
		if (!model->IsSearching()) mClosed.erase(model->GetID(at));
	});
	QObject::connect(list, &QTreeView::collapsed, mWidgets->focus.get(), [this, model = mWidgets->model](const QModelIndex& at)
	{
		if (!model->IsSearching()) mClosed.insert(model->GetID(at));
	});
	list->addAction("Expand All", mWidgets->focus.get(), [this]
	{
		mClosed.clear();
		OpenFolders();
	});
	list->addAction("Collapse All", mWidgets->focus.get(), [this]
	{
		const vector<int> all = mWidgets->model->GetFolders();
		mClosed.insert(all.begin(), all.end());
		OpenFolders();
	});
	QObject::connect(list, &QTreeView::clicked, mWidgets->focus.get(), [this, list](const QModelIndex& at)
	{
		if (at.column() != WED_HierarchyModel::NameColumn) Toggle(mWidgets->model->GetID(at), at.column(), list->ClickModifiers() & (Qt::ControlModifier | Qt::AltModifier));
	});
	QObject::connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, mWidgets->focus.get(), [this, list]
	{
		if (!mMarking && !list->Waits()) Select(false);
	});
	archive->AddListener(this);
}

// The window deletes the widgets, but hides first, and they still get events then. So cut them off from WED here.
WED_HierarchyPanel::~WED_HierarchyPanel()
{
	mWidgets->focus.reset();
	if (mWidgets->box) mWidgets->model->Detach();
	delete mWidgets;
}

void	WED_HierarchyPanel::OpenFolders(void)
{
	WED_HierarchyModel * model = mWidgets->model;
	mWidgets->list->scheduleDelayedItemsLayout();			// else Qt lays the tree out again for each folder
	for (int id : model->GetFolders())
		mWidgets->list->setExpanded(model->Find(id), model->IsSearching() || !mClosed.count(id));
}

void	WED_HierarchyPanel::Update(bool new_search)
{
	QTreeView * list = mWidgets->list;
	WED_HierarchyModel * model = mWidgets->model;
	const bool searched = model->IsSearching();
	int first = model->GetID(list->indexAt(QPoint(0, 0))), current = model->GetID(list->currentIndex());
	const int place = list->verticalScrollBar()->value();
	const QWidget * editor = WED_GetCellEditor(list);
	const bool editing = editor && editor->window()->focusWidget() == editor;		// not so after a click elsewhere, which ends the edit. A popup has the focus itself, but for the window it is still here.
	vector<int> nearest;									// if the current one is gone: what comes after it, then what is before it, then the same for its parent. As Qt does it.
	if (!mArchive->Fetch(current))
		for (QModelIndex at = list->currentIndex(); at.isValid(); at = at.parent())
		{
			const int count = model->rowCount(at.parent());
			for (int row = at.row(); row < count; ++row) nearest.push_back(model->GetID(at.siblingAtRow(row)));
			for (int row = at.row() - 1; row >= 0; --row) nearest.push_back(model->GetID(at.siblingAtRow(row)));
		}
	QScopedValueRollback marking(mMarking, true);
	if (!model->Fill(mWidgets->search->text()) && !new_search) return;		// the same rows can be open now, or closed again
	if (editing) list->setFocus();							// Qt has closed the editor, and given the focus to whatever comes after it
	OpenFolders();
	for (int id : nearest)
		if (model->HasRow(id))
		{
			current = id;
			break;
		}
	if (!searched && model->IsSearching())
	{
		mBefore[0] = first;
		mBefore[1] = current;
	}
	if (searched && !model->IsSearching())					// one searches to find a thing, and then to see where it is
	{
		bool selected = false;
		for (int id : mSelected)
			for (QModelIndex at = model->Find(id); at.isValid(); at = at.parent())
			{
				selected = true;
				list->expand(at.parent());
			}
		if (!selected)
		{
			first = mBefore[0];
			if (model->HasRow(mBefore[1])) current = mBefore[1];	// else it was deleted meanwhile
		}
	}
	list->setAutoScroll(false);								// else it opens the folders of the item
	list->selectionModel()->setCurrentIndex(model->Find(current), QItemSelectionModel::NoUpdate);
	list->setAutoScroll(true);
	const QModelIndex top = model->Find(first);
	if (CanScrollTo(list, top)) list->scrollTo(top, QAbstractItemView::PositionAtTop);
	else
	{
		list->doItemsLayout();								// so that the scroll bar knows how long the tree is
		list->verticalScrollBar()->setValue(place);
	}
}

void	WED_HierarchyPanel::MarkSelected(void)
{
	QTreeView * list = mWidgets->list;
	WED_HierarchyModel * model = mWidgets->model;
	QItemSelectionModel * marked = list->selectionModel();
	set<int> rows;
	for (int id : mSelected)
		if (model->CanSelect(id)) rows.insert(id);
	if (rows == model->GetIDs(marked->selection())) return;

	QScopedValueRollback marking(mMarking, true);
	QModelIndex current = marked->currentIndex();
	const QItemSelection ranges = model->GetRows(rows);
	if (!ranges.isEmpty() && !rows.count(model->GetID(current)) && !WED_GetCellEditor(list)) current = ranges.first().topLeft();	// the arrow keys go on from there
	marked->reset();										// without this Qt needs seconds for many separate rows
	marked->select(ranges, QItemSelectionModel::Select);
	list->setAutoScroll(false);
	marked->setCurrentIndex(current, QItemSelectionModel::NoUpdate);
	list->setAutoScroll(true);
	list->viewport()->update();								// reset tells nobody
}

void	WED_HierarchyPanel::Reveal(void)
{
	QTreeView * list = mWidgets->list;
	WED_HierarchyModel * model = mWidgets->model;
	for (QModelIndex at = list->indexAt(QPoint(0, 0)); at.isValid() && list->visualRect(at).top() < list->viewport()->height(); at = list->indexBelow(at))
		if (mSelected.count(model->GetID(at)) && model->CanSelect(model->GetID(at))) return;
	for (int id : mSelected)
		if (model->CanSelect(id) && CanScrollTo(list, model->Find(id)))
		{
			list->scrollTo(model->Find(id));
			return;
		}
}

void	WED_HierarchyPanel::Select(bool by_key)
{
	const HierarchyView * list = mWidgets->list;
	const WED_HierarchyModel * model = mWidgets->model;
	ISelection * s = WED_GetSelect(mResolver);
	set<int> wanted = model->GetIDs(list->selectionModel()->selection()), before = SelectedIn(mResolver);
	if (list->KeepsOthers())
		for (int id : before)
			if (!model->CanSelect(id)) wanted.insert(id);
	if (wanted == before) return;

	XWinQtImpl * im = XQt_WindowAround(mWidgets->box);
	XWinQtKeep keep(im);
	IOperation * op = dynamic_cast<IOperation *>(s);
	auto thing = [this](int id) { return dynamic_cast<ISelectable *>(mArchive->Fetch(id)); };
	op->StartOperation("Change Selection");
	for (int id : before)
		if (!wanted.count(id)) s->Erase(thing(id));
	for (int id : wanted)
		if (ISelectable * t = before.count(id) ? nullptr : thing(id)) s->Insert(t);
	mSelected = wanted;										// so that the message doesn't scroll
	op->CommitOperation();
	if (by_key) mArchive->JoinWalk();

	if (!gModeratorMode || wanted.empty()) return;			// moderator mode: the map follows
	GUI_Commander * parent = mParent;
	parent->DispatchHandleCommand(wed_ZoomSelection);
	if (!im->owner) return;									// and we are gone too
	ISelectable * sel0 = s->GetNthSelection(0);
	WED_Group * grp = SAFE_CAST(WED_Group, sel0);
	string name;
	if (grp) grp->GetName(name);
	const bool atc = SAFE_CAST(WED_RampPosition, sel0) || SAFE_CAST(WED_TaxiRoute, sel0) || SAFE_CAST(WED_TaxiRouteNode, sel0) ||
		SAFE_CAST(WED_TruckParkingLocation, sel0) || SAFE_CAST(WED_TruckDestination, sel0) || SAFE_CAST(WED_Runway, sel0) ||
		name == "Runways" || name == "Ramp Starts" || name == "Ground Vehicles" || name == "Taxi Routes" || name == "Ground Routes";
	parent->DispatchHandleCommand(atc ? wed_MapATC : wed_MapSelection);
}

void	WED_HierarchyPanel::Rename(int id, const string& name)
{
	WED_Thing * thing = dynamic_cast<WED_Thing *>(mArchive->Fetch(id));
	const char * property = WED_HierarchyModel::PropertyOf(WED_HierarchyModel::NameColumn);
	WED_PropertyCell cell;
	if (!thing || !WED_ReadProperty(thing, property, cell)) return;
	XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
	cell.val.string_val = name;								// has the kind already: a text, or a sign
	WED_WriteProperty({ thing }, property, cell.val);
}

void	WED_HierarchyPanel::Toggle(int id, int column, bool all)
{
	WED_Thing * clicked = dynamic_cast<WED_Thing *>(mArchive->Fetch(id));
	const char * property = WED_HierarchyModel::PropertyOf(column);
	int n = clicked ? clicked->FindProperty(property) : -1;
	if (n == -1) return;
	PropertyVal_t val;
	clicked->GetNthProperty(n, val);
	const bool on = !val.int_val;
	vector<WED_Thing *> things;
	if (all)												// that are marked. What else the document has selected the user doesn't see.
		for (int marked : mWidgets->model->GetIDs(mWidgets->list->selectionModel()->selection()))
			if (WED_Thing * t = dynamic_cast<WED_Thing *>(mArchive->Fetch(marked))) things.push_back(t);
	if (things.empty()) things.push_back(clicked);

	XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
	WED_Thing * started = nullptr;
	for (WED_Thing * t : things)
	{
		if ((n = t->FindProperty(property)) == -1) continue;
		const int wanted = on && !dynamic_cast<IGISPolygon *>(t->GetParent());	// the rings of a polygon must never be locked or hidden
		t->GetNthProperty(n, val);
		if (val.int_val == wanted) continue;
		if (!started) (started = t)->StartCommand(string("Change ") + property);
		val.int_val = wanted;
		t->SetNthProperty(n, val);
	}
	if (started) started->CommitCommand();
}

static int	IsInAirport(ISelectable * what, void *)				// an airport itself isn't
{
	WED_Thing * thing = dynamic_cast<WED_Thing *>(what);
	return thing && WED_GetParentAirport(thing->GetParent());
}

// Nothing leaves its airport by a slip, as an upload of that would miss it: below the last row, and at the lower edge of a row that is in no airport, only what
// is in none either can be dropped. The upper edge is the way out. Into another airport it goes everywhere: nobody hits that by a slip.
// With a search a row of the tree isn't the position in the document. And below the line of an open folder is in front of its first child: that is
// where the view draws the line. The view itself would answer "behind the folder".
pair<WED_Thing *, int>	WED_HierarchyPanel::DropTarget(int row, int parent) const
{
	const HierarchyView * list = mWidgets->list;
	const WED_HierarchyModel * model = mWidgets->model;
	QModelIndex in = model->Find(parent);
	if (row > 0 && list->DropsBelowRow())
	{
		const QModelIndex above = model->index(row - 1, 0, in);
		if (list->isExpanded(above) && model->rowCount(above))
		{
			in = above;
			row = 0;
		}
	}
	auto thing = [&](const QModelIndex& at) { return dynamic_cast<WED_Thing *>(mArchive->Fetch(model->GetID(at))); };
	WED_Thing * folder = thing(in);
	if (!folder) return { nullptr, 0 };
	const bool by_slip = list->DropsBelowRow() || (row < 0 && !in.isValid());
	if (by_slip && !WED_GetParentAirport(folder) && WED_GetSelect(mResolver)->IterateSelectionOr(IsInAirport, nullptr)) return { nullptr, 0 };
	if (row < 0 || !model->rowCount(in)) return { folder, folder->CountChildren() };
	WED_Thing * beside = thing(model->index(row ? row - 1 : 0, 0, in));		// directly behind it, else in front of it. What the search hides can follow.
	if (!beside) return { nullptr, 0 };
	return { folder, beside->GetMyPosition() + (row ? 1 : 0) };
}

bool	WED_HierarchyPanel::CanDrop(int row, int parent)
{
	const auto [in, position] = DropTarget(row, parent);
	if (!in) return false;
	if (mCanDropKey != mArchive->CacheKey()) mCanDrop.clear();
	mCanDropKey = mArchive->CacheKey();
	auto known = mCanDrop.find(in->GetID());				// the position makes no difference
	if (known == mCanDrop.end()) known = mCanDrop.emplace(in->GetID(), WED_CanMoveSelectionTo(mResolver, in, position)).first;
	return known->second;
}

bool	WED_HierarchyPanel::Drop(int row, int parent)
{
	const auto [in, position] = DropTarget(row, parent);
	if (!WED_CanMoveSelectionTo(mResolver, in, position)) return false;
	vector<WED_Thing *> things;
	WED_GetSelectionInOrder(mResolver, things);
	if (things.empty()) return false;
	const int count = things.size(), first = things[0]->GetMyPosition();
	bool there = things[0]->GetParent() == in && position >= first && position <= first + count && first + count <= in->CountChildren();
	for (int n = 0; there && n < count; ++n) there = in->GetNthChild(first + n) == things[n];
	if (there) return true;									// they are there already, one behind the other: no step

	XWinQtImpl * im = XQt_WindowAround(mWidgets->box);
	XWinQtKeep keep(im);
	mWidgets->list->expand(mWidgets->model->Find(in->GetID()));		// else what was dropped into a closed folder would vanish
	WED_DoMoveSelectionTo(mResolver, in, position);
	if (im->owner) Reveal();
	return true;
}

void	WED_HierarchyPanel::EndEdit(bool save)
{
	if (mWidgets->box) WED_EndCellEdit(mWidgets->list, save);
}

bool	WED_HierarchyPanel::HasTypedName(void) const
{
	const QWidget * editor = mWidgets->box ? WED_GetCellEditor(mWidgets->list) : nullptr;
	if (!editor) return false;
	const QModelIndex at = mWidgets->list->currentIndex();
	WED_PropertyCell cell;
	PropertyVal_t typed;
	if (NameDelegate::GetSign(at, cell)) return WED_PropertyDelegate::GetEditor(editor, cell, typed);
	const QLineEdit * field = qobject_cast<const QLineEdit *>(editor);
	return field && field->text() != at.data(Qt::EditRole).toString();
}

void	WED_HierarchyPanel::FromPrefs(IDocPrefs * prefs)
{
	mClosed.clear();										// ReadIntSetPref leaves it alone if there is nothing to read
	prefs->ReadIntSetPref(CLOSED_PREF, mClosed);
	if (mWidgets->box) OpenFolders();
}

void	WED_HierarchyPanel::Close(const set<int>& folders)
{
	mClosed.insert(folders.begin(), folders.end());
	if (mWidgets->box) OpenFolders();
}

void	WED_HierarchyPanel::ToPrefs(IDocPrefs * prefs)
{
	set<int> closed;
	for (int id : mClosed)
		if (mArchive->Fetch(id)) closed.insert(id);
	prefs->WriteIntSetPref(CLOSED_PREF, closed);
}

void	WED_HierarchyPanel::SaveAndCatchUp(void)
{
	QMetaObject::invokeMethod(mWidgets->focus.get(), [this]
	{
		WED_AfterWriting([this, alive = QPointer<QObject>(mWidgets->focus.get())]
		{
			if (!alive || !mWidgets->box || mArchive->IsCommandOpen()) return;		// the end of the command comes to ReceiveMessage
			EndEdit(true);
			if (alive && mMissed) ReceiveMessage(mArchive, msg_ArchiveChanged, 0);
		});
	}, Qt::QueuedConnection);
}

void	WED_HierarchyPanel::ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam)
{
	if (!mWidgets->box) return;
	if (inMsg == msg_ArchiveChangedEphemerally) mWidgets->list->viewport()->update();		// for each change in a command, so no more than this. And when it is given up.
	// The command that SaveAndCatchUp waits for was given up. Not now: no command is open in the middle of Undo and Redo either, and then the document is half restored
	if (mMissed && inMsg == msg_ArchiveChangedEphemerally && !mArchive->IsCommandOpen()) SaveAndCatchUp();
	if (inMsg != msg_ArchiveChanged) return;
	if (WED_IsWriting())									// a name of ours, or something in another view
	{
		mMissed |= inParam;
		// For each message, as an exception drops these, and mMissed stays. The first one that runs does it all.
		WED_AfterWriting([this, alive = QPointer<QObject>(mWidgets->focus.get())]
		{
			if (alive && mMissed) ReceiveMessage(mArchive, msg_ArchiveChanged, 0);
		});
		return;
	}
	inParam |= std::exchange(mMissed, 0);					// also if an exception has ended the write
	if (inParam & (wed_Change_CreateDestroy | wed_Change_Topology))
	{
		if (HasTypedName() && mArchive->Fetch(mWidgets->model->GetID(mWidgets->list->currentIndex())))
		{
			mMissed = inParam;								// New rows close the editor. So first the name is saved, but not in this message, as that is a command.
			SaveAndCatchUp();
			return;
		}
		Update(false);
	}
	const set<int> selected = SelectedIn(mResolver);
	const bool changed = selected != mSelected;
	mSelected = selected;
	MarkSelected();
	if (changed) Reveal();
	mWidgets->list->viewport()->update();					// names and icons
}
