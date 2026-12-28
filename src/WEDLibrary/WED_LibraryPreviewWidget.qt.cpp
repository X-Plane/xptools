#include "WED_LibraryPreviewWidget.qt.h"
#include "WED_LibraryPreview.h"
#include "XWin.qt.h"
#include "XWinQtCanvas.qt.h"

#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>

// The picture. Never hidden, as Qt can make a floating panel's window anew when its first OpenGL widget appears. A label covers it instead.
class WED_LibraryPreviewWidget::Canvas : public XWinQtCanvas {
public:
	Canvas(WED_LibraryPreviewWidget * panel) : mPanel(panel)
	{
		QSurfaceFormat smooth = format();
		smooth.setSamples(4);
		setFormat(smooth);
		setFocusPolicy(Qt::ClickFocus);
	}

protected:

	void	Draw(void) override
	{
		if (mPanel->mPreview)	mPanel->mPreview->Draw(width(), height(), devicePixelRatioF());
		else					DrawNothing();
	}

	void	mousePressEvent(QMouseEvent * e) override
	{
		if (!mPanel->mPreview) return;
		mPressed = e->position().toPoint();
		mPanel->mPreview->Press(mPressed.x(), height() - 1 - mPressed.y(), width(), height());
		update();
	}

	void	mouseMoveEvent(QMouseEvent * e) override
	{
		if (!mPanel->mPreview) return;
		const QPoint by = e->position().toPoint() - mPressed;		// with y down, as the text can grow and move our lower edge
		mPanel->mPreview->Drag(by.x(), -by.y(), e->buttons() & Qt::RightButton);
		mPanel->Changed();
	}

	void	mouseReleaseEvent(QMouseEvent * e) override
	{
		const QPoint at = e->position().toPoint();
		if (!mPanel->mPreview || e->button() != Qt::LeftButton || (at - mPressed).manhattanLength() >= QApplication::startDragDistance()) return;
		const string item = mPanel->mPreview->GetItemAt(at.x(), height() - 1 - at.y(), width(), height());
		const auto pick = mPanel->on_pick;							// Detach can clear the other one while it runs
		if (!item.empty() && pick) pick(item);
	}

	void	wheelEvent(QWheelEvent * e) override
	{
		if (!mPanel->mPreview) return;
		mPanel->mPreview->Zoom(XQt_WheelDelta(e).y() / (double) QWheelEvent::DefaultDeltasPerStep);
		update();
	}

private:

	WED_LibraryPreviewWidget *	mPanel;
	QPoint						mPressed;
};

WED_LibraryPreviewWidget::WED_LibraryPreviewWidget(WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr) :
	mPreview(new WED_LibraryPreview(res_mgr, tex_mgr)), mCanvas(new Canvas(this)), mVariant(new QPushButton), mHint(new QLabel), mInfo(new QLabel)
{
	mCanvas->setMinimumHeight(50);					// at most half of the least height below, or the text can lie on the picture
	mVariant->setToolTip("Show the next variant");
	mHint->setObjectName("hint");
	mHint->setText("Select an item in the library");
	mHint->setAlignment(Qt::AlignCenter);
	mHint->setWordWrap(true);
	mHint->setAutoFillBackground(true);
	mHint->setAttribute(Qt::WA_TransparentForMouseEvents);
	for (QWidget * w : { (QWidget *) mHint, (QWidget *) mVariant })
		w->setAttribute(Qt::WA_LayoutUsesWidgetRect);	// else the Mac's style keeps room at the edges, even for the hidden button, and the picture shows there
	QGridLayout * over = new QGridLayout(mCanvas);
	over->setContentsMargins(0, 0, 0, 0);
	over->addWidget(mHint, 0, 0);
	over->addWidget(mVariant, 0, 0, Qt::AlignTop | Qt::AlignRight);

	mInfo->setObjectName("info");
	mInfo->setTextFormat(Qt::PlainText);			// descriptions come from files
	mInfo->setWordWrap(true);
	mInfo->setAlignment(Qt::AlignLeft | Qt::AlignTop);		// if it is cut off, then at the end
	mInfo->setMargin(4);
	QVBoxLayout * column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(0);
	column->setSizeConstraint(QLayout::SetNoConstraint);		// else each new text changes the least size of the panel
	column->addWidget(mCanvas, 1);
	column->addWidget(mInfo);
	setMinimumSize(100, 100);
	setFocusProxy(mCanvas);

	connect(mVariant, &QPushButton::clicked, this, [this]
	{
		if (!mPreview) return;
		mPreview->NextVariant();
		Changed();
	});
	Changed();
}

WED_LibraryPreviewWidget::~WED_LibraryPreviewWidget()
{
}

void	WED_LibraryPreviewWidget::SetResource(const string& path, int res_type, int variants)
{
	if (mPreview) mPreview->SetResource(path, res_type, variants);
	if (mPreview) Changed();
}

const string&	WED_LibraryPreviewWidget::GetResource(void) const
{
	static const string none;
	return mPreview ? mPreview->GetResource() : none;
}

void	WED_LibraryPreviewWidget::Detach(void)
{
	mPreview.reset();
	on_pick = nullptr;
}

// Showing a widget can run other code, and the document can close in it. So first everything that needs mPreview.
void	WED_LibraryPreviewWidget::Changed(void)
{
	const bool empty = mPreview->GetResource().empty();
	const QString info = QString::fromStdString(mPreview->GetInfo()), variant = QString::fromStdString(mPreview->GetVariant());
	mHint->setVisible(empty);
	mVariant->setText(variant);
	mVariant->setVisible(!variant.isEmpty());
	mInfo->setText(info);
	mInfo->setVisible(!info.isEmpty());
	mCanvas->update();
}
