// Menu bars and shortcuts (src/UI/XMenuModel.h, src/UI/XQtMenus.qt.cpp), alone and in an XWin, and popup menus (XWin.qt.cpp)

#include "XWinQtTest.h"
#include "NeedPopups.h"
#include "XQtApp.qt.h"
#include "XQtMenus.qt.h"
#include "XWin.qt.h"
#include "GUI_Menus.h"
#include "PlatformUtils.h"
#include <QtTest>
#include <QAbstractEventDispatcher>
#include <QAction>
#include <QDialog>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#if APL
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <qpa/qplatformmenu.h>
#endif

enum { cmd_New = GUI_APP_MENUS, cmd_Sub, cmd_Up, cmd_Down, cmd_First };

// Knows the answers that WED would give and writes down what it is asked and told
struct Owner {
	struct Answer { bool allowed = true; string name; int check = 0; };
	std::map<int, Answer>	answers;
	QStringList				log;					// "pick <cmd>" and "key <ch> <vk> <flags>"
	std::map<int, int>		asked;
	std::function<void()>	in_query, in_picked;

	XQtMenuHandler	Handler()
	{
		XQtMenuHandler h;
		h.query = [this](int cmd, string& name, int& check) {
			++asked[cmd];
			const Answer a = answers[cmd];
			if (!a.name.empty()) name = a.name;
			check = a.check;
			if (in_query) in_query();
			return a.allowed;
		};
		h.picked = [this](int cmd) {
			log << QString("pick %1").arg(cmd);
			if (in_picked) in_picked();
		};
		h.refused_arrow = [this](const XKey& k) { log << QString("key %1 %2 %3").arg(k.ch).arg(k.vk).arg(k.flags); };
		return h;
	}
};

// As the window of an XWin: a QMainWindow with one widget that takes the keys
struct Window {
	struct Keys : QWidget {
		int presses = 0;
		bool event(QEvent * e) override
		{
			if (e->type() != QEvent::KeyPress)
				return QWidget::event(e);
			if (!XQt_MapKey(*static_cast<QKeyEvent *>(e)).empty())		// not Control and Shift themselves
				++presses;
			return true;
		}
	};
	QPointer<QMainWindow>	win = new QMainWindow;
	Keys *					keys = new Keys;

	Window()
	{
		keys->setFocusPolicy(Qt::StrongFocus);
		win->setCentralWidget(keys);
		win->resize(400, 200);
	}
	~Window() { delete win; }
	bool	Show()
	{
		win->show();
		win->raise();					// on the Mac only this activates the program
		win->activateWindow();
		keys->setFocus();
		return QTest::qWaitForWindowActive(win);
	}
	void	Press(QKeySequence s)
	{
		QTest::keyPress(win->windowHandle(), s[0].key(), s[0].keyboardModifiers());
		if (win)
			QTest::keyRelease(win->windowHandle(), s[0].key(), s[0].keyboardModifiers());
	}
	QMenu *	Menu(int n) { return win->menuBar()->actions().at(n)->menu(); }
};

static const GUI_MenuItem_t	kFile[] = {
{	"&New...",		'N',			gui_ControlFlag,				0,	cmd_New		},
{	"-",			0,				0,								0,	0			},
{	"Convert To",	0,				0,								0,	0			},
{	"-",			0,				0,								0,	0			},
{	"A/B && C",		0,				0,								0,	gui_Save	},
{	"&Parent",		GUI_KEY_UP,		gui_ControlFlag,				0,	cmd_Up		},
{	"E&xit",		0,				0,								0,	gui_Quit	},
{	NULL,			0,				0,								0,	0			},
};

static const GUI_MenuItem_t	kConvert[] = {
{	"&Line",		'L',			gui_ControlFlag + gui_ShiftFlag,	0,	cmd_Sub	},
{	NULL,			0,				0,								0,	0			},
};

// The menus above, attached as WED_MakeMenus does it
struct Models {
	XMenuModel	file, convert;
	Models()
	{
		file.title = "&File";
		XMenu_SetItems(file, kFile);
		XMenu_SetItems(convert, kConvert);
		file.items[2].submenu = &convert;
	}
	vector<XMenuModel *>	Bar() { return { &file }; }
};

// Every shortcut in WED_Menus.cpp, in its order
static const struct { char key; int flags; } kWEDShortcuts[] = {
	{ 'N', 4 }, { 'O', 4 }, { 'W', 4 }, { 'S', 4 }, { 'V', 5 }, { 'B', 4 },
	{ 'Z', 4 }, { 'Z', 5 }, { 'X', 4 }, { 'C', 4 }, { 'V', 4 }, { 'G', 4 }, { 'G', 5 }, { 'E', 4 }, { 'L', 4 }, { 'B', 5 },
	{ 'Q', 4 }, { 'Q', 5 }, { 'M', 5 }, { 'R', 5 }, { 'R', 4 }, { '[', 5 }, { '[', 4 }, { ']', 4 }, { ']', 5 },
	{ 'D', 5 },
	{ '/', 5 }, { '/', 6 }, { '/', 4 }, { 'P', 4 },
	{ 'P', 5 }, { 'U', 4 }, { 'U', 5 },
	{ '1', 4 }, { '2', 4 }, { '3', 4 }, { '4', 4 }, { '5', 4 }, { '6', 4 },
	{ 'A', 4 }, { 'D', 4 }, { GUI_KEY_UP, 4 }, { GUI_KEY_DOWN, 4 }, { GUI_KEY_UP, 5 }, { GUI_KEY_DOWN, 5 },
	{ 'A', 5 }, { 'F', 4 }, { 'E', 5 },
};

// Adds an item with the next command from cmd_First on
static void	AddShortcut(XMenuModel& m, int key, int flags)
{
	XMenuEntry e;
	e.cmd = cmd_First + int(m.items.size());
	e.label = "Item " + std::to_string(e.cmd);
	e.key = key;
	e.flags = flags;
	m.items.push_back(e);
}

static XMenuModel	AllShortcuts()
{
	XMenuModel m;
	m.title = "All";
	for (const auto& s : kWEDShortcuts)
		AddShortcut(m, s.key, s.flags);
	return m;
}

static QKeySequence	Key(int key, int flags)
{
	XMenuEntry e;
	e.key = key;
	e.flags = flags;
	return XQt_Shortcut(e);
}

static QString	Shortcut(int key, int flags) { return Key(key, flags).toString(QKeySequence::PortableText); }

class MenuTests : public QObject {
	Q_OBJECT
private slots:

	void initTestCase() { NEED_POPUPS(); }

	void cleanup() { QVERIFY(!XWin::IsBusy()); }

	// The model

	void submenuIndexCountsSeparators()
	{
		Models m;
		QCOMPARE(m.file.items.size(), size_t(7));
		QVERIFY(m.file.items[1].separator && m.file.items[3].separator && !m.file.items[2].separator);
		QCOMPARE(m.file.items[4].cmd, int(gui_Save));

		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		const QList<QAction *> items = w.Menu(0)->actions();
		QCOMPARE(items.size(), 7);
		for (int n = 0; n < 7; ++n)
		{
			QCOMPARE(items[n]->isSeparator(), n == 1 || n == 3);
			QCOMPARE(items[n]->menu() != nullptr, n == 2);
		}
		QCOMPARE(items[2]->text(), QString("Convert To"));
		QCOMPARE(items[2]->menu()->actions().size(), 1);
	}

	void itemsFromTable()
	{
		static const GUI_MenuItem_t items[] = {
			{ "One",		0,		0,					1,	0 },
			{ ";Two",		0,		0,					0,	0 },
			{ "-",			0,		0,					0,	0 },
			{ "- three",	'T',	gui_OptionAltFlag,	0,	7 },
			{ NULL,			0,		0,					0,	0 } };
		XMenuModel sub, m;
		m.items.resize(9);
		m.items[0].submenu = &sub;
		XMenu_SetItems(m, items);
		QCOMPARE(m.items.size(), size_t(4));
		QVERIFY(m.items[0].checked && !m.items[0].disabled && !m.items[0].submenu);
		QCOMPARE(m.items[1].label, string("Two"));
		QVERIFY(m.items[1].disabled && !m.items[1].checked);
		QVERIFY(m.items[2].separator);
		QCOMPARE(m.items[3].label, string("- three"));
		QVERIFY(!m.items[3].separator);
		QCOMPARE(m.items[3].key, int('T'));
		QCOMPARE(m.items[3].flags, int(gui_OptionAltFlag));
		QCOMPARE(m.items[3].cmd, 7);

		static const GUI_MenuItem_t none[] = { { NULL, 0, 0, 0, 0 } };
		XMenu_SetItems(m, none);
		QVERIFY(m.items.empty());
	}

