#ifndef XWINQTCANVAS_QT_H
#define XWINQTCANVAS_QT_H

// A widget that is drawn with OpenGL, with what each of them needs next to WED's other windows. The code is in XWinGL.qt.cpp.

#include <QOpenGLWidget>

// Draw may call WED. If that can delete the window, the rules above XWinQtImpl hold: put an XWinQtKeep round it.
// It is never called inside resizeEvent, in the middle of Qt's layout code, though Qt draws there. The frame after that calls it.
// It still runs while Qt paints, so it must not change the layout, for example by setting the text of a label.
class XWinQtCanvas : public QOpenGLWidget {
public:
	explicit		XWinQtCanvas(int redraws = 2);		// frames to draw after the first one of each show. 2 if it can get another system window, as in a panel
protected:
	virtual void	Draw(void) = 0;				// its context and framebuffer are current
	void			DrawNothing(void);			// for Draw: only the background of a window
	void			paintGL(void) final;
	void			resizeEvent(QResizeEvent * e) override;
	bool			event(QEvent * e) override;
private:
	const int		mRedraws;
	int				mRedraw = 0;				// frames to draw after the next one
	bool			mInResize = false;
};

#endif
