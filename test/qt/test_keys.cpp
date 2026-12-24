// Keyboard mapping and key state (src/UI/XQtKeys.qt.cpp)

#include "XWinQtTest.h"
#include "XQtKeys.qt.h"
#include "GUI_Defs.h"
#include <QtTest>
#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenu>
#include <QWidget>

#define KEYPAD	Qt::KeypadModifier
#define SHIFT	Qt::ShiftModifier
#define CTRL	Qt::ControlModifier
#define ALT		Qt::AltModifier

static QString	Describe(const vector<XKey>& keys)
{
	QString s;
	for (const XKey& k : keys)
		s += QString("[ch %1 vk %2 flags %3]").arg(k.ch).arg(k.vk).arg(k.flags);
	return s;
}

static QString	Mapped(int key, Qt::KeyboardModifiers mods, const QString& text)
{
	return Describe(XQt_MapKey(QKeyEvent(QEvent::KeyPress, key, mods, text)));
}

static QString	One(uint32_t ch, int vk, int flags = 0)
{
	return Describe({ XKey{ ch, vk, flags | gui_DownFlag } });
}

static bool	IsDown(int vk) { return XQtKeyTracker::Get().IsDown(vk); }

// Without native codes, as if the key had no known place on the keyboard
static void	Send(QObject * to, QEvent::Type type, int key, Qt::KeyboardModifiers mods = Qt::NoModifier, bool repeat = false)
{
	QKeyEvent e(type, key, mods, QString(), repeat);
	QCoreApplication::sendEvent(to, &e);
}

static void	SendNative(QObject * to, QEvent::Type type, int key, Qt::KeyboardModifiers mods, quint32 scan, quint32 native_vk)
{
	QKeyEvent e(type, key, mods, scan, native_vk, 0);
	QCoreApplication::sendEvent(to, &e);
}

// Records the key events that reach it
class KeyWidget : public QWidget {
public:
	vector<XKey>	keys;
	int				presses = 0, overrides = 0;
	bool			tracked = true;			// the tracker knew each of them when it came
	std::vector<std::pair<int, int>>	live;	// key and XQt_LiveModifiers inside each KeyPress and KeyRelease
	bool			event(QEvent * e) override
	{
		if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease)
			live.push_back({ static_cast<QKeyEvent *>(e)->key(), XQt_LiveModifiers() });
		if (e->type() == QEvent::ShortcutOverride) ++overrides;
		if (e->type() == QEvent::KeyPress)
		{
			++presses;
			for (const XKey& k : XQt_MapKey(*static_cast<QKeyEvent *>(e)))
			{
				keys.push_back(k);
				tracked = tracked && IsDown(k.vk);
			}
			return true;
		}
		return QWidget::event(e);
	}
};

class KeyTests : public QObject {
	Q_OBJECT

	void allUp() { QEvent e(QEvent::ApplicationDeactivate); QCoreApplication::sendEvent(qApp, &e); }

private Q_SLOTS:

	void init()		{ allUp(); }
	void cleanup()	{ allUp(); }