	// Shortcuts

	void shortcutMapping()
	{
		QCOMPARE(Shortcut(0, gui_ControlFlag), QString());
		QCOMPARE(Shortcut('N', gui_ControlFlag), QString("Ctrl+N"));
		QCOMPARE(Shortcut('n', gui_ControlFlag), QString("Ctrl+N"));
		QCOMPARE(Shortcut('Z', gui_ControlFlag + gui_ShiftFlag), QString("Ctrl+Shift+Z"));
		QCOMPARE(Shortcut('K', gui_ControlFlag + gui_ShiftFlag + gui_OptionAltFlag), QString("Ctrl+Alt+Shift+K"));
		QCOMPARE(Shortcut(GUI_KEY_UP, gui_ControlFlag), QString("Ctrl+Up"));
		QCOMPARE(Shortcut(GUI_KEY_DOWN, gui_ControlFlag + gui_ShiftFlag), QString("Ctrl+Shift+Down"));
		QCOMPARE(Shortcut(GUI_KEY_LEFT, 0), QString("Left"));
		QCOMPARE(Shortcut(GUI_KEY_RIGHT, 0), QString("Right"));
		QCOMPARE(Shortcut(GUI_KEY_BACK, 0), QString("Backspace"));
		QCOMPARE(Shortcut(GUI_KEY_RETURN, gui_OptionAltFlag), QString("Alt+Return"));
#if !IBM	// on Windows the keyboard layout counts, see windowsShortcutsAreTheNativeOnes
		QCOMPARE(Shortcut('/', gui_ControlFlag + gui_ShiftFlag), QString("Ctrl+Shift+/"));
		QCOMPARE(Shortcut('/', gui_ControlFlag + gui_OptionAltFlag), QString("Ctrl+Alt+/"));
		QCOMPARE(Shortcut('[', gui_ControlFlag), QString("Ctrl+["));
		QCOMPARE(Shortcut(']', gui_ControlFlag + gui_ShiftFlag), QString("Ctrl+Shift+]"));
		QCOMPARE(Shortcut('1', gui_ControlFlag), QString("Ctrl+1"));
#endif
	}

	// Two of the same in one window would both do nothing: Qt calls them ambiguous.
	void everyWEDShortcutFiresItsOwnCommand_data()
	{
		QTest::addColumn<bool>("visible");
		QTest::newRow("menu bar") << true;
		QTest::newRow("no menu bar") << false;
	}
	void everyWEDShortcutFiresItsOwnCommand()
	{
		QFETCH(bool, visible);
		XMenuModel all = AllShortcuts();
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &all }, visible, owner.Handler());
		QVERIFY(w.Show());
		QList<QKeySequence> app_menu;
#if APL
		app_menu = { QKeySequence::Quit, QKeySequence::Preferences, QKeySequence("Ctrl+H"), QKeySequence("Ctrl+Alt+H") };
#endif
		int reserved = 0;
		for (const XMenuEntry& e : all.items)
		{
			owner.log.clear();
			w.Press(XQt_Shortcut(e));
			const bool in_app_menu = app_menu.contains(XQt_Shortcut(e));
			reserved += in_app_menu;
			QVERIFY2(owner.log == (in_app_menu ? QStringList() : QStringList(QString("pick %1").arg(e.cmd))),
				qPrintable(XQt_Shortcut(e).toString() + ": " + owner.log.join(", ")));
		}
		QCOMPARE(w.keys->presses, reserved);
		QCOMPARE(reserved, APL);			// Orthogonalize
	}

#if IBM
	// Window messages for every key that types something, with every mix of modifiers, against an accelerator table made as
	// in GUI_Application::RebuildMenu. WED uses no characters that need Shift on a US keyboard, but on others [ and / do.
	void windowsShortcutsAreTheNativeOnes_data()
	{
		QTest::addColumn<bool>("shifted");
		QTest::newRow("those of WED") << false;
		QTest::newRow("shifted and dead keys") << true;
	}
	void windowsShortcutsAreTheNativeOnes()
	{
		QFETCH(bool, shifted);
		XMenuModel all = shifted ? XMenuModel() : AllShortcuts();
		if (shifted)
		{
			AddShortcut(all, '?', gui_ControlFlag);
			AddShortcut(all, '!', gui_ControlFlag);
			AddShortcut(all, '{', gui_ControlFlag + gui_ShiftFlag);
			AddShortcut(all, '"', gui_ControlFlag);						// dead keys on US International and others
			AddShortcut(all, '`', gui_ControlFlag);
		}
		std::map<std::pair<int, int>, int> native;			// VK and gui_*Flag -> command
		for (const XMenuEntry& e : all.items)
		{
			int vk = e.key == GUI_KEY_UP ? VK_UP : e.key == GUI_KEY_DOWN ? VK_DOWN : VkKeyScan(e.key) & 0xFF;
			QVERIFY(native.emplace(std::make_pair(vk, e.flags), e.cmd).second);
		}
		vector<int> vks = { VK_BACK, VK_RETURN, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_HOME, VK_END, VK_DELETE, VK_OEM_102 };
		for (int vk = '0'; vk <= '9'; ++vk)					vks.push_back(vk);
		for (int vk = 'A'; vk <= 'Z'; ++vk)					vks.push_back(vk);
		for (int vk = VK_OEM_1; vk <= VK_OEM_3; ++vk)		vks.push_back(vk);
		for (int vk = VK_OEM_4; vk <= VK_OEM_8; ++vk)		vks.push_back(vk);

		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &all }, false, owner.Handler());
		QVERIFY(w.Show());
		HWND wnd = (HWND) w.win->winId();

		BYTE old_state[256];
		QVERIFY(GetKeyboardState(old_state));
		QStringList wrong;
		int fired = 0;
		for (int flags : { 0, 1, 4, 5, 6, 7 })				// Alt without Control is for the menu bar
			for (int vk : vks)
			{
				BYTE state[256] = { 0 };
				if (flags & gui_ShiftFlag)		state[VK_SHIFT] = state[VK_LSHIFT] = 0x80;
				if (flags & gui_ControlFlag)	state[VK_CONTROL] = state[VK_LCONTROL] = 0x80;
				if (flags & gui_OptionAltFlag)	state[VK_MENU] = state[VK_LMENU] = 0x80;
				state[vk] = 0x80;
				SetKeyboardState(state);
				owner.log.clear();
				LPARAM lparam = 1 | LPARAM(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)) << 16;
				if (vk >= VK_END && vk <= VK_DELETE)
					lparam |= 1 << 24;						// not on the keypad
				PostMessageW(wnd, WM_KEYDOWN, vk, lparam);
				for (int n = 0; n < 20; ++n)
					QCoreApplication::processEvents();
				PostMessageW(wnd, WM_KEYUP, vk, lparam | 0xC0000000);
				for (int n = 0; n < 5; ++n)
					QCoreApplication::processEvents();

				auto want = native.find({ vk, flags });
				QStringList want_log;
				if (want != native.end())
				{
					want_log << QString("pick %1").arg(want->second);
					++fired;
				}
				if (owner.log != want_log)
					wrong << QString("VK %1 flags %2: %3, native %4").arg(vk, 0, 16).arg(flags).arg(owner.log.join(", "), want_log.join(", "));
			}
		SetKeyboardState(old_state);
		QVERIFY2(wrong.empty(), qPrintable(wrong.join("\n")));
		QCOMPARE(fired, int(native.size()));
	}
