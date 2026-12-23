// Logical to device pixels (src/GUI/GUI_PixelScale.cpp)

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include "GUI_PixelScale.h"
#include <QtTest>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

static int GetInt(GLenum what)
{
	GLint v = -1;
	glGetIntegerv(what, &v);
	return v;
}

static float GetFloat(GLenum what)
{
	GLfloat v = -1;
	glGetFloatv(what, &v);
	return v;
}

static vector<int> GetBox(GLenum what)
{
	GLint v[4] = { 0 };
	glGetIntegerv(what, v);
	return vector<int>(v, v + 4);
}

static vector<double> GetLogicalViewport(void)
{
	double v[4] = { 0.0 };
	GUI_GetViewport(v);
	return vector<double>(v, v + 4);
}

// Draws panes that are one pixel wide, so that every edge is tried, as GUI_Window::GLDraw does, and looks for places where
// the background shows.
static QString FindGaps(float scale, int w, int h)
{
	GUI_SetPixelScale(scale);
	const int dw = GUI_ToDevice(w);
	const int dh = GUI_ToDevice(h);
	QOpenGLFramebufferObject fbo(dw, dh);
	if (!fbo.bind())
		return "no framebuffer";

	QString gaps;
	for (bool columns : { true, false })
	{
		glPushAttrib(GL_ALL_ATTRIB_BITS);
		GUI_Viewport(0, 0, w, h);
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		GUI_Ortho(w, h, -1.0, 1.0);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();
		glDisable(GL_SCISSOR_TEST);
		glClearColor(1, 1, 1, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glEnable(GL_SCISSOR_TEST);
		for (int i = 0; i < (columns ? w : h); ++i)
		{
			const int l = columns ? i : 0, r = columns ? i + 1 : w;
			const int b = columns ? 0 : i, t = columns ? h : i + 1;
			GUI_Scissor(l, b, r, t);
			glColor3f(i % 2, 0, 0);
			glBegin(GL_QUADS);
			glVertex2i(l, b); glVertex2i(r, b); glVertex2i(r, t); glVertex2i(l, t);
			glEnd();
		}
		glPopMatrix();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopAttrib();

		vector<unsigned char> rgba((size_t) dw * dh * 4);
		glReadPixels(0, 0, dw, dh, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		int lines = 0, first = -1;
		for (int i = 0; i < (columns ? dw : dh); ++i)
		{
			bool gap = false;
			for (int j = 0; j < (columns ? dh : dw) && !gap; ++j)
				gap = rgba[((columns ? (size_t) j * dw + i : (size_t) i * dw + j)) * 4 + 1] != 0;
			if (gap && lines++ == 0)
				first = i;
		}
		if (lines)
			gaps += QString("%1 of %2 device %3 show the background, first %4. ").arg(lines).arg(columns ? dw : dh)
					.arg(columns ? "columns" : "rows").arg(first);
	}
	return gaps;
}

class PixelScaleTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void init()
	{
		XQt_MakeSharedCurrent();
		QVERIFY(QOpenGLContext::currentContext() != nullptr);
		glPushAttrib(GL_VIEWPORT_BIT | GL_SCISSOR_BIT | GL_LINE_BIT | GL_POINT_BIT);
	}

	void cleanup()
	{
		GUI_SetPixelScale(1.0f);
		glPopAttrib();
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	}

	void adjacentEdgesMeet_data()
	{
		QTest::addColumn<float>("scale");
		for (float s : { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f })
			QTest::addRow("%g", s) << s;
	}

	void adjacentEdgesMeet()
	{
		QFETCH(float, scale);
		GUI_SetPixelScale(scale);
		for (int e = 1; e < 500; ++e)
		{
			GUI_Scissor(e - 1, e - 1, e, e);
			vector<int> a = GetBox(GL_SCISSOR_BOX);
			GUI_Scissor(e, e, e + 1, e + 1);
			vector<int> b = GetBox(GL_SCISSOR_BOX);
			QCOMPARE(a[0] + a[2], b[0]);
			QCOMPARE(a[1] + a[3], b[1]);

			GUI_Viewport(e - 1, e - 1, e, e);
			a = GetBox(GL_VIEWPORT);
			GUI_Viewport(e, e, e + 1, e + 1);
			b = GetBox(GL_VIEWPORT);
			QCOMPARE(a[0] + a[2], b[0]);
			QCOMPARE(a[1] + a[3], b[1]);
			QVERIFY(a[2] > 0 && b[2] > 0);
		}
	}

	void adjacentPanesLeaveNoGap_data()
	{
		QTest::addColumn<float>("scale");
		QTest::addColumn<int>("w");
		QTest::addColumn<int>("h");
		for (float s : { 1.0f, 1.2f, 1.25f, 1.3f, 1.5f, 1.75f, 2.0f })
			for (QSize size : { QSize(401, 299), QSize(1003, 701) })
				QTest::addRow("%g, %dx%d", s, size.width(), size.height()) << s << size.width() << size.height();
	}

	void adjacentPanesLeaveNoGap()
	{
		QFETCH(float, scale);
		QFETCH(int, w);
		QFETCH(int, h);
		QString gaps = FindGaps(scale, w, h);
		QVERIFY2(gaps.isEmpty(), qPrintable(gaps));
	}

	void adjacentPanesLeaveNoGapAtAnyPercentage()
	{
		QStringList bad;
		for (int percent = 100; percent <= 300; ++percent)
			if (!FindGaps(percent / 100.0f, 401, 299).isEmpty())
				bad += QString::number(percent);
		QVERIFY2(bad.isEmpty(), qPrintable(bad.join(' ')));
	}

	void projectionOfWholeScalesIsExact()
	{
		for (float s : { 1.0f, 2.0f, 3.0f })
		{
			GUI_SetPixelScale(s);
			double want[16] = { 0.0 }, got[16] = { 0.0 };
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadIdentity();
			glOrtho(0, 1003, 0, 701, -1000.0, 0.01);
			glGetDoublev(GL_PROJECTION_MATRIX, want);
			glLoadIdentity();
			GUI_Ortho(1003, 701, -1000.0, 0.01);
			glGetDoublev(GL_PROJECTION_MATRIX, got);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
			QCOMPARE(vector<double>(got, got + 16), vector<double>(want, want + 16));
		}
	}

	void scaleOneIsIdentity()
	{
		GUI_SetPixelScale(1.0f);
		for (int i : { -16777217, -3, 0, 1, 7, 1023, 16777217, 2147483647 })
			QCOMPARE(GUI_ToDevice(i), i);

		GUI_Scissor(3, 4, 103, 54);
		QCOMPARE(GetBox(GL_SCISSOR_BOX), (vector<int>{ 3, 4, 100, 50 }));
		GUI_Viewport(-5, 6, 95, 56);
		QCOMPARE(GetBox(GL_VIEWPORT), (vector<int>{ -5, 6, 100, 50 }));
		QCOMPARE(GetLogicalViewport(), (vector<double>{ -5, 6, 100, 50 }));

		for (float w : { 1.0f, 1.6f, 3.3f, 9.0f })
		{
			GUI_LineWidth(w);
			QCOMPARE(GetFloat(GL_LINE_WIDTH), w);
			GUI_PointSize(w);
			QCOMPARE(GetFloat(GL_POINT_SIZE), w);
		}
		for (int f : { 1, 2, 3 })
		{
			GUI_LineStipple(f, 0x24FF);
			QCOMPARE(GetInt(GL_LINE_STIPPLE_REPEAT), f);
			QCOMPARE(GetInt(GL_LINE_STIPPLE_PATTERN), 0x24FF);
		}

		vector<unsigned char> device(4 * 3 * 2), logical;
		for (size_t i = 0; i < device.size(); ++i)
			device[i] = (unsigned char) (i * 10);
		GUI_AverageToLogical(device, 3, 2, logical);
		QCOMPARE(logical, device);
	}

	void sizesGrowWithTheScale()
	{
		GUI_SetPixelScale(1.5f);
		GUI_LineWidth(2);
		QCOMPARE(GetFloat(GL_LINE_WIDTH), 3.0f);
		GUI_PointSize(4);
		QCOMPARE(GetFloat(GL_POINT_SIZE), 6.0f);
		GUI_LineStipple(2, 0xF0F0);
		QCOMPARE(GetInt(GL_LINE_STIPPLE_REPEAT), 3);
		GUI_Viewport(10, 20, 110, 220);
		QCOMPARE(GetBox(GL_VIEWPORT), (vector<int>{ 15, 30, 150, 300 }));
		QCOMPARE(GetLogicalViewport(), (vector<double>{ 10, 20, 100, 200 }));

		GUI_SetPixelScale(0.5f);
		GUI_LineStipple(1, 0xF0F0);
		QCOMPARE(GetInt(GL_LINE_STIPPLE_REPEAT), 1);
	}

	void captureIsAveragedDown()
	{
		for (float s : { 0.5f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f })
		{
			GUI_SetPixelScale(s);
			vector<unsigned char> device((size_t) GUI_ToDevice(401) * GUI_ToDevice(300) * 4, 77), logical;
			GUI_AverageToLogical(device, 401, 300, logical);
			QVERIFY(logical == vector<unsigned char>(401 * 300 * 4, 77));
		}

		GUI_SetPixelScale(2.0f);
		vector<unsigned char> device = {
			0,0,0,255,		100,0,0,255,	8,8,8,8,	8,8,8,8,
			100,0,0,255,	200,40,0,255,	8,8,8,8,	9,9,9,9 };
		vector<unsigned char> logical;
		GUI_AverageToLogical(device, 2, 1, logical);
		QCOMPARE(logical, (vector<unsigned char>{ 100,10,0,255, 8,8,8,8 }));
	}
};

REGISTER_QT_TEST(PixelScaleTests)
#include "test_pixelscale.moc"
