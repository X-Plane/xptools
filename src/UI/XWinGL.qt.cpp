#include "XWin.qt.h"
#include "XQtApp.qt.h"

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QOpenGLWidget>
#include "XWinGL.h"			// after Qt's OpenGL header

// The content of an XWinGL. Qt draws it into a framebuffer object of its own and puts that on the screen, so while drawing,
// framebuffer 0 is not ours. The id changes when the size does.
class XWinQtGL : public QOpenGLWidget {
public:
	XWinQtGL(void)
	{
		// Qt has another context current now
		connect(this, &QOpenGLWidget::frameSwapped, this, [this]
		{
			if (redraw) { redraw = false; update(); }
			XQt_MakeSharedCurrent();
		});
	}

	float	test_scale = 0;				// 0: the real one

protected:

	void	initializeGL(void) override
	{
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
	}

	void	paintGL(void) override
	{
		XWinQtImpl * im = static_cast<XWinQtImpl *>(window());
		XWinQtKeep keep(im);
		if (im->owner && im->ready && !in_resize)
		{
			struct StDrawing {						// GLDraw may throw
				QOpenGLWidget *	outer = XWinQtBusy::drawing;		// if this is in a nested loop in its GLDraw
				StDrawing(QOpenGLWidget * w)	{ XWinQtBusy::drawing = w; }
				~StDrawing()					{ XWinQtBusy::drawing = outer; }
			} drawing(this);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);	// Qt may change these between frames
			glPixelStorei(GL_PACK_ALIGNMENT, 1);
			static_cast<XWinGL *>(im->owner)->GLDraw();

			// Clearing and blending can lower alpha, and Wayland compositors may then show what is behind the window.
			makeCurrent();							// GLDraw may have left another context or framebuffer
			glPushAttrib(GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT);
			glDisable(GL_SCISSOR_TEST);
			glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
			glClearColor(0, 0, 0, 1);
			glClear(GL_COLOR_BUFFER_BIT);
			glPopAttrib();
			return;
		}
		QColor c = palette().color(QPalette::Window);
		glClearColor(c.redF(), c.greenF(), c.blueF(), 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	// Qt draws at once in here, inside its layout code and before the XWin knows its new size. Wait for the next real frame.
	void	resizeEvent(QResizeEvent * e) override
	{
		in_resize = true;
		QOpenGLWidget::resizeEvent(e);
		in_resize = false;
		update();
	}

	bool	event(QEvent * e) override
	{
		bool result = QOpenGLWidget::event(e);
		if (e->type() == QEvent::DevicePixelRatioChange) update();		// the framebuffer is a new, empty one
#if LIN
		// On Wayland, Qt changes the size of the EGL surface only after Mesa has taken the buffer for the frame. So where Qt draws the
		// title bar, the first frame has no room for it, and a window that never draws again would stay like that.
		if (e->type() == QEvent::Show) redraw = QGuiApplication::platformName().startsWith("wayland");
#endif
		return result;
	}

	int		metric(PaintDeviceMetric m) const override
	{
		if (test_scale)
			switch(m) {
			case PdmDevicePixelRatio:			return test_scale;
			case PdmDevicePixelRatioScaled:		return test_scale * devicePixelRatioFScale();
			case PdmDevicePixelRatioF_EncodedA:
			case PdmDevicePixelRatioF_EncodedB:	return encodeMetricF(m, test_scale);
			default:							break;
			}
		return QOpenGLWidget::metric(m);
	}

private:

	bool	in_resize = false;
	bool	redraw = false;				// draw once more after the next frame
};

static XWinQtGL *	Content(XWinQtImpl * im) { return static_cast<XWinQtGL *>(im->content); }

XWinGL::XWinGL(int default_dnd, XWinGL * inShare) :
	XWinGL(default_dnd, "", xwin_style_resizable | xwin_style_visible | xwin_style_fullscreen, 0, 0, 512, 384, inShare)
{
}

// All windows share their textures and buffers, with or without inShare.
XWinGL::XWinGL(int default_dnd, const char * inTitle, int inAttributes, int inX, int inY, int inWidth, int inHeight, XWinGL *) :
	XWin(default_dnd, inTitle, inAttributes & ~xwin_style_visible, inX, inY, inWidth, inHeight)
{
	mImpl->SetContent(new XWinQtGL);
	if (inAttributes & xwin_style_visible)
		mImpl->ShowWindow();
}

XWinGL::~XWinGL()
{
}

// The window has its own context only once it has been shown.
void	XWinGL::SetGLContext(void)
{
	if (mImpl && Content(mImpl)->isValid())		// null after XQt_Shutdown
		Content(mImpl)->makeCurrent();
	else
		XQt_MakeSharedCurrent();
}

void	XWinGL::SwapBuffer(void)
{
}

float	XWinGL::GetPixelScale(void) const
{
	return Content(mImpl)->devicePixelRatioF();
}

void	XWinGL::SetPixelScaleForTest(float s)
{
	Content(mImpl)->test_scale = s;
	QEvent e(QEvent::DevicePixelRatioChange);
	QCoreApplication::sendEvent(Content(mImpl), &e);
}

void	XWinGL::Resized(int inWidth, int inHeight)
{
	SetGLContext();
	GLReshaped(inWidth, inHeight);
}

void	XWinGL::Update(XContext)
{
	ForceRefresh();
}
