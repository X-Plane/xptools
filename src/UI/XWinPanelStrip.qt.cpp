// The strips at the left and right edge of an XWin with panels: a button per panel that shows and hides it.

#include "XWin.qt.h"

#include <QDockWidget>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>

// Its text runs along the edge of the window: up at the left, down at the right
class XWinQtStripButton : public QToolButton {
public:
	XWinQtStripButton(void)
	{
		setCheckable(true);
		setAutoRaise(true);
		setFocusPolicy(Qt::NoFocus);
	}
	QSize	sizeHint(void) const override	{ return QToolButton::sizeHint().transposed(); }
protected:
	void	nextCheckState(void) override	{ }			// shows what the panel does, see UpdateStrips
	void	paintEvent(QPaintEvent *) override
	{
		QStylePainter painter(this);
		QStyleOptionToolButton opt;
		initStyleOption(&opt);
		opt.rect = opt.rect.transposed();
		const QToolBar * strip = qobject_cast<QToolBar *>(parentWidget());
		const bool right = strip && static_cast<QMainWindow *>(window())->toolBarArea(strip) == Qt::RightToolBarArea;
		painter.translate(right ? width() : 0, right ? 0 : height());
		painter.rotate(right ? 90 : -90);
		painter.drawComplexControl(QStyle::CC_ToolButton, opt);
	}
};

void	XWinQtImpl::AddPanelButton(Panel& p)
{
	if (!strips[0])
		for (int right = 0; right < 2; ++right)
		{
			QToolBar * strip = strips[right] = new QToolBar(this);
			strip->setObjectName(right ? "strip_right" : "strip_left");		// saveState() wants one
			strip->setMovable(false);
			strip->setFloatable(false);
			strip->toggleViewAction()->setVisible(false);					// not in the menu that QMainWindow makes
			strip->setContextMenuPolicy(Qt::PreventContextMenu);			// a panel hidden with that menu would not end an edit
			addToolBar(right ? Qt::RightToolBarArea : Qt::LeftToolBarArea, strip);
		}
	QDockWidget * dock = p.dock;
	XWinQtStripButton * button = new XWinQtStripButton;
	button->setText(dock->windowTitle());
	p.button = button;
	p.on_strip = strips[p.right]->addWidget(button);
	connect(button, &QToolButton::clicked, this, [this, dock] { TogglePanel(dock); });
	// These come from the middle of Qt's layout code, and in a drag
	auto later = [this] { QMetaObject::invokeMethod(this, [this] { UpdateStrips(false); }, Qt::QueuedConnection); };
	connect(dock, &QDockWidget::visibilityChanged, this, later);
	connect(dock, &QDockWidget::dockLocationChanged, this, later);
}

static bool	IsShown(const QDockWidget * dock)
{
	return !dock->isHidden() && (dock->isFloating() || dock->geometry().right() >= 0);		// Qt moves one behind another tab out of sight
}

void	XWinQtImpl::UpdateStrips(bool floating_too)
{
	bool moved = false;
	for (Panel& p : panels)
	{
		const Qt::DockWidgetArea side = dockWidgetArea(p.dock);			// of a closed or floating one: where it was
		// In a drag Qt already counts it to where it could go, and gets confused if its toolbars change
		if ((floating_too || !p.dock->isFloating()) && (p.right ? side == Qt::LeftDockWidgetArea : side == Qt::RightDockWidgetArea))
		{
			p.right = !p.right;
			moved = true;
		}
		const bool shown = IsShown(p.dock);
		p.button->setChecked(shown);
		p.button->setToolTip((shown ? "Hide " : "Show ") + p.dock->windowTitle());
	}
	if (moved)															// all, to keep them in order
	{
		for (Panel& p : panels)
			for (QToolBar * strip : strips) strip->removeAction(p.on_strip);
		for (Panel& p : panels)
			strips[p.right]->addAction(p.on_strip);
	}
	for (QToolBar * strip : strips)
		if (strip) strip->setVisible(!strip->actions().isEmpty());
}

void	XWinQtImpl::TogglePanel(QDockWidget * dock)
{
	XWinQtKeep keep(this);
	if (!owner || !ready || XWin::IsBusy()) return;
	owner->PanelButton();
	if (!owner) return;
	if (IsShown(dock))
	{
		// Qt would give the focus to the next widget, which can be in another panel
		const QWidget * focus = focusWidget();
		if (!focus || dock->isAncestorOf(focus)) content->setFocus();
		dock->close();
	}
	else
	{
		dock->show();
		dock->raise();						// if it is behind another tab
		if (dock->isFloating())
		{
			// The system gives the focus to a window that appears, on Wayland a little later
			activateWindow();
			QObject * soon = new QObject(this);
			connect(dock->windowHandle(), &QWindow::activeChanged, soon, [this, dock, soon]
			{
				if (!dock->isActiveWindow()) return;
				activateWindow();
				soon->deleteLater();
			});
			QTimer::singleShot(500, soon, [soon] { soon->deleteLater(); });
		}
	}
	PanelsChanged();
}
