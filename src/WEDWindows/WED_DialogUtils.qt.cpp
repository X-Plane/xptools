#include "WED_DialogUtils.qt.h"
#include "GUI_Resources.h"
#include "WED_Document.h"
#include "WED_Messages.h"
#include "XWin.qt.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFocusEvent>
#include <QFocusFrame>
#include <QItemSelectionModel>
#include <QPalette>
#include <QProxyStyle>
#include <QPushButton>
#include <QStyleOption>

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

#if APL
// Qt's own draws the ring in its QFocusFrame for fields and buttons, but for all other widgets just outside of that, where nobody sees it (Qt 6.12)
class RingStyle : public QProxyStyle {
public:
	void	drawControl(ControlElement element, const QStyleOption * option, QPainter * painter, const QWidget * widget) const override
	{
		QStyleOption inner(*option);
		const int h = pixelMetric(PM_FocusFrameHMargin, option, widget), v = pixelMetric(PM_FocusFrameVMargin, option, widget);
		inner.rect.adjust(h, v, -h, -v);
		QProxyStyle::drawControl(element, element == CE_FocusFrame ? &inner : option, painter, widget);
	}
};
#endif

class KeyboardFocusFrame : public QObject {
public:
	KeyboardFocusFrame(QWidget * widget) : QObject(widget), mWidget(widget)
	{
		widget->installEventFilter(this);
		// When Qt hides the widget with the focus, the next one gets it with the reason of the Tab key. So it is when a panel begins to float.
		connect(qApp, &QApplication::focusChanged, this, [this](QWidget * before, QWidget * now)
		{
			if (now != mWidget || !before || before->isVisible()) return;
			mByKeyboard = false;
			delete mFrame;
		});
	}
	~KeyboardFocusFrame()	{ delete mFrame; }
protected:
	bool	eventFilter(QObject * widget, QEvent * e) override
	{
		if (e->type() == QEvent::FocusOut) delete mFrame;
		if (e->type() != QEvent::FocusIn) return false;
		const Qt::FocusReason reason = static_cast<QFocusEvent *>(e)->reason();
		if (reason != Qt::ActiveWindowFocusReason && reason != Qt::PopupFocusReason && reason != Qt::MenuBarFocusReason)		// then it only comes back
			mByKeyboard = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason;
		if (!mByKeyboard || mFrame) return false;
		mFrame = new QFocusFrame(mWidget);
#if APL
		mFrame->setStyle(&mStyle);
#else
		QPalette colors = mFrame->palette();
		colors.setColor(QPalette::WindowText, colors.color(QPalette::Highlight));		// the styles fill it with that
		mFrame->setPalette(colors);
#endif
		mFrame->setWidget(mWidget);
		return false;
	}
private:
#if APL
	RingStyle				mStyle;
#endif
	QWidget *				mWidget = nullptr;
	QPointer<QFocusFrame>	mFrame;					// Qt makes it a child of the window or of a panel, which can be deleted first
	bool					mByKeyboard = false;
};

void	WED_FrameKeyboardFocus(QWidget * widget)
{
	new KeyboardFocusFrame(widget);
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