	void mapKey_data()
	{
		QTest::addColumn<int>("key");
		QTest::addColumn<int>("mods");
		QTest::addColumn<QString>("text");
		QTest::addColumn<QString>("want");
		auto row = [](const char * name, int key, Qt::KeyboardModifiers mods, const char * text, const QString& want)
		{
			QTest::newRow(name) << key << int(mods.toInt()) << QString::fromUtf8(text) << want;
		};
		const Qt::KeyboardModifiers none;

		row("return",		Qt::Key_Return,		none,	"\r",	One(GUI_KEY_RETURN,	GUI_VK_RETURN));
		row("keypad enter",	Qt::Key_Enter,		KEYPAD,	"\r",	One(GUI_KEY_RETURN,	GUI_VK_RETURN));
		row("mac enter",	Qt::Key_Enter,		KEYPAD,	"\x03",	One(GUI_KEY_RETURN,	GUI_VK_RETURN));
		row("escape",		Qt::Key_Escape,		none,	"\x1b",	One(GUI_KEY_ESCAPE,	GUI_VK_ESCAPE));
		row("tab",			Qt::Key_Tab,		none,	"\t",	One(GUI_KEY_TAB,	GUI_VK_TAB));
		row("shift tab",	Qt::Key_Backtab,	SHIFT,	"\t",	One(GUI_KEY_TAB,	GUI_VK_TAB, gui_ShiftFlag));
		row("backtab",		Qt::Key_Backtab,	none,	"",		One(GUI_KEY_TAB,	GUI_VK_TAB, gui_ShiftFlag));
		row("backspace",	Qt::Key_Backspace,	none,	"\b",	One(GUI_KEY_BACK,	GUI_VK_BACK));
		row("mac backspace",Qt::Key_Backspace,	none,	"\x7f",	One(GUI_KEY_BACK,	GUI_VK_BACK));
		row("delete",		Qt::Key_Delete,		none,	"\x7f",	One(GUI_KEY_DELETE,	GUI_VK_DELETE));
		row("keypad delete",Qt::Key_Delete,		KEYPAD,	"",		One(GUI_KEY_DELETE,	GUI_VK_DELETE));

		row("left",			Qt::Key_Left,		none,	"",		One(GUI_KEY_LEFT,	GUI_VK_LEFT));
		row("right",		Qt::Key_Right,		none,	"",		One(GUI_KEY_RIGHT,	GUI_VK_RIGHT));
		row("up",			Qt::Key_Up,			none,	"",		One(GUI_KEY_UP,		GUI_VK_UP));
		row("down",			Qt::Key_Down,		none,	"",		One(GUI_KEY_DOWN,	GUI_VK_DOWN));
		row("mac left",		Qt::Key_Left,		KEYPAD,	"\xEF\x9C\x82",	One(GUI_KEY_LEFT, GUI_VK_LEFT));	// U+F702
		row("ctrl up",		Qt::Key_Up,			CTRL,	"",		One(GUI_KEY_UP,		GUI_VK_UP, gui_ControlFlag));
		row("shift alt right", Qt::Key_Right,	SHIFT | ALT, "",	One(GUI_KEY_RIGHT, GUI_VK_RIGHT, gui_ShiftFlag | gui_OptionAltFlag));

		// Home and End carry the Mac's character: a text field ignores keys that have none
		row("home",			Qt::Key_Home,		none,	"",		One(1,				GUI_VK_HOME));
		row("end",			Qt::Key_End,		none,	"",		One(4,				GUI_VK_END));
		row("keypad home",	Qt::Key_Home,		KEYPAD,	"",		One(1,				GUI_VK_HOME));
		row("page up",		Qt::Key_PageUp,		none,	"",		One(0,				GUI_VK_PRIOR));
		row("page down",	Qt::Key_PageDown,	none,	"",		One(0,				GUI_VK_NEXT));
		row("insert",		Qt::Key_Insert,		none,	"",		One(0,				GUI_VK_INSERT));
		row("help",			Qt::Key_Help,		none,	"",		One(0,				GUI_VK_HELP));
		row("clear",		Qt::Key_Clear,		KEYPAD,	"\x1b",	One(0,				GUI_VK_CLEAR));
		row("select",		Qt::Key_Select,		none,	"",		One(0,				GUI_VK_SELECT));
		row("print",		Qt::Key_Printer,	none,	"",		One(0,				GUI_VK_PRINT));
		row("execute",		Qt::Key_Execute,	none,	"",		One(0,				GUI_VK_EXECUTE));
		row("snapshot",		Qt::Key_Print,		none,	"",		One(0,				GUI_VK_SNAPSHOT));
		row("f1",			Qt::Key_F1,			none,	"\xEF\x9C\x84",	One(0,		GUI_VK_F1));		// U+F704, on the Mac
		row("f12",			Qt::Key_F12,		none,	"",		One(0,				GUI_VK_F12));
		row("f16",			Qt::Key_F16,		none,	"",		One(0,				GUI_VK_F16));
		row("f17",			Qt::Key_F17,		none,	"",		One(0,				GUI_VK_F17));	// the first negative one
		row("f24",			Qt::Key_F24,		none,	"",		One(0,				GUI_VK_F24));

		row("a",			Qt::Key_A,			none,	"a",	One('a',	GUI_VK_A));
		row("A",			Qt::Key_A,			SHIFT,	"A",	One('A',	GUI_VK_A, gui_ShiftFlag));
		row("z",			Qt::Key_Z,			none,	"z",	One('z',	GUI_VK_Z));
		row("0",			Qt::Key_0,			none,	"0",	One('0',	GUI_VK_0));
		row("9",			Qt::Key_9,			none,	"9",	One('9',	GUI_VK_9));
		row("space",		Qt::Key_Space,		none,	" ",	One(' ',	GUI_VK_SPACE));
		row("alt r",		Qt::Key_R,			ALT,	"r",	One('r',	GUI_VK_R, gui_OptionAltFlag));

		for (int n = 0; n < 10; ++n)
		{
			QString digit(QChar('0' + n));
			row(qPrintable("keypad " + digit), Qt::Key_0 + n, KEYPAD, qPrintable(digit), One('0' + n, GUI_VK_NUMPAD0 + n));
		}
		row("keypad *",		Qt::Key_Asterisk,	KEYPAD,	"*",	One('*',	GUI_VK_MULTIPLY));
		row("keypad +",		Qt::Key_Plus,		KEYPAD,	"+",	One('+',	GUI_VK_ADD));
		row("keypad -",		Qt::Key_Minus,		KEYPAD,	"-",	One('-',	GUI_VK_SUBTRACT));
		row("keypad /",		Qt::Key_Slash,		KEYPAD,	"/",	One('/',	GUI_VK_DIVIDE));
		row("keypad =",		Qt::Key_Equal,		KEYPAD,	"=",	One('=',	GUI_VK_NUMPAD_EQ));
		row("keypad .",		Qt::Key_Period,		KEYPAD,	".",	One('.',	GUI_VK_DECIMAL));
		row("german keypad ,", Qt::Key_Comma,	KEYPAD,	",",	One('.',	GUI_VK_DECIMAL));

		row(",",			Qt::Key_Comma,			none,	",",	One(',',	GUI_VK_COMMA));
		row(".",			Qt::Key_Period,			none,	".",	One('.',	GUI_VK_PERIOD));
		row("=",			Qt::Key_Equal,			none,	"=",	One('=',	GUI_VK_EQUAL));
		row("-",			Qt::Key_Minus,			none,	"-",	One('-',	GUI_VK_MINUS));
		row("/",			Qt::Key_Slash,			none,	"/",	One('/',	GUI_VK_SLASH));
		row(";",			Qt::Key_Semicolon,		none,	";",	One(';',	GUI_VK_SEMICOLON));
		row("'",			Qt::Key_Apostrophe,		none,	"'",	One('\'',	GUI_VK_QUOTE));
		row("[",			Qt::Key_BracketLeft,	none,	"[",	One('[',	GUI_VK_LBRACE));
		row("]",			Qt::Key_BracketRight,	none,	"]",	One(']',	GUI_VK_RBRACE));
		row("backslash",	Qt::Key_Backslash,		none,	"\\",	One('\\',	GUI_VK_BACKSLASH));
		row("backquote",	Qt::Key_QuoteLeft,		none,	"`",	One('`',	GUI_VK_BACKQUOTE));
		row("<",			Qt::Key_Less,			SHIFT,	"<",	One('<',	GUI_VK_COMMA, gui_ShiftFlag));
		row(">",			Qt::Key_Greater,		SHIFT,	">",	One('>',	GUI_VK_PERIOD, gui_ShiftFlag));
		row("+",			Qt::Key_Plus,			SHIFT,	"+",	One('+',	GUI_VK_EQUAL, gui_ShiftFlag));
		row("!",			Qt::Key_Exclam,			SHIFT,	"!",	One('!',	GUI_VK_1, gui_ShiftFlag));

		row("e acute",		Qt::Key_Eacute,		none,	"\xC3\xA9",			One(0xE9, 0));
		row("han",			0,					none,	"\xE6\xBC\xA2",		One(0x6F22, 0));
		row("beyond 16 bit",0,					none,	"\xF0\x9F\x9B\xA9",	One(0x1F6E9, 0));
		row("two",			0,					none,	"\xC3\xA9\xE6\xBC\xA2",	One(0xE9, 0) + One(0x6F22, 0));

		row("ctrl k",		Qt::Key_K,			CTRL,	"\x0b",	One(0,		GUI_VK_K, gui_ControlFlag));
		row("mac cmd k",	Qt::Key_K,			CTRL,	"k",	One(0,		GUI_VK_K, gui_ControlFlag));
		row("ctrl =",		Qt::Key_Equal,		CTRL,	"=",	One(0,		GUI_VK_EQUAL, gui_ControlFlag));
#if IBM
		row("AltGr e",		Qt::Key_E,	CTRL | ALT,	"\xE2\x82\xAC",	One(0x20AC, GUI_VK_E, gui_ControlFlag | gui_OptionAltFlag));
#endif

		row("shift alone",	Qt::Key_Shift,		none,	"",		"");
		row("ctrl alone",	Qt::Key_Control,	none,	"",		"");
		row("caps lock",	Qt::Key_CapsLock,	none,	"",		"");
		row("volume",		Qt::Key_VolumeUp,	none,	"",		"");
	}

