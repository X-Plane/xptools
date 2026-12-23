#include "XQtKeys.qt.h"
#include "GUI_Defs.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QPointer>
#if !IBM
#include <private/qkeymapper_p.h>
#endif

/***************************************************************************************************
 * GUI_VK_*
 ***************************************************************************************************/

// The keys that type something without Shift, named by what they type on a US keyboard. 0 if there is no such key.
static int	VKForChar(int c)
{
	if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))	return c;		// GUI_VK_0..9 and A..Z are ASCII
	switch(c) {
	case '=':	return GUI_VK_EQUAL;
	case '-':	return GUI_VK_MINUS;
	case ']':	return GUI_VK_RBRACE;
	case '[':	return GUI_VK_LBRACE;
	case '\'':	return GUI_VK_QUOTE;
	case ';':	return GUI_VK_SEMICOLON;
	case '\\':	return GUI_VK_BACKSLASH;
	case ',':	return GUI_VK_COMMA;
	case '/':	return GUI_VK_SLASH;
	case '.':	return GUI_VK_PERIOD;
	case '`':	return GUI_VK_BACKQUOTE;
	default:	return 0;
	}
}

#if IBM

// Windows tells which key it is, so do as gui_Key_Map in GUI_Window.cpp does.
static int	VKForWindowsVK(quint32 vk)
{
	switch(vk) {
	case VK_BACK:	case VK_TAB:	case VK_CLEAR:	case VK_RETURN:	case VK_ESCAPE:
		return vk;
	case VK_OEM_1:		return GUI_VK_SEMICOLON;
	case VK_OEM_PLUS:	return GUI_VK_EQUAL;
	case VK_OEM_COMMA:	return GUI_VK_COMMA;
	case VK_OEM_MINUS:	return GUI_VK_MINUS;
	case VK_OEM_PERIOD:	return GUI_VK_PERIOD;
	case VK_OEM_2:		return GUI_VK_SLASH;
	case VK_OEM_3:		return GUI_VK_BACKQUOTE;
	case VK_OEM_4:		return GUI_VK_LBRACE;
	case VK_OEM_5:		return GUI_VK_BACKSLASH;
	case VK_OEM_6:		return GUI_VK_RBRACE;
	case VK_OEM_7:		return GUI_VK_QUOTE;
	case VK_OEM_8:		return GUI_VK_BACKQUOTE;
	}
	if ((vk >= VK_SPACE && vk <= '9') || (vk >= 'A' && vk <= 'Z') || (vk >= VK_NUMPAD0 && vk <= VK_F24 && vk != VK_SEPARATOR))
		return (char) vk;			// as the GUI_VK constants, which are chars
	return 0;
}

#else

// What the key at this place types on a US keyboard, 0 if unknown
static int	CharAtPosition(const QKeyEvent& e)
{
#if APL
	// by kVK_ANSI_*, starting at 0
	static const char	keys[] = "ASDFHGZXCV BQWERYT123465=97-80]OU[IP LJ'K;\\,/NM.  `";
	const quint32		first = 0, code = e.nativeVirtualKey();
#else
	// by XKB keycode (evdev + 8), the same on Wayland and X11
	static const char	keys[] = "1234567890-=  QWERTYUIOP[]  ASDFGHJKL;'` \\ZXCVBNM,./";
	const quint32		first = 10, code = e.nativeScanCode();
#endif
	return code >= first && code - first < sizeof(keys) - 1 ? keys[code - first] : 0;
}

static int	UnshiftedKey(const QKeyEvent& e)
{
	// Meant for finding shortcuts: all keys that the event can stand for, the one without Shift first. Qt has no public way.
	QList<QKeyCombination> keys = QKeyMapper::possibleKeys(&e);
	return keys.isEmpty() ? 0 : keys.first().key();
}

int		(* gXQt_UnshiftedKey)(const QKeyEvent& e) = UnshiftedKey;

#endif

