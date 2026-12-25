#ifndef XWINQTCANVAS_QT_H
#define XWINQTCANVAS_QT_H

// A widget that is drawn with OpenGL, with what each of them needs next to WED's other windows. The code is in XWinGL.qt.cpp.

#include <QOpenGLWidget>

// Draw may call WED. If that can delete the window, the rules above XWinQtImpl hold: put an XWinQtKeep round it.
// Qt also calls it inside resizeEvent, in the middle of its layout code, so it must not start an event loop or change the layout,
// for example by setting the text of a label.
class XWinQtCanvas : public QOpenGLWidget {
public:
					XWinQtCanvas(void);
protected:
	virtual void	Draw(void) = 0;				// its context and framebuffer are current
	void			DrawNothing(void);			// for Draw: only the background of a window
	void			paintGL(void) final;
	bool			event(QEvent * e) override;
private:
	int				mRedraw = 0;				// frames to draw after the next one
};

#endif
