#include "WED_PropertyPanel.h"
#include "WED_Archive.h"
#include "WED_MapPane.h"
#include "WED_Menus.h"
#include "WED_Messages.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyEdit.h"
#include "WED_PropertyModel.qt.h"
#include "WED_TextureEditor.qt.h"
#include "WED_Thing.h"
#include "WED_ToolUtils.h"
#include "WED_UIDefs.h"
#include "GUI_QtFocus.qt.h"
#include "ILibrarian.h"
#include "PlatformUtils.h"
#include "XWin.qt.h"

#include <QGuiApplication>
#include <QHeaderView>
#include <QMenu>
#include <QPointer>
#include <QSignalBlocker>
#include <QStackedLayout>
#include <QStyle>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>
#include <functional>
#include <memory>
#include <vector>

/************************************************************************************************************
 * THE CHOICE OF THE MODE
 ************************************************************************************************************/

// Only these two functions know what the control is. It could be a box as well.

static const struct {
	int				command;
	const char *	name;									// short, so that most fit
	const char *	full_name;								// as in the menu
} kModes[] = {												// in the order of tab_*
	{ wed_MapSelection,		"Selection",	"Selection" },
	{ wed_MapPavement,		"Pavement",		"Pavement" },
	{ wed_MapATC,			"Taxi",			"Taxi Routes" },
	{ wed_MapLights,		"Lights",		"Lights and Markings" },
	{ wed_Map3D,			"3D",			"3D Objects" },
	{ wed_MapExclusions,	"Exclusion",	"Exclusions and Boundaries" },
	{ wed_MapTexture,		"Texture",		"Texture" } };
static_assert(std::size(kModes) == tab_Count);

static QWidget *	MakeModes(QObject * context, std::function<void(int mode)> on_choose)
{
	QTabBar * tabs = new QTabBar;
	tabs->setObjectName("mode");
	tabs->setExpanding(false);
	tabs->setDocumentMode(true);
	tabs->setDrawBase(false);
	tabs->setElideMode(Qt::ElideNone);
	tabs->setUsesScrollButtons(true);
	for (auto& mode : kModes) tabs->setTabToolTip(tabs->addTab(mode.name), mode.full_name);
	QObject::connect(tabs, &QTabBar::currentChanged, context, std::move(on_choose));
	return tabs;
}

static void	SetShownMode(QWidget * modes, int mode)			// without a call of on_choose
{
	const QSignalBlocker quiet(modes);
	static_cast<QTabBar *>(modes)->setCurrentIndex(mode);
}

/************************************************************************************************************
 * PANEL
 ************************************************************************************************************/

class PropertyBox : public QWidget {
public:
	std::function<void(void)>	on_visible;				// or not any more
protected:
	void	showEvent(QShowEvent * e) override
	{
		QWidget::showEvent(e);
		if (on_visible) on_visible();
	}
	void	hideEvent(QHideEvent * e) override
	{
		QWidget::hideEvent(e);
		if (on_visible) on_visible();
	}
};

struct WED_PropertyPanel::Widgets {
	QPointer<PropertyBox>			box;					// null once Qt has shut down, and then the others are gone too
	QWidget *						modes;
	QStackedLayout *				pages;
	WED_PropertyView *				table;
	WED_PropertyModel *				model;
	WED_TextureEditor *				texture;
	QTimer							refill;
	std::unique_ptr<GUI_QtFocus>	focus;
};

WED_PropertyPanel::WED_PropertyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver, int mode, double share) :
	mParent(parent), mArchive(archive), mResolver(resolver), mWidgets(new Widgets), mMode(tab_Selection)
{
	PropertyBox * box = new PropertyBox;
	mWidgets->box = box;
	mWidgets->focus.reset(new GUI_QtFocus(parent, box));
	GUI_QtFocus * focus = mWidgets->focus.get();
	mWidgets->modes = MakeModes(focus, [this](int mode) { ChooseMode(mode); });
	mWidgets->model = new WED_PropertyModel(archive, resolver, box);
	WED_PropertyView * table = mWidgets->table = new WED_PropertyView(mWidgets->model);
	mWidgets->texture = new WED_TextureEditor(archive, resolver);

	QVBoxLayout * column = new QVBoxLayout(box);
	column->setContentsMargins(4, 4, 4, 4);
	column->setSpacing(4);
	column->addWidget(mWidgets->modes);
	mWidgets->pages = new QStackedLayout(column);
	mWidgets->pages->addWidget(table);
	mWidgets->pages->addWidget(mWidgets->texture);
	ShowMode(mode);

	QPointer<QObject> alive(focus);							// the widgets live longer than we
	box->on_visible = [this, alive] { if (alive) mWidgets->refill.start(); };		// not now: it can end an edit, and Qt is in the middle of a layout
	table->on_file = [this, alive](const QModelIndex& at, bool all) { if (alive) PickFile(at, all); };
	table->on_menu = [this, alive](const QModelIndex& at, const QPoint& where) { if (alive) ShowMenu(at, where); };
	mWidgets->refill.setSingleShot(true);
	mWidgets->refill.setInterval(0);
	QObject::connect(&mWidgets->refill, &QTimer::timeout, focus, [this] { Refill(); });

	mWidgets->model->Fill();
	// With the canvas of the texture editor in it, hidden or not. If an OpenGL widget came later, Qt would make the window of a floating panel anew
	window->AddPanel("properties", "Properties", xwin_panel_right, WantedWidth(), box, share, nullptr, true);
	XQt_SetPanelFocus(box, mWidgets->pages->currentWidget());
	archive->AddListener(this);
}

