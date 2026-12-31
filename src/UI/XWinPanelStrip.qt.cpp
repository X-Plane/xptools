// The strips at the left and right edge of an XWin with panels: a button per panel that shows and hides it.

#include "XWin.qt.h"

#include <QDockWidget>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QToolBar>
#include <QToolButton>

// A button for the action that Qt has for each panel. Its text runs along the edge of the window: up at the left, down at the right.
class XWinQtStripButton : public QToolButton {
public:
	XWinQtStripButton(XWinQtImpl * im, QDockWidget * dock) : mImpl(im), mDock(dock)
	{
		setAutoRaise(true);
		setFocusPolicy(Qt::NoFocus);
		setDefaultAction(dock->toggleViewAction());
	}
	QSize	sizeHint(void) const override	{ return QToolButton::sizeHint().transposed(); }
protected:
	void	nextCheckState(void) override				// a click, before anything has changed
	{
		XWinQtKeep keep(mImpl);			// also keeps us, a child
		if (!mImpl->owner || !mImpl->ready || XWin::IsBusy()) return;
		mImpl->owner->PanelButton();
		if (!mImpl->owner) return;
		// Qt would give the focus of a hidden panel to the next widget, which can be in another panel
		if (mDock->isAncestorOf(mImpl->focusWidget())) mImpl->content->setFocus();
		// Behind another tab Qt calls a panel visible too, but nothing of it is. The same can be true of a floating one that is in
		// plain sight, if its content is opaque and its title belongs to the system (Windows, Mac), so that one always goes.
		if (!isChecked() || mDock->isFloating() || !mDock->visibleRegion().isEmpty()) QToolButton::nextCheckState();
		if (isChecked()) mDock->raise();			// Qt shows it behind the other tab again
	}
	void	paintEvent(QPaintEvent *) override
	{
		QStylePainter painter(this);
		QStyleOptionToolButton opt;
		initStyleOption(&opt);
		opt.rect = opt.rect.transposed();
		const QToolBar * strip = qobject_cast<QToolBar *>(parentWidget());
		const bool right = strip && mImpl->toolBarArea(strip) == Qt::RightToolBarArea;
		painter.translate(right ? width() : 0, right ? 0 : height());
		painter.rotate(right ? 90 : -90);
#if APL
		// In a toolbar the Mac's style writes on a pressed button in white, also in light mode
		const QString name = opt.text;
		opt.text.clear();
		painter.drawComplexControl(QStyle::CC_ToolButton, opt);
		painter.drawItemText(opt.rect, Qt::AlignCenter | Qt::TextHideMnemonic, opt.palette, isEnabled(), name, QPalette::ButtonText);
#else
		painter.drawComplexControl(QStyle::CC_ToolButton, opt);
#endif
	}
private:
	XWinQtImpl *	mImpl;
	QDockWidget *	mDock;
};

void	XWinQtImpl::AddFixedBar(const char * id, Qt::ToolBarArea area, QToolBar * bar)
{
	bar->setObjectName(QString::fromUtf8(id));			// saveState() wants one
	bar->setMovable(false);
	bar->setFloatable(false);
	bar->toggleViewAction()->setVisible(false);			// not in the menu that QMainWindow makes
	bar->setContextMenuPolicy(Qt::PreventContextMenu);	// a panel hidden with that menu would not end an edit
	addToolBar(area, bar);
}

QAction *	XWinQtImpl::AddPanelButton(QDockWidget * dock)
{
	if (!strips[0])
		for (int right = 0; right < 2; ++right)
			AddFixedBar(right ? "strip_right" : "strip_left", right ? Qt::RightToolBarArea : Qt::LeftToolBarArea, strips[right] = new QToolBar(this));
	QAction * action = dock->toggleViewAction();
	auto tip = [dock, action](bool shown) { action->setToolTip((shown ? "Hide " : "Show ") + dock->windowTitle()); };
	tip(action->isChecked());
	connect(action, &QAction::toggled, dock, tip);

	const Panel p{ dock, strips[0]->addWidget(new XWinQtStripButton(this, dock)) };		// PanelsChanged moves it
	// Queued, as it comes from the middle of Qt's layout code. In a drag the panel floats, and Qt already counts it to where it could go.
	connect(dock, &QDockWidget::dockLocationChanged, this, [this, p] { if (!p.dock->isFloating()) PlaceButton(p); }, Qt::QueuedConnection);
	return p.button;
}

bool	XWinQtImpl::IsAtSide(const Panel& p) const
{
	const Qt::DockWidgetArea area = dockWidgetArea(p.dock);		// of a closed or floating one: where it was
	return area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea;
}

void	XWinQtImpl::PutButton(const Panel& p, bool right)
{
	if (strips[right]->actions().contains(p.button)) return;
	strips[!right]->removeAction(p.button);
	strips[right]->addAction(p.button);
}

void	XWinQtImpl::PlaceButton(const Panel& p)
{
	if (IsAtSide(p)) PutButton(p, dockWidgetArea(p.dock) == Qt::RightDockWidgetArea);		// else it stays where it is
	for (QToolBar * strip : strips)
		strip->setVisible(!strip->actions().isEmpty());
}
