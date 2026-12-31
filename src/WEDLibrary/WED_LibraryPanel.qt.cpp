#include "WED_LibraryPanel.h"
#include "WED_DialogUtils.qt.h"
#include "WED_LibraryMgr.h"
#include "WED_LibraryPreviewWidget.qt.h"
#include "WED_MapPane.h"
#include "WED_Messages.h"
#include "WED_PackageMgr.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_Resources.h"
#include "STLUtils.h"
#include "XWin.qt.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QPainter>
#include <QScopedValueRollback>
#include <QScreen>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

#define PANEL_WIDTH		300

/************************************************************************************************************
 * MODEL
 ************************************************************************************************************/

// Without a search a folder asks the library for its children only when the view wants them, as most stay closed. With one, everything is
// listed at once, but only what matches and the folders above it.
class LibraryModel : public QStandardItemModel {
public:
	enum { PathRole = Qt::UserRole, UnlistedRole };		// path: as WED_LibraryPanel::mSelected

	LibraryModel(WED_LibraryMgr * library, QTreeView * view) : QStandardItemModel(0, 2, view), mLibrary(library), mView(view) { }

	void		Fill(const string& search, int pack);
	bool		IsSearching(void) const								{ return !mWords.empty(); }
	QModelIndex	Find(const QString& path);							// invalid if it isn't there

	QVariant	data(const QModelIndex& at, int role) const override;
	bool		hasChildren(const QModelIndex& parent) const override	{ return canFetchMore(parent) || QStandardItemModel::hasChildren(parent); }
	bool		canFetchMore(const QModelIndex& parent) const override	{ return parent.data(UnlistedRole).toBool(); }
	void		fetchMore(const QModelIndex& parent) override
	{
		if (!canFetchMore(parent)) return;
		setData(parent, false, UnlistedRole);
		List(itemFromIndex(parent), parent.data(PathRole).toString().toStdString());
	}

private:

	bool			Matches(const string& path) const			{ return mWords.empty() || filter_match(path, mWords.begin(), mWords.end()); }
	QStandardItem *	NewFolder(const char * name, const string& path);		// null if there is nothing to show
	void			List(QStandardItem * folder, const string& path);

	WED_LibraryMgr *				mLibrary;
	QTreeView *						mView;			// for the color of its text
	int								mPack = pack_Default;
	vector<string>					mWords;
	mutable QMap<QString, QPixmap>	mPictures;		// by their tip and color
};

void	LibraryModel::Fill(const string& search, int pack)
{
	mPack = pack;
	mWords.clear();
	tokenize_string_func(search.begin(), search.end(), back_inserter(mWords), ::isspace);
	removeRows(0, rowCount());
	for (const char * name : { "Local", "Library" })
		if (QStandardItem * folder = NewFolder(name, string(name) + "/")) appendRow(folder);
}

QStandardItem *	LibraryModel::NewFolder(const char * name, const string& path)
{
	QStandardItem * folder = new QStandardItem(name);
	folder->setData(QString::fromStdString(path), PathRole);
	folder->setData(!IsSearching(), UnlistedRole);
	if (IsSearching()) List(folder, path);
	if (!IsSearching() || folder->hasChildren() || Matches(path)) return folder;
	delete folder;
	return nullptr;
}

void	LibraryModel::List(QStandardItem * folder, const string& path)
{
	const size_t top = path.find('/') + 1;
	folder->setColumnCount(2);
	vector<string> children;
	mLibrary->GetResourceChildren(path.substr(top), path.compare(0, top, "Local/") ? mPack : pack_Local, children);
	for (const string& vpath : children)
	{
		const string child = path.substr(0, top) + vpath;
		const char * name = vpath.c_str() + (vpath.rfind('/') + 1);
		if (mLibrary->GetResourceType(vpath) == res_Directory)
		{
			if (QStandardItem * item = NewFolder(name, child)) folder->appendRow(item);
			continue;
		}
		if (!Matches(child)) continue;
		QStandardItem * item = new QStandardItem(name);
		item->setData(QString::fromStdString(child), PathRole);
		folder->appendRow(item);
	}
}

