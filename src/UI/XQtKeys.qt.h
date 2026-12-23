#ifndef XQTKEYS_QT_H
#define XQTKEYS_QT_H

// Keyboard input on Qt: from Qt's keys to the codes of GUI_Defs.h, and which keys are down right now.
// Has Qt headers, so include it only in *.qt.* files. Main thread only.

#include <QElapsedTimer>
#include <QObject>
class QKeyEvent;

struct XKey {
	uint32_t	ch;			// GUI_KEY_* or UTF-32, 0 = no character
	int			vk;			// GUI_VK_*, 0 = none. Compare with the constants only: as they are chars, some are negative.
	int			flags;		// gui_*Flag
};

// What to pass to KeyPressed for a key press: one entry per code point, none if there is nothing to pass on (Shift,
// media keys). The flags always include gui_DownFlag. Not for releases: KeyPressed never gets those.
vector<XKey>	XQt_MapKey(const QKeyEvent& e);

// Shift, Alt/Option and Control as gui_*Flag. On the Mac Command counts as Control too.
int				XQt_MapModifiers(Qt::KeyboardModifiers m);

// As the system sees them now, not as of the last event. While the press or release of a modifier is being handled, its
// result is already in here.
int				XQt_LiveModifiers(void);

#if !IBM
// Qt's key for what this key types without Shift in the current keyboard layout. A test can put another layout here.
extern int		(* gXQt_UnshiftedKey)(const QKeyEvent& e);
#endif

// Knows which keys are down. It watches the events of the whole application, because a release can go to another
// widget than the press, and because a press that triggers a shortcut arrives only as a ShortcutOverride.
// XQt_Init makes it, so that it sees every press. It never holds back an event.
class XQtKeyTracker : public QObject {
public:
	static XQtKeyTracker&	Get();					// needs the QApplication, which owns it

	bool	IsDown(int vk) const;					// GUI_VK_*
	void	Clear(void);							// the releases of the keys that are down go elsewhere

protected:
	bool	eventFilter(QObject * o, QEvent * e) override;

private:
	friend int XQt_LiveModifiers(void);

	XQtKeyTracker(QObject * parent);
	void	KeyEvent(const QKeyEvent& e);
	void	ModifierEvent(const QKeyEvent& e, quint64 key);
	int		CorrectModifiers(int system);

	// By physical key, not by GUI_VK: Shift can change what a key means before it is released, and the two Enter
	// keys share a GUI_VK.
	std::map<quint64, int>	mDown;
	std::map<quint64, int>	mModsDown;				// the same for modifiers, with their gui_*Flag
	quint64					mReleased = 0;			// the last key that went up, until any key goes down

	// Modifiers that just changed, until the system reports a change or some time has passed
	int				mNewMask = 0, mNewFlags = 0;
	int				mSystemFlags = 0;				// what the system said at that time
	QElapsedTimer	mNewSince;
};

#endif