#endif

	void firstOfTwoEqualShortcutsWins_data()		// as natively; Qt would run neither
	{
		QTest::addColumn<bool>("visible");
		QTest::newRow("menu bar") << true;
		QTest::newRow("no menu bar") << false;
	}
	void firstOfTwoEqualShortcutsWins()
	{
		QFETCH(bool, visible);
		Models m;
		m.convert.items[0].key = 'N';				// a submenu comes after all rows of its parent
		m.convert.items[0].flags = gui_ControlFlag;
		m.file.items[0].key = 0;
		m.file.items[4].key = 'N';
		m.file.items[4].flags = gui_ControlFlag;
		XMenuModel last;
		AddShortcut(last, 'N', gui_ControlFlag);
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &m.file, &last }, visible, owner.Handler());
		QVERIFY(w.Show());
		w.Press(Key('N', gui_ControlFlag));
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner.log, QStringList(2, QString("pick %1").arg(gui_Save)));
	}

	void keypadDigitsWorkToo()						// a difference with native Windows
	{
		XMenuModel m;
		AddShortcut(m, '1', gui_ControlFlag);
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &m }, false, owner.Handler());
		QVERIFY(w.Show());
		const QKeyCombination k = Key('1', gui_ControlFlag)[0];
		QTest::keyClick(w.win->windowHandle(), k.key(), k.keyboardModifiers() | Qt::KeypadModifier);
		QCOMPARE(owner.log.size(), 1);
	}

	void shortcutWorksBeforeMenuOpened()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		QVERIFY(owner.asked.empty());
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_New)));
		w.Press(Key('L', gui_ControlFlag + gui_ShiftFlag));			// in the submenu
		QCOMPARE(owner.log.size(), 2);
		QCOMPARE(owner.log[1], QString("pick %1").arg(cmd_Sub));
		QCOMPARE(w.keys->presses, 0);
	}

	void shortcutInWindowWithoutBar()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), false, owner.Handler());
		QVERIFY(w.Show());
		QVERIFY(!w.win->menuWidget());
		w.Press(Key('N', gui_ControlFlag));
		w.Press(Key('L', gui_ControlFlag + gui_ShiftFlag));
		QCOMPARE(owner.log, (QStringList{ QString("pick %1").arg(cmd_New), QString("pick %1").arg(cmd_Sub) }));
	}

	void shortcutGoesToTheActiveWindowOnly()
	{
		Models m;
		Owner owner1, owner2;
		Window w1, w2;
		XQt_SetMenus(w1.win, m.Bar(), true, owner1.Handler());
		XQt_SetMenus(w2.win, m.Bar(), false, owner2.Handler());
		QVERIFY(w1.Show());
		QVERIFY(w2.Show());
		w2.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner1.log.size(), 0);
		QCOMPARE(owner2.log.size(), 1);
	}

	void refusedCommandIsDropped()
	{
		Models m;
		Owner owner;
		owner.answers[cmd_New].allowed = false;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner.asked[cmd_New], 1);
		w.Menu(0)->actions()[0]->trigger();						// a pick
		QCOMPARE(owner.asked[cmd_New], 2);
		QVERIFY2(owner.log.empty(), qPrintable(owner.log.join(", ")));
		QCOMPARE(w.keys->presses, 0);							// swallowed, as on Windows
	}

	void refusedArrowIsAKey()
	{
		static const GUI_MenuItem_t items[] = {
			{ "Up",		GUI_KEY_UP,		gui_ControlFlag,					0,	cmd_Up },
			{ "Down",	GUI_KEY_DOWN,	gui_ControlFlag + gui_ShiftFlag,	0,	cmd_Down },
			{ NULL,		0,				0,									0,	0 } };
		XMenuModel m;
		XMenu_SetItems(m, items);
		Owner owner;
		owner.answers[cmd_Up].allowed = owner.answers[cmd_Down].allowed = false;
		Window w;
		XQt_SetMenus(w.win, { &m }, false, owner.Handler());
		QVERIFY(w.Show());
		w.Press(Key(GUI_KEY_UP, gui_ControlFlag));
		w.Press(Key(GUI_KEY_DOWN, gui_ControlFlag + gui_ShiftFlag));
		QCOMPARE(owner.log, (QStringList{
			QString("key %1 %2 %3").arg(GUI_KEY_UP).arg(int(GUI_VK_UP)).arg(gui_ControlFlag | gui_DownFlag),
			QString("key %1 %2 %3").arg(GUI_KEY_DOWN).arg(int(GUI_VK_DOWN)).arg(gui_ControlFlag | gui_ShiftFlag | gui_DownFlag) }));

		// and nothing else once it is allowed
		owner.answers[cmd_Up].allowed = true;
		owner.log.clear();
		w.Press(Key(GUI_KEY_UP, gui_ControlFlag));
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_Up)));
	}

	// A refused pick is not a key. The item can be enabled: if the menu was closed behind the user's back, as Wayland does, or
	// if the command was still allowed when the menu opened.
	void refusedPickIsNoKey()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		QMenu * menu = w.Menu(0);
		menu->popup(w.win->mapToGlobal(QPoint(50, 50)));
		QTRY_VERIFY(menu->isVisible());
		owner.answers[cmd_Up].allowed = false;
		QVERIFY(menu->actions()[5]->isEnabled());
		QTest::qWait(QApplication::doubleClickInterval() + 50);
		QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(menu->actions()[5]).center());
		QCOMPARE(owner.asked[cmd_Up], 2);						// when it opened, and for the pick
		QVERIFY2(owner.log.empty(), qPrintable(owner.log.join(", ")));

		menu->close();
		menu->actions()[5]->trigger();
		QCOMPARE(owner.asked[cmd_Up], 3);
		QVERIFY2(owner.log.empty(), qPrintable(owner.log.join(", ")));

		w.Press(Key(GUI_KEY_UP, gui_ControlFlag));				// the shortcut still is one
		QCOMPARE(owner.log.size(), 1);

		owner.log.clear();
		owner.in_picked = [&] { menu->actions()[5]->trigger(); };	// a pick in the event loop of a command that came from a key
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_New)));
	}

	void heldShortcutRepeats()
	{
		Models m;
		Owner owner;
		owner.answers[cmd_Up].allowed = false;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		for (int n = 0; n < 3; ++n)
			QTest::simulateEvent(w.win->windowHandle(), true, Qt::Key_Up, Qt::ControlModifier, QString(), n > 0);
		QTest::simulateEvent(w.win->windowHandle(), false, Qt::Key_Up, Qt::ControlModifier, QString(), false);
		QCOMPARE(owner.log.size(), 3);
	}

	// Labels, check marks and enabled state

	void openingMenuRefreshesState()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QMenu * menu = w.Menu(0);
		QAction * a = menu->actions()[0];

		owner.answers[cmd_New] = { true, "New &Thing", 1 };
		emit menu->aboutToShow();
		QCOMPARE(a->text(), QString("New &Thing"));
		QVERIFY(a->isEnabled() && a->isCheckable() && a->isChecked());
		QCOMPARE(a->shortcut().toString(), QString("Ctrl+N"));			// a new label keeps it
		QVERIFY(menu->actions()[2]->isEnabled());
		QCOMPARE(owner.asked.count(0), size_t(0));						// separators and submenus are not commands
		QCOMPARE(owner.asked.count(cmd_Sub), size_t(0));				// not open yet
		emit menu->aboutToHide();

		owner.answers[cmd_New] = { false, "", 0 };						// no new label: keep the last one
		emit menu->aboutToShow();
		QCOMPARE(a->text(), QString("New &Thing"));
		QVERIFY(!a->isEnabled() && !a->isChecked() && !a->isCheckable());
		emit menu->aboutToHide();

		owner.answers[cmd_New] = { false, "&New", 0 };					// WED does this for Undo
		emit menu->aboutToShow();
		QCOMPARE(a->text(), QString("&New"));
		emit menu->aboutToHide();

		QMenu * sub = menu->actions()[2]->menu();
		owner.answers[cmd_Sub] = { false, "", 0 };
		emit sub->aboutToShow();
		QVERIFY(!sub->actions()[0]->isEnabled());
		emit sub->aboutToHide();
	}

	void checkMarkComesFromTheOwner()			// not from Qt, which toggles checkable items
	{
		Models m;
		Owner owner;
		owner.answers[cmd_New] = { true, "", 1 };
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QMenu * menu = w.Menu(0);
		for (int n = 0; n < 2; ++n)
		{
			emit menu->aboutToShow();
			QVERIFY(menu->actions()[0]->isChecked());
			emit menu->aboutToHide();
			menu->actions()[0]->trigger();
		}
		QCOMPARE(owner.log.size(), 2);
	}

	void closingMenuReenablesActions()
	{
		Models m;
		Owner owner;
		owner.answers[cmd_New].allowed = false;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		QMenu * menu = w.Menu(0);
		emit menu->aboutToShow();
		QVERIFY(!menu->actions()[0]->isEnabled());
		emit menu->aboutToHide();
		QVERIFY(menu->actions()[0]->isEnabled());

		owner.answers[cmd_New].allowed = true;
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_New)));
	}

	void itemWithoutCommandKeepsItsState()
	{
		static const GUI_MenuItem_t items[] = {
			{ ";Off",	0,	0,	0,	0 },
			{ "On",		0,	0,	1,	0 },
			{ NULL,		0,	0,	0,	0 } };
		XMenuModel m;
		XMenu_SetItems(m, items);
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &m }, true, owner.Handler());
		QMenu * menu = w.Menu(0);
		for (int n = 0; n < 2; ++n)
		{
			QVERIFY(!menu->actions()[0]->isEnabled());
			QVERIFY(menu->actions()[1]->isEnabled() && menu->actions()[1]->isChecked());
			emit menu->aboutToShow();
			emit menu->aboutToHide();
		}
		menu->actions()[1]->trigger();
		QVERIFY(owner.asked.empty() && owner.log.empty());
	}

	void ampersandAndSlashInLabels()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QCOMPARE(w.win->menuBar()->actions()[0]->text(), QString("&File"));
		QAction * a = w.Menu(0)->actions()[4];
		QCOMPARE(a->text(), QString("A/B && C"));
		QCOMPARE(a->iconText(), QString("A/B & C"));			// what Qt shows, without the mnemonics
		QVERIFY(!a->menu());

		owner.answers[gui_Save].name = "Z\xC3\xBCrich && \xE6\xBC\xA2";
		emit w.Menu(0)->aboutToShow();
		QCOMPARE(a->text(), QString::fromUtf8("Z\xC3\xBCrich && \xE6\xBC\xA2"));
		emit w.Menu(0)->aboutToHide();
	}

	void noAutomaticMacRoles()
	{
		static const GUI_MenuItem_t items[] = {
			{ "Options...",		0,	0,	0,	cmd_New },
			{ "About Foo",		0,	0,	0,	cmd_First },
			{ "Quit it",		0,	0,	0,	cmd_Up },
			{ "Settings",		0,	0,	0,	0 },			// gets a submenu
			{ "Copy",			0,	0,	0,	gui_Copy },
			{ "&Preferences...",0,	0,	0,	gui_Prefs },
			{ "E&xit",			0,	0,	0,	gui_Quit },
			{ "&About WED",		0,	0,	0,	gui_About },
			{ NULL,				0,	0,	0,	0 } };
		XMenuModel m, sub;
		XMenu_SetItems(m, items);
		XMenu_SetItems(sub, kConvert);
		m.items[3].submenu = &sub;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, { &m }, true, owner.Handler());
		const QList<QAction *> a = w.Menu(0)->actions();
		for (int n = 0; n < 5; ++n)
			QCOMPARE(a[n]->menuRole(), QAction::NoRole);
		QCOMPARE(a[5]->menuRole(), QAction::PreferencesRole);
		QCOMPARE(a[6]->menuRole(), QAction::NoRole);
		QCOMPARE(a[6]->isVisible(), !APL);				// Qt has one in the app menu
		QCOMPARE(a[7]->menuRole(), QAction::AboutRole);
	}

