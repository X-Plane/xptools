#ifndef WED_DialogUtils_H
#define WED_DialogUtils_H

// What WED's own Qt dialogs and views share.

#include <QColor>
#include <QDialog>
#include <QPixmap>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <functional>
#include "GUI_Listener.h"

class	QComboBox;
class	WED_Document;

// Shows the one dialog that `open` stands for, in front of the window that the user is in. If it is already open there, it only
// comes to the front. `make` gets the parent. The dialog is deleted when it closes, and when that window is deleted. The 3D preview
// window is only hidden when it is closed, so a dialog that was opened from there stays.
void		WED_ShowDialog(QPointer<QDialog>& open, const std::function<QDialog *(QWidget * parent)>& make);

// A dialog about one document. It is deleted at once when the document closes; mDoc is always valid.
class WED_DocDialog : public QDialog, public GUI_Listener {
public:
					WED_DocDialog(QWidget * parent, WED_Document * doc);
	void			ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam) override;
protected:
	WED_Document *	mDoc;
};

QWidget *	WED_CloseButton(QDialog * dialog);				// the row with this one button, for the bottom of the dialog

void		WED_KeepChoiceInView(QComboBox * box);				// the current row of its open list, on the Mac

void		WED_FrameKeyboardFocus(QWidget * widget);			// a frame round it while it has the focus from the Tab key. For what the styles don't show it on

QPixmap		WED_Logo(int height, qreal pixel_scale);		// the globe with the brush, height in logical pixels

QVariant	WED_TextTip(const QString& text);				// for Qt::ToolTipRole: just this text, also if it is long or looks like HTML. Invalid without one.
QColor		WED_PaleText(const QWidget * view);				// for what can't be changed or picked. Not the color of disabled text: that of KDE's dark theme can hardly be read.

#endif /* WED_DialogUtils_H */
