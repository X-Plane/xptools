// The panels of an XWin: QDockWidgets round the content, their layout, and the size of the window with them.

#include "XWin.qt.h"
#include "XQtKeys.qt.h"

#include <QAbstractEventDispatcher>
#include <QDataStream>
#include <QDockWidget>
#include <QLayout>
#include <QMenuBar>
#include <QMouseEvent>

static const int	kLayoutVersion = 1;

// On Wayland, Qt moves a panel with a drag, so a nested event loop runs inside one of these events. Elsewhere this does no harm.
class XWinQtDock : public QDockWidget {
public:
	XWinQtDock(XWinQtImpl * im) : QDockWidget(im), mImpl(im) { }
protected:
	bool	event(QEvent * e) override
	{
		if (e->type() != QEvent::MouseMove || !(static_cast<QMouseEvent *>(e)->buttons() & Qt::LeftButton))
			return QDockWidget::event(e);
		XWinQtKeep keep(mImpl);			// also keeps us, a child
		XWinQtLoop running;
		bool looped = false;
		auto wakes = QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, [&looped] { looped = true; });
		bool result = QDockWidget::event(e);
		QObject::disconnect(wakes);
		if (looped) XQtKeyTracker::Get().Clear();		// a drag. Qt keeps its keys to itself.
		return result;
	}
private:
	XWinQtImpl *	mImpl;
};

XWinQtImpl *	XQt_WindowAround(QWidget * widget)
{
	for (; widget; widget = widget->parentWidget())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(widget)) return im;
	return nullptr;
}

int		XWinQtImpl::BarHeight(int width) const
{
	QMenuBar * bar = qobject_cast<QMenuBar *>(menuWidget());
	if (!bar) return 0;
	bar->ensurePolished();				// else a new one doesn't know its font yet
	return bar->heightForWidth(width);	// 0 on the Mac
}

void	XWinQtImpl::PanelsChanged(void)
{
	XWinQtKeep keep(this);
	for (const Panel& p : panels)
		PlaceButton(p);
	// Else Qt does it later, and for a hidden window only when it is shown
	layout()->invalidate();
	layout()->activate();
	size[0] = content->width();
	size[1] = content->height();
	if (ready) SendSize();
}

void	XWin::AddPanel(const char * id, const char * title, int side, int width, QWidget * widget)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// the windows become active and inactive in here, and the XWin hears that
	QDockWidget * dock = new XWinQtDock(im);
	dock->setObjectName(QString::fromUtf8(id));		// the layout knows it by this
	dock->setWindowTitle(QString::fromUtf8(title));
	dock->setWidget(widget);
	im->panels.push_back({ dock, side == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea, width });
	im->AddPanelButton(im->panels.back());
	im->PlacePanel(im->panels.back());
	im->PanelsChanged();
}

void	XWinQtImpl::PlacePanel(const Panel& p)
{
	p.dock->setFloating(false);
	addDockWidget(p.side, p.dock);		// takes it out of its present place first
	p.dock->show();						// now, as a hidden one gets no room
	resizeDocks({ p.dock }, { p.width }, Qt::Horizontal);
}

void	XWin::ShowAllPanels(void)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (im->panels.empty()) return;
	for (const XWinQtImpl::Panel& p : im->panels)
		im->PlacePanel(p);
	im->PanelsChanged();
}

string	XWin::GetPanelLayout(void) const
{
	return mImpl->saveState(kLayoutVersion).toBase64().toStdString();
}

// Adds the names of the panels in one group of a layout, as QDockAreaLayoutInfo::saveState() writes it. False if it is something else.
static bool	ReadNames(QDataStream& s, QStringList& names)
{
	enum { tabs = 0xFA, panel = 0xFB, group = 0xFC };
	quint8 kind, orientation, flags;
	qint32 count = 0, skip;
	s >> kind;
	if (kind == tabs)		s >> skip;				// the one in front
	else if (kind != group)	return false;
	s >> orientation >> count;
	for (int n = 0; n < count; ++n)
	{
		kind = 0;
		s >> kind;
		if (kind == panel)
		{
			QString name;
			s >> name >> flags;
			names << name;
		}
		else if (kind != group) return false;		// also at the end of the data
		s >> skip >> skip >> skip >> skip;			// place and size
		if (kind == group && !ReadNames(s, names)) return false;
	}
	return s.status() == QDataStream::Ok;
}

// Is this a layout of exactly these panels? QMainWindow::restoreState() doesn't tell: it takes any. It leaves a panel that is missing
// in the layout more or less where it is, and keeps room in mind for those that it doesn't know. No other function of Qt gives
// the names, so read them from the data. A change of Qt's format would show in the tests; WED then only forgets the layout.
bool	XWinQtImpl::LayoutFits(const QByteArray& layout) const
{
	QDataStream s(layout);
	s.setVersion(QDataStream::Qt_5_0);				// as QMainWindow does
	qint32 marker, version = 0, sides = 0, side;
	quint8 part = 0;
	QSize size;
	QStringList names, ours;
	s >> marker >> version >> part >> sides;
	if (version != kLayoutVersion || part != 0xFD) return false;
	for (int n = 0; n < sides; ++n)
	{
		s >> side >> size;
		if (!ReadNames(s, names)) return false;
	}
	for (const Panel& p : panels)
		ours << p.dock->objectName();
	names.sort();
	ours.sort();
	return names == ours;
}

bool	XWin::SetPanelLayout(const string& layout)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	auto bytes = QByteArray::fromBase64Encoding(QByteArray::fromStdString(layout), QByteArray::AbortOnBase64DecodingErrors);
	if (!bytes || !im->LayoutFits(*bytes) || !im->restoreState(*bytes, kLayoutVersion)) return false;
	im->PanelsChanged();
	return true;
}

void	XWin::GetClientSize(int * w, int * h)
{
	int width = mImpl->size[0], height = mImpl->size[1];
	if (!mImpl->panels.empty())
	{
		width = mImpl->width();
		height = mImpl->height() - mImpl->BarHeight(width);
	}
	if (w) *w = width;
	if (h) *h = height;
}