// The tips and icons only for what the view shows, as asking the library for all of them would make the search slow
QVariant	LibraryModel::data(const QModelIndex& at, int role) const
{
	if (role != Qt::ToolTipRole && (role != Qt::DecorationRole || at.column() == 0)) return QStandardItemModel::data(at, role);
	const string path = at.siblingAtColumn(0).data(PathRole).toString().toStdString(), vpath = path.substr(path.find('/') + 1);
	if (mLibrary->GetResourceType(vpath) < res_Object) return QVariant();			// a folder
	if (at.column() == 0)
	{
		if (mLibrary->IsResourceLocal(vpath)) return QString::fromStdString(vpath);
		string file = mLibrary->GetResourcePath(vpath);
		for (const string in : { "default scenery", "Custom Scenery" })
			if (file.rfind(in) != string::npos) file.erase(0, file.rfind(in) + in.size() + 1);
		return QString::fromStdString(file);
	}
	const bool seasons = mLibrary->IsSeasonal(vpath), regions = mLibrary->IsRegional(vpath), customized = mLibrary->IsCustomized(vpath);
	const bool variants = mLibrary->GetNumVariants(vpath) > 1;		// for now WED is reading all regions, regardless. So you get fake variants ...
	QStringList varies;
	if (seasons)	varies << "seasonally";
	if (regions)	varies << "regionally";
	if (variants)	varies << "randomly";
	QStringList tip;
	if (!varies.isEmpty())	tip << "Varies " + varies.join(',');
	if (customized)			tip << "Modified by custom library";
	if (tip.isEmpty()) return QVariant();
	if (role == Qt::ToolTipRole) return tip.join(" + ");

	// Qt has room for one picture in a cell. Not as a QIcon: that would shrink to the view's size for icons.
	// The two that are only grey get the color of the text. Of the unselected text, which reads well in a selected row too: Qt tints it a
	// little there, and the style of Windows 11 uses it for the names in both.
	const QColor color = mView->palette().color(QPalette::Text);
	QPixmap& picture = mPictures[tip.join(" + ") + color.name()];
	if (picture.isNull())
	{
		QList<QImage> icons;
		int width = 0, height = 0;
		const std::tuple<bool, const char *, bool> marks[] = {
			{ seasons, "seasons.png", false }, { variants, "variants.png", true }, { regions, "regions.png", true }, { customized, "customized.png", false } };
		for (auto& [has, name, is_grey] : marks)
			if (GUI_Resource res = has ? GUI_LoadResource(name) : nullptr)
			{
				icons << QImage::fromData(QByteArrayView(GUI_GetResourceBegin(res), GUI_GetResourceEnd(res)));
				GUI_UnloadResource(res);
				if (is_grey)
				{
					QPainter painter(&icons.last());
					painter.setCompositionMode(QPainter::CompositionMode_SourceIn);		// keeps the shape
					painter.fillRect(icons.last().rect(), color);
				}
				width += icons.last().width();
				height = max(height, icons.last().height());
			}
		picture = QPixmap(width, height);
		picture.fill(Qt::transparent);
		QPainter painter(&picture);
		int x = 0;
		for (const QImage& icon : icons)
		{
			painter.drawImage(x, 0, icon);
			x += icon.width();
		}
	}
	return picture;
}

QModelIndex	LibraryModel::Find(const QString& path)
{
	QModelIndex at;
	for (;;)
	{
		if (canFetchMore(at)) fetchMore(at);
		QModelIndex next;
		for (int row = 0; row < rowCount(at) && !next.isValid(); ++row)
		{
			const QModelIndex child = index(row, 0, at);
			const QString p = child.data(PathRole).toString();
			if (p == path) return child;
			if (path.startsWith(p.endsWith('/') ? p : p + '/', Qt::CaseInsensitive)) next = child;		// the library doesn't care about case either
		}
		if (!next.isValid()) return next;
		at = next;
	}
}

/************************************************************************************************************
 * PANEL
 ************************************************************************************************************/