#if !APL	// the Mac's menu bar is not Qt's
	void menuBarWithTheMouse()
	{
		Models m;
		Owner owner;
		owner.answers[cmd_Up].allowed = false;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		QVERIFY(w.Show());
		QMenuBar * bar = w.win->menuBar();
		QMenu * menu = w.Menu(0);
		auto open = [&] {
			// Through the window, so that Qt knows where the mouse is. A menu closes at a click near the place where the mouse was when it opened.
			const QPoint title = bar->mapTo(w.win, bar->actionGeometry(bar->actions()[0]).center());
			QTest::mouseClick(w.win->windowHandle(), Qt::LeftButton, Qt::NoModifier, title);
			return QTest::qWaitFor([&] { return menu->isVisible(); });
		};
		auto click = [&](int n) {
			QTest::qWait(QApplication::doubleClickInterval() + 50);		// Qt takes a quick second click for the first one
			QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(menu->actions()[n]).center());
		};

		QVERIFY(open());
		QVERIFY(!menu->actions()[5]->isEnabled());
		click(5);												// refused: neither a pick nor a key
		QVERIFY2(owner.log.empty(), qPrintable(owner.log.join(", ")));

		// While a menu is open the window's shortcuts rest, as natively
		QTest::keyClick(menu, Qt::Key_N, Qt::ControlModifier);
		QVERIFY2(owner.log.empty(), qPrintable(owner.log.join(", ")));

		QVERIFY(menu->isVisible());
		click(0);
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_New)));
		QTRY_VERIFY(!menu->isVisible());
		QVERIFY(menu->actions()[5]->isEnabled());

		QVERIFY(open());
		QTest::keyClick(menu, Qt::Key_Escape);
		QTRY_VERIFY(!menu->isVisible());
		QVERIFY(menu->actions()[5]->isEnabled());
		QCOMPARE(owner.log.size(), 1);
	}
#endif

	// Lifetime

	void modelsAreCopied()
	{
		Owner owner;
		Window w;
		{
			Models m;
			XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
			m.file.items.clear();
			m.convert.items.clear();
		}
		QVERIFY(w.Show());
		w.Press(Key('L', gui_ControlFlag + gui_ShiftFlag));
		emit w.Menu(0)->aboutToShow();
		emit w.Menu(0)->aboutToHide();
		QCOMPARE(owner.log, QStringList(QString("pick %1").arg(cmd_Sub)));
	}

	void newMenusReplaceTheOld_data()
	{
		QTest::addColumn<bool>("before");
		QTest::addColumn<bool>("after");
		for (int n = 0; n < 4; ++n)
			QTest::addRow("%s to %s", n & 1 ? "bar" : "no bar", n & 2 ? "bar" : "no bar") << bool(n & 1) << bool(n & 2);
	}
	void newMenusReplaceTheOld()
	{
		QFETCH(bool, before);
		QFETCH(bool, after);
		static const GUI_MenuItem_t items[] = {
			{ "Other",	'N',	gui_ControlFlag,	0,	cmd_First },
			{ NULL,		0,		0,					0,	0 } };
		Models m;
		XMenuModel other;
		XMenu_SetItems(other, items);
		Owner owner1, owner2;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), before, owner1.Handler());
		QVERIFY(w.Show());

		// From inside a pick, and the old ones must be out of the way at once
		bool pressed = false;
		owner1.in_picked = [&] {
			XQt_SetMenus(w.win, { &other }, after, owner2.Handler());
			w.Press(Key('N', gui_ControlFlag));
			pressed = true;
		};
		w.Press(Key('N', gui_ControlFlag));
		QVERIFY(pressed);
		QCOMPARE(owner1.log.size(), 1);
		QCOMPARE(owner2.log, QStringList(QString("pick %1").arg(cmd_First)));

		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		w.Press(Key('L', gui_ControlFlag + gui_ShiftFlag));		// only the old ones had it
		w.Press(Key('N', gui_ControlFlag));
		QCOMPARE(owner1.log.size(), 1);
		QCOMPARE(owner2.log.size(), 2);
		QCOMPARE(w.win->menuWidget() != nullptr, after);
		QCOMPARE(w.win->findChildren<QMenuBar *>().size(), after ? 1 : 0);
		QCOMPARE(w.win->actions().size(), after ? 0 : 1);
	}

	void deleteWindowInsideMenuPicked_data()
	{
		QTest::addColumn<bool>("visible");
		QTest::addColumn<bool>("in_query");
		for (int n = 0; n < 4; ++n)
			QTest::addRow("%s, %s", n & 1 ? "bar" : "no bar", n & 2 ? "query" : "pick") << bool(n & 1) << bool(n & 2);
	}
	void deleteWindowInsideMenuPicked()
	{
		QFETCH(bool, visible);
		QFETCH(bool, in_query);
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), visible, owner.Handler());
		QVERIFY(w.Show());
		// A command that shows a dialog runs an event loop, and that loop deletes what was closed in it
		auto close = [&] {
			QTimer::singleShot(0, w.win, [&] { w.win->hide(); w.win->deleteLater(); });
			QEventLoop loop;
			connect(w.win, &QObject::destroyed, &loop, &QEventLoop::quit);
			QTimer::singleShot(5000, &loop, &QEventLoop::quit);
			loop.exec();
		};
		(in_query ? owner.in_query : owner.in_picked) = close;
		w.Press(Key('N', gui_ControlFlag));
		QVERIFY(!w.win);
		QCOMPARE(owner.log.size(), in_query ? 0 : 1);			// nothing to pick from after the window is gone
	}

	void deleteWindowWhileMenuOpens()
	{
		Models m;
		Owner owner;
		Window w;
		XQt_SetMenus(w.win, m.Bar(), true, owner.Handler());
		owner.in_query = [&] { delete w.win; };					// not allowed in real life, but the worst case
		emit w.Menu(0)->aboutToShow();
		QVERIFY(!w.win);
		QCOMPARE(owner.asked.size(), size_t(1));				// stopped at once
	}
};

// An XWin with menus that writes down what it is told
class MenuWin : public XWin {
public:
	MenuWin(int style = xwin_style_resizable | xwin_style_visible) : XWin(0, "MenuWin", style, 50, 50, 400, 300) { }

	QStringList				log;
	std::set<int>			refused;
	bool					wants_arrows = false;
	std::function<void()>	on_down, on_query, on_picked;