// Keys that type a character. Windows' own table needs no Qt key; this is for the Mac and Linux, and for made-up events.
static int	VKForTypingKey(const QKeyEvent& e)
{
	const int key = e.key();
	if (key >= Qt::Key_A && key <= Qt::Key_Z)
		return key;
	if (key == Qt::Key_Space)
		return GUI_VK_SPACE;
	switch(key) {				// these type nothing, and on the Mac Qt logs a warning if asked
	case Qt::Key_Shift:
	case Qt::Key_Control:
	case Qt::Key_Alt:
	case Qt::Key_AltGr:
	case Qt::Key_Meta:
	case Qt::Key_CapsLock:
	case Qt::Key_NumLock:
		return 0;
	}
#if !IBM
	if (e.nativeScanCode() || e.nativeVirtualKey())
	{
		// Qt's key follows the keyboard layout, as it should, but also Shift: Shift+. is > here and : in Germany. So
		// ask for the key without Shift. If that types no ASCII, as in Greece, go by the place of the key.
		int vk = VKForChar(gXQt_UnshiftedKey(e));
		return vk ? vk : VKForChar(CharAtPosition(e));
	}
#endif
	static const char typed[]   = "<>?:\"{}|~+_!@#$%^&*()";
	static const char unshift[] = ",./;'[]\\`=-1234567890";
	if (const char * p = key > 0 && key < 128 ? strchr(typed, key) : nullptr)
		return VKForChar(unshift[p - typed]);
	return VKForChar(key);
}

static int	MapVK(const QKeyEvent& e)
{
#if IBM
	if (e.nativeVirtualKey())
		return VKForWindowsVK(e.nativeVirtualKey());
#endif
	const int key = e.key();

	// Arrows, Home and the like can have this modifier too: always on the Mac, elsewhere without Num Lock.
	if (e.modifiers() & Qt::KeypadModifier)
	{
		if (key >= Qt::Key_0 && key <= Qt::Key_9)
			return GUI_VK_NUMPAD0 + key - Qt::Key_0;
		switch(key) {
		case Qt::Key_Asterisk:	return GUI_VK_MULTIPLY;
		case Qt::Key_Plus:		return GUI_VK_ADD;
		case Qt::Key_Minus:		return GUI_VK_SUBTRACT;
		case Qt::Key_Slash:		return GUI_VK_DIVIDE;
		case Qt::Key_Equal:		return GUI_VK_NUMPAD_EQ;
		case Qt::Key_Period:
		case Qt::Key_Comma:		return GUI_VK_DECIMAL;		// depends on the language
		}
	}

	if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
		return (char) (GUI_VK_F1 + key - Qt::Key_F1);		// as the constants, which are chars

	switch(key) {
	case Qt::Key_Return:
	case Qt::Key_Enter:		return GUI_VK_RETURN;
	case Qt::Key_Escape:	return GUI_VK_ESCAPE;
	case Qt::Key_Tab:
	case Qt::Key_Backtab:	return GUI_VK_TAB;
	case Qt::Key_Backspace:	return GUI_VK_BACK;
	case Qt::Key_Delete:	return GUI_VK_DELETE;
	case Qt::Key_Insert:	return GUI_VK_INSERT;
	case Qt::Key_Left:		return GUI_VK_LEFT;
	case Qt::Key_Right:		return GUI_VK_RIGHT;
	case Qt::Key_Up:		return GUI_VK_UP;
	case Qt::Key_Down:		return GUI_VK_DOWN;
	case Qt::Key_Home:		return GUI_VK_HOME;
	case Qt::Key_End:		return GUI_VK_END;
	case Qt::Key_PageUp:	return GUI_VK_PRIOR;
	case Qt::Key_PageDown:	return GUI_VK_NEXT;
	case Qt::Key_Clear:		return GUI_VK_CLEAR;
	case Qt::Key_Help:		return GUI_VK_HELP;
	case Qt::Key_Select:	return GUI_VK_SELECT;
	case Qt::Key_Printer:	return GUI_VK_PRINT;
	case Qt::Key_Execute:	return GUI_VK_EXECUTE;
	case Qt::Key_Print:		return GUI_VK_SNAPSHOT;
	default:				return VKForTypingKey(e);
	}
}

/***************************************************************************************************
 * MAPPING
 ***************************************************************************************************/

int		XQt_MapModifiers(Qt::KeyboardModifiers m)
{
	int flags = 0;
	if (m & Qt::ShiftModifier)		flags |= gui_ShiftFlag;
	if (m & Qt::AltModifier)		flags |= gui_OptionAltFlag;
	if (m & Qt::ControlModifier)	flags |= gui_ControlFlag;		// Command on the Mac
#if APL
	if (m & Qt::MetaModifier)		flags |= gui_ControlFlag;		// Control
#endif
	return flags;
}