// As in WED_HierarchyPanel: the widgets still get events after this
WED_PropertyPanel::~WED_PropertyPanel()
{
	mWidgets->focus.reset();
	if (mWidgets->box)
	{
		mWidgets->model->Detach();
		mWidgets->texture->Detach();
	}
	delete mWidgets;
}

int		WED_PropertyPanel::WantedWidth(void) const
{
	if (!mWidgets->box) return 0;
	// A panel that floats has a frame round it, and Qt gives it the width that it had at the side
	return mWidgets->box->sizeHint().width() + 2 * mWidgets->box->style()->pixelMetric(QStyle::PM_DockWidgetFrameWidth);
}

void	WED_PropertyPanel::EndEdit(bool save)
{
	if (!mWidgets->box) return;
	QPointer<QObject> alive(mWidgets->focus.get());
	mWidgets->texture->EndDrag();
	if (alive) WED_EndCellEdit(mWidgets->table, save);
}

bool	WED_PropertyPanel::HasTypedValue(void) const
{
	const QWidget * editor = mWidgets->box ? WED_GetCellEditor(mWidgets->table) : nullptr;
	WED_PropertyCell cell;
	PropertyVal_t typed;
	return editor && mWidgets->model->GetCell(mWidgets->table->currentIndex(), cell) && WED_PropertyDelegate::GetEditor(editor, cell, typed) && !WED_SameValue(typed, cell.val);
}

void	WED_PropertyPanel::ShowMode(int mode)
{
	if (!mWidgets->box) return;
	SetShownMode(mWidgets->modes, mode);
	const bool texture = mode == tab_Texture, before = mMode == tab_Texture;
	mMode = mode;
	if (texture == before) return;
	QPointer<QObject> alive(mWidgets->focus.get());
	if (before) mWidgets->texture->EndDrag();
	if (!alive) return;
	QWidget * page = mWidgets->table;
	if (texture) page = mWidgets->texture;
	mWidgets->pages->setCurrentWidget(page);				// takes the focus along, and that saves what is typed
	if (alive) XQt_SetPanelFocus(mWidgets->box, page);
}

void	WED_PropertyPanel::ChooseMode(int mode)
{
	const XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
	QPointer<QObject> alive(mWidgets->focus.get());
	EndEdit(true);											// the wheel over the tabs takes no focus
	if (!alive) return;
	const int before = mMode;
	ShowMode(mode);											// first: the map has the last word, if it tells us another one
	const int command = kModes[mode].command;
	string name;
	int check = 0;
	const bool done = mParent->DispatchCanHandleCommand(command, name, check) && mParent->DispatchHandleCommand(command);
	if (alive && !done) ShowMode(before);
}

void	WED_PropertyPanel::Refill(void)
{
	if (!mWidgets->box) return;
	if (WED_IsWriting())									// Qt still uses the editor, and what it writes can change all this again
	{
		WED_AfterWriting([refill = QPointer<QTimer>(&mWidgets->refill)] { if (refill) refill->start(); });
		return;
	}
	if (mArchive->IsCommandOpen()) return;					// a drag on the map: its selection can be for a moment only, and what is typed can't be saved in it. Its end starts the timer again
	WED_PropertyModel * model = mWidgets->model;
	WED_PropertyView * table = mWidgets->table;
	const bool visible = mWidgets->box->isVisible();		// Comes again when it is shown. Behind another tab it is hidden too
	if (visible && WED_GetCellEditor(table) && !model->WouldChange()) return;		// then it stays open. Without one Fill looks by itself: each look goes through the whole document

	const XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
	QPointer<QObject> alive(mWidgets->focus.get());
	WED_EndCellEdit(table, true);							// goes to the object that it was typed for, as the model still has that one. The focus goes to the table. Hidden, it can still have an editor whose popup was open: that loses no focus
	if (!alive || !visible) return;
	const QModelIndex current = table->currentIndex();
	const int id = current.isValid() ? model->GetID(current.column()) : 0;
	const string name = current.isValid() ? model->GetName(current.row()) : string();
	if (!model->Fill()) return;
	QModelIndex at = model->Find(id, name);
	if (!at.isValid() && model->columnCount()) at = model->Find(model->GetID(0), name);
	table->setAutoScroll(false);							// one looks at the same rows of one object after the other
	table->setCurrentIndex(at);
	table->setAutoScroll(true);
}