	void mapKey()
	{
		QFETCH(int, key);
		QFETCH(int, mods);
		QFETCH(QString, text);
		QFETCH(QString, want);
		QCOMPARE(Mapped(key, Qt::KeyboardModifiers(mods), text), want);
	}

	void mapModifiers()
	{
		QCOMPARE(XQt_MapModifiers(Qt::NoModifier), 0);
		QCOMPARE(XQt_MapModifiers(SHIFT), int(gui_ShiftFlag));
		QCOMPARE(XQt_MapModifiers(CTRL), int(gui_ControlFlag));			// Command on the Mac
		QCOMPARE(XQt_MapModifiers(ALT), int(gui_OptionAltFlag));
		QCOMPARE(XQt_MapModifiers(KEYPAD), 0);
#if APL
		QCOMPARE(XQt_MapModifiers(Qt::MetaModifier), int(gui_ControlFlag));	// Control
#else
		QCOMPARE(XQt_MapModifiers(Qt::MetaModifier), 0);					// the Windows key
#endif
		QCOMPARE(XQt_MapModifiers(SHIFT | CTRL | ALT), int(gui_ShiftFlag | gui_ControlFlag | gui_OptionAltFlag));
	}

	void trackerPressAndRelease()			// the first to use the tracker: XQt_Init must have made it
	{
		QWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Period);
		QVERIFY(IsDown(GUI_VK_PERIOD));
		QVERIFY(!IsDown(GUI_VK_COMMA));
		QVERIFY(!IsDown(0));
		Send(&w, QEvent::KeyPress, Qt::Key_Left);
		QVERIFY(IsDown(GUI_VK_LEFT) && IsDown(GUI_VK_PERIOD));
		Send(&w, QEvent::KeyRelease, Qt::Key_Period);
		QVERIFY(IsDown(GUI_VK_LEFT) && !IsDown(GUI_VK_PERIOD));
		Send(&w, QEvent::KeyRelease, Qt::Key_Left);
		QVERIFY(!IsDown(GUI_VK_LEFT));
	}

	void trackerSeesShortcutOverride()		// a matching shortcut leaves no KeyPress
	{
		QWidget w;
		Send(&w, QEvent::ShortcutOverride, Qt::Key_Up, CTRL);
		QVERIFY(IsDown(GUI_VK_UP));
		Send(&w, QEvent::KeyRelease, Qt::Key_Up, CTRL);
		QVERIFY(!IsDown(GUI_VK_UP));
	}

	void trackerSeesRealShortcut()			// the same through Qt's own shortcut handling
	{
		QMainWindow win;
		KeyWidget * w = new KeyWidget;
		w->setFocusPolicy(Qt::StrongFocus);
		win.setCentralWidget(w);
		int fired = 0;
		bool down_when_fired = false;
		QAction action;
		action.setShortcut(QKeySequence(CTRL | Qt::Key_Up));
		connect(&action, &QAction::triggered, [&] { ++fired; down_when_fired = IsDown(GUI_VK_UP); });
		win.addAction(&action);
		win.show();
		win.raise();						// on the Mac only this activates the program
		win.activateWindow();
		QVERIFY(QTest::qWaitForWindowActive(&win));
		w->setFocus();

		QTest::keyPress(win.windowHandle(), Qt::Key_Up, CTRL);
		if (fired != 1)
		{
			QString state;
			QDebug(&state) << "fired" << fired << "window" << &win << "active window" << QApplication::activeWindow()
				<< "focus window" << QGuiApplication::focusWindow() << "focus widget" << QApplication::focusWidget()
				<< "application state" << QGuiApplication::applicationState() << "action enabled" << action.isEnabled()
				<< "modal" << QApplication::activeModalWidget() << "popup" << QApplication::activePopupWidget()
				<< "keys" << Describe(w->keys);
			QFAIL(qPrintable(state));
		}
		QVERIFY(down_when_fired);			// WED_MapPreviewPane::HandleCommand asks right then
		QVERIFY2(w->keys.empty(), qPrintable(Describe(w->keys)));	// no KeyPress for Up, only for Control
		QVERIFY(IsDown(GUI_VK_UP));
		QTest::keyRelease(win.windowHandle(), Qt::Key_Up, CTRL);
		QVERIFY(!IsDown(GUI_VK_UP));
	}

	void trackerCountsRepeatedEventsOnce()	// one press, seen at the widget, its window, and again as a KeyPress
	{
		QWidget window, w(&window);
		Send(&w, QEvent::ShortcutOverride, Qt::Key_Up);
		Send(&window, QEvent::ShortcutOverride, Qt::Key_Up);
		Send(&w, QEvent::KeyPress, Qt::Key_Up);
		Send(&window, QEvent::KeyPress, Qt::Key_Up);
		QVERIFY(IsDown(GUI_VK_UP));
		Send(&w, QEvent::KeyRelease, Qt::Key_Up);
		QVERIFY(!IsDown(GUI_VK_UP));
		Send(&window, QEvent::KeyRelease, Qt::Key_Up);
		QVERIFY(!IsDown(GUI_VK_UP));
	}

	void trackerSeesReleaseElsewhere()		// a popup menu opens or closes while the key is down
	{
		QWidget w;
		QMenu menu;
		Send(&w, QEvent::KeyPress, Qt::Key_Down);
		Send(&menu, QEvent::KeyRelease, Qt::Key_Down);
		QVERIFY(!IsDown(GUI_VK_DOWN));
		Send(&menu, QEvent::KeyPress, Qt::Key_Escape);
		QVERIFY(IsDown(GUI_VK_ESCAPE));
		Send(&w, QEvent::KeyRelease, Qt::Key_Escape);
		QVERIFY(!IsDown(GUI_VK_ESCAPE));
	}

	void trackerIgnoresAutoRepeat()
	{
		QWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Up);
		for (int n = 0; n < 3; ++n)
		{
			Send(&w, QEvent::KeyRelease, Qt::Key_Up, Qt::NoModifier, true);
			QVERIFY(IsDown(GUI_VK_UP));
			Send(&w, QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier, true);
			QVERIFY(IsDown(GUI_VK_UP));
		}
		Send(&w, QEvent::KeyRelease, Qt::Key_Up);
		QVERIFY(!IsDown(GUI_VK_UP));
	}

	void trackerClearsOnDeactivate()		// the releases go to another program
	{
		QWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Up);
		Send(&w, QEvent::KeyPress, Qt::Key_Comma);
		allUp();
		QVERIFY(!IsDown(GUI_VK_UP) && !IsDown(GUI_VK_COMMA));
		Send(&w, QEvent::KeyRelease, Qt::Key_Up);				// a late one does no harm
		QVERIFY(!IsDown(GUI_VK_UP));
		Send(&w, QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier, true);	// back, and the key is still held
		QVERIFY(IsDown(GUI_VK_UP));
		Send(&w, QEvent::KeyRelease, Qt::Key_Up);
		QVERIFY(!IsDown(GUI_VK_UP));
	}

	// Shift is "move fast" in the 3D preview, and turns . into > for Qt.
	void trackerShiftChangesWhileDown()
	{
		QWidget w;
#if IBM
		const quint32 scan = 0x34, native_vk = VK_OEM_PERIOD;
#elif APL
		const quint32 scan = 0, native_vk = 47;				// kVK_ANSI_Period
#else
		const quint32 scan = 60, native_vk = 0;				// the keysym, which Shift changes
#endif
		SendNative(&w, QEvent::KeyPress, Qt::Key_Period, Qt::NoModifier, scan, native_vk);
		QVERIFY(IsDown(GUI_VK_PERIOD));
		Send(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT);
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Greater, SHIFT, scan, native_vk);
		QVERIFY(!IsDown(GUI_VK_PERIOD));

		SendNative(&w, QEvent::KeyPress, Qt::Key_Colon, SHIFT, scan, native_vk);		// Shift+. on a German keyboard
		QVERIFY(IsDown(GUI_VK_PERIOD));
		Send(&w, QEvent::KeyRelease, Qt::Key_Shift);
		QVERIFY(IsDown(GUI_VK_PERIOD));
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Period, Qt::NoModifier, scan, native_vk);
		QVERIFY(!IsDown(GUI_VK_PERIOD));
	}

	void trackerShiftChangesWithoutNativeCodes()
	{
		QWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Period);
		Send(&w, QEvent::KeyRelease, Qt::Key_Greater, SHIFT);
		QVERIFY(!IsDown(GUI_VK_PERIOD));
	}

	void trackerTwoKeysWithOneCode()		// Return and Enter
	{
		QWidget win, w(&win);				// each event comes twice: at the widget and at its window
		SendNative(&w, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, 0x1C, 0);
		SendNative(&w, QEvent::KeyPress, Qt::Key_Enter, KEYPAD, 0x11C, 0);
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, 0x1C, 0);
		QVERIFY(IsDown(GUI_VK_RETURN));
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Enter, KEYPAD, 0x11C, 0);
		QVERIFY(!IsDown(GUI_VK_RETURN));
	}

	void trackerReleaseWithOtherCodes()		// again and again, also after the same key was released
	{
		QWidget win, w(&win);
		for (int n = 0; n < 2; ++n)
		{
			SendNative(&w, QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier, 0x48, 0);
			Send(&w, QEvent::KeyRelease, Qt::Key_Up);
			QVERIFY(!IsDown(GUI_VK_UP));
			Send(&w, QEvent::KeyPress, Qt::Key_Up);
			SendNative(&w, QEvent::KeyRelease, Qt::Key_Up, Qt::NoModifier, 0x48, 0);
			QVERIFY(!IsDown(GUI_VK_UP));
			SendNative(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT, 42, 0);
			SendNative(&w, QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier, 54, 0);
			QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, 0);
		}
	}

	// The same key has the same GUI_VK, with and without Shift, whatever is printed on it
	void otherLayouts_data()
	{
		QTest::addColumn<int>("plain");			// Qt's key without Shift, with it, and the native codes
		QTest::addColumn<int>("shifted");
		QTest::addColumn<int>("xkb");
		QTest::addColumn<int>("mac");
		QTest::addColumn<int>("windows");
		QTest::addColumn<int>("want");
		auto row = [](const char * name, int plain, int shifted, int xkb, int mac, int windows, int want)
		{
			QTest::newRow(name) << plain << shifted << xkb << mac << windows << want;
		};
		// Windows' own codes: VK_OEM_COMMA 0xBC, VK_OEM_PERIOD 0xBE, VK_OEM_1 0xBA
		row("us ,",			Qt::Key_Comma,		Qt::Key_Less,		59, 43, 0xBC, GUI_VK_COMMA);
		row("us .",			Qt::Key_Period,		Qt::Key_Greater,	60, 47, 0xBE, GUI_VK_PERIOD);
		row("german ,",		Qt::Key_Comma,		Qt::Key_Semicolon,	59, 43, 0xBC, GUI_VK_COMMA);
		row("german .",		Qt::Key_Period,		Qt::Key_Colon,		60, 47, 0xBE, GUI_VK_PERIOD);
		row("french ,",		Qt::Key_Comma,		Qt::Key_Question,	58, 46, 0xBC, GUI_VK_COMMA);
		row("french ;",		Qt::Key_Semicolon,	Qt::Key_Period,		59, 43, 0xBE, GUI_VK_SEMICOLON);
		row("french 1",		Qt::Key_Ampersand,	Qt::Key_1,			10, 18, 0x31, GUI_VK_1);
		row("french a",		Qt::Key_A,			Qt::Key_A,			24, 12, 0x41, GUI_VK_A);
		row("dvorak ,",		Qt::Key_Comma,		Qt::Key_Less,		25, 13, 0xBC, GUI_VK_COMMA);
		row("dvorak .",		Qt::Key_Period,		Qt::Key_Greater,	26, 14, 0xBE, GUI_VK_PERIOD);
		row("russian b",	0x411,				0x411,				59, 43, 0xBC, GUI_VK_COMMA);
	}

	void otherLayouts()
	{
		QFETCH(int, plain);
		QFETCH(int, shifted);
		QFETCH(int, want);
#if IBM
		QFETCH(int, windows);
		const quint32 scan = 0x33, native_vk = windows;
		if (want == GUI_VK_SEMICOLON)
			want = GUI_VK_PERIOD;			// Windows calls this key VK_OEM_PERIOD in France
#else
#if APL
		QFETCH(int, mac);
		const quint32 scan = 0, native_vk = mac;
#else
		QFETCH(int, xkb);
		const quint32 scan = xkb, native_vk = shifted;
#endif
		static int sPlain;
		sPlain = plain;
		struct StLayout {					// the keyboard layout of the test instead of the system's
			int	(* old)(const QKeyEvent&) = gXQt_UnshiftedKey;
			 StLayout() { gXQt_UnshiftedKey = [](const QKeyEvent&) { return sPlain; }; }
			~StLayout() { gXQt_UnshiftedKey = old; }
		} layout;
#endif
		QWidget w;
		SendNative(&w, QEvent::KeyPress, plain, Qt::NoModifier, scan, native_vk);
		QVERIFY(IsDown(want));
		SendNative(&w, QEvent::KeyRelease, shifted, SHIFT, scan, native_vk);
		QVERIFY(!IsDown(want));
		SendNative(&w, QEvent::KeyPress, shifted, SHIFT, scan, native_vk);
		QVERIFY(IsDown(want));
		SendNative(&w, QEvent::KeyRelease, plain, Qt::NoModifier, scan, native_vk);
		QVERIFY(!IsDown(want));
	}

