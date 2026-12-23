// SPIKE, thrown away: GUI_Timer, GUI_Clipboard and GUI_Application on Qt, and the dialogs for Linux.

#include "GUI_Application.h"
#include "GUI_Window.h"
#include "GUI_Menus.h"
#include "GUI_Clipboard.h"
#include "GUI_Timer.h"
#include "AssertUtils.h"
#include "PlatformUtils.h"

#include <QtWidgets>

// TIMER
GUI_Timer::GUI_Timer(void) : mTimer(nullptr) { }
GUI_Timer::~GUI_Timer(void)
{
	if (QTimer * t = (QTimer *) mTimer) { t->disconnect(); t->stop(); t->deleteLater(); }
}
void	GUI_Timer::Start(float seconds)
{
	QTimer * t = (QTimer *) mTimer;
	if (!t)
	{
		mTimer = t = new QTimer;
		t->setTimerType(Qt::PreciseTimer);
		QObject::connect(t, &QTimer::timeout, [this] { TimerFired(); });
	}
	t->start((int) (seconds * 1000.0f + 0.5f));
}
void	GUI_Timer::Stop(void) { if (mTimer) ((QTimer *) mTimer)->stop(); }

// CLIPBOARD
static vector<string>	sTypes;
void			GUI_InitClipboard(void) { sTypes.push_back("text"); }
GUI_ClipType	GUI_RegisterPrivateClipType(const char * t)
{
	for(int n = 0; n < sTypes.size(); ++n) if (sTypes[n] == t) return n;
	sTypes.push_back(t);
	return sTypes.size() - 1;
}
GUI_ClipType	GUI_GetTextClipType(void) { return 0; }
bool			GUI_Clipboard_HasClipType(GUI_ClipType t) { return t == 0 && QGuiApplication::clipboard()->mimeData()->hasText(); }
void			GUI_Clipboard_GetTypes(vector<GUI_ClipType>& t) { t.clear(); if (GUI_Clipboard_HasClipType(0)) t.push_back(0); }
int				GUI_Clipboard_GetSize(GUI_ClipType t) { return QGuiApplication::clipboard()->text().toUtf8().size(); }
bool			GUI_Clipboard_GetData(GUI_ClipType t, int size, void * p)
{
	QByteArray b = QGuiApplication::clipboard()->text().toUtf8();
	if (b.size() != size) return false;
	memcpy(p, b.constData(), size);
	return true;
}
bool			GUI_Clipboard_SetData(int n, GUI_ClipType t[], int sizes[], const void * p[])
{
	QGuiApplication::clipboard()->setText(QString::fromUtf8((const char *) p[0], sizes[0]));
	return true;
}
bool			GUI_GetTextFromClipboard(string& s) { s = QGuiApplication::clipboard()->text().toStdString(); return !s.empty(); }
bool			GUI_SetTextToClipboard(const string& s) { QGuiApplication::clipboard()->setText(QString::fromStdString(s)); return true; }

// APPLICATION
GUI_Application *			gApplication = NULL;
static vector<XMenuModel *>	sBar;
static int					sBarTag;			// its address stands for the menu bar
static XMenuModel			sPopup;

vector<GUI_Window *>	GUI_AllWindows(void);

GUI_Application::GUI_Application(int& argc, char * argv[]) : args(argc, argv), GUI_Commander(NULL)
{
	gApplication = this;
	mDone = false;
	XQt_Init(argc, argv);
	XQt_SetTryQuit([this] { if (CanQuit()) Quit(); });
}
GUI_Application::~GUI_Application()		{ gApplication = NULL; }
void		GUI_Application::Run(void)	{ XQt_Run(); }
void		GUI_Application::Quit(void)	{ mDone = true; XQt_Quit(); }
GUI_Menu	GUI_Application::GetMenuBar(void)			{ return &sBarTag; }
GUI_Menu	GUI_Application::GetPopupContainer(void)	{ return NULL; }

void		GUI_Application::InstallMenus(GUI_Window * w, bool visible)
{
	if (!sBar.empty()) w->SetMenuBarModel(sBar, visible);
}

GUI_Menu	GUI_Application::CreateMenu(const char * title, const GUI_MenuItem_t items[], GUI_Menu parent, int item)
{
	if (parent == GetPopupContainer()) { RebuildMenu(&sPopup, items); return &sPopup; }
	XMenuModel * m = new XMenuModel;
	m->title = title;
	RebuildMenu(m, items);
	if (parent == &sBarTag)
	{
		sBar.push_back(m);
		// The start window exists before the menus do.
		static bool queued = false;
		if (!queued) { queued = true; QTimer::singleShot(0, qApp, [] { for(auto w : GUI_AllWindows()) InstallMenus(w, true); }); }
	}
	else
	{
		XMenuModel * p = (XMenuModel *) parent;
		if (item < p->items.size()) p->items[item].submenu = m;
	}
	return m;
}

void		GUI_Application::RebuildMenu(GUI_Menu menu, const GUI_MenuItem_t items[])
{
	XMenuModel * m = (XMenuModel *) menu;
	m->items.clear();
	for(int n = 0; items[n].name; ++n)
	{
		XMenuEntry e;
		e.label = items[n].name;
		if (!e.label.empty() && e.label[0] == ';') { e.disabled = true; e.label.erase(0, 1); }
		e.separator = e.label == "-";
		e.cmd = items[n].cmd; e.key = items[n].key; e.flags = items[n].flags; e.checked = items[n].checked;
		m->items.push_back(e);
	}
}

int			GUI_Application::HandleCommand(int command)
{
	switch(command) {
	case gui_About: this->AboutBox(); return 1;
	case gui_Prefs: this->Preferences(); return 1;
	case gui_Quit: if (this->CanQuit()) this->Quit(); return 1;
	default: return 0;
	}
}

int			GUI_Application::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	return command == gui_About || command == gui_Prefs || command == gui_Quit;
}

// DIALOGS (macOS and Windows keep their native ones in the spike)
#if LIN
int		GetFilePathFromUser(int type, const char * prompt, const char * action, int id, char * out, int size, const char * initial)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->get_file_path(type, prompt, action, out, size, initial);
	QString p = type == getFile_PickFolder ? QFileDialog::getExistingDirectory(nullptr, prompt, initial) :
				type == getFile_Save ? QFileDialog::getSaveFileName(nullptr, prompt, initial) : QFileDialog::getOpenFileName(nullptr, prompt, initial);
	if (p.isEmpty() || p.toUtf8().size() >= size) return 0;
	strcpy(out, p.toUtf8().constData());
	return 1;
}
char *	GetMultiFilePathFromUser(const char * prompt, const char * action, int id, const char * initial)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->get_multi_file_path(prompt, action, initial);
	return NULL;
}
void	DoUserAlert(const char * msg)
{
	LOG_MSG("I/Alert %s\n", msg);
	if (gPlatformModalHooks) { gPlatformModalHooks->user_alert(msg); return; }
	QMessageBox::warning(nullptr, "WED", QString::fromUtf8(msg));
}
int		ConfirmMessage(const char * msg, const char * ok, const char * cancel, const char * option)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->confirm_message(msg, ok, cancel, option);
	return QMessageBox::question(nullptr, "WED", QString::fromUtf8(msg), QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok;
}
int		DoSaveDiscardDialog(const char * m1, const char * m2)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->save_discard(m1, m2);
	switch(QMessageBox::question(nullptr, "WED", QString::fromUtf8(m2), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel)) {
	case QMessageBox::Save:		return close_Save;
	case QMessageBox::Discard:	return close_Discard;
	default:					return close_Cancel;
	}
}
#endif
