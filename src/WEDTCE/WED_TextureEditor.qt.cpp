#include "WED_TextureEditor.qt.h"
#include "GUI_DrawUtils.h"
#include "GUI_GraphState.h"
#include "IPropertyObject.h"
#include "WED_Archive.h"
#include "WED_TCE.h"
#include "WED_TCEDebugLayer.h"
#include "WED_TCEMarqueeTool.h"
#include "WED_TCEToolAdapter.h"
#include "WED_TCEVertexTool.h"
#include "XWin.qt.h"
#include "XWinQtCanvas.qt.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>
#include <utility>

#if APL
	#include <OpenGL/gl.h>
#else
	#include <GL/gl.h>
#endif

// The old pane without a window round it
class WED_TextureEditor::Editor : public WED_TCE {
public:
	Editor(IResolver * resolver, QWidget * canvas) : WED_TCE(resolver), mCanvas(canvas) { }

	void	Refresh(void) override							{ mCanvas->update(); }
	void	GetMouseLocNow(int * out_x, int * out_y) override	{ *out_x = mAt.x(); *out_y = mAt.y(); }

	QPoint		mAt;										// the last place of the mouse, with y up

private:
	QWidget *	mCanvas;
};

// The picture. A mouse button that is pressed on it holds a gesture. The invariant: a tool's operation is open only while the left one does.
// Anything that can keep the release from us ends the gesture, and then the rest of it, its moves and a late release, does nothing.
class WED_TextureEditor::Canvas : public XWinQtCanvas {
public:
	Canvas(WED_TextureEditor * panel) : mPanel(panel)
	{
		QSurfaceFormat smooth = format();
		smooth.setSamples(4);
		setFormat(smooth);
		setFocusPolicy(Qt::ClickFocus);
		setMouseTracking(true);								// a move without the button tells that its release got lost
		qApp->installEventFilter(this);						// for the modifiers: we needn't have the focus
	}

	void	EndGesture(void)								// what was dragged so far stays, as one step
	{
		if (mHeld == Qt::NoButton) return;
		mHeld = Qt::NoButton;								// first: the commit tells everybody, and we can get hidden in that
		const InUse use(mPanel);
		if (mButton == 0) use.tool->KillOperation(true);
		use.tce->MouseUp(use.tce->mAt.x(), use.tce->mAt.y(), mButton);		// so that it counts its buttons right. The tool has no drag any more
	}

protected:

	void	Draw(void) override
	{
		if (!mPanel->mTCE) return DrawNothing();
		GUI_GraphState g;
		g.BeginFrame(width(), height(), devicePixelRatioF());
		int all[4] = { 0, 0, width(), height() }, whole[4] = { 0, 0, 1, 1 };
		glColor4f(1, 1, 1, 1);								// the last frame can have left the colour of a line
		GUI_DrawStretched(&g, "gradient.png", all, whole);	// the grey of WED's panes, also in a light theme: handles, lines and texts are made for a dark ground
		mPanel->mTCE->Draw(&g);

		QString hint;
		if (!mPanel->mTCE->HasTexture())
		{
			DrawNothing();
			const string& missing = mPanel->mTCE->GetMissing();
			hint = missing.empty() ? QString("Select a draped orthophoto") : QString("Can't load the texture of %1").arg(QString::fromStdString(missing));
		}
		if (hint == mHint) return;
		mHint = hint;
		QMetaObject::invokeMethod(this, [this]				// not now: we can be in the middle of a layout
		{
			mPanel->mHint->setText(mHint);
			mPanel->mHint->setVisible(!mHint.isEmpty());
		}, Qt::QueuedConnection);
	}

	void	resizeEvent(QResizeEvent * e) override
	{
		if (mPanel->mTCE) mPanel->mTCE->SetBounds(0, 0, width(), height());
		XWinQtCanvas::resizeEvent(e);						// draws
	}

	void	mousePressEvent(QMouseEvent * e) override
	{
		if (!mPanel->mTCE) return;
		// A second button ends the gesture and does nothing else. But if the first one isn't down any more, its release got lost and this is a new press.
		const bool second = mHeld != Qt::NoButton && mHeld != e->button() && (e->buttons() & mHeld);
		EndGesture();
		if (!mPanel->mTCE || second || XQt_IsReleaseLost(this, e)) return;
		switch(e->button()) {
		case Qt::LeftButton:	mButton = 0; if (APL && (e->modifiers() & Qt::MetaModifier)) mButton = 1; break;		// Qt's name for the Mac's Control key
		case Qt::RightButton:	mButton = 1; break;
		case Qt::MiddleButton:	mButton = 2; break;
		default:				return;
		}
		mHeld = e->button();
		Follow(e);
		mPanel->mTCE->MouseDown(mPanel->mTCE->mAt.x(), mPanel->mTCE->mAt.y(), mButton);
	}

	void	mouseDoubleClickEvent(QMouseEvent * e) override	{ mousePressEvent(e); }