#if LIN
	// The tests above put their own function here. This is the real one, on a private function of Qt whose order could change.
	void unshiftedKeyOnLinux()				// needs the US layout
	{
		QKeyEvent less(QEvent::KeyPress, Qt::Key_Less, SHIFT, 59, 0x3C, 1, "<");		// XKB keycode, keysym, Shift
		QCOMPARE(gXQt_UnshiftedKey(less), int(Qt::Key_Comma));
	}

	void positionsOnLinux()					// where the layout has no ASCII, such as in Greece; XKB keycodes
	{
		struct StLayout {
			int	(* old)(const QKeyEvent&) = gXQt_UnshiftedKey;
			 StLayout() { gXQt_UnshiftedKey = [](const QKeyEvent&) { return 0; }; }
			~StLayout() { gXQt_UnshiftedKey = old; }
		} layout;
		const struct { int first; vector<int> vks; } rows[] = {
			{ 10, { GUI_VK_1, GUI_VK_2, GUI_VK_3, GUI_VK_4, GUI_VK_5, GUI_VK_6, GUI_VK_7, GUI_VK_8, GUI_VK_9, GUI_VK_0,
					GUI_VK_MINUS, GUI_VK_EQUAL, 0, 0 } },
			{ 24, { GUI_VK_Q, GUI_VK_W, GUI_VK_E, GUI_VK_R, GUI_VK_T, GUI_VK_Y, GUI_VK_U, GUI_VK_I, GUI_VK_O, GUI_VK_P,
					GUI_VK_LBRACE, GUI_VK_RBRACE, 0, 0 } },
			{ 38, { GUI_VK_A, GUI_VK_S, GUI_VK_D, GUI_VK_F, GUI_VK_G, GUI_VK_H, GUI_VK_J, GUI_VK_K, GUI_VK_L,
					GUI_VK_SEMICOLON, GUI_VK_QUOTE, GUI_VK_BACKQUOTE, 0, GUI_VK_BACKSLASH } },
			{ 52, { GUI_VK_Z, GUI_VK_X, GUI_VK_C, GUI_VK_V, GUI_VK_B, GUI_VK_N, GUI_VK_M, GUI_VK_COMMA, GUI_VK_PERIOD,
					GUI_VK_SLASH, 0 } } };
		for (const auto& r : rows)
			for (int n = 0; n < (int) r.vks.size(); ++n)
			{
				QKeyEvent e(QEvent::KeyPress, 0x3B1, Qt::NoModifier, r.first + n, 0x7E1, 0, "x");
				QCOMPARE(Describe(XQt_MapKey(e)), One('x', r.vks[n]));
			}
	}