	static void	Call(std::function<void()> f)		{ if (f) f(); }		// a copy: f may delete this
	void	Timer(void) override					{ }
	bool	Closed(void) override					{ log << "closed"; return false; }
	void	Resized(int w, int h) override			{ sizes << QSize(w, h); }
	void	Update(XContext) override				{ }
	void	Activate(void) override					{ }
	void	ClickDown(int, int, int) override		{ log << "down"; Call(on_down); }
	void	ClickUp(int, int, int) override			{ log << "up"; }
	void	ClickDrag(int, int, int) override		{ }
	void	ClickMove(int, int) override			{ }
	void	MouseWheel(int, int, int, int) override	{ }
	void	DragEnter(int, int) override			{ }
	void	DragOver(int, int) override				{ }
	void	DragLeave(void) override				{ }
	void	ReceiveFiles(const vector<string>&, int, int) override		{ }
	int		KeyPressed(uint32_t ch, long, long, long) override			{ log << QString("key %1").arg(ch); return 1; }
	int		HandleMenuCmd(xmenu, int) override		{ return 0; }
	bool	MenuQuery(int cmd, string&, int&) override
	{
		const bool allowed = !refused.count(cmd);
		Call(on_query);
		return allowed;
	}
	void	MenuPicked(int cmd) override			{ log << QString("pick %1").arg(cmd); Call(on_picked); }
	bool	WantsRefusedArrows(void) override		{ return wants_arrows; }

	QList<QSize>	sizes;

	QString		TakeLog(void)	{ QString s = log.join(" | "); log.clear(); return s; }
	QWindow *	Window(void)	{ return mImpl->windowHandle(); }
	QSize		Content(void)	{ return mImpl->content->size(); }
	QPoint		At(int x, int y)	{ return mImpl->content->mapTo(mImpl, QPoint(x, y)); }		// in the window

	// Qt gives shortcuts to QApplication::activeWindow(). That follows the focus a little later, so ask for both: when a popup has
	// closed, no window has the focus for a moment, but the old one is still the active one.
	bool	WaitActive(void)
	{
		return QTest::qWaitFor([this] { return QGuiApplication::focusWindow() == Window() && QApplication::activeWindow() == mImpl; });
	}
	bool	Open(void)
	{
		Window()->raise();				// on the Mac only this activates the program
		if (!WaitActive() || !QTest::qWaitFor([this] { return !sizes.empty(); })) return false;
		QTest::mouseMove(Window(), At(100, 100));
		QTest::qWait(50);
		log.clear();
		return true;
	}
	void	Press(void)			{ QTest::mousePress(Window(), Qt::LeftButton, Qt::NoModifier, At(100, 100)); }
	void	Release(void)		{ QTest::mouseRelease(Window(), Qt::LeftButton, Qt::NoModifier, At(100, 100)); }
	void	Type(QKeySequence s)	{ QTest::keyClick(Window(), s[0].key(), s[0].keyboardModifiers()); }
};

static QString	Pick(int cmd) { return QString("pick %1").arg(cmd); }

static const GUI_MenuItem_t	kPopup[] = {
{	"One",			0,	0,	0,	0 },
{	"-",			0,	0,	0,	0 },
{	"Two",			0,	0,	1,	0 },
{	";Off",			0,	0,	0,	0 },
{	"A/B && C",		0,	0,	0,	0 },
{	NULL,			0,	0,	0,	0 },
};

// The functions of QTest call processEvents() without an XWinQtBusy, which all of our own nested loops have. If that happens after
// a loop was told to end, it takes the wake-up, and the loop sleeps on.
static void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }

class XWinMenuTests : public QObject {
	Q_OBJECT

	QTimer		mWatchdog;
	QObject *	mTimers = nullptr;		// owns the timers of the current test: they use its local variables

	bool		mForced = false;		// a popup was still open after its test code, say because a check failed

	// Runs f as soon as a popup is open. f closes it.
	void	InPopup(std::function<void(QMenu *)> f)
	{
		QTimer * t = new QTimer(mTimers);
		connect(t, &QTimer::timeout, t, [this, t, f]
		{
			QMenu * menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
			if (!menu || !menu->windowHandle() || !menu->windowHandle()->isExposed()) return;
			t->stop();
			QPointer<QMenu> still(menu);
			f(menu);
			if (still && still->isVisible())
			{
				mForced = true;
				still->close();
			}
			WakeLoops();
		});
		t->start(5);
	}
	void	Later(std::function<void()> f, int ms = 1) { QTimer::singleShot(ms, mTimers, [f] { f(); WakeLoops(); }); }

	static int	Popup(XWin& w, int current = -1)
	{
		XMenuModel m;
		XMenu_SetItems(m, kPopup);
		return w.TrackPopupModel(m, 100, 100, current);
	}
	static void	ClickItem(QMenu * menu, int n)
	{
		QTest::qWait(QApplication::doubleClickInterval() + 50);		// Qt takes a quick second click for the first one
		const QPoint p = menu->actionGeometry(menu->actions()[n]).center();
		QTest::mouseMove(menu->windowHandle(), p);
		QTest::mouseClick(menu->windowHandle(), Qt::LeftButton, Qt::NoModifier, p);
	}
	static void	Escape(QMenu * menu) { QTest::keyClick(menu, Qt::Key_Escape); }

private slots:

	void initTestCase()
	{
		NEED_POPUPS();
		// A popup that nobody closes would hang the whole program
		WatchForHangs(mWatchdog, this);
	}
	void init()
	{
		mWatchdog.start(HANG_TIME);
		mTimers = new QObject;
		mForced = false;
	}
	void cleanup()
	{
		mWatchdog.stop();
		delete mTimers;
		XQt_SetCallbacks(XQtCallbacks());
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QVERIFY(!XWin::IsBusy());
		QVERIFY(!XWinQtLoop::IsRunning());
		QVERIFY(!mForced);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QVERIFY(!QApplication::activePopupWidget());
	}

	// Menu bar

