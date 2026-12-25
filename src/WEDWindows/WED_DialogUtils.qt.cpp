#include "WED_DialogUtils.qt.h"
#include "GUI_Resources.h"
#include "XWin.qt.h"

#include <QDialogButtonBox>
#include <QPushButton>

void	WED_ShowDialog(QPointer<QDialog>& open, const std::function<QDialog *(QWidget * parent)>& make)
{
	QWidget * parent = XWinQtImpl::DialogParent();
	while (parent && parent->parentWidget())			// another dialog, or a floating panel
		parent = parent->parentWidget()->window();
	if (!parent) return;								// nothing would delete the dialog before XQt_Shutdown

	if (!open || !open->isVisible() || open->parentWidget() != parent)
	{
		delete open;									// Qt deletes a closed one only from the event loop
		open = make(parent);
		open->setAttribute(Qt::WA_DeleteOnClose);
	}
	open->show();
	open->raise();
	open->activateWindow();
}

QWidget *	WED_CloseButton(QDialog * dialog)
{
	QDialogButtonBox * buttons = new QDialogButtonBox(QDialogButtonBox::Close);
	buttons->button(QDialogButtonBox::Close)->setIcon(QIcon());			// Qt's own is black, also on a dark button
	QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
	return buttons;
}

QPixmap	WED_Logo(int height, qreal pixel_scale)
{
	QPixmap logo;
	if (GUI_Resource res = GUI_LoadResource("startup_bkgnd.png"))
	{
		const char * begin = GUI_GetResourceBegin(res);
		logo.loadFromData((const uchar *) begin, GUI_GetResourceEnd(res) - begin);
		GUI_UnloadResource(res);
	}
	if (logo.isNull()) return logo;
	logo = logo.copy(0, 0, 178, 206).scaledToHeight(qRound(height * pixel_scale), Qt::SmoothTransformation);		// the rest is empty
	logo.setDevicePixelRatio(pixel_scale);
	return logo;
}
