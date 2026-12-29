#include "XQtMenus.qt.h"
#include "XWin.qt.h"
#include "GUI_Menus.h"

#include <QAction>
#include <QEvent>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <optional>
#if APL
#include <CoreGraphics/CoreGraphics.h>
#endif

// Marks what XQt_SetMenus made for a window: the menu bar, or the object that owns the shortcuts
static const char	kOurMenus[] = "XQtMenus";

// Shared by all actions of a window, and kept by a call that is under way, as the window can go meanwhile.
typedef std::shared_ptr<const XQtMenuHandler>	HandlerPtr;

/***************************************************************************************************
 * SHORTCUTS
 ***************************************************************************************************/

static int	KeyForChar(int c)
{
#if IBM
	// A Windows accelerator is a key, not a character. On a German keyboard [ is AltGr+8, so the native Ctrl+[ is
	// Ctrl+8 there. Qt would wait for a [ typed with Control alone, which that keyboard doesn't have. Qt knows a key
	// by what it types without Shift.
	const SHORT vk = VkKeyScanW(c);
	const UINT typed = vk == -1 ? 0 : MapVirtualKeyW(LOBYTE(vk), MAPVK_VK_TO_CHAR) & 0xFFFF;		// the top bit marks a dead key
	if (typed)
		c = typed;
#endif
	return QChar::toUpper(char32_t(c));
}

QKeySequence	XQt_Shortcut(const XMenuEntry& entry)
{
	int key;
	switch(entry.key) {
	case 0:					return QKeySequence();
	case GUI_KEY_UP:		key = Qt::Key_Up;			break;
	case GUI_KEY_DOWN:		key = Qt::Key_Down;			break;
	case GUI_KEY_RIGHT:		key = Qt::Key_Right;		break;
	case GUI_KEY_LEFT:		key = Qt::Key_Left;			break;
	case GUI_KEY_BACK:		key = Qt::Key_Backspace;	break;
	case GUI_KEY_RETURN:	key = Qt::Key_Return;		break;
	default:				key = KeyForChar(entry.key);
	}
	Qt::KeyboardModifiers mods;
	if (entry.flags & gui_ControlFlag)		mods |= Qt::ControlModifier;		// Command on the Mac
	if (entry.flags & gui_ShiftFlag)		mods |= Qt::ShiftModifier;
	if (entry.flags & gui_OptionAltFlag)	mods |= Qt::AltModifier;
	return QKeySequence(QKeyCombination(mods, Qt::Key(key)));
}

static int	ArrowVK(int key)
{
	switch(key) {
	case GUI_KEY_UP:	return GUI_VK_UP;
	case GUI_KEY_DOWN:	return GUI_VK_DOWN;
	case GUI_KEY_RIGHT:	return GUI_VK_RIGHT;
	case GUI_KEY_LEFT:	return GUI_VK_LEFT;
	default:			return 0;
	}
}

/***************************************************************************************************
 * MENUS
 ***************************************************************************************************/

// Qt reports picks and shortcuts in the same way, so take note of the event that shortcuts come with.
static bool	sFromKey = false;

class XQtAction : public QAction {
public:
	using QAction::QAction;
protected:
	bool	event(QEvent * e) override
	{
		if (e->type() != QEvent::Shortcut) return QAction::event(e);
		sFromKey = true;
		const bool handled = QAction::event(e);		// may delete us
		sFromKey = false;
		return handled;
	}
};

// The Mac's menu bar finds shortcuts itself, without that event. Then an arrow command comes from the key if the key is down.
static bool	ArrowIsDown(int vk)
{
#if APL
	const CGKeyCode code = vk == GUI_VK_UP ? 0x7E : vk == GUI_VK_DOWN ? 0x7D : vk == GUI_VK_RIGHT ? 0x7C : 0x7B;
	return CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, code);
#else
	return false;
#endif
}

// Picks and shortcuts both come here. Everything by value: the action can be gone after each call.
static void	RunCommand(QPointer<QAction> action, HandlerPtr handler, int cmd, int key, int flags)
{
	const int arrow = ArrowVK(key);
	const bool arrow_key = arrow && (sFromKey || ArrowIsDown(arrow));
	sFromKey = false;						// the calls below can run an event loop, with other commands
	string name;
	int check = 0;
	const bool allowed = handler->query(cmd, name, check);
	if (!action)
		return;
	if (allowed)
		handler->picked(cmd);
	else if (arrow_key)
		handler->refused_arrow(XKey{ uint32_t(key), arrow, flags | gui_DownFlag });
}

// Two actions with the same shortcut block each other in Qt. Natively the first one in the table wins, and there can be two:
// on a French keyboard [ and 5 are one key.
typedef std::set<QKeySequence>	Shortcuts;

static QAction *	MakeAction(QObject * parent, const XMenuEntry& e, const HandlerPtr& handler, Shortcuts& taken)
{
	QAction * a = new XQtAction(QString::fromStdString(e.label), parent);
	a->setMenuRole(QAction::NoRole);			// else Qt goes by the text, and moves things like "Options..." to the app menu
	if (e.cmd)
	{
		const QKeySequence s = XQt_Shortcut(e);
		if (!s.isEmpty() && taken.insert(s).second)
			a->setShortcut(s);
		QObject::connect(a, &QAction::triggered, a, [a, handler, cmd = e.cmd, key = e.key, flags = e.flags] {
			RunCommand(a, handler, cmd, key, flags);
		});
	}
	return a;
}