struct WED_LibraryPanel::Widgets {
	QPointer<QWidget>				box;		// all are gone after XQt_Shutdown
	QLineEdit *						search;
	QComboBox *						packs;
	QTreeView *						list;
	LibraryModel *					model;
	std::unique_ptr<GUI_QtFocus>	focus;		// goes with us, and with it the connections
	QPointer<WED_LibraryPreviewWidget>	preview;
	std::unique_ptr<GUI_QtFocus>	preview_focus;
};

WED_LibraryPanel::WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr, WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr, WED_MapPane * map) :
	mLibrary(mgr), mMap(map), mWidgets(new Widgets), mMarking(false)
{
	QWidget * box = mWidgets->box = new QWidget;
	mWidgets->search = new QLineEdit;
	mWidgets->search->setPlaceholderText("Search");
	mWidgets->search->setClearButtonEnabled(true);
	mWidgets->packs = new QComboBox;
	mWidgets->packs->setToolTip("Filter Libraries");
	mWidgets->packs->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);		// else a long name makes the panel wider
	mWidgets->packs->setMinimumContentsLength(8);
	mWidgets->packs->setMaxVisibleItems(20);

	QTreeView * list = mWidgets->list = new QTreeView;
	mWidgets->model = new LibraryModel(mgr, list);
	list->setModel(mWidgets->model);
	mWidgets->model->setHorizontalHeaderLabels({ "", "" });		// else the hidden header needs room for "2" above the icons
	list->setHeaderHidden(true);
	list->setUniformRowHeights(true);
	list->setEditTriggers(QAbstractItemView::NoEditTriggers);
	list->header()->setMinimumSectionSize(1);
	list->header()->setStretchLastSection(false);
	list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
	list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

	QVBoxLayout * column = new QVBoxLayout(box);
	column->setContentsMargins(4, 4, 4, 4);
	column->setSpacing(4);
	column->addWidget(mWidgets->search);
	column->addWidget(mWidgets->packs);
	column->addWidget(list);

	window->AddPanel("library", "Library", xwin_panel_left, PANEL_WIDTH, box);
	XQt_SetPanelFocus(box, list);			// also when the panel comes to the front of its tabs (test: coveredEditorSaves)
	mWidgets->focus.reset(new GUI_QtFocus(parent, box));

	WED_LibraryPreviewWidget * preview = mWidgets->preview = new WED_LibraryPreviewWidget(res_mgr, tex_mgr);
	preview->on_pick = [this](const string& vpath) { Picked(vpath); };
	window->AddPanel("library_preview", "Library Preview", xwin_panel_left, PANEL_WIDTH, preview, 0.4);		// a low window needs room for the lists above it too
	mWidgets->preview_focus.reset(new GUI_QtFocus(parent, preview));

	ListPacks();
	Rebuild(true);
	QObject::connect(mWidgets->search, &QLineEdit::textChanged, mWidgets->focus.get(), [this] { Rebuild(true); });
	QObject::connect(mWidgets->packs, &QComboBox::currentIndexChanged, mWidgets->focus.get(), [this] { Rebuild(false); });
	QObject::connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, mWidgets->focus.get(), [this]
	{
		if (!mMarking) Select(mWidgets->list->selectionModel()->selectedRows().value(0).data(LibraryModel::PathRole).toString().toStdString());
	});
	mgr->AddListener(this);
}

// The window deletes the widgets, but hides first, and they still get events then. So cut them off from WED here.
WED_LibraryPanel::~WED_LibraryPanel()
{
	mWidgets->focus.reset();
	mWidgets->preview_focus.reset();
	if (mWidgets->preview) mWidgets->preview->Detach();
	if (mWidgets->box) mWidgets->model->clear();		// no folder is left that could ask the library
	delete mWidgets;
}

