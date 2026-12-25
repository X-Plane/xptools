/*
 * Copyright (c) 2007, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#include "WED_StartWindow.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Document.h"
#include "WED_DocumentWindow.h"
#include "WED_Errors.h"
#include "WED_Menus.h"
#include "WED_Messages.h"
#include "WED_PackageMgr.h"
#include "WED_UIDefs.h"
#include "WED_Version.h"
#include "GUI_Application.h"
#include "GUI_QtFocus.qt.h"
#include "PlatformUtils.h"
#include "XWin.qt.h"

#include <filesystem>

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

struct open_doc_t {
	WED_Document *			d;
	WED_DocumentWindow *	w;
	string					n;
};

static vector<open_doc_t>	sDocs;
static string				sOpening;		// the package that is just being opened, which can show dialogs. Not in sDocs yet.
static WED_StartWindow *	sStart = nullptr;

static bool	IsOpen(const string& name)
{
	return (!name.empty() && name == sOpening) || std::any_of(sDocs.begin(), sDocs.end(), [&](const open_doc_t& doc) { return doc.n == name; });
}

enum { col_Name, col_Contents, col_State };
enum { role_Package = Qt::UserRole };				// in col_Name: the name as WED knows it. On Linux it needn't be valid UTF-8.

// The name that was typed only goes to `rename`. The list shows it once the folder has it, when it is filled again.
class PackageModel : public QStandardItemModel {
public:
	using QStandardItemModel::QStandardItemModel;

	std::function<void(const string& from, const string& to)>	rename;

	bool		setData(const QModelIndex& at, const QVariant& value, int role) override
	{
		if (role != Qt::EditRole) return QStandardItemModel::setData(at, value, role);
		const QString to = value.toString();
		if (to.isEmpty() || to == at.data().toString()) return false;
		rename(at.data(role_Package).toByteArray().toStdString(), to.toStdString());
		return true;
	}
	// So F2 and a second click edit the name from every column
	QModelIndex	buddy(const QModelIndex& at) const override		{ return at.siblingAtColumn(col_Name); }
};

// One line that takes the width it gets. What doesn't fit is left out in the middle, as both ends of a path tell more.
class PathLabel : public QLabel {
public:
	PathLabel(void)
	{
		setTextFormat(Qt::PlainText);
		setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	}
protected:
	void	paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		style()->drawItemText(&p, contentsRect(), alignment(), palette(), isEnabled(),
							  fontMetrics().elidedText(text(), Qt::ElideMiddle, contentsRect().width()), foregroundRole());
	}
};

static QLabel *	BigLabel(const char * text, double factor)
{
	QLabel * label = new QLabel(text);
	QFont font = label->font();
	font.setPointSizeF(QFontInfo(font).pointSizeF() * factor);
	label->setFont(font);
	return label;
}

static QLabel *	LogoLabel(int height, qreal pixel_scale)
{
	QLabel * label = new QLabel;
	label->setPixmap(WED_Logo(height, pixel_scale));
	return label;
}

// Logo, name and version, with the widgets centered below them. All such pages have this in the same place.
static QWidget *	WelcomePage(const char * name, qreal pixel_scale, QLabel * text, QPushButton * button)
{
	QVBoxLayout * words = new QVBoxLayout;
	words->addStretch();
	words->addWidget(BigLabel("WorldEditor", 2.2));
	words->addWidget(new QLabel("Version " WED_VERSION_STRING "\n" WED_COPYRIGHT_STRING));
	words->addStretch();

	QHBoxLayout * head = new QHBoxLayout;
	head->addStretch();
	head->addWidget(LogoLabel(160, pixel_scale));
	head->addSpacing(20);
	head->addLayout(words);
	head->addStretch();

	text->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	text->setWordWrap(true);

	QWidget * page = new QWidget;
	page->setObjectName(name);
	QVBoxLayout * all = new QVBoxLayout(page);
	all->addStretch(2);
	all->addLayout(head);
	all->addSpacing(24);
	all->addWidget(text);
	QWidget * below = button ? button : new QWidget;		// the same room without a button
	if (!button) below->setFixedHeight(QPushButton("X").sizeHint().height());
	all->addSpacing(8);
	all->addWidget(below, 0, Qt::AlignHCenter);
	all->addStretch(3);
	return page;
}

WED_StartWindow::WED_StartWindow(GUI_Commander * cmder) :
	XWin(0, "WED", xwin_style_centered | xwin_style_resizable, 0, 0, 700, 500), GUI_Commander(cmder), mStarting(true)
{
	const qreal scale = mImpl->devicePixelRatioF();
	mPages = new QStackedWidget;

	mPages->addWidget(WelcomePage("starting", scale, mStatus = new QLabel, nullptr));

	mChooseFirst = new QPushButton("Choose X-Plane Folder...");
	mPages->addWidget(mNoFolderPage = WelcomePage("no_folder", scale, mWhy = new QLabel, mChooseFirst));

	mPackagePage = new QWidget;
	QVBoxLayout * title = new QVBoxLayout;
	title->addStretch();
	title->addWidget(BigLabel("Scenery packages", 1.5));
	title->addWidget(mFolder = new PathLabel);
	title->addStretch();
	QHBoxLayout * top = new QHBoxLayout;
	top->addWidget(LogoLabel(48, scale));
	top->addLayout(title, 1);
	top->addWidget(mChoose = new QPushButton("Choose X-Plane Folder..."));

	PackageModel * model = new PackageModel(mPackagePage);
	mModel = model;
	mList = new QTreeView;
	mList->setModel(mModel);
	mList->setRootIsDecorated(false);
	mList->setUniformRowHeights(true);
	mList->setAllColumnsShowFocus(true);
	mList->setAlternatingRowColors(true);
	mList->setEditTriggers(QAbstractItemView::SelectedClicked | QAbstractItemView::EditKeyPressed);

	QHBoxLayout * bottom = new QHBoxLayout;
	bottom->addWidget(mNew = new QPushButton("New Scenery Package"));
	bottom->addStretch();
	bottom->addWidget(mOpen = new QPushButton("Open Scenery Package"));

	QVBoxLayout * all = new QVBoxLayout(mPackagePage);
	all->addLayout(top);
	all->addWidget(mList, 1);
	all->addLayout(bottom);
	mPages->addWidget(mPackagePage);

	mPackagePage->setObjectName("package_page");		// the tests go by these names
	mStatus->setObjectName("status");
	mWhy->setObjectName("why");
	mChooseFirst->setObjectName("choose_first");
	mFolder->setObjectName("folder");
	mChoose->setObjectName("choose_folder");
	mList->setObjectName("packages");
	mNew->setObjectName("new_package");
	mOpen->setObjectName("open_package");

	SetWidget(mPages);
	SetMenuBarModel(gApplication->GetMenus(), true);

	mFocus = new GUI_QtFocus(this, mPages);
	QObject::connect(mChooseFirst,	&QPushButton::clicked,	mFocus, [this] { Do(wed_ChangeSystem); });
	QObject::connect(mChoose,		&QPushButton::clicked,	mFocus, [this] { Do(wed_ChangeSystem); });
	QObject::connect(mNew,			&QPushButton::clicked,	mFocus, [this] { Do(wed_NewPackage); });
	QObject::connect(mOpen,			&QPushButton::clicked,	mFocus, [this] { Do(wed_OpenPackage); });
	QObject::connect(mList,			&QTreeView::activated,	mFocus, [this](const QModelIndex& at)
	{
		mList->setCurrentIndex(at);			// Return also comes for a current row that isn't selected
		Do(wed_OpenPackage);
	});
	QObject::connect(mList->selectionModel(), &QItemSelectionModel::selectionChanged, mFocus, [this] { ShowPage(); });
	// From the event loop, when the editor has closed: this can show an alert, and it fills the list again. A command that comes
	// before that does it first. The editor also commits when the window goes, after our destructor.
	model->rename = [this, focus = QPointer<QObject>(mFocus)](const string& from, const string& to)
	{
		if (!focus) return;
		mRenameFrom = from;
		mRenameTo = to;
		QMetaObject::invokeMethod(focus, [this] { ApplyRename(); }, Qt::QueuedConnection);
	};

	Fill();
	gPackageMgr->AddListener(this);
	FocusChain(1);
	sStart = this;
}

WED_StartWindow::~WED_StartWindow()
{
	sStart = nullptr;
	delete mFocus;
}

void	WED_StartWindow::ShowMessage(const string& msg)
{
	mStarting = !msg.empty();
	if (mStarting)
	{
		mStatus->setText(QString::fromStdString(msg));
		UpdateNow();
		return;
	}

	ShowPage();
	if (!gPackageMgr->HasSystemFolder()) return;

	string name(gApplication->args.get_value("--package"));
	const bool autostart = !name.empty();
	if (!autostart) gPackageMgr->GetRecentName(name);
	if (name.empty()) return;
	if (!Select(name))	gPackageMgr->SetRecentName("");
	else if (autostart)	DispatchHandleCommand(wed_OpenPackage);
}

string	WED_StartWindow::Selected(void) const
{
	const QModelIndexList rows = mList->selectionModel()->selectedRows(col_Name);
	return rows.isEmpty() ? string() : rows[0].data(role_Package).toByteArray().toStdString();
}

bool	WED_StartWindow::Select(const string& name)
{
	for (int row = 0; row < mModel->rowCount(); ++row)
	{
		const QModelIndex at = mModel->index(row, col_Name);
		if (at.data(role_Package).toByteArray().toStdString() != name) continue;
		mList->setCurrentIndex(at);
		mList->scrollTo(at);
		return true;
	}
	return false;
}

void	WED_StartWindow::Fill(void)
{
	const string selected = Selected();
	const int scrolled = mList->verticalScrollBar()->value();

	// A double-click on another package can end a rename, and this comes between its two clicks. Qt only takes the second one as
	// a double-click if the row is still the same one.
	const int count = gPackageMgr->CountCustomPackages();
	int renamed = -1, differ = 0;
	for (int n = 0; n < count && count == mModel->rowCount(); ++n)
	{
		string name;
		gPackageMgr->GetNthPackageName(n, name);
		if (mModel->index(n, col_Name).data(role_Package).toByteArray().toStdString() == name) continue;
		renamed = n;
		++differ;
	}
	if (differ != 1 || renamed == mList->currentIndex().row())
		mModel->clear();			// closes an open editor without a rename. Removing the rows would first commit what was typed.
	mModel->setHorizontalHeaderLabels({ "Name", "Contents", "State" });
	for (int n = 0; n < count; ++n)
	{
		string name;
		gPackageMgr->GetNthPackageName(n, name);
		const bool open = IsOpen(name);
		const char * contents = gPackageMgr->HasXML(n) ? "WED Airport" : gPackageMgr->HasAPT(n) ? "Airport" : gPackageMgr->HasLibrary(n) ? "Library" : "";
		const char * state = open ? "Open" : gPackageMgr->IsDisabled(n) ? "Disabled" : "";
		QList<QStandardItem *> row = { new QStandardItem(QString::fromStdString(name)), new QStandardItem(contents), new QStandardItem(state) };
		row[col_Name]->setData(QByteArray::fromStdString(name), role_Package);
		row[col_Name]->setEditable(!open);
		for (int col = 0; col < row.size(); ++col) mModel->setItem(n, col, row[col]);
	}
	QHeaderView * header = mList->header();
	header->setStretchLastSection(false);
	header->setSectionResizeMode(QHeaderView::ResizeToContents);
	header->setSectionResizeMode(col_Name, QHeaderView::Stretch);

	Select(selected);
	mList->doItemsLayout();
	mList->verticalScrollBar()->setValue(scrolled);
}

void	WED_StartWindow::ShowPage(void)
{
	if (mStarting) return;			// the window becomes active, and the package manager reports, in the middle of that

	string folder;
	const bool has_folder = gPackageMgr->GetXPlaneFolder(folder);
	const string version = gPackageMgr->GetXPversion();
	if (version != "Unknown") folder = "X-Plane " + version + ", " + folder;
	mFolder->setText(QString::fromStdString(folder));
	mFolder->setToolTip(QString::fromStdString(folder));

	const bool can_change = sDocs.empty() && sOpening.empty();
	mChoose->setEnabled(can_change);
	mChoose->setToolTip(can_change ? "" : "Close all scenery packages to choose another folder.");
	mChooseFirst->setEnabled(can_change);
	mWhy->setText(can_change ? "To begin, choose the folder of your X-Plane installation." :
							   "The X-Plane folder can't be found. Close all scenery packages to choose another one.");
	mOpen->setEnabled(!Selected().empty());

	QWidget * page = has_folder ? mPackagePage : mNoFolderPage;
	if (page == mPages->currentWidget()) return;
	mPages->setCurrentWidget(page);
	if (has_folder)	mList->setFocus();
	else			mChooseFirst->setFocus();
}

bool	WED_StartWindow::RenamePackage(const string& from, const string& to)
{
	const int count = gPackageMgr->CountCustomPackages();
	int n = 0;
	string name;
	for (; n < count; ++n)
	{
		gPackageMgr->GetNthPackageName(n, name);
		if (name == from) break;
	}
	if (n == count || IsOpen(from)) return true;

	if (to.find_first_of("/\\") != string::npos)
	{
		DoUserAlert("The name of a package can't contain / or \\.");
		return false;
	}
	if (to[0] == '.')				// WED and X-Plane would not show it any more
	{
		DoUserAlert("The name of a package can't begin with a dot.");
		return false;
	}
	if (to.back() == ' ' || to.back() == '.')		// Windows drops both, so the folder would have another name than we think
	{
		DoUserAlert("The name of a package can't end with a space or a dot.");
		return false;
	}
	for (int other = 0; other < count; ++other)
	{
		gPackageMgr->GetNthPackageName(other, name);
		if (other == n || strcasecmp(name.c_str(), to.c_str()) != 0) continue;
		DoUserAlert("There is already a package with this name.");		// Linux and the Mac would replace it if it's empty
		return false;
	}
	for (const open_doc_t& doc : sDocs)			// its folder may be gone, but it will be saved there
	{
		if (strcasecmp(doc.n.c_str(), to.c_str()) != 0) continue;
		DoUserAlert("A package with this name is still open.");
		return false;
	}
	// The disk knows better which names are the same, and what isn't in our list. If it's our own folder, only upper and lower case change.
	auto path = [](const string& name)
	{
		const string utf8 = gPackageMgr->ComputePath("", name);
		return std::filesystem::path(reinterpret_cast<const char8_t *>(utf8.c_str()));
	};
	std::error_code err;
	if (std::filesystem::exists(std::filesystem::symlink_status(path(to), err)) && !std::filesystem::equivalent(path(from), path(to), err))
	{
		DoUserAlert("There is already a file or folder with this name in Custom Scenery.");
		return false;
	}

	const bool was = Selected() == from;		// not so if a click on another package has ended the edit. That one stays selected.
	const bool done = gPackageMgr->RenameCustomPackage(n, to);	// can show an alert. The list may have changed after that, so n is of no use.
	if (was && !Select(from)) Select(to);
	return done;
}

bool	WED_StartWindow::ApplyRename(void)
{
	if (mRenameFrom.empty()) return true;
	XWinQtKeep keep(mImpl);
	return RenamePackage(std::exchange(mRenameFrom, string()), std::exchange(mRenameTo, string()));
}

bool	WED_StartWindow::EndEdit(void)
{
	if (!sOpening.empty()) return false;
	for (QLineEdit * editor : mList->viewport()->findChildren<QLineEdit *>())
	{
		if (editor->isHidden()) continue;		// closed already, and deleted later
		// As the delegate does it for Return. Taking the focus away isn't enough, as our window needn't be the active one.
		emit mList->itemDelegate()->commitData(editor);
		emit mList->itemDelegate()->closeEditor(editor);
	}
	return ApplyRename();
}

bool	WED_StartWindow::CanQuit(void)
{
	return !sStart || sStart->EndEdit();
}

void	WED_StartWindow::Do(int command)
{
	XWinQtKeep keep(mImpl);			// opening a package can run event loops
	DispatchHandleCommand(command);
}

bool	WED_StartWindow::Closed(void)
{
	this->DispatchHandleCommand(gui_Quit);
	return false;
}

void	WED_StartWindow::Activate(int inActive)
{
	if (!inActive) return;
	FocusChain(1);
	gPackageMgr->Rescan();
	ShowPage();						// Rescan doesn't report a folder that is gone
}

bool	WED_StartWindow::MenuQuery(int cmd, string& ioName, int& ioCheck)
{
	return gApplication->MenuQuery(this, cmd, ioName, ioCheck);
}

void	WED_StartWindow::MenuPicked(int cmd)
{
	string name;
	int check = 0;
	if (!mFocus->CanHandleCommand(cmd, name, check) && !EndEdit()) return;		// Copy and the like are for the text
	gApplication->MenuPicked(this, cmd);
}

void	WED_StartWindow::ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t				inMsg,
							intptr_t				inParam)
{
	switch(inMsg) {
	case msg_DocumentDestroyed:
		sDocs.erase(std::remove_if(sDocs.begin(), sDocs.end(), [&](const open_doc_t& doc) { return doc.d == inSrc; }), sDocs.end());
		break;
	case msg_SystemFolderChanged:
	case msg_SystemFolderUpdated:
		break;
	default:
		return;
	}
	Fill();
	ShowPage();
}

int			WED_StartWindow::HandleCommand(int command)
{
	char buf[1024];

	switch(command) {
	case wed_ChangeSystem:
	case wed_NewPackage:
	case wed_OpenPackage:
		if (!EndEdit()) return 1;
	}

	switch(command) {
	case wed_ChangeSystem:
		if (!sDocs.empty()) return 1;				// they would save to the old X-Plane, with library and textures of the new one
		if (GetFilePathFromUser(getFile_PickFolder, "Please select your X-Plane folder", "Select", FILE_DIALOG_PICK_XSYSTEM, buf, sizeof(buf) ))
		{
			if (!gPackageMgr->SetXPlaneFolder(buf))
			{
				string msg = string("'") + buf + "' is not the base of a X-Plane installation.\n"
				                + "It needs to have 'Custom Scenery' and 'Resources/default scenery' folders inside it.";
				DoUserAlert(msg.c_str());
			}
			ShowPage();								// the version is read after the message of the package manager
		}
		return 1;
	case wed_NewPackage:
		if (!gPackageMgr->HasSystemFolder()) return 1;					// Ben says: buttons do NOT check whether we are command-enabled, so recheck!
		{
			const int n = gPackageMgr->CreateNewCustomPackage();
			if (n < 0) return 1;					// it has shown an alert
			string name;
			gPackageMgr->GetNthPackageName(n, name);
			Select(name);
			mList->setFocus();						// the click was on a button, and the next thing is to type a name
		}
		return 1;
	case wed_OpenPackage:
		//if(HasSystemFolder == false) is another way of saying this.
		if (!gPackageMgr->HasSystemFolder()) return 1;
		{
			const string name = Selected();
			if (name.empty()) return 1;

			for(int i = 0; i < sDocs.size(); ++i)
			if (sDocs[i].n == name)
			{
				sDocs[i].w->Show();
				return 1;
			}

				sOpening = name;
				try {
					open_doc_t nd;
					double b[4] = { -180, -90, 180, 90 };
					nd.n = name;
					nd.d = new WED_Document(name.c_str(), b);
					nd.w = new WED_DocumentWindow(name.c_str(), this->GetCmdParent(), nd.d);
					sDocs.push_back(nd);
					sOpening.clear();
					gPackageMgr->SetRecentName(name);
					nd.d->AddListener(this);
				} catch(wed_cancelled_exception&) {
					sOpening.clear();
				} catch(exception& e) {
					sOpening.clear();
					DoUserAlert(e.what());				
				} catch (...) {
					sOpening.clear();
					DoUserAlert("An unknown error occurred.");
				}
				Fill();
				ShowPage();
		}
		return 1;
	default:
		return 0;
	}

}

bool		WED_StartWindow::OpenPackage(const string& name)
{
	if (!EndEdit() || !Select(name))
		return false;
	HandleCommand(wed_OpenPackage);
	return IsOpen(name);
}

int		WED_StartWindow::CountOpenDocuments(void)
{
	return sDocs.size();
}

void	WED_StartWindow::GetNthOpenDocument(int n, WED_Document *& out_doc, WED_DocumentWindow *& out_window, string& out_package)
{
	out_doc = sDocs[n].d;
	out_window = sDocs[n].w;
	out_package = sDocs[n].n;
}

int			WED_StartWindow::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	if (!sOpening.empty()) return 0;
	switch(command) {
	case wed_NewPackage:	return gPackageMgr->HasSystemFolder();
	case wed_ChangeSystem:	return sDocs.empty();
	case wed_OpenPackage:	return gPackageMgr->HasSystemFolder() && !Selected().empty();
	default: return 0;
	}
}