static int	SystemModifiers(void)
{
	return XQt_MapModifiers(QGuiApplication::queryKeyboardModifiers());
}

int		XQt_LiveModifiers(void)
{
	return XQtKeyTracker::Get().CorrectModifiers(SystemModifiers());
}

vector<XKey>	XQt_MapKey(const QKeyEvent& e)
{
	const int vk = MapVK(e);
	int flags = XQt_MapModifiers(e.modifiers()) | gui_DownFlag;
	if (e.key() == Qt::Key_Backtab)
		flags |= gui_ShiftFlag;

	// Keys with a fixed character, whatever Qt says that they type
	uint32_t ch = 0;
	switch(vk) {
	case GUI_VK_RETURN:		ch = GUI_KEY_RETURN;	break;
	case GUI_VK_ESCAPE:		ch = GUI_KEY_ESCAPE;	break;
	case GUI_VK_TAB:		ch = GUI_KEY_TAB;		break;
	case GUI_VK_BACK:		ch = GUI_KEY_BACK;		break;
	case GUI_VK_DELETE:		ch = GUI_KEY_DELETE;	break;
	case GUI_VK_LEFT:		ch = GUI_KEY_LEFT;		break;
	case GUI_VK_UP:			ch = GUI_KEY_UP;		break;
	case GUI_VK_RIGHT:		ch = GUI_KEY_RIGHT;		break;
	case GUI_VK_DOWN:		ch = GUI_KEY_DOWN;		break;
	case GUI_VK_DECIMAL:	ch = GUI_KEY_DECIMAL;	break;
	// What the Mac sends. GUI_TextField goes by the GUI_VK, but only if there is a character.
	case GUI_VK_HOME:		ch = 1;					break;
	case GUI_VK_END:		ch = 4;					break;
	default:
		if (vk >= GUI_VK_NUMPAD0 && vk <= GUI_VK_NUMPAD9)
			ch = GUI_KEY_0 + vk - GUI_VK_NUMPAD0;
	}
	if (ch)
		return { XKey{ ch, vk, flags } };

	// With Control a key types nothing, but Qt may still name a character. On Windows Control+Alt is AltGr, which types.
	vector<XKey> keys;
	bool types = !(flags & gui_ControlFlag);
#if IBM
	if (flags & gui_OptionAltFlag)
		types = true;
#endif
	if (types)
		for (uint c : e.text().toUcs4())
			if (c >= ' ' && c != 0x7F && !(c >= 0xF700 && c <= 0xF7FF))		// the last are the Mac's function keys
				keys.push_back(XKey{ c, keys.empty() ? vk : 0, flags });
	if (keys.empty() && vk)
		keys.push_back(XKey{ 0, vk, flags });
	return keys;
}

/***************************************************************************************************
 * KEY STATE
 ***************************************************************************************************/

// Made-up events have no native codes, only Qt's key. The A key on the Mac looks like one, as its code is 0.
const quint64	kMadeUp = quint64(2) << 32;

// The same for press and release of one key.
static quint64	PhysicalKey(const QKeyEvent& e)
{
#if IBM
	// Qt itself tells keys apart by the VK here. If two keys share one, such as the two Enter keys, only one of the
	// releases arrives. So take them for one key, as Windows does too in GetKeyState.
	if (e.nativeVirtualKey())	return e.nativeVirtualKey() | (quint64(1) << 32);
#endif
	if (e.nativeScanCode())		return e.nativeScanCode();
	if (e.nativeVirtualKey())	return e.nativeVirtualKey() | (quint64(1) << 32);		// the Mac has no scan codes
	return quint32(e.key()) | kMadeUp;
}

static int	FlagForKey(int key)
{
	switch(key) {
	case Qt::Key_Shift:		return gui_ShiftFlag;
	case Qt::Key_Alt:		return gui_OptionAltFlag;
	case Qt::Key_Control:	return gui_ControlFlag;			// Command on the Mac
#if APL
	case Qt::Key_Meta:		return gui_ControlFlag;			// Control
#endif
	default:				return 0;
	}
}