// Only the Mac uses roles. Call this when the action is in its menu: an item that Qt puts straight into the app menu never learns
// which window it belongs to, and then it's disabled while a modal window is active.
static void	SetRole(QAction * a, int cmd)
{
	if (cmd == gui_About)	a->setMenuRole(QAction::AboutRole);
	if (cmd == gui_Prefs)	a->setMenuRole(QAction::PreferencesRole);
#if APL
	// As long as no action takes it over, Quit in the app menu is never hidden, whatever window goes or is active. It comes as QEvent::Quit.
	if (cmd == gui_Quit)	a->setVisible(false);
#endif
}

static void	SetCheck(QAction * a, bool check)
{
	a->setCheckable(check);
	a->setChecked(check);
}

static void	FillMenu(QMenu * menu, const XMenuModel& model, const HandlerPtr& handler, Shortcuts& taken)
{
	vector<std::pair<QAction *, int>> cmds;
	vector<std::pair<QMenu *, const XMenuModel *>> subs;		// filled last, as WED makes submenus after their parent
	for (const XMenuEntry& e : model.items)
	{
		if (e.separator)
			menu->addSeparator();
		else if (e.submenu)
		{
			QMenu * sub = menu->addMenu(QString::fromStdString(e.label));
			sub->menuAction()->setMenuRole(QAction::NoRole);
			subs.push_back({ sub, e.submenu });
		}
		else
		{
			QAction * a = MakeAction(menu, e, handler, taken);
			SetCheck(a, e.checked);
			menu->addAction(a);
			SetRole(a, e.cmd);
			if (e.cmd)
				cmds.push_back({ a, e.cmd });
			else
				a->setEnabled(!e.disabled);
		}
	}
	for (const auto& s : subs)
		FillMenu(s.first, *s.second, handler, taken);

	// Actions are disabled only while their menu is open. A disabled one would swallow its shortcut, though the command
	// may be allowed by then.
	//
	// An open menu counts as busy, but only after the refresh. If the menu is deleted while it is open, that ends too.
	auto busy = std::make_shared<std::optional<XWinQtBusy>>();
	QObject::connect(menu, &QMenu::aboutToShow, menu, [menu, cmds, handler, busy] {
		QPointer<QMenu> alive(menu);
		for (const auto& c : cmds)
		{
			string name;
			int check = 0;
			const bool allowed = handler->query(c.second, name, check);
			if (!alive)
				return;
			if (!name.empty())
				c.first->setText(QString::fromStdString(name));
			SetCheck(c.first, check != 0);
			c.first->setEnabled(allowed);
		}
#if !APL	// there the system runs the menus, and no close or quit gets lost
		busy->emplace();
#endif
	});
	QObject::connect(menu, &QMenu::aboutToHide, menu, [cmds, busy] {
		busy->reset();
		for (const auto& c : cmds)
			c.first->setEnabled(true);
	});
}

static void	AddShortcuts(QMainWindow * window, QObject * owner, const XMenuModel& model, const HandlerPtr& handler, Shortcuts& taken)
{
	for (const XMenuEntry& e : model.items)
		if (!e.submenu && e.key && e.cmd)
			window->addAction(MakeAction(owner, e, handler, taken));
	for (const XMenuEntry& e : model.items)
		if (e.submenu)
			AddShortcuts(window, owner, *e.submenu, handler, taken);
}

// On the Mac Qt leaks the native items of actions that are still in a menu when it goes. The actions themselves stay: FillMenu needs
// them as long as their menu.
class XQtMenuBar : public QMenuBar {
public:
	using QMenuBar::QMenuBar;
	~XQtMenuBar() override
	{
		for (QMenu * menu : findChildren<QMenu *>())
			for (QAction * a : menu->actions())
				menu->removeAction(a);
	}
};

void	XQt_SetMenus(QMainWindow * window, const vector<XMenuModel *>& menus, bool visible, const XQtMenuHandler& handler)
{
	// We may have been called by one of the old menus, so they go later. Until then they must not have shortcuts: two
	// actions with the same one block each other. Nor roles: with an old action its item in the Mac's app menu would be hidden,
	// which is the new one's by then.
	for (QObject * old : window->findChildren<QObject *>(kOurMenus, Qt::FindDirectChildrenOnly))
	{
		for (QAction * a : old->findChildren<QAction *>())
		{
			a->setShortcut(QKeySequence());
			a->setMenuRole(QAction::NoRole);
		}
		old->setObjectName(QString());
		old->deleteLater();
	}
	window->setMenuBar(nullptr);	// before there is a new one: on the Mac Qt would detach that one from the window with it

	const HandlerPtr shared = std::make_shared<const XQtMenuHandler>(handler);
	Shortcuts taken;
#if APL
	taken.insert(QKeySequence(QKeySequence::Quit));		// of the app menu. Natively the system prefers that one too.
#endif
	QMenuBar * bar = nullptr;
	if (visible)
	{
		bar = new XQtMenuBar(window);
		bar->setObjectName(kOurMenus);
		for (const XMenuModel * m : menus)
			FillMenu(bar->addMenu(QString::fromStdString(m->title)), *m, shared, taken);
	}
	else
	{
		QObject * owner = new QObject(window);
		owner->setObjectName(kOurMenus);
		for (const XMenuModel * m : menus)
			AddShortcuts(window, owner, *m, shared, taken);
	}
	window->setMenuBar(bar);
	if (bar)
		bar->show();			// else Qt shows it later, and until then the layout leaves it out
}