	void	mouseMoveEvent(QMouseEvent * e) override
	{
		if (!mPanel->mTCE) return;
		if (mHeld != Qt::NoButton && !(e->buttons() & mHeld)) EndGesture();
		if (!mPanel->mTCE) return;
		Follow(e);
		if (mHeld != Qt::NoButton) mPanel->mTCE->MouseDrag(mPanel->mTCE->mAt.x(), mPanel->mTCE->mAt.y(), mButton);		// else no frame: nothing in it depends on the mouse
	}

	void	mouseReleaseEvent(QMouseEvent * e) override
	{
		if (mHeld == Qt::NoButton || e->button() != mHeld) return;
		mHeld = Qt::NoButton;
		Follow(e);
		const InUse use(mPanel);
		use.tce->MouseUp(use.tce->mAt.x(), use.tce->mAt.y(), mButton);
		if (mButton == 0) use.tool->KillOperation(true);		// nothing left to do, unless the texture got lost in the drag: then MouseUp doesn't tell the tool
	}

	void	wheelEvent(QWheelEvent * e) override
	{
		if (!mPanel->mTCE) return;
		const int by = XQt_WheelDelta(e).y();
		if (e->phase() == Qt::ScrollBegin || mWheel * by < 0) mWheel = 0;
		mWheel += by;
		const int notches = mWheel / QWheelEvent::DefaultDeltasPerStep;
		mWheel -= notches * QWheelEvent::DefaultDeltasPerStep;
		const QPoint at = InGUI(e->position());
		if (notches) mPanel->mTCE->ScrollWheel(at.x(), at.y(), notches, 0);
	}

	bool	event(QEvent * e) override
	{
		switch(e->type()) {
		case QEvent::FocusOut:						// also when a popup opens. It gets the release then
		case QEvent::Hide:
		case QEvent::WindowBlocked:					// by a dialog
		case QEvent::WindowDeactivate:
			EndGesture();
			break;
		default:
			break;
		}
		return XWinQtCanvas::event(e);
	}

	bool	eventFilter(QObject *, QEvent * e) override
	{
		if ((e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease) && mPanel->mTCE && mPanel->mTCE->HasTexture())
			switch(static_cast<QKeyEvent *>(e)->key()) {
			case Qt::Key_Shift:
			case Qt::Key_Control:
			case Qt::Key_Meta:
			case Qt::Key_Alt:
				update();
			}
		return false;
	}

private:

	// What a call into WED_TCE works with. It can commit, and who hears of that may call Detach, but the call isn't over yet.
	struct InUse {
		InUse(WED_TextureEditor * p) : tools(p->mTools), tce(p->mTCE), tool(p->mTool) { }
		std::vector<std::shared_ptr<WED_TCEToolNew> >	tools;
		std::shared_ptr<Editor>							tce;		// goes first, as in Detach
		WED_TCEToolNew *								tool;
	};

	QPoint	InGUI(const QPointF& p) const			{ return QPoint(int(floor(p.x() + 0.01)), height() - 1 - int(floor(p.y() + 0.01))); }
	void	Follow(const QMouseEvent * e)			{ mPanel->mTCE->mAt = InGUI(e->position()); }

	WED_TextureEditor *	mPanel;
	Qt::MouseButton		mHeld = Qt::NoButton;		// that began the gesture
	int					mButton = 0;				// what it is for WED_TCE
	int					mWheel = 0;					// less than a notch, not used yet
	QString				mHint;
};

WED_TextureEditor::WED_TextureEditor(WED_Archive * archive, IResolver * resolver) :
	mTool(nullptr), mCanvas(new Canvas(this)), mHint(new QLabel), mBar(new QBoxLayout(QBoxLayout::LeftToRight)), mButtons(new QButtonGroup(this))
{
	mTCE.reset(new Editor(resolver, mCanvas));
	WED_TCE * tce = mTCE.get();
	mLayers.emplace_back(new WED_TCEDebugLayer(tce, tce, resolver));
	mTools.emplace_back(new WED_TCEToolAdapter("Vertex Tool", tce, tce, resolver, new WED_TCEVertexTool("Vertex Tool", tce, tce, resolver)));
	mTools.emplace_back(new WED_TCEToolAdapter("Marquee Tool", tce, tce, resolver, new WED_TCEMarqueeTool("Marquee Tool", tce, tce, resolver)));
	tce->SetBounds(0, 0, 10, 10);
	tce->SetMapLogicalBounds(0, 0, 1, 1);
	tce->ZoomShowAll();
	for (auto& l : mLayers) tce->AddLayer(l.get());
	for (auto& t : mTools) tce->AddLayer(t.get());

	QHBoxLayout * tools = new QHBoxLayout;
	mBar->setContentsMargins(4, 4, 4, 4);
	mBar->setSpacing(fontMetrics().averageCharWidth());
	mBar->addLayout(tools);
	for (size_t n = 0; n < mTools.size(); ++n)
	{
		QToolButton * b = new QToolButton;
		b->setText(mTools[n]->GetToolName());
		b->setCheckable(true);
		b->setAutoRaise(true);								// then only the active one has a frame. In dark mode its colour alone hardly shows
		mButtons->addButton(b, int(n));
		tools->addWidget(b);
		mOptions.push_back(MakeOption(mTools[n].get()));
		mBar->addWidget(mOptions.back(), 1);
	}
	tools->addStretch(1);

	mHint->setObjectName("hint");
	mHint->setTextFormat(Qt::PlainText);					// names come from files
	mHint->setAlignment(Qt::AlignCenter);
	mHint->setWordWrap(true);
	mHint->setMargin(4);
	// Without a background: Qt may leave out the paintEvent of a canvas that is covered, and Draw is what finds that there is a texture again
	mHint->setAttribute(Qt::WA_TransparentForMouseEvents);
	mHint->setAttribute(Qt::WA_LayoutUsesWidgetRect);
	mHint->hide();
	QGridLayout * over = new QGridLayout(mCanvas);
	over->setContentsMargins(0, 0, 0, 0);
	over->setSizeConstraint(QLayout::SetNoConstraint);		// a long name must not make us larger
	over->addWidget(mHint, 0, 0);

	QVBoxLayout * column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(0);
	column->setSizeConstraint(QLayout::SetNoConstraint);
	column->addLayout(mBar);
	column->addWidget(mCanvas, 1);
	setFocusProxy(mCanvas);

	connect(mButtons, &QButtonGroup::idToggled, this, [this](int n, bool on) { if (on) SetTool(n); });
	mButtons->button(1)->setChecked(true);
	archive->AddListener(tce);
}

