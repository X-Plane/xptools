#ifndef GUI_SECONDCLICK_QT_H
#define GUI_SECONDCLICK_QT_H

// Has Qt headers, so include it only in *.qt.* files.

#include <QElapsedTimer>
#include <QObject>

class QWidget;

// Keeps a popup open at a double click on what opens it. An open popup gets all of the mouse, so the second press goes there, as an ordinary press beside the popup or on
// it. Qt closes a list at the first, and can pick from it at the release of the second. Here both the press and its release do nothing.
// - What counts is when the user has pressed, not when we get to it. That can be much later, if the popup takes long to draw.
// - Only for a popup that a click has opened. After a key the first press is a click of its own.
// Belongs to `opener`: a QComboBox, or a widget that calls ClickedAt.
class GUI_SecondClick : public QObject {
public:
			GUI_SecondClick(QWidget * opener, QWidget * popup);

	void	ClickedAt(quint64 time);	// QMouseEvent::timestamp() of the click that opens the popup, if `opener` itself doesn't get the press

protected:
	bool	eventFilter(QObject * from, QEvent * e) override;

private:
	bool	IsSecond(quint64 time) const;

	QWidget *		mOpener;
	QWidget *		mPopup;
	quint64			mClicked = 0;
	QElapsedTimer	mSince;				// that click. For a mouse without times, as that of a remote control can be. Not valid after a key
	bool			mSecond = false;	// the button is down from the second press
};

#endif /* GUI_SECONDCLICK_QT_H */