	void commandsReachTheXWin_data()
	{
		QTest::addColumn<bool>("visible");
		QTest::newRow("menu bar") << true;
		QTest::newRow("no menu bar") << false;
	}
	void commandsReachTheXWin()
	{
		QFETCH(bool, visible);
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), visible);
		QCOMPARE(w.mImpl->menuWidget() != nullptr, visible);
		QVERIFY(w.Open());
		w.Type(Key('N', gui_ControlFlag));
		QCOMPARE(w.TakeLog(), Pick(cmd_New));
		w.refused = { cmd_New, cmd_Up };
		w.Type(Key('N', gui_ControlFlag));
		QCOMPARE(w.TakeLog(), QString(""));
		w.Type(Key(GUI_KEY_UP, gui_ControlFlag));
		QCOMPARE(w.TakeLog(), QString(""));
	}

	void refusedArrows_data()
	{
		QTest::addColumn<bool>("visible");
		QTest::addColumn<bool>("wanted");
		for (int n = 0; n < 4; ++n)
			QTest::addRow("%s, %s", n & 1 ? "bar" : "no bar", n & 2 ? "wanted" : "not wanted") << bool(n & 1) << bool(n & 2);
	}
	void refusedArrows()						// the 3D preview wants them, a table would change its selection
	{
		QFETCH(bool, visible);
		QFETCH(bool, wanted);
		const QString key = QString("key %1").arg(GUI_KEY_UP);
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), visible);
		w.refused = { cmd_Up };
		w.wants_arrows = wanted;
		QVERIFY(w.Open());
		QTest::keyPress(w.Window(), Qt::Key_Up, Qt::ControlModifier);
		QCOMPARE(w.TakeLog(), wanted ? key : QString(""));
		QVERIFY(XWin::IsKeyDown(GUI_VK_UP));
		QTest::keyRelease(w.Window(), Qt::Key_Up, Qt::ControlModifier);
		QCOMPARE(w.TakeLog(), QString(""));
		QVERIFY(!XWin::IsKeyDown(GUI_VK_UP));
		w.Type(Key(GUI_KEY_UP, 0));
		QCOMPARE(w.TakeLog(), key);
		w.Type(Key(GUI_KEY_LEFT, gui_ControlFlag));			// no shortcut
		QCOMPARE(w.TakeLog(), QString("key %1").arg(GUI_KEY_LEFT));
		w.refused.clear();
		w.Type(Key(GUI_KEY_UP, gui_ControlFlag));
		QCOMPARE(w.TakeLog(), Pick(cmd_Up));
	}

	void contentKeepsItsSize_data()
	{
		QTest::addColumn<bool>("resizable");
		QTest::addColumn<bool>("after_show");
		for (int n = 0; n < 4; ++n)
			QTest::addRow("%s, %s", n & 1 ? "resizable" : "fixed", n & 2 ? "after show" : "before show") << bool(n & 1) << bool(n & 2);
	}
	void contentKeepsItsSize()
	{
		QFETCH(bool, resizable);
		QFETCH(bool, after_show);
		Models m;
		MenuWin w(xwin_style_visible | (resizable ? xwin_style_resizable : 0));
		if (after_show) QVERIFY(w.Open());
		for (int n = 0; n < 3; ++n)							// as when WED makes its menus
			w.SetMenuBarModel(m.Bar(), true);
		int width = 0, height = 0;
		w.GetBounds(&width, &height);
		QCOMPARE(QSize(width, height), QSize(400, 300));
		if (!after_show) QVERIFY(w.Open());
		QTRY_COMPARE(w.Content(), QSize(400, 300));
#if !APL
		QVERIFY(w.mImpl->height() > 300);
#endif
		w.SetMenuBarModel(m.Bar(), true);					// new menus, same size
		QTest::qWait(50);
		QCOMPARE(w.Content(), QSize(400, 300));
		w.Resize(500, 350);
		QTRY_COMPARE(w.Content(), QSize(500, 350));
		w.SetMenuBarModel(m.Bar(), false);
		QTRY_COMPARE(w.mImpl->height(), 350);
		QTest::qWait(50);
		QCOMPARE(w.Content(), QSize(500, 350));
		QCOMPARE(w.sizes.last(), QSize(500, 350));
		if (!resizable) QCOMPARE(w.mImpl->maximumHeight(), 350);
	}

	void maximisedWindowKeepsItsSize()
	{
		Models m;
		MenuWin w(xwin_style_visible | xwin_style_resizable | xwin_style_fullscreen);
		QVERIFY(w.Open());
		QTRY_VERIFY(w.Content().width() > w.mImpl->screen()->availableGeometry().width() * 0.9);
		const QRect before = w.mImpl->geometry();
		w.SetMenuBarModel(m.Bar(), true);
		QTest::qWait(100);
		QVERIFY(w.mImpl->isMaximized());
		QCOMPARE(w.mImpl->geometry(), before);
		QTRY_COMPARE(w.sizes.last(), w.Content());
	}

	void deleteXWinInMenus_data()
	{
		QTest::addColumn<bool>("visible");
		QTest::addColumn<bool>("in_query");
		for (int n = 0; n < 4; ++n)
			QTest::addRow("%s, %s", n & 1 ? "bar" : "no bar", n & 2 ? "query" : "pick") << bool(n & 1) << bool(n & 2);
	}
	void deleteXWinInMenus()
	{
		QFETCH(bool, visible);
		QFETCH(bool, in_query);
		Models m;
		auto w = std::make_unique<MenuWin>();
		w->SetMenuBarModel(m.Bar(), visible);
		QVERIFY(w->Open());
		QPointer<XWinQtImpl> im = w->mImpl;
		int calls = 0;
		(in_query ? w->on_query : w->on_picked) = [&]
		{
			++calls;
			w.reset();
			QTest::qWait(20);								// a nested loop that carries out deleteLater()
			QVERIFY(im);
		};
		const QKeySequence s = Key('N', gui_ControlFlag);
		QTest::keyPress(w->Window(), s[0].key(), s[0].keyboardModifiers());
		QCOMPARE(calls, 1);
		QTRY_VERIFY(!im);
	}

#if !APL	// there the system runs the menus
	void openMenuIsBusy()
	{
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), true);
		QVERIFY(w.Open());
		bool busy_in_query = false;
		w.on_query = [&] { busy_in_query |= XWin::IsBusy(); };
		QMenuBar * bar = w.mImpl->menuBar();
		QMenu * menu = bar->actions()[0]->menu();
		auto open = [&]
		{
			QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->actionGeometry(bar->actions()[0]).center());
			return QTest::qWaitFor([&] { return menu->isVisible(); });
		};

		QVERIFY(open());
		QVERIFY(!busy_in_query);
		QVERIFY(menu->actions()[0]->isEnabled());
		QVERIFY(XWin::IsBusy());
		w.Window()->close();
#if IBM
		PostMessageW((HWND) w.mImpl->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
		QTest::qWait(50);
		QCOMPARE(w.log.count("closed"), 0);
		QMenu * sub = menu->actions()[2]->menu();
		sub->popup(menu->mapToGlobal(QPoint(50, 50)));
		QVERIFY(sub->actions()[0]->isEnabled());			// its refresh comes while the first one is open
		sub->close();
		menu->close();
		QVERIFY(!XWin::IsBusy());
		QTRY_COMPARE(w.log.count("closed"), 1);

		// Menus that are replaced or deleted while one is open
		QVERIFY(open());
		QPointer<QMenu> old(menu);
		w.SetMenuBarModel(m.Bar(), true);
		QTRY_VERIFY(!old);
		QVERIFY(!XWin::IsBusy());
	}
#endif

