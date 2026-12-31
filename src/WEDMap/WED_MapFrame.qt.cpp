#include "WED_MapFrame.h"
#include "WED_ToolOption.qt.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_Resources.h"
#include "XWin.qt.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QGridLayout>
#include <QIconEngine>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScrollArea>
#include <QStyle>
#include <QToolBar>
#include <QToolButton>
#include <ctype.h>

// map_tools.png: light gray on dark gray, the first tool at the bottom left. Its right half has the same pictures on blue, for the old tool bar.
#define PICTURE_ROWS	15
#define PICTURE_CELL	39			// with a line at the left and at the top, or at the edge of the picture

// A picture of a tool in the color of the button's text, and of the current one on the color of a selection. It is made each time that Qt draws the button, so it needs no word about a new palette or screen.
class ToolIcon : public QIconEngine {
public:
	ToolIcon(const QWidget * button, const QImage& shape) : mButton(button), mShape(shape) { }

	QIconEngine *	clone(void) const override		{ return new ToolIcon(*this); }
	QPixmap			pixmap(const QSize& size, QIcon::Mode, QIcon::State state) override
	{
		const bool current = state == QIcon::On;
		const QPalette colors = mButton->palette();
		QImage icon(size, QImage::Format_ARGB32_Premultiplied);
		icon.fill(current ? colors.color(QPalette::Active, QPalette::HighlightedText) : colors.color(QPalette::ButtonText));
		icon.setAlphaChannel(mShape.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
		if (!current) return QPixmap::fromImage(icon);
		QPixmap marked(size);
		marked.fill(colors.color(QPalette::Active, QPalette::Highlight));		// the Mac's inactive one can hardly be told from a button
		QPainter(&marked).drawImage(0, 0, icon);
		return marked;
	}
	void			paint(QPainter * painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
	{
		painter->drawPixmap(rect, pixmap(rect.size() * painter->device()->devicePixelRatio(), mode, state));
	}
private:
	const QWidget *	mButton;		// has the icon
	QImage			mShape;			// white where the picture is, else black
};

static QImage	LoadShapes(void)	// of all tools
{
	QImage shapes;
	if (GUI_Resource res = GUI_LoadResource("map_tools.png"))
	{
		shapes = QImage::fromData(QByteArrayView(GUI_GetResourceBegin(res), GUI_GetResourceEnd(res))).convertToFormat(QImage::Format_Grayscale8);
		GUI_UnloadResource(res);
	}
	const int dark = 51, light = 225;
	for (int y = 0; y < shapes.height(); ++y)
	{
		uchar * line = shapes.scanLine(y);
		for (int x = 0; x < shapes.width(); ++x) line[x] = qBound(0, (line[x] - dark) * 255 / (light - dark), 255);
	}
	return shapes;
}

// First in the bar, and as high as the highest option. Else the map would get another size with each tool, as some have only check boxes, or no options.
class Strut : public QWidget {
public:
	Strut(void)									{ setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred); }
	QSize	sizeHint(void) const override
	{
		QToolButton button;
		button.setText("X");
		return QSize(0, max({ QComboBox().sizeHint().height(), QLineEdit().sizeHint().height(), QCheckBox("X").sizeHint().height(), button.sizeHint().height(), QLabel("X").sizeHint().height() }));
	}
};

// Qt closes the row behind ">>" when the mouse has left the bar, at once or after a popup. While the keyboard is in the bar that has to wait, or what is typed on goes to the map.
class OptionsBar : public QToolBar {
public:
	OptionsBar(void)
	{
		// Whatever had the keyboard: while another window is active, the bar can lose it without a word
		connect(qApp, &QApplication::focusChanged, this, [this]
		{
			QMetaObject::invokeMethod(this, [this]		// later, as closing hides widgets
			{
				QEvent leave(QEvent::Leave);
				// Where the mouse is, too: when a list opens under it, Qt on the Mac sometimes misses that it has left the bar
				if (!underMouse() || !rect().contains(mapFromGlobal(QCursor::pos()))) QCoreApplication::sendEvent(this, &leave);
			}, Qt::QueuedConnection);
		});
		// Closes it without the animation: Qt doesn't lay out options that come while the row rolls up, not even at the end, so they would stay hidden.
		// A click on ">>" says this too before Qt closes the row.
		connect(findChild<QToolButton *>("qt_toolbar_ext_button"), &QToolButton::toggled, this, [this](bool open)
		{
			QMainWindow * around = qobject_cast<QMainWindow *>(parentWidget());
			if (open || !around || !around->isAnimated()) return;
			around->setAnimated(false);
			QMetaObject::invokeMethod(this, [this, around]
			{
				around->setAnimated(true);
				layout()->setGeometry(rect());			// else ">>" can stay with nothing behind it
			}, Qt::QueuedConnection);
		});
	}
protected:
	bool	event(QEvent * e) override
	{
		const bool closes = e->type() == QEvent::Leave || e->type() == QEvent::Timer;
		return closes && isAncestorOf(window()->focusWidget()) ? QWidget::event(e) : QToolBar::event(e);
	}
};

// The buttons on the map. What lies between them belongs to the map: Qt gives the mouse to what is below a mask.
class Corner : public QWidget {
protected:
	void	resizeEvent(QResizeEvent *) override		{ setMask(childrenRegion()); }		// the layout has placed them already
};

struct WED_MapFrame::Widgets {
	struct Option {
		int							index;			// of the property
		QPointer<WED_ToolOption>	widget;
		QPointer<QAction>			action;			// its place in the bar. Owns the widget
	};
	void	Remove(const Option& o)
	{
		// First out of the bar. Else, with the mouse on it and the second row of the bar open, Qt closes that row in the middle of the widget's destructor, and crashes.
		if (bar && o.action) bar->removeAction(o.action);
		delete o.action;
	}