#endif

	void trackerNeverHoldsBackEvents()
	{
		KeyWidget w;
		Send(&w, QEvent::ShortcutOverride, Qt::Key_Up);
		QCOMPARE(w.overrides, 1);
		Send(&w, QEvent::KeyPress, Qt::Key_Up);		// Qt adds a ShortcutOverride of its own to such a press
		Send(&w, QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier, true);
		QCOMPARE(w.presses, 2);
	}

	// Made-up events do not change what the system says, just as on Wayland, where it learns of the modifier later.
	void liveModifiersIncludeTheEvent()
	{
		if (QGuiApplication::queryKeyboardModifiers()) QSKIP("A modifier key is held on the real keyboard");
		KeyWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT);
		Send(&w, QEvent::KeyPress, Qt::Key_Control, SHIFT | CTRL);
		Send(&w, QEvent::KeyRelease, Qt::Key_Shift, CTRL);
		Send(&w, QEvent::KeyPress, Qt::Key_Alt, CTRL | ALT);
		Send(&w, QEvent::KeyRelease, Qt::Key_Control, ALT);
		Send(&w, QEvent::KeyRelease, Qt::Key_Alt);
		QCOMPARE(w.live.size(), size_t(6));
		QCOMPARE(w.live[0].second, int(gui_ShiftFlag));
		QCOMPARE(w.live[1].second, int(gui_ShiftFlag | gui_ControlFlag));
		QCOMPARE(w.live[2].second, int(gui_ControlFlag));
		QCOMPARE(w.live[3].second, int(gui_ControlFlag | gui_OptionAltFlag));
		QCOMPARE(w.live[4].second, int(gui_OptionAltFlag));
		QCOMPARE(w.live[5].second, 0);
	}

	void liveModifiersWithBothShifts()		// Qt calls both Key_Shift
	{
		QWidget win, w(&win);				// each event comes twice: at the widget and at its window
#if APL
		const quint32 left[2] = { 0, 56 }, right[2] = { 0, 60 };			// kVK_Shift, kVK_RightShift
#else
		const quint32 left[2] = { 42, 0 }, right[2] = { 54, 0 };
#endif
		SendNative(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT, left[0], left[1]);
		SendNative(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT, right[0], right[1]);
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Shift, SHIFT, left[0], left[1]);
		QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, int(gui_ShiftFlag));
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier, right[0], right[1]);
		QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, 0);
	}

