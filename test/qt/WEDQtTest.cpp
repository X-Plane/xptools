// Tests on Qt that need all of WED, as src/GUI can't be built without it.

#include "XQtApp.qt.h"
#include <QtTest>
#include "XWin.qt.h"
#include "GUI_Fonts.h"
#include "GUI_PixelScale.h"
#include "GUI_Window.h"

FILE * gLogFile = stdout;		// for LOG_MSG

// Fills more than its own area, so that it shows whether it is clipped.
class ColorPane : public GUI_Pane {
public:
	ColorPane(GUI_Pane * parent, int l, int b, int r, int t, int red, int green, int blue) : rgb { red, green, blue }
	{
		SetBounds(l, b, r, t);
		SetParent(this->parent = parent);
		Show();
	}
	void	Draw(GUI_GraphState * g) override
	{
		if (on_draw) { on_draw(g); return; }
		g->SetState(false, 0, false, false, false, false, false);
		glColor3ub(rgb[0], rgb[1], rgb[2]);
		Quad(-10, -10, 2000, 2000);
	}
	int		MouseDown(int x, int y, int button) override	{ hits.push_back(QPoint(x, y)); return 1; }

	static void	Quad(int l, int b, int r, int t)			// clockwise: a front face for WED
	{
		glBegin(GL_QUADS);
		glTexCoord2f(0, 0); glVertex2i(l, b);
		glTexCoord2f(0, 1); glVertex2i(l, t);
		glTexCoord2f(1, 1); glVertex2i(r, t);
		glTexCoord2f(1, 0); glVertex2i(r, b);
		glEnd();
	}

	GUI_Pane *								parent = nullptr;
	int										rgb[3];
	std::function<void(GUI_GraphState *)>	on_draw;
	vector<QPoint>							hits;
};

struct Picture {
	int						w = 0, h = 0;
	vector<unsigned char>	rgba;
	bool operator==(const Picture& p) const { return w == p.w && h == p.h && rgba == p.rgba; }
	QColor at(int x, int y) const { const unsigned char * p = &rgba[(y * w + x) * 4]; return QColor(p[0], p[1], p[2]); }
};

static const int kBounds[4] = { 50, 50, 450, 350 };

class TestWindow : public GUI_Window {
public:
	TestWindow() : GUI_Window("WEDQtTest", xwin_style_resizable | xwin_style_visible, kBounds, nullptr) { }

	using GUI_Window::KeyPressed;
	int		HandleKeyPress(uint32_t ch, int vk, GUI_KeyFlags flags) override	{ keys.push_back({ (int) ch, vk, flags }); return 1; }

	vector<vector<int> >	keys;

	Picture		Capture(void)			// empty if nothing was drawn
	{
		Picture p;
		bool done = false;
		RequestCapture([&](int w, int h, const vector<unsigned char>& rgba) { p.w = w; p.h = h; p.rgba = rgba; done = true; });
		if (!QTest::qWaitFor([&] { return done; })) RequestCapture(CaptureFunc());
		return p;
	}
};

class WEDTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void cleanup()
	{
		GUI_SetPixelScale(1);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void stateResetEachFrame()
	{
		TestWindow w;
		ColorPane pane(&w, 0, 0, 400, 300, 0, 0, 0);
		GLuint tex = 0;
		pane.on_draw = [&](GUI_GraphState * g)
		{
			if (!tex)
			{
				const unsigned char dots[16] = { 255,0,0,255, 0,255,0,255, 0,0,255,255, 255,255,0,255 };
				glGenTextures(1, &tex);
				glBindTexture(GL_TEXTURE_2D, tex);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, dots);
			}
			glColor4f(1, 0, 0, 0.5);
			ColorPane::Quad(10, 10, 60, 60);
			ColorPane::Quad(120, 10, 70, 60);			// back face: not drawn
			glEnable(GL_BLEND);
			ColorPane::Quad(130, 10, 180, 60);
			glEnable(GL_TEXTURE_2D);
			g->BindTex(tex, 0);
			glColor4f(1, 1, 1, 1);
			ColorPane::Quad(190, 10, 240, 60);

			glCullFace(GL_FRONT);
			glFrontFace(GL_CCW);
			glBlendFunc(GL_ONE, GL_ONE);
			glAlphaFunc(GL_LESS, 0.5);
			glEnable(GL_ALPHA_TEST);
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_NEVER);
		};
		Picture first = w.Capture();
		QCOMPARE(first.w, 400);
		QCOMPARE(first.at(30, 30), QColor(255, 0, 0));
		QCOMPARE(first.at(95, 30), QColor(255, 255, 255));
		QCOMPARE(first.at(200, 20), QColor(255, 0, 0));
		QVERIFY(w.Capture() == first);
		QVERIFY(w.Capture() == first);
		w.SetGLContext();
		glDeleteTextures(1, &tex);
	}

	void keysArriveOnce()
	{
		TestWindow w;
		w.KeyPressed('a', GUI_VK_A, gui_DownFlag, 0);
		w.KeyPressed('a', GUI_VK_A, gui_UpFlag, 0);			// 16 is also VK_SHIFT on Windows
		QCOMPARE(w.keys, (vector<vector<int> >{ { 'a', GUI_VK_A, gui_DownFlag }, { 'a', GUI_VK_A, gui_UpFlag } }));
	}

	void captureIsLogicalSize()
	{
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		for (float s : { 0.0f, 1.25f, 1.5f, 2.0f })		// 0: the real one
		{
			w.SetPixelScaleForTest(s);
			Picture p = w.Capture();
			QCOMPARE(QSize(p.w, p.h), QSize(400, 300));
			QCOMPARE(p.at(0, 0), QColor(255, 0, 0));
			QCOMPARE(p.at(131, 299), QColor(255, 0, 0));
			QCOMPARE(p.at(135, 0), QColor(0, 0, 255));
			QCOMPARE(p.at(399, 299), QColor(0, 0, 255));
		}
	}

	void captureOfSmallerFramebuffer()		// Qt can round to one pixel less than GUI_ToDevice
	{
		TestWindow w;
		w.Resize(450, 350);
		ColorPane pane(&w, 0, 0, 450, 350, 255, 0, 0);
		w.SetPixelScaleForTest(1.13f);
		int fb[2] = { 0, 0 };
		pane.on_draw = [&](GUI_GraphState * g)
		{
			QSize z = w.mImpl->content->size() * (double) w.GetPixelScale();
			fb[0] = z.width();
			fb[1] = z.height();
			g->SetState(false, 0, false, false, false, false, false);
			glColor3ub(255, 0, 0);
			ColorPane::Quad(-10, -10, 2000, 2000);
		};
		Picture p = w.Capture();
		QCOMPARE(QSize(p.w, p.h), QSize(450, 350));
		QCOMPARE(QSize(fb[0] + 1, fb[1] + 1), QSize(GUI_ToDevice(450), GUI_ToDevice(350)));
		QCOMPARE(p.at(449, 100), QColor(255, 0, 0));
		QCOMPARE(p.at(100, 349), QColor(255, 0, 0));
		QCOMPARE(p.at(449, 349), QColor(255, 0, 0));
	}

	void fontMetricsUnchanged()
	{
		const string text = "WorldEditor 123.45 \xC3\xBC";
		for (int font = 0; font < font_Max; ++font)
		{
			GUI_SetPixelScale(1);
			const float width = GUI_MeasureRange(font, text.data(), text.data() + text.size());
			const float height = GUI_GetLineHeight(font);
			QVERIFY(width > 0 && height > 0);
			for (float s : { 1.25f, 1.5f, 2.0f })
			{
				GUI_SetPixelScale(s);
				QCOMPARE(GUI_MeasureRange(font, text.data(), text.data() + text.size()), width);
				QCOMPARE(GUI_GetLineHeight(font), height);
			}
		}
	}

	void scaleChangeRealigns()
	{
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		Picture before;
		for (float s : { 1.0f, 2.0f, 1.0f })
		{
			w.SetPixelScaleForTest(s);
			Picture p = w.Capture();
			QCOMPARE(p.w, 400);
			if (before.w == 0) before = p;
			QVERIFY(p == before);					// at 2 as well: plain colours, and all edges on whole pixels

			left.hits.clear();
			right.hits.clear();
			for (int x : { 132, 133 })
			{
				QTest::mousePress(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, 10));
				QTest::mouseRelease(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, 10));
			}
			QCOMPARE(left.hits, vector<QPoint>{ QPoint(132, 290) });
			QCOMPARE(right.hits, vector<QPoint>{ QPoint(133, 290) });
		}
	}
};

int main(int argc, char ** argv)
{
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	XQt_Init(argc, argv);
	int failed;
	{
		WEDTests tests;
		failed = QTest::qExec(&tests, argc, argv);
	}
	XQt_Shutdown();
	return failed ? 1 : 0;
}

#include "WEDQtTest.moc"
