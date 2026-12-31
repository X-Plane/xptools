#ifndef WED_SignWidget_H
#define WED_SignWidget_H

#include "WED_SignModel.h"
#include <QBasicTimer>
#include <QPixmap>
#include <QWidget>
#include <set>
#include <string>

class QButtonGroup;

QPixmap		WED_SignPicture(const std::string& code, int height, qreal scale);	// front, and after a gap the back. Null if the code can't be read, or there is nothing on the sign
QPixmap		WED_LinePicture(const std::set<int>& lines, int height, qreal scale);	// one beside the other. Null for none, and if one of them has no picture

// An editor for a taxi sign: front and back to type in, the color for that, and everything that can be on a sign, to click on. Only the widget itself takes the
// focus, none of its parts, so an event filter on it sees all keys first.
class WED_SignWidget : public QWidget {
public:
	explicit WED_SignWidget(QWidget * parent = nullptr);

	bool	SetCode(const std::string& code);	// false if it can't be read, then nothing changes
	string	GetCode(void) const;				// to the letter as it was set, unless the sign was changed
	bool	IsChanged(void) const;				// not if it says the same again

protected:
	bool	event(QEvent * e) override;
	void	keyPressEvent(QKeyEvent * e) override;
	void	inputMethodEvent(QInputMethodEvent * e) override;		// the letter that has opened the editor. After that this asks for no input method.
	void	focusInEvent(QFocusEvent * e) override;
	void	focusOutEvent(QFocusEvent * e) override;
	void	timerEvent(QTimerEvent * e) override;

private:
	class Side;

	QWidget *	MakeColors(void);
	QWidget *	MakePalette(void);
	void		Refresh(void);					// after each change, also of the selection

	sign_edit		mEdit;
	string			mSet, mRead;				// the code that was set, and how to_code writes that sign
	Side *			mSides[2];
	QButtonGroup *	mColors;					// their IDs are parser_color_t
	QBasicTimer		mBlink;
	bool			mCaret = false;				// can be seen just now
};

#endif /* WED_SignWidget_H */