void	WED_LibraryPanel::Rebuild(bool new_search)
{
	QTreeView * list = mWidgets->list;
	LibraryModel * model = mWidgets->model;
	const bool searching = model->IsSearching();
	QStringList kept;				// folders that the user has opened, or closed in the results of a search: those start open
	std::function<void(const QModelIndex&)> keep = [&](const QModelIndex& folder)
	{
		for (int row = 0; row < model->rowCount(folder); ++row)
		{
			const QModelIndex child = model->index(row, 0, folder);
			if (model->hasChildren(child) && list->isExpanded(child) != searching) kept << child.data(LibraryModel::PathRole).toString();
			keep(child);
		}
	};
	if (!new_search) keep(QModelIndex());
	const QString first = list->indexAt(QPoint(0, 0)).data(LibraryModel::PathRole).toString();
	{
		QScopedValueRollback marking(mMarking, true);
		model->Fill(mWidgets->search->text().toStdString(), mWidgets->packs->currentData().toInt());
	}
	if (model->IsSearching()) list->expandAll();
	for (const QString& path : kept) list->setExpanded(model->Find(path), !searching);
	MarkSelected();
	if (new_search)	list->scrollTo(list->currentIndex());		// opens its folders
	else			list->scrollTo(model->Find(first), QAbstractItemView::PositionAtTop);
}

void	WED_LibraryPanel::MarkSelected(void)
{
	QScopedValueRollback marking(mMarking, true);
	mWidgets->list->setAutoScroll(false);						// else it opens the folders of the item
	// Not the list's own setCurrentIndex: after that, even with no item, Qt makes no row the current one when the list gets the focus
	mWidgets->list->selectionModel()->setCurrentIndex(mWidgets->model->Find(QString::fromStdString(mSelected)), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
	mWidgets->list->setAutoScroll(true);
}

void	WED_LibraryPanel::Select(const string& path)
{
	if (path == mSelected) return;
	mSelected = path;
	XWinQtImpl * im = XQt_WindowAround(mWidgets->box);
	XWinQtKeep keep(im);
	const string vpath = ShowSelected();
	if (!im->owner) return;				// and we are gone too
	if (!vpath.empty()) mMap->SetResource(vpath, mLibrary->GetResourceType(vpath));
}

string	WED_LibraryPanel::ShowSelected(void)
{
	const size_t top = mSelected.find('/');
	const string vpath = top + 1 < mSelected.size() ? mSelected.substr(top + 1) : mSelected.substr(0, top);
	mWidgets->preview->SetResource(vpath, mLibrary->GetResourceType(vpath), mLibrary->GetNumVariants(vpath));
	return vpath;
}

// The number of a package changes when others come and go, so the choice stays by name.
void	WED_LibraryPanel::ListPacks(void)
{
	QComboBox * packs = mWidgets->packs;
	const QString chosen = packs->currentText();
	QSignalBlocker quiet(packs);
	packs->clear();
	packs->addItem("Newly Released Items", pack_New);
	packs->addItem("Laminar Library", pack_Default);
	packs->addItem("All Libraries", pack_Library);
	for (int n = 0; n < gPackageMgr->CountPackages(); ++n)
		if (gPackageMgr->HasPublicItems(n))
		{
			string name;
			gPackageMgr->GetNthPackageName(n, name);
			packs->addItem(QString::fromStdString(name), n);
		}
	const int wanted = packs->view()->sizeHintForColumn(0) + packs->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
	packs->view()->setMinimumWidth(qMin(wanted, packs->screen()->availableGeometry().width()));		// else the list is as narrow as the box
	const int found = packs->findText(chosen);
	packs->setCurrentIndex(found >= 0 ? found : packs->findData(pack_Default));
}

void	WED_LibraryPanel::ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam)
{
	if (!mWidgets->box) return;
	if (inMsg == msg_LibraryChanged)
	{
		XWinQtKeep keep(XQt_WindowAround(mWidgets->box));
		ListPacks();
		Rebuild(false);
		ShowSelected();					// last, as we can be gone after it
	}
}

void	WED_LibraryPanel::Picked(const string& vpath)
{
	XWinQtImpl * im = XQt_WindowAround(mWidgets->box);
	XWinQtKeep keep(im);
	string path = mSelected.substr(0, mSelected.find('/') + 1) + vpath;
	if (!mWidgets->model->Find(QString::fromStdString(path)).isValid()) path = "Library/" + vpath;		// can be from there too
	Select(path);
	if (!im->owner) return;				// and we are gone too
	MarkSelected();
	mWidgets->list->scrollTo(mWidgets->list->currentIndex());
}