	QPointer<QToolBar>				bar;			// it and the buttons are gone after XQt_Shutdown
	QPointer<QButtonGroup>			buttons;
	QPointer<QScrollArea>			grid;			// they are in it
	vector<Option>					options;
	IPropertyObject *				tool = nullptr;	// that they belong to. Not always the current one: new ones are made later
	std::unique_ptr<GUI_QtFocus>	focus;			// goes with us, and with it the connections
	QTimer *						rebuild;
};

WED_MapFrame::WED_MapFrame(XWin * window, GUI_Commander * parent, const vector<Tool>& tools) :
	mWindow(window), mWidgets(new Widgets), mTools(tools), mTool(-1)
{
	QToolBar * bar = mWidgets->bar = new OptionsBar;
	bar->addWidget(new Strut);
	window->AddTopBar("tool_options", bar);
	mWidgets->focus.reset(new GUI_QtFocus(parent, bar));
	QObject * here = mWidgets->focus.get();
	mWidgets->rebuild = new QTimer(here);
	mWidgets->rebuild->setSingleShot(true);
	QObject::connect(mWidgets->rebuild, &QTimer::timeout, here, [this] { Rebuild(); });

	QWidget * box = new QWidget;
	QGridLayout * grid = new QGridLayout(box);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(0);
	QButtonGroup * group = mWidgets->buttons = new QButtonGroup(box);
	const QImage shapes = LoadShapes();
	const int rows = int(tools.size() + 1) / 2;
	for (int n = 0; n < tools.size(); ++n)
	{
		if (tools[n].name.empty()) continue;
		QToolButton * button = new QToolButton;
		const QString name = QString::fromStdString(tools[n].name);
		const int extent = button->style()->pixelMetric(QStyle::PM_ToolBarIconSize, nullptr, button);
		button->setText(name);							// for screen readers
		button->setToolTip(tools[n].key ? name + " [" + QChar(toupper(tools[n].key)) + "]" : name);
		button->setIcon(QIcon(new ToolIcon(button, shapes.copy(n % 2 * PICTURE_CELL + 1, (PICTURE_ROWS - 1 - n / 2) * PICTURE_CELL + 1, PICTURE_CELL - 1, PICTURE_CELL - 1))));
		button->setIconSize(QSize(extent, extent));
		button->setCheckable(true);
		button->setAutoRaise(true);						// this and the next as in a QToolBar
		button->setFocusPolicy(Qt::NoFocus);
		group->addButton(button, n);
		grid->addWidget(button, rows - 1 - n / 2, n % 2);
	}
	QObject::connect(group, &QButtonGroup::idClicked, here, [this](int n)
	{
		XWinQtKeep keep(XQt_WindowAround(mWidgets->bar));
		QPointer<QObject> alive(mWidgets->focus.get());
		const std::function<void(int)> picked = on_tool;
		if (picked) picked(n);
		if (alive) mWindow->FocusContent();
	});
	QScrollArea * area = mWidgets->grid = new QScrollArea;		// so that the window can be lower than all tools. The wheel moves them, as a scroll bar would need room beside them.
	area->setFrameShape(QFrame::NoFrame);
	area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	area->setFocusPolicy(Qt::NoFocus);
	area->setWidget(box);

	QWidget * corner = new Corner;
	QGridLayout * cross = new QGridLayout(corner);
	cross->setSpacing(0);
	const struct { Qt::ArrowType arrow; const char * name; int row, column; float x, y; } tilts[] = {
		{ Qt::UpArrow, "Tilt up", 0, 1, 0, 0.6f }, { Qt::LeftArrow, "Tilt left", 1, 0, -0.6f, 0 }, { Qt::RightArrow, "Tilt right", 1, 2, 0.6f, 0 }, { Qt::DownArrow, "Tilt down", 2, 1, 0, -0.6f } };
	QActionGroup * directions = new QActionGroup(corner);
	directions->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
	for (auto& tilt : tilts)
	{
		QAction * action = directions->addAction(tilt.name);
		action->setCheckable(true);
		QToolButton * button = new QToolButton;
		button->setDefaultAction(action);
		button->setArrowType(tilt.arrow);
		button->setAutoFillBackground(true);			// the Mac's dark buttons are see-through
		button->setFocusPolicy(Qt::NoFocus);
		cross->addWidget(button, tilt.row, tilt.column);
		QObject::connect(action, &QAction::triggered, here, [this, x = tilt.x, y = tilt.y](bool on)
		{
			XWinQtKeep keep(XQt_WindowAround(mWidgets->bar));
			const std::function<void(float, float)> tilted = on_tilt;
			if (tilted) tilted(on ? x : 0, on ? y : 0);
		});
	}
	window->AddContentTools(area, corner);
}

// The options have a pointer to their tool, and the window deletes its widgets later than us
WED_MapFrame::~WED_MapFrame()
{
	EndEdit(false);
	mWidgets->focus.reset();
	for (const Widgets::Option& o : mWidgets->options) mWidgets->Remove(o);
	delete mWidgets;
}

void	WED_MapFrame::ShowTool(int n)
{
	if (!mWidgets->bar) return;
	EndEdit(true);
	mTool = n;
	if (QAbstractButton * button = mWidgets->buttons->button(n))
	{
		button->setChecked(true);
		mWidgets->grid->ensureWidgetVisible(button, 0, 0);		// no margin, so that a double click stays on it
	}
	Sync();
}

void	WED_MapFrame::Sync(void)
{
	if (!mWidgets->bar) return;
	for (const Widgets::Option& o : vector<Widgets::Option>(mWidgets->options)) if (o.widget) o.widget->Sync();
	SyncLater();
}

void	WED_MapFrame::SyncLater(void)
{
	if (mWidgets->bar) mWidgets->rebuild->start(0);
}

void	WED_MapFrame::EndEdit(bool save)
{
	for (const Widgets::Option& o : vector<Widgets::Option>(mWidgets->options)) if (o.widget) o.widget->EndEdit(save);		// a copy, in case a tool runs an event loop when it gets a value, which it may not
}

bool	WED_MapFrame::HasTypedValue(void) const
{
	for (const Widgets::Option& o : mWidgets->options) if (o.widget && o.widget->HasTypedValue()) return true;
	return false;
}

// Those that are still right stay, also with what is typed in them
void	WED_MapFrame::Rebuild(void)
{
	QToolBar * bar = mWidgets->bar;
	if (!bar) return;
	vector<Widgets::Option>& options = mWidgets->options;
	IPropertyObject * tool = mTool >= 0 && mTool < mTools.size() ? mTools[mTool].options : nullptr;
	const auto fits = [&](const Widgets::Option& o) { return o.widget && mWidgets->tool == tool && o.widget->Matches() && WED_ToolOption::IsShown(tool, o.index); };

	QPointer<QObject> alive(mWidgets->focus.get());
	for (const Widgets::Option& o : vector<Widgets::Option>(options))
	{
		if (o.widget && !fits(o)) o.widget->EndEdit(true);
		if (!alive) return;
	}
	const QWidget * focus = bar->window()->focusWidget();
	for (const Widgets::Option& o : options)
		if (o.widget && o.widget->isAncestorOf(focus) && !fits(o)) mWindow->FocusContent();
	for (size_t n = options.size(); n-- > 0; )
		if (!fits(options[n]))
		{
			mWidgets->Remove(options[n]);
			options.erase(options.begin() + n);
		}
	mWidgets->tool = tool;
	const int count = tool ? tool->CountProperties() : 0;
	size_t at = 0;
	for (int n = 0; n < count; ++n)
	{
		if (!WED_ToolOption::IsShown(tool, n)) continue;
		if (at == options.size() || options[at].index != n)
		{
			WED_ToolOption * option = new WED_ToolOption(bar, tool, n);
			option->on_change = [this] { Sync(); };
			option->on_leave = [this] { mWindow->FocusContent(); };
			QAction * action = bar->insertWidget(at < options.size() ? options[at].action.data() : nullptr, option);
			options.insert(options.begin() + at, Widgets::Option{ n, option, action });
		}
		else options[at].widget->Sync();
		++at;
	}
	// Qt has put the new ones last for the Tab key. The control is the last one in an option's layout.
	const auto control = [](const Widgets::Option& o) { return o.widget->layout()->itemAt(o.widget->layout()->count() - 1)->widget(); };
	for (size_t n = 1; n < options.size(); ++n) QWidget::setTabOrder(control(options[n - 1]), control(options[n]));
}