XQtKeyTracker::XQtKeyTracker(QObject * parent) : QObject(parent)
{
	qApp->installEventFilter(this);
}

XQtKeyTracker&	XQtKeyTracker::Get()
{
	static QPointer<XQtKeyTracker> tracker;		// goes with the QApplication
	if (!tracker)
		tracker = new XQtKeyTracker(qApp);
	return *tracker;
}

bool	XQtKeyTracker::IsDown(int vk) const
{
	for (const auto& k : mDown)
		if (k.second == vk)
			return true;
	return false;
}

int		XQtKeyTracker::CorrectModifiers(int system)
{
	// The key event can come before the system knows about it: Wayland tells the modifiers after the key. What the
	// system says wins as soon as it changes, and in any case after a second, so that no lost release can leave a
	// modifier stuck.
	if (mNewMask && (system != mSystemFlags || mNewSince.elapsed() > 1000))
		mNewMask = mNewFlags = 0;
	return (system & ~mNewMask) | mNewFlags;
}

void	XQtKeyTracker::KeyEvent(const QKeyEvent& e)
{
	const quint64 key = PhysicalKey(e);
	const int vk = MapVK(e);
	const bool release = e.type() == QEvent::KeyRelease;

	// One release arrives several times: at the window, the widget and its parents. After the first, no key that we
	// still have is this one, so the search for a press with other codes below must not run again.
	if (release && (e.isAutoRepeat() || key == mReleased))
		return;
	mReleased = release ? key : 0;

	// For a key press that an input method or a test sends on, Qt makes up a ShortcutOverride without native codes. No
	// release will ever match that one, so the real event replaces it.
	if (key < kMadeUp)
	{
		std::erase_if(mDown, [](const auto& d) { return d.first >= kMadeUp; });
		std::erase_if(mModsDown, [](const auto& d) { return d.first >= kMadeUp; });
	}
	ModifierEvent(e, key);

	if (!release)
	{
		// Comes several times per press. Auto-repeat counts too: it tells which key is still held after we were inactive.
		if (vk)
			mDown.emplace(key, vk);
	}
	else if (mDown.erase(key) == 0)
	{
		// Pressed with other codes than released: better a key too many up than one that stays down
		std::erase_if(mDown, [vk](const auto& d) { return d.second == vk; });
	}
}

void	XQtKeyTracker::ModifierEvent(const QKeyEvent& e, quint64 key)
{
	// By physical key: there are two of each, and on the Mac Command and Control are the same to us.
	int flag = FlagForKey(e.key());
	auto known = mModsDown.find(key);
	if (known != mModsDown.end())
		flag = known->second;			// on X11 other modifiers can change what a modifier key means
	if (!flag || e.isAutoRepeat())
		return;

	if (e.type() != QEvent::KeyRelease)
		mModsDown.emplace(key, flag);
	else if (mModsDown.erase(key) == 0)
		std::erase_if(mModsDown, [flag](const auto& d) { return d.second == flag; });

	bool down = false;
	for (const auto& m : mModsDown)
		if (m.second == flag)
			down = true;

#if IBM
	// Windows knows better: it is never late with a real key, and Qt does not tell if a second Shift or Control goes down.
	if (e.nativeVirtualKey())
	{
		mNewMask &= ~flag;
		mNewFlags &= ~flag;
		return;
	}
#endif
	const int system = SystemModifiers();
	CorrectModifiers(system);			// forgets the older changes if the system knows them by now
	mNewMask |= flag;
	mNewFlags = down ? mNewFlags | flag : mNewFlags & ~flag;
	mSystemFlags = system;
	mNewSince.start();
}

void	XQtKeyTracker::Clear(void)
{
	mDown.clear();
	mModsDown.clear();
	mNewMask = mNewFlags = 0;
	mReleased = 0;
}

bool	XQtKeyTracker::eventFilter(QObject * o, QEvent * e)
{
	switch(e->type()) {
	case QEvent::ShortcutOverride:
	case QEvent::KeyPress:
	case QEvent::KeyRelease:
		KeyEvent(*static_cast<QKeyEvent *>(e));
		break;
	case QEvent::ApplicationDeactivate:
		Clear();
		break;
	default:
		break;
	}
	return QObject::eventFilter(o, e);
}