void	WED_PropertyPanel::PickFile(const QModelIndex& at, bool all)
{
	const WED_PropertyModel * model = mWidgets->model;
	WED_PropertyCell cell;
	if (!model->GetCell(at, cell)) return;
	const string name = model->GetName(at.row());			// the table can be filled again while the dialog is open
	vector<int> ids;
	if (!all) ids.push_back(model->GetID(at.column()));
	else for (int n = 0; n < model->columnCount(); ++n) ids.push_back(model->GetID(n));

	ILibrarian * librarian = WED_GetLibrarian(mResolver);
	string path = cell.val.string_val;
	librarian->LookupPath(path);
	char file[2048];
	snprintf(file, sizeof(file), "%s", path.c_str());
	QPointer<QObject> alive(mWidgets->focus.get());
	if (!GetFilePathFromUser(getFile_Open, "Pick file", "Open", FILE_DIALOG_PROPERTY_TABLE, file, sizeof(file)) || !alive) return;
	PropertyVal_t val;
	val.prop_kind = prop_FilePath;
	val.string_val = file;
	librarian->ReducePath(val.string_val);
	vector<WED_Thing *> things;
	for (int id : ids)
		if (WED_Thing * t = dynamic_cast<WED_Thing *>(mArchive->Fetch(id))) things.push_back(t);
	const XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
	WED_WriteProperty(things, name, val);
}

static bool	CanCopy(const WED_PropertyCell& cell)
{
	if (!cell.can_edit || cell.info.prop_kind != prop_EnumSet) return cell.can_edit;
	set<int> values = cell.val.set_val;
	values.erase(0);
	return !(cell.info.exclusive && values.size() > 1) && (values.empty() || *values.begin() > 0);		// WED_WriteProperty takes none with several, or without a name
}

void	WED_PropertyPanel::ShowMenu(const QModelIndex& at, const QPoint& where)
{
	WED_PropertyModel * model = mWidgets->model;
	WED_PropertyView * table = mWidgets->table;
	if (!at.isValid() || XWinQtLoop::IsRunning() || QGuiApplication::mouseButtons() & Qt::LeftButton) return;
	const int id = model->GetID(at.column());				// both for later: the table can be filled again meanwhile
	const string name = model->GetName(at.row());
	XWinQtImpl * im = XQt_WindowAround(table);
	const XWinQtKeep keep(im);
	QObject * context = mWidgets->focus.get();
	QPointer<QObject> alive(context);
	WED_EndCellEdit(table, true);
	WED_PropertyCell cell;
	if (!alive || !model->GetCell(model->Find(id, name), cell)) return;

	QMenu * menu = new QMenu(table);
	menu->setAttribute(Qt::WA_DeleteOnClose);
	if (model->columnCount() > 1)
		menu->addAction("Copy to All Selected Objects", context, [model, id, name]
		{
			model->setData(model->Find(id, name), QVariant(), WED_PropertyModel::AllRole);
		})->setEnabled(CanCopy(cell));
	if (cell.info.can_delete)
		menu->addAction("Remove " + QString::fromStdString(name).replace("&", "&&"), context, [model, table, id, name]
		{
			const XWinQtKeep keep(XQt_WindowAround(table));
			if (WED_Thing * t = model->GetThing(model->Find(id, name))) WED_DeleteProperty(t, name);
		});
	if (menu->isEmpty())
	{
		delete menu;
		return;
	}
	im->popup = menu;
	menu->popup(where);
}

void	WED_PropertyPanel::ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam)
{
	if (!mWidgets->box || (inMsg != msg_ArchiveChanged && inMsg != msg_ArchiveChangedEphemerally)) return;
	mWidgets->table->viewport()->update();
	if (mArchive->IsCommandOpen()) return;					// this comes for each change in it. And once more when it is given up, but then it isn't open
	mWidgets->table->horizontalHeader()->viewport()->update();		// the names
	mWidgets->refill.start();
}