#if APL
	void appMenuWorksInModalWindow()			// but for Quit, which AppKit refuses then
	{
		static const GUI_MenuItem_t items[] = { { "&Preferences...", 0, 0, 0, gui_Prefs }, {} };
		XMenuModel m;
		XMenu_SetItems(m, items);
		MenuWin below;
		below.SetMenuBarModel({ &m }, true);
		QVERIFY(below.Open());
		MenuWin modal(xwin_style_visible | xwin_style_modal);
		modal.SetMenuBarModel({ &m }, true);
		QVERIFY(modal.Open());
		QVERIFY(QGuiApplication::modalWindow() == modal.Window());

		auto send = [](id object, const char * name) { return ((id (*)(id, SEL)) objc_msgSend)(object, sel_registerName(name)); };
		auto item = [](id menu, long n) { return ((id (*)(id, SEL, long)) objc_msgSend)(menu, sel_registerName("itemAtIndex:"), n); };
		id bar = send(send((id) objc_getClass("NSApplication"), "sharedApplication"), "mainMenu");
		id menu = send(item(bar, 0), "submenu");
		send(menu, "update");
		id prefs = nil;
		for (long n = 0; n < long(send(menu, "numberOfItems")); ++n)
			if (QString((const char *) send(send(item(menu, n), "keyEquivalent"), "UTF8String")) == ",")
				prefs = item(menu, n);
		QVERIFY(prefs);
		QVERIFY(((bool (*)(id, SEL)) objc_msgSend)(prefs, sel_registerName("isEnabled")));
	}

	void nativeItemsGoWithTheirMenus_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "rebuild", "rebuild in a pick", "close", "close behind a dialog" })
			QTest::newRow(how) << how;
	}
	void nativeItemsGoWithTheirMenus()			// Qt leaves that to us, see ~XQtMenuBar
	{
		QFETCH(QString, how);
		static const GUI_MenuItem_t app_items[] = {
			{ "&About WED",		0,	0,					0,	gui_About },
			{ "&Preferences...",',',	gui_ControlFlag,	0,	gui_Prefs },
			{ "E&xit",			0,	0,					0,	gui_Quit }, {} };
		XMenuModel app;
		XMenu_SetItems(app, app_items);
		Models m;
		const vector<XMenuModel *> bar = { &m.file, &app };

		auto send = [](id object, const char * name) { return ((id (*)(id, SEL)) objc_msgSend)(object, sel_registerName(name)); };
		auto item = [](id menu, long n) { return ((id (*)(id, SEL, long)) objc_msgSend)(menu, sel_registerName("itemAtIndex:"), n); };
		auto is = [](id object, const char * name) { return ((bool (*)(id, SEL)) objc_msgSend)(object, sel_registerName(name)); };
		auto main_menu = [&] { return send(send((id) objc_getClass("NSApplication"), "sharedApplication"), "mainMenu"); };
		auto app_menu = [&]						// the keys of what can be picked there, or the title without one
		{
			id menu = send(item(main_menu(), 0), "submenu");
			send(menu, "update");
			QStringList l;
			for (long n = 0; n < long(send(menu, "numberOfItems")); ++n)
				if (id i = item(menu, n); !is(i, "isHidden") && is(i, "isEnabled") && !is(i, "isSeparatorItem"))
				{
					const QString key((const char *) send(send(i, "keyEquivalent"), "UTF8String"));
					l << (key.isEmpty() ? QString((const char *) send(send(i, "title"), "UTF8String")) : key);
				}
			return l;
		};
		int quits = 0;
		XQtCallbacks cb;
		cb.try_quit = [&] { ++quits; };
		XQt_SetCallbacks(cb);
		auto press_cmd_q = [&]					// in an event loop: outside of one AppKit would end the program
		{
			QEventLoop loop;
			QTimer::singleShot(0, &loop, [&]
			{
				id q = ((id (*)(id, SEL, const char *)) objc_msgSend)((id) objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), "q");
				id e = ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, id, id, bool, unsigned short)) objc_msgSend)(
					(id) objc_getClass("NSEvent"), sel_registerName("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:charactersIgnoringModifiers:isARepeat:keyCode:"),
					10, CGPoint(), 1 << 20, 0, 0, nil, q, q, false, 12);		// NSEventTypeKeyDown, NSEventModifierFlagCommand, kVK_ANSI_Q
				((bool (*)(id, SEL, id)) objc_msgSend)(main_menu(), sel_registerName("performKeyEquivalent:"), e);
			});
			QTimer::singleShot(100, &loop, &QEventLoop::quit);
			loop.exec();
		};

		MenuWin w1;
		w1.SetMenuBarModel(bar, true);
		QVERIFY(w1.Open());
		const QStringList first = app_menu();
		QVERIFY(first.contains("About XWinQtTest") && first.contains(",") && first.contains("q"));
		auto w2 = std::make_unique<MenuWin>();
		w2->SetMenuBarModel(bar, true);
		QVERIFY(w2->Open());

		QList<QPointer<QPlatformMenuItem>> old;
		for (QMenu * menu : w2->mImpl->menuBar()->findChildren<QMenu *>())
			for (QAction * a : menu->actions())
				old << menu->platformMenu()->menuItemForTag(quintptr(a));
		QCOMPARE(old.size(), 11);
		QCOMPARE(old.count(nullptr), 0);

		QDialog dialog;							// without a menu bar, as Preferences
		if (how == "close behind a dialog")
		{
			dialog.show();
			dialog.activateWindow();
			QVERIFY(QTest::qWaitForWindowActive(&dialog));
		}
		if (how.startsWith("close"))
			w2.reset();
		else if (how == "rebuild")
			w2->SetMenuBarModel(bar, true);
		else
		{
			w2->on_picked = [&] { w2->SetMenuBarModel(bar, true); };
			const QKeySequence s = Key('N', gui_ControlFlag);
			QTest::keyClick(w2->Window(), s[0].key(), s[0].keyboardModifiers());
			QCOMPARE(w2->log.filter("pick").size(), 1);
		}
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QCOMPARE(old.count(nullptr), old.size());

		if (w2)
			QCOMPARE(app_menu(), first);
		QVERIFY(app_menu().contains("q"));		// also while no window with a menu bar is active
		press_cmd_q();
		QCOMPARE(quits, 1);
		dialog.hide();
		w1.Window()->requestActivate();
		QVERIFY(QTest::qWaitForWindowActive(w1.Window()));
		QCOMPARE(app_menu(), first);
		press_cmd_q();
		QCOMPARE(quits, 2);
	}

	void systemItemsInEditMenuDontPileUp()		// AppKit adds some for typing special characters and dictation
	{
		static const GUI_MenuItem_t edit_items[] = { { "&Undo", 'Z', gui_ControlFlag, 0, gui_Undo }, { "&Redo", 0, 0, 0, gui_Redo }, {} };
		XMenuModel edit, view;
		edit.title = "&Edit";
		XMenu_SetItems(edit, edit_items);
		view.title = "&View";
		XMenu_SetItems(view, kConvert);
		Models m;
		const vector<XMenuModel *> bar = { &m.file, &edit, &view };

		auto send = [](id object, const char * name) { return ((id (*)(id, SEL)) objc_msgSend)(object, sel_registerName(name)); };
		auto item = [](id menu, long n) { return ((id (*)(id, SEL, long)) objc_msgSend)(menu, sel_registerName("itemAtIndex:"), n); };
		auto titles = [&]
		{
			QTest::qWait(50);
			id menus = send(send((id) objc_getClass("NSApplication"), "sharedApplication"), "mainMenu");
			id menu = nil;
			for (long n = 0; n < long(send(menus, "numberOfItems")); ++n)
				if (QString((const char *) send(send(send(item(menus, n), "submenu"), "title"), "UTF8String")) == "Edit")
					menu = send(item(menus, n), "submenu");
			QStringList l;
			for (long n = 0; n < long(send(menu, "numberOfItems")); ++n)
				l << QString((const char *) send(send(item(menu, n), "title"), "UTF8String"));
			return l;
		};

		MenuWin w1;
		w1.SetMenuBarModel(bar, true);
		QVERIFY(w1.Open());
		const QStringList first = titles();
		QCOMPARE(first.value(0), QString("Undo"));
		MenuWin w2;
		w2.SetMenuBarModel(bar, true);
		QVERIFY(w2.Open());
		QCOMPARE(titles(), first);
		for (int n = 0; n < 3; ++n)
		{
			MenuWin w3;
			w3.SetMenuBarModel(bar, true);
			QVERIFY(w3.Open());
			QCOMPARE(titles(), first);
			for (MenuWin * w : { &w1, &w2 })
			{
				w->Window()->requestActivate();
				QVERIFY(QTest::qWaitForWindowActive(w->Window()));
				QCOMPARE(titles(), first);
				w->SetMenuBarModel(bar, true);
				QCOMPARE(titles(), first);
			}
		}
	}