WED_TextureEditor::~WED_TextureEditor()
{
	Detach();
}

void	WED_TextureEditor::EndDrag(void)
{
	mCanvas->EndGesture();
}

void	WED_TextureEditor::Detach(void)
{
	EndDrag();
	mTCE.reset();											// it is the listener
	mTool = nullptr;
	mTools.clear();
	mLayers.clear();
	mCanvas->update();
}

void	WED_TextureEditor::SetTool(int n)
{
	EndDrag();
	if (!mTCE) return;
	mTool = mTools[n].get();
	mTCE->SetTool(mTool);
	for (size_t o = 0; o < mOptions.size(); ++o) mOptions[o]->setVisible(int(o) == n);
	ArrangeBar();
	mCanvas->update();
}

// A tool has one property. Its value lives in the tool.
QWidget *	WED_TextureEditor::MakeOption(WED_TCEToolNew * tool)
{
	const int prop = 0;
	PropertyInfo_t info;
	PropertyVal_t val;
	tool->GetNthPropertyInfo(prop, info);
	tool->GetNthProperty(prop, val);
	const QString name = QString::fromStdString(info.prop_name);
	auto set = [this, tool](PropertyVal_t v, int to)
	{
		EndDrag();
		if (!mTCE) return;
		v.int_val = to;
		tool->SetNthProperty(prop, v);
		mCanvas->update();
	};
	if (info.prop_kind == prop_Bool)
	{
		QCheckBox * box = new QCheckBox(name);
		box->setChecked(val.int_val);
		box->setAttribute(Qt::WA_LayoutUsesWidgetRect);		// else the Mac's style lets it stick out of the bar, and the layout takes that room from the tools
		connect(box, &QCheckBox::toggled, this, [set, val](bool on) { set(val, on); });
		return box;
	}

	DebugAssert(info.prop_kind == prop_Enum);
	QWidget * both = new QWidget;
	QHBoxLayout * row = new QHBoxLayout(both);
	QComboBox * box = new QComboBox;
	QLabel * label = new QLabel(name);
	label->setBuddy(box);
	row->setContentsMargins(0, 0, 0, 0);
	row->addWidget(label);
	row->addWidget(box);
	row->addStretch(1);
	PropertyDict_t dict;
	tool->GetNthPropertyDict(prop, dict);
	for (auto& choice : dict) box->addItem(QString::fromStdString(choice.second.first), choice.first);
	box->setCurrentIndex(box->findData(val.int_val));
	connect(box, &QComboBox::currentIndexChanged, this, [set, val, box](int n) { set(val, box->itemData(n).toInt()); });
	return both;
}

void	WED_TextureEditor::ArrangeBar(void)					// the option goes below the tools if there is no room beside them
{
	int needed = 0;
	const QMargins m = mBar->contentsMargins();
	for (int n = 0; n < mBar->count(); ++n)
		if (!mBar->itemAt(n)->isEmpty()) needed += mBar->itemAt(n)->sizeHint().width() + (needed ? mBar->spacing() : 0);
	mBar->setDirection(needed + m.left() + m.right() <= width() ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

QSize	WED_TextureEditor::minimumSizeHint(void) const		// else a narrow panel cuts off the texts of the tools and their options
{
	int width = mBar->itemAt(0)->sizeHint().width();
	for (const QWidget * option : mOptions) width = max(width, option->sizeHint().width());
	return QSize(width + mBar->contentsMargins().left() + mBar->contentsMargins().right(), 100);
}

void	WED_TextureEditor::resizeEvent(QResizeEvent * e)
{
	ArrangeBar();
	QWidget::resizeEvent(e);
}