#if APL
	void liveModifiersWithControlAndCommand()
	{
		QWidget win, w(&win);
		SendNative(&w, QEvent::KeyPress, Qt::Key_Control, CTRL, 0, 55);					// Command
		SendNative(&w, QEvent::KeyPress, Qt::Key_Meta, CTRL | Qt::MetaModifier, 0, 59);	// Control
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Control, Qt::MetaModifier, 0, 55);
		QCOMPARE(XQt_LiveModifiers() & gui_ControlFlag, int(gui_ControlFlag));
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Meta, Qt::NoModifier, 0, 59);
		QCOMPARE(XQt_LiveModifiers() & gui_ControlFlag, 0);
	}
#endif

	void liveModifiersDoNotStick()			// the release never comes
	{
		KeyWidget w;
		Send(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT);
		QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, int(gui_ShiftFlag));
		allUp();
		QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, 0);

		Send(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT);
		QTest::qSleep(1100);
		QCOMPARE(XQt_LiveModifiers() & gui_ShiftFlag, 0);
	}

#if IBM
	void liveModifiersFollowTheSystem()		// once it has caught up with the event, only the system counts
	{
		KeyWidget w;
		BYTE old_state[256], state[256];
		QVERIFY(GetKeyboardState(old_state));
		memset(state, 0, sizeof(state));
		SetKeyboardState(state);
		Send(&w, QEvent::KeyPress, Qt::Key_Shift, SHIFT);
		const int early = XQt_LiveModifiers();
		state[VK_SHIFT] = 0x80;
		SetKeyboardState(state);
		const int known = XQt_LiveModifiers();
		state[VK_SHIFT] = 0;
		SetKeyboardState(state);
		const int lost = XQt_LiveModifiers();
		SetKeyboardState(old_state);
		QCOMPARE(early, int(gui_ShiftFlag));
		QCOMPARE(known, int(gui_ShiftFlag));
		QCOMPARE(lost, 0);
	}

	void liveModifiersOneOfTwoControls()	// Qt did not tell about the press of the second one, but Windows knows it
	{
		QWidget w;
		BYTE old_state[256], state[256];
		QVERIFY(GetKeyboardState(old_state));
		memset(state, 0, sizeof(state));
		state[VK_CONTROL] = 0x80;
		SetKeyboardState(state);
		SendNative(&w, QEvent::KeyPress, Qt::Key_Control, CTRL, 0x1D, VK_CONTROL);
		SendNative(&w, QEvent::KeyRelease, Qt::Key_Control, CTRL, 0x1D, VK_CONTROL);
		const int one_left = XQt_LiveModifiers();
		SetKeyboardState(old_state);
		QCOMPARE(one_left, int(gui_ControlFlag));
	}

	void liveModifiersAreLive()				// this thread's key state, without touching the real keyboard
	{
		BYTE old_state[256], state[256];
		QVERIFY(GetKeyboardState(old_state));
		int none, shift, all;
		memset(state, 0, sizeof(state));
		SetKeyboardState(state);
		none = XQt_LiveModifiers();
		state[VK_SHIFT] = 0x80;
		SetKeyboardState(state);
		shift = XQt_LiveModifiers();
		state[VK_CONTROL] = state[VK_MENU] = 0x80;
		SetKeyboardState(state);
		all = XQt_LiveModifiers();
		SetKeyboardState(old_state);
		QCOMPARE(none, 0);
		QCOMPARE(shift, int(gui_ShiftFlag));
		QCOMPARE(all, int(gui_ShiftFlag | gui_ControlFlag | gui_OptionAltFlag));
	}

	void windowsKeysThatShareACode()		// Qt drops one of the two releases
	{
		KeyWidget w;
		w.setAttribute(Qt::WA_ShowWithoutActivating);
		w.show();
		HWND wnd = (HWND) w.winId();
		const LPARAM extended = 0x01000000;
		const struct { int vk; LPARAM scan; int want; } keys[] = {
			{ VK_RETURN, 0x1C, GUI_VK_RETURN }, { VK_UP, 0x48, GUI_VK_UP } };		// Enter, and Up without Num Lock
		for (const auto& k : keys)
		{
			const LPARAM one = 1 | k.scan << 16, two = one | extended;
			w.live.clear();
			PostMessageW(wnd, WM_KEYDOWN, k.vk, one);
			PostMessageW(wnd, WM_KEYDOWN, k.vk, two);
			PostMessageW(wnd, WM_KEYUP, k.vk, one | 0xC0000000);
			PostMessageW(wnd, WM_KEYUP, k.vk, two | 0xC0000000);
			PostMessageW(wnd, WM_KEYDOWN, VK_F9, 1);
			for (int n = 0; n < 100 && (w.live.empty() || w.live.back().first != Qt::Key_F9); ++n)
				QCoreApplication::processEvents();
			PostMessageW(wnd, WM_KEYUP, VK_F9, 0xC0000001);
			QVERIFY(w.live.size() >= 4);
			QVERIFY(w.tracked);
			QVERIFY(!IsDown(k.want));
		}
	}

	// Window messages through Qt's own keyboard code, for every key in the Windows gui_Key_Map of GUI_Window.cpp
	void windowsKeys()
	{
		KeyWidget w;
		w.setAttribute(Qt::WA_ShowWithoutActivating);
		w.show();
		HWND wnd = (HWND) w.winId();

		std::map<int, int> want;			// VK_* -> GUI_VK_*
		for (int vk : { 0x08, 0x09, 0x0C, 0x0D, 0x1B, 0x6D, 0x6E, 0x6F })	want[vk] = vk;
		for (int vk = 0x20; vk <= 0x39; ++vk)								want[vk] = vk;
		for (int vk = 0x41; vk <= 0x5A; ++vk)								want[vk] = vk;
		for (int vk = 0x60; vk <= 0x6B; ++vk)								want[vk] = vk;
		for (int vk = 0x70; vk <= 0x87; ++vk)								want[vk] = (char) vk;
		want[VK_OEM_1] = GUI_VK_SEMICOLON;		want[VK_OEM_PLUS] = GUI_VK_EQUAL;	want[VK_OEM_COMMA] = GUI_VK_COMMA;
		want[VK_OEM_MINUS] = GUI_VK_MINUS;		want[VK_OEM_PERIOD] = GUI_VK_PERIOD;	want[VK_OEM_2] = GUI_VK_SLASH;
		want[VK_OEM_3] = GUI_VK_BACKQUOTE;		want[VK_OEM_4] = GUI_VK_LBRACE;		want[VK_OEM_5] = GUI_VK_BACKSLASH;
		want[VK_OEM_6] = GUI_VK_RBRACE;			want[VK_OEM_7] = GUI_VK_QUOTE;		want[VK_OEM_8] = GUI_VK_BACKQUOTE;

		for (auto k : want)
		{
			if (MapVirtualKeyW(k.first, MAPVK_VK_TO_CHAR) & 0x80000000)
				continue;				// a dead key in the current keyboard layout: Qt holds it back until the next key
			w.keys.clear();
			LPARAM lparam = 1 | LPARAM(MapVirtualKeyW(k.first, MAPVK_VK_TO_VSC)) << 16;
			PostMessageW(wnd, WM_KEYDOWN, k.first, lparam);
			for (int n = 0; n < 100 && w.keys.empty(); ++n)
				QCoreApplication::processEvents();
			QByteArray what = "VK " + QByteArray::number(k.first, 16);
			QVERIFY2(w.keys.size() == 1, what);
			QVERIFY2(w.keys[0].vk == k.second, what + " got " + QByteArray::number(w.keys[0].vk));
			QVERIFY2(w.tracked, what);		// not IsDown now: a real change of focus may have come in since
			PostMessageW(wnd, WM_KEYUP, k.first, lparam | 0xC0000000);
			for (int n = 0; n < 100 && IsDown(k.second); ++n)
				QCoreApplication::processEvents();
			QVERIFY2(!IsDown(k.second), what);
		}
	}
#endif
};

REGISTER_QT_TEST(KeyTests)
#include "test_keys.moc"
