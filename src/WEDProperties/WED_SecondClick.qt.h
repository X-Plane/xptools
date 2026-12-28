#ifndef WED_SecondClick_H
#define WED_SecondClick_H

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>

class QMouseEvent;
class QWidget;

// Keeps a popup open at a double click on what opens it. An open popup gets all of the mouse, so the second press goes there, as an ordinary press beside the popup or on
// it. Qt closes a list at the first, and can pick from it at the release of the second. Here both the press and its release do nothing.
// - What counts is when the user has pressed, not when we get to it. That can be much later, if the popup takes long to draw.
// - It is a double click where it is one for Qt: soon after the first and near to it.
// - Only for a popup that a click has opened. After a key the first press is a click of its own.
// Belongs to `opener`: a QComboBox, or a widget that calls Clicked.
class WED_SecondClick : public QObject {
public:
			WED_SecondClick(QWidget * opener, QWidget * popup);

	void	Clicked(const QPointF& at, quint64 time);	// on the screen, and QMouseEvent::timestamp(): the click that opens the popup, if `opener` itself doesn't get the press

protected:
	bool	eventFilter(QObject * from, QEvent * e) override;

private:
	bool	IsSecond(const QMouseEvent * press) const;

	QWidget *		mOpener;
	QWidget *		mPopup;
	QPointF			mAt;
	quint64			mClicked = 0;
	QElapsedTimer	mSince;				// that click. For a mouse without times, as that of a remote control can be. Not valid after a key
	bool			mSecond = false;	// the button is down from the second press
};

#endif /* WED_SecondClick_H */
