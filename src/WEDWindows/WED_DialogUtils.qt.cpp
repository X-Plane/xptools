#include "WED_DialogUtils.qt.h"
#include "GUI_Resources.h"
#include "WED_Document.h"
#include "WED_Messages.h"
#include "XWin.qt.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QItemSelectionModel>
#include <QPalette>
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
	open->setWindowState(open->windowState() & ~Qt::WindowMinimized);		// on Windows activateWindow doesn't bring it back
	open->show();
	open->raise();
	open->activateWindow();
}

WED_DocDialog::WED_DocDialog(QWidget * parent, WED_Document * doc) : QDialog(parent), mDoc(doc)
{
	mDoc->AddListener(this);
}

#if APL
// There a list that is higher than the screen has arrows at its ends. Qt scrolls to the current row before they come and take room, so they can hide it (Qt 6.12).
class ChoiceKeeper : public QObject {
public:
	ChoiceKeeper(QComboBox * box) : QObject(box), mView(box->view())
	{
		mView->window()->installEventFilter(this);
		connect(mView->selectionModel(), &QItemSelectionModel::currentChanged, this, &ChoiceKeeper::ScrollLater);
	}
protected:
	bool	eventFilter(QObject * list, QEvent * e) override
	{
		if (e->type() == QEvent::Show) ScrollLater();
		return QObject::eventFilter(list, e);
	}
private:
	void	ScrollLater(void)	{ QMetaObject::invokeMethod(mView, [view = mView] { view->scrollTo(view->currentIndex()); }, Qt::QueuedConnection); }

	QAbstractItemView *	mView;
};
#endif

void	WED_KeepChoiceInView(QComboBox * box)
{
#if APL
	new ChoiceKeeper(box);
#endif
}

void	WED_DocDialog::ReceiveMessage(GUI_Broadcaster *, intptr_t inMsg, intptr_t)
{
	// None of our functions is on the stack: a document can't close while an alert or a question is open. Not deleteLater: until then
	// the dialog would stay on the screen, and its timers would go on.
	if (inMsg == msg_DocumentDestroyed) delete this;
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

QVariant	WED_TextTip(const QString& text)
{
	return text.isEmpty() ? QVariant() : "<p style='white-space:pre-wrap'>" + text.toHtmlEscaped() + "</p>";
}

QColor	WED_PaleText(const QWidget * view)
{
	QColor pale = view->palette().color(QPalette::Text);
	pale.setAlphaF(0.6f);
	return pale;
}
