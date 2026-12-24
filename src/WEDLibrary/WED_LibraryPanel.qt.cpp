#include "WED_LibraryPanel.h"
#include "WED_LibraryMgr.h"
#include "WED_Messages.h"
#include "WED_PackageMgr.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_TableModel.qt.h"
#include "GUI_TableView.qt.h"
#include "XQtPanelKeys.qt.h"
#include "XWin.qt.h"

#include <QComboBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QVBoxLayout>

#define PANEL_WIDTH	300
#define MIN_CONTENT	500, 200		// the preview, the map's tools, and the property panes

class PanelBox : public QWidget {
public:
	QSize	sizeHint() const override	{ return QSize(PANEL_WIDTH, 500); }		// Qt takes it when the panel moves to another side
};

class PackBox : public QComboBox {
public:
	void	showPopup() override		// on the Mac this returns only when the popup closes
	{
		XWinQtImpl * im = XQt_WindowAround(this);
		if (!im) return;
		XWinQtKeep keep(im);
		XWinQtLoop running;
		QComboBox::showPopup();
	}
};

struct WED_LibraryPanel::Widgets {
	QPointer<QWidget>				box;		// all are gone after XQt_Shutdown
	QPointer<GUI_TableModel>		model;
	QLineEdit *						search;
	QComboBox *						packs;
	std::unique_ptr<GUI_QtFocus>	focus;		// goes with us, and with it the connections
};

WED_LibraryPanel::WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr) :
	mAdapter(mgr), mWidgets(new Widgets), mPack(pack_Default)
{
	QWidget * box = mWidgets->box = new PanelBox;
	mWidgets->search = new QLineEdit;
	mWidgets->search->setPlaceholderText("Search");
	mWidgets->search->setClearButtonEnabled(true);
	mWidgets->packs = new PackBox;
	mWidgets->packs->setToolTip("Filter Libraries");
	mWidgets->packs->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);		// else a long name makes the panel wider
	mWidgets->packs->setMinimumContentsLength(8);
	// Not by a click: with the focus, the next letter would choose another library instead of a map tool.
	mWidgets->packs->setFocusPolicy(Qt::TabFocus);

	GUI_TableView * list = new GUI_TableView(nullptr);
	mWidgets->model = new GUI_TableModel(&mAdapter, &mAdapter, &mAdapter, list);
	list->setModel(mWidgets->model);
	list->setShowGrid(false);
	list->horizontalHeader()->setMinimumSectionSize(1);
	list->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
	list->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
	list->on_tip = [this](int x, int y, string& tip) { return mAdapter.GetTip(x, y, tip); };

	QVBoxLayout * column = new QVBoxLayout(box);
	column->setContentsMargins(4, 4, 4, 4);
	column->setSpacing(4);
	column->addWidget(mWidgets->search);
	column->addWidget(mWidgets->packs);
	column->addWidget(list);

	window->mImpl->content->setMinimumSize(MIN_CONTENT);		// a wide panel, or the layout of a larger window, would leave no map
	window->AddPanel("library", "Library", xwin_panel_left, PANEL_WIDTH, box);
	mWidgets->focus.reset(new GUI_QtFocus(parent, box));
	// A click on what takes no focus itself, the title too, gives it to the list. So it also ends an edit in WED's own panes.
	for (QWidget * w : { box, box->parentWidget() })
	{
		w->setFocusPolicy(Qt::ClickFocus);
		w->setFocusProxy(list);
	}

	// Most lists have no icons, or one per row, and the names need the room. Not ResizeToContents: that asks for every row at each click.
	QObject::connect(mWidgets->model.data(), &QAbstractItemModel::modelReset, mWidgets->focus.get(), [this, list]
		{ list->horizontalHeader()->resizeSection(1, GUI_TableView::IconsWidth(mAdapter.GetMaxIcons())); });
	ListPacks();
	Filter();
	QObject::connect(mWidgets->search, &QLineEdit::textChanged, mWidgets->focus.get(), [this] { Filter(); });
	QObject::connect(mWidgets->packs, &QComboBox::currentIndexChanged, mWidgets->focus.get(), [this] { Filter(); });
	mgr->AddListener(this);
}

// The window hides before Qt deletes the widgets, and they still get events then. So cut them off from WED here.
WED_LibraryPanel::~WED_LibraryPanel()
{
	mWidgets->focus.reset();
	if (mWidgets->model) mWidgets->model->Detach();
	if (mWidgets->box) mWidgets->box->deleteLater();
	delete mWidgets;
}

void	WED_LibraryPanel::Filter(void)
{
	mPack = mWidgets->packs->currentData().toInt();
	mAdapter.SetFilter(mWidgets->search->text().toStdString(), mPack);
}

// The number of a package changes when others come and go, so the choice stays by name.
void	WED_LibraryPanel::ListPacks(void)
{
	QComboBox * packs = mWidgets->packs;
	const QString chosen = packs->currentText();
	{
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
		const int found = packs->findText(chosen);
		packs->setCurrentIndex(found >= 0 ? found : packs->findData(pack_Default));
	}
	if (packs->currentData().toInt() != mPack) Filter();
}

void	WED_LibraryPanel::ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam)
{
	if (inMsg == msg_LibraryChanged && mWidgets->box) ListPacks();
}
