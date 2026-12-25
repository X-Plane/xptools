#ifndef XWINQTCANVAS_QT_H
#define XWINQTCANVAS_QT_H

// A widget that is drawn with OpenGL, with what each of them needs next to WED's other windows. The code is in XWinGL.qt.cpp.

#include <QOpenGLWidget>

// Draw may call WED. If that can delete the window, the rules above XWinQtImpl hold: put an XWinQtKeep round it.
class XWinQtCanvas : public QOpenGLWidget {
public:
					XWinQtCanvas(void);
protected:
	virtual void	Draw(void) = 0;				// its context and framebuffer are current
	void			paintGL(void) final;
	bool			event(QEvent * e) override;
private:
	bool			mRedraw = false;			// once more after the next frame
};

#endif