#endif

	void noCommandsWhileAlertIsOpen()		// on the Mac the menus still work then
	{
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), true);
		QVERIFY(w.Open());
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
		bool ran = false;
		QTimer * t = new QTimer(mTimers);
		connect(t, &QTimer::timeout, t, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box) return;
			t->stop();
			w.mImpl->menuBar()->actions()[0]->menu()->actions()[0]->trigger();
			ran = true;
			box->accept();
		});
		t->start(5);
		DoUserAlert("alert");
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		QVERIFY(ran);
		QCOMPARE(w.TakeLog(), QString(""));
		w.mImpl->menuBar()->actions()[0]->menu()->actions()[0]->trigger();
		QCOMPARE(w.TakeLog(), Pick(cmd_New));
	}

	// Popup menus

	void popupReturnsIndex_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<int>("result");
		QTest::newRow("pick") << "pick" << 4;
		QTest::newRow("disabled item, then pick") << "disabled" << 2;
		QTest::newRow("keyboard") << "keyboard" << 0;
		QTest::newRow("click away") << "away" << -1;
		QTest::newRow("Escape") << "escape" << -1;
		QTest::newRow("release while it is open") << "release" << 2;
	}
	void popupReturnsIndex()
	{
		QFETCH(QString, how);
		QFETCH(int, result);
		MenuWin w;
		QVERIFY(w.Open());
		int got = -2;
		QStringList log_in_popup;
		w.on_down = [&]
		{
			w.on_down = nullptr;
			InPopup([&](QMenu * menu)
			{
				QCOMPARE(menu->actions().size(), 5);
				QVERIFY(menu->actions()[1]->isSeparator());
				QVERIFY(menu->actions()[2]->isChecked() && !menu->actions()[0]->isCheckable());
				QVERIFY(!menu->actions()[3]->isEnabled());
				QVERIFY(XWin::IsBusy());
				if (how == "release")		w.Release();
				if (how == "disabled")		{ ClickItem(menu, 3); QVERIFY(menu->isVisible()); }
				log_in_popup = w.log;
				if (how == "keyboard")		{ QTest::keyClick(menu, Qt::Key_Down); QTest::keyClick(menu, Qt::Key_Return); }
				else if (how == "escape")	Escape(menu);
				else if (how == "away")		QTest::mousePress(w.Window(), Qt::LeftButton, Qt::NoModifier, w.At(20, 20));
				else						ClickItem(menu, result);
			});
			got = Popup(w, 2);
		};
		w.Press();
		QCOMPARE(got, result);
		QCOMPARE(log_in_popup, QStringList("down"));		// no ClickUp before ClickDown has returned
		QCOMPARE(w.log, (QStringList{ "down", "up" }));
		w.Release();
		QTest::qWait(50);
		// Except on the Mac, the click that closed the popup also does what it would do without it, as natively
		if (how == "away")	QCOMPARE(w.log.count("down"), w.log.count("up"));
		else				QCOMPARE(w.log, (QStringList{ "down", "up" }));

		// and the next click is a normal one
		w.log.clear();
		w.Press();
		w.Release();
		QCOMPARE(w.log, (QStringList{ "down", "up" }));
	}

	void popupWithoutClick()				// from a key
	{
		MenuWin w;
		QVERIFY(w.Open());
		InPopup([&](QMenu * menu) { ClickItem(menu, 2); });
		QCOMPARE(Popup(w), 2);
		QCOMPARE(w.TakeLog(), QString(""));
	}

	void popupInPopupIsRefused()
	{
		MenuWin w;
		QVERIFY(w.Open());
		int second = -2;
		InPopup([&](QMenu * menu) { second = Popup(w); Escape(menu); });
		QCOMPARE(Popup(w), -1);
		QCOMPARE(second, -1);
	}

	// The Mac sends shortcuts to the menu bar even while a popup is open. Triggering the action is what it does then.
	void noCommandsInNestedLoops_data()
	{
		QTest::addColumn<QString>("loop");
		QTest::addColumn<QString>("end");
		QTest::addColumn<bool>("visible");
		for (bool visible : { true, false })
			for (const char * loop : { "popup", "drag click" })
				for (const char * end : { "Escape", "normal", "window hidden" })
					QTest::addRow("%s, %s, %s", loop, end, visible ? "bar" : "no bar") << loop << end << visible;
		for (const char * end : { "Escape", "normal" })
			QTest::addRow("drag, %s", end) << "drag" << end << true;
	}
	void noCommandsInNestedLoops()
	{
		QFETCH(QString, loop);
		QFETCH(QString, end);
		QFETCH(bool, visible);
		if (loop == "drag" && QGuiApplication::platformName() != "xcb")
			QSKIP("NOT TESTED: only on X11 can a test start a drag");
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), visible);
		w.refused = { cmd_Up };
		w.wants_arrows = true;
		QVERIFY(w.Open());
		const QKeySequence shortcut = Key('N', gui_ControlFlag);
		const QList<QAction *> actions = visible ? w.mImpl->menuBar()->actions()[0]->menu()->actions() : w.mImpl->actions();

		struct Recorder : QObject {
			std::vector<std::pair<QObject *, std::unique_ptr<QEvent>>> events;
			bool eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() == QEvent::Shortcut) events.emplace_back(o, e->clone());
				return false;
			}
		} shortcuts;
		qApp->installEventFilter(&shortcuts);
		w.Type(shortcut);
		w.Type(Key(GUI_KEY_UP, gui_ControlFlag));
		qApp->removeEventFilter(&shortcuts);
		QCOMPARE(shortcuts.events.size(), size_t(2));
		w.log.clear();

		bool ran = false;
		QStringList log;
		auto commands = [&]
		{
			QVERIFY(XWinQtLoop::IsRunning());
			w.Type(shortcut);
			w.Type(Key(GUI_KEY_UP, gui_ControlFlag));
			for (QAction * a : actions)
			{
				if (a->menu()) continue;
				a->trigger();
			}
			for (auto& s : shortcuts.events)				// Qt keeps keys from the actions here, but not on every platform
				QApplication::sendEvent(s.first, s.second.get());
			log = w.log;
			ran = true;
		};
		int result = -2;
		w.on_down = [&]
		{
			if (loop == "popup")
			{
				InPopup([&](QMenu * menu)
				{
					commands();
					if (end == "Escape")		Escape(menu);
					else if (end == "normal")	ClickItem(menu, 2);
					else						w.SetVisible(false);
				});
				result = Popup(w);
			}
			else if (loop == "drag")
			{
				Later([&]
				{
					commands();
					if (end == "Escape")		QTest::keyClick(w.Window(), Qt::Key_Escape);
					else						w.Release();
				}, 100);
				result = w.StartDrag({ { "text/plain", { 'x' } } }, gui_Drag_Copy);
			}
			else
			{
				Later([&]
				{
					commands();
					if (end == "Escape")		QTest::keyClick(w.Window(), Qt::Key_Escape);
					else if (end == "normal")	w.Release();
					else						w.SetVisible(false);
				});
				result = w.TrackDragClick(100, 100, 0);
			}
			w.log << "loop ended";
			w.on_down = nullptr;
		};
		w.Press();
		QVERIFY(ran);
		QCOMPARE(log, QStringList("down"));
		QCOMPARE(result, loop != "popup" ? 0 : end == "normal" ? 2 : -1);		// a pick in the popup itself does arrive
		QCOMPARE(w.log, (QStringList{ "down", "loop ended", "up" }));

		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		if (!w.GetVisible())
		{
			QTRY_VERIFY(!w.Window()->isActive());			// the system takes the focus away a little later
			w.SetVisible(true);
		}
		QVERIFY(w.WaitActive());
		w.log.clear();
		w.Type(shortcut);
		QCOMPARE(w.TakeLog(), Pick(cmd_New));
	}

	void commandInPlainGestureArrives()			// GUI_Commander keeps it until the button is up
	{
		Models m;
		MenuWin w;
		w.SetMenuBarModel(m.Bar(), true);
		QVERIFY(w.Open());
		w.Press();
		w.Type(Key('N', gui_ControlFlag));
		w.Release();
		QCOMPARE(w.log, (QStringList{ "down", Pick(cmd_New), "up" }));
	}

	void closeWaitsForPopup_data()
	{
		QTest::addColumn<bool>("native");
		QTest::addColumn<bool>("click");		// or from a key: then only the popup itself is busy
		QTest::addColumn<bool>("loop");
#if IBM
		QTest::newRow("SC_CLOSE, menu without a loop") << true << false << false;		// as the context menu of WED's hierarchy
#endif
		for (bool click : { true, false })
		{
			QTest::addRow("Qt, %s", click ? "click" : "key") << false << click << true;
#if IBM
			QTest::addRow("SC_CLOSE, %s", click ? "click" : "key") << true << click << true;	// Alt+F4 and the title bar. Qt alone loses it
#endif
		}
	}
	void closeWaitsForPopup()
	{
		QFETCH(bool, native);
		QFETCH(bool, click);
		QFETCH(bool, loop);
		MenuWin w;
		QVERIFY(w.Open());
		if (!loop)								// nothing is busy, so it closes at once
		{
			QMenu * menu = new QMenu(w.mImpl);
			menu->addAction("One");
			w.mImpl->popup = menu;
			menu->popup(w.mImpl->mapToGlobal(QPoint(50, 50)));
			QVERIFY(menu->isVisible() && !XWin::IsBusy());
#if IBM
			PostMessageW((HWND) w.mImpl->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
			QTRY_COMPARE(w.log, QStringList("closed"));
			return;
		}
		auto popup = [&]
		{
			InPopup([&](QMenu * menu)
			{
#if IBM
				if (native) PostMessageW((HWND) w.mImpl->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
				if (!native) w.Window()->close();
				QTest::qWait(50);
				w.log << "still open";
				QPointer<QMenu> alive(menu);
				if (alive) Escape(menu);
			});
			Popup(w);
		};
		w.on_down = popup;
		if (click)	w.Press();
		else		popup();
		QTRY_VERIFY(w.log.contains("closed"));
		QTest::qWait(50);
		QCOMPARE(w.log, click ? QStringList({ "down", "still open", "up", "closed" }) : QStringList({ "still open", "closed" }));
	}

	void quitWaitsForPopup_data()
	{
		QTest::addColumn<bool>("logout");
		QTest::newRow("quit") << false;
#if IBM
		QTest::newRow("logout") << true;
#endif
	}
	void quitWaitsForPopup()
	{
		QFETCH(bool, logout);
		MenuWin w;
		QVERIFY(w.Open());
		XQtCallbacks cb;
		cb.try_quit = [&] { w.log << (XWin::IsBusy() ? "asked too soon" : "asked"); };
		XQt_SetCallbacks(cb);
		InPopup([&](QMenu * menu)
		{
			for (int n = 0; n < 2; ++n)
			{
#if IBM
				if (logout)
				{
					HWND wnd = (HWND) w.mImpl->winId();
					QCOMPARE(SendMessageW(wnd, WM_QUERYENDSESSION, 0, 0), LRESULT(FALSE));
					SendMessageW(wnd, WM_ENDSESSION, FALSE, 0);		// Windows tells that the logout is off
				}
#endif
				if (!logout) QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit));
				QTest::qWait(20);
			}
			w.log << "still open";
			Escape(menu);
		});
		QCOMPARE(Popup(w), -1);
		QTRY_VERIFY(w.log.contains("asked"));
		QTest::qWait(50);
		QCOMPARE(w.log, (QStringList{ "still open", "asked" }));			// neither lost nor repeated
	}

	void deleteXWinInPopup()
	{
		auto w = std::make_unique<MenuWin>();
		QVERIFY(w->Open());
		QPointer<XWinQtImpl> im = w->mImpl;
		int result = -2;
		bool alive = false;
		w->on_down = [&]
		{
			InPopup([&](QMenu *) { w.reset(); });
			result = Popup(*w);
			QTest::qWait(20);
			alive = im;
		};
		w->Press();
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QCOMPARE(result, -1);
		QVERIFY(alive);
		QTRY_VERIFY(!im);
	}
};

REGISTER_QT_TEST(MenuTests)
REGISTER_QT_TEST(XWinMenuTests)
#include "test_menus.moc"
