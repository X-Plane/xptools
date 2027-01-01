// Application start-up, quitting and the shared GL context (src/UI/XQtApp.qt.cpp)

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFileOpenEvent>
#include <QGroupBox>
#include <QLineEdit>
#include <QListWidget>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QPalette>
#include <QPixmapCache>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProxyStyle>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOptionComboBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QWidget>
#include <locale.h>
#include <math.h>

int	PrintLook(void)
{
	const QStyle * style = QApplication::style();
	if (const QProxyStyle * proxy = qobject_cast<const QProxyStyle *>(style))	style = proxy->baseStyle();		// ours has no name
	printf("look: %s, window %s, style %s\n", QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? "dark" : "light",
		qPrintable(QApplication::palette().color(QPalette::Window).name()), qPrintable(style->name()));
	for (const char * name : { "QT_QPA_PLATFORM", "QT_QPA_PLATFORMTHEME", "QT_XCB_GL_INTEGRATION" })
		if (qEnvironmentVariableIsSet(name)) printf("%s=%s\n", name, qgetenv(name).constData());
	XQt_Shutdown();
	return 0;
}

#if LIN
// WCAG's contrast between two colours, 1 to 21
static double	Contrast(const QColor& a, const QColor& b)
{
	auto luminance = [](const QColor& c)
	{
		auto linear = [](double v) { return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); };
		return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
	};
	const double la = luminance(a), lb = luminance(b);
	return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

static QPalette	DarkPalette(void)
{
	QPalette pal(QColor(32, 35, 38));
	pal.setColor(QPalette::Base, QColor(20, 22, 24));
	pal.setColor(QPalette::Text, QColor(252, 252, 252));
	return pal;
}
#endif

class AppTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void cleanup() { XQt_SetCallbacks(XQtCallbacks()); }

	// Qt silently falls back from Wayland to X11. Set the variable where the platform matters.
	void platformIsAsExpected()
	{
		if (!qEnvironmentVariableIsSet("XWINQT_EXPECT_PLATFORM"))
			QSKIP("XWINQT_EXPECT_PLATFORM is not set");
		QCOMPARE(QGuiApplication::platformName(), qEnvironmentVariable("XWINQT_EXPECT_PLATFORM"));
	}

#if IBM
	// Loaded with the program, it goes after OLEAUT32 and ends the process before the C library has written its files.
	// See xpt_use_qt in cmake/Qt.cmake.
	void uiAutomationIsLoadedLate()
	{
		const char * base = (const char *) GetModuleHandle(NULL);
		const IMAGE_NT_HEADERS * nt = (const IMAGE_NT_HEADERS *) (base + ((const IMAGE_DOS_HEADER *) base)->e_lfanew);
		const IMAGE_DATA_DIRECTORY& imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		QStringList dlls;
		for (const IMAGE_IMPORT_DESCRIPTOR * d = (const IMAGE_IMPORT_DESCRIPTOR *) (base + imports.VirtualAddress); d->Name; ++d)
			dlls << QString(base + d->Name).toLower();
		QVERIFY(dlls.contains("oleaut32.dll"));
		QVERIFY(!dlls.contains("uiautomationcore.dll"));
	}
#endif

#if LIN
	// Qt can do this only if it was built with D-Bus (conanfile.py). Its KDE theme reads this file, also without a session bus.
	void followsTheColoursOfKDE_data()
	{
		QTest::addColumn<QByteArray>("settings");
		QTest::addColumn<QByteArray>("look");
		QTest::newRow("dark") << QByteArray("[General]\nColorScheme=BreezeDark\n[KDE]\nwidgetStyle=Breeze\n"
			"[Colors:Button]\nBackgroundNormal=49,54,59\n[Colors:Window]\nBackgroundNormal=1,2,3\n") << QByteArray("look: dark, window #010203, style fusion");
		// Fusion's own colours, not the fixed light ones of Qt's KDE theme
		QTest::newRow("dark, only the name") << QByteArray("[General]\nColorScheme=BreezeDark\n") << QByteArray("look: dark, window #323232, style fusion");
		QTest::newRow("no colours") << QByteArray("[KDE]\nwidgetStyle=Breeze\n") << QByteArray("look: light, window #efefef, style fusion");
	}

	void followsTheColoursOfKDE()
	{
		QFETCH(QByteArray, settings);
		QFETCH(QByteArray, look);
		QTemporaryDir dir;
		QFile file(dir.filePath("kdeglobals"));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(settings);
		file.close();

		QProcess p;
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("XDG_CONFIG_HOME", dir.path());
		env.insert("XDG_CONFIG_DIRS", dir.path());
		env.insert("XDG_CURRENT_DESKTOP", "KDE");
		env.insert("KDE_SESSION_VERSION", "6");
		env.remove("QT_QPA_PLATFORMTHEME");
		env.insert("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent");		// else the portal of whoever runs this says light or dark
		env.remove("QT_STYLE_OVERRIDE");
		p.setProcessEnvironment(env);
		p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
		p.start(QCoreApplication::applicationFilePath(), { "--print-look" });
		QVERIFY(p.waitForFinished());
		const QByteArray out = p.readAllStandardOutput();
		QVERIFY2(out.contains(look), out.constData());
	}

	// What XQt_Init sets for itself isn't for programs that WED starts. What the user has set is.
	void variablesForOtherPrograms_data()
	{
		QTest::addColumn<bool>("users");
		QTest::newRow("ours") << false;
		QTest::newRow("the user's") << true;
	}

	void variablesForOtherPrograms()
	{
		QFETCH(bool, users);
		const QString platform = QGuiApplication::platformName();
		QProcess p;
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		for (const char * name : { "QT_QPA_PLATFORM", "QT_QPA_PLATFORMTHEME", "QT_XCB_GL_INTEGRATION" }) env.remove(name);
		if (users) env.insert("QT_QPA_PLATFORM", platform);
		if (users) env.insert("QT_XCB_GL_INTEGRATION", "xcb_egl");
		p.setProcessEnvironment(env);
		p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
		p.start(QCoreApplication::applicationFilePath(), { "--print-look" });
		QVERIFY(p.waitForFinished());
		const QByteArray out = p.readAllStandardOutput();
		QVERIFY2(out.contains("look: "), out.constData());
		QCOMPARE(out.contains("\nQT_QPA_PLATFORM="), users);
		QCOMPARE(out.contains("\nQT_XCB_GL_INTEGRATION=xcb_egl\n"), users);
		QCOMPARE(out.count("\nQT_"), users ? 2 : 0);
	}

	void checksCanBeSeen_data()
	{
		QTest::addColumn<QString>("kind");
		QTest::addColumn<QString>("look");
		for (const char * kind : { "check box", "radio button", "check box in a list" })
			for (const char * look : { "dark", "dark, disabled", "light", "dark with focus" })
				if (strcmp(kind, "check box in a list") || strcmp(look, "dark with focus"))		// Qt shows no focus there
					QTest::addRow("%s, %s", kind, look) << QString(kind) << QString(look);
	}

	void checksCanBeSeen()
	{
		QFETCH(QString, kind);
		QFETCH(QString, look);
		std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));		// before the widget, which must go first
		// No texts and no frame, so that there is nothing to see but the box
		std::unique_ptr<QWidget> w;
		if (kind == "check box")			w.reset(new QCheckBox);
		else if (kind == "radio button")	w.reset(new QRadioButton);
		else
		{
			QTreeWidget * tree = new QTreeWidget;
			w.reset(tree);
			tree->setFrameShape(QFrame::NoFrame);
			tree->setHeaderHidden(true);
			(new QTreeWidgetItem(tree))->setCheckState(0, Qt::Unchecked);
		}
		QPalette pal(QColor(239, 239, 239));
		if (look != "light")
		{
			pal = DarkPalette();
			// 3.6 to the base. KDE's own is paler, and so is the frame there: "disabled" only checks that it has the colour of the text, not a grey.
			pal.setColor(QPalette::Disabled, QPalette::Text, QColor(110, 113, 116));
		}
		w->setPalette(pal);
		w->setEnabled(look != "dark, disabled");
		if (look == "dark with focus")
		{
			w->show();
			QVERIFY(QTest::qWaitForWindowActive(w.get()));
			w->setFocus();
			w->setAttribute(Qt::WA_KeyboardFocusChange);		// as after the Tab key
			QVERIFY(w->hasFocus());
		}

		const QImage ours = w->grab().toImage();
		if (look == "dark" || look == "dark, disabled")
		{
			auto seen = [&](const QPoint& p) { return Contrast(ours.pixelColor(p), pal.color(QPalette::Base)) >= 3; };
			QRect box;
			for (int y = 0; y < ours.height(); ++y)
				for (int x = 0; x < ours.width(); ++x)
					if (seen(QPoint(x, y))) box |= QRect(x, y, 1, 1);
			QVERIFY2(box.width() > 8 && box.height() > 8, qPrintable(QString("%1 x %2").arg(box.width()).arg(box.height())));
			for (const QPoint& step : { QPoint(-1, 0), QPoint(1, 0), QPoint(0, -1), QPoint(0, 1) })		// from the middle to each side
			{
				QPoint p = box.center() + step;
				while (box.contains(p) && !seen(p)) p += step;
				QVERIFY2(box.contains(p), qPrintable(QString("no frame at %1, %2").arg(step.x()).arg(step.y())));
			}
		}
		else
		{
			w->setStyle(fusion.get());
			QCOMPARE(ours, w->grab().toImage());
		}
	}

	void fieldsCanBeSeen_data()
	{
		QTest::addColumn<QString>("kind");
		QTest::addColumn<QString>("look");
		for (const char * kind : { "text field", "spin box", "text area" })
			for (const char * look : { "dark", "dark, disabled", "dark with focus", "light" })
				QTest::addRow("%s, %s", kind, look) << QString(kind) << QString(look);
		for (const char * kind : { "text field", "spin box", "text area" })		// as in a cell of a list
			QTest::addRow("%s, dark, no frame", kind) << QString(kind) << QString("dark, no frame");
		for (const char * kind : { "table", "tree", "list", "scroll area", "group box", "frame" })		// Fusion's in the dark, too
			QTest::addRow("%s, dark", kind) << QString(kind) << QString("dark");
	}

	void fieldsCanBeSeen()
	{
		QFETCH(QString, kind);
		QFETCH(QString, look);
		std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));		// before the widget, which must go first
		std::unique_ptr<QWidget> w;
		if (kind == "text field")			w.reset(new QLineEdit);
		else if (kind == "spin box")		w.reset(new QSpinBox);
		else if (kind == "text area")		w.reset(new QPlainTextEdit);
		else if (kind == "table")			w.reset(new QTableWidget(2, 2));
		else if (kind == "tree")			w.reset(new QTreeWidget);
		else if (kind == "list")			w.reset(new QListWidget);
		else if (kind == "scroll area")		w.reset(new QScrollArea);
		else if (kind == "group box")		w.reset(new QGroupBox("Title"));
		else								w.reset(new QFrame);
		if (kind == "frame")				static_cast<QFrame *>(w.get())->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
		const bool field = kind == "text field" || kind == "spin box" || kind == "text area";
		if (look == "dark, no frame")
		{
			if (QFrame * area = qobject_cast<QFrame *>(w.get()))	area->setFrameShape(QFrame::NoFrame);
			else													w->setProperty("frame", false);
		}
		QPalette pal = look == "light" ? QPalette(QColor(239, 239, 239)) : DarkPalette();
		pal.setColor(QPalette::Disabled, QPalette::Text, QColor(110, 113, 116));
		w->setPalette(pal);
		w->setEnabled(look != "dark, disabled");
		w->resize(w->sizeHint());
		const int flash = QApplication::cursorFlashTime();
		auto restore = qScopeGuard([flash] { QApplication::setCursorFlashTime(flash); });
		if (look == "dark with focus")
		{
			QApplication::setCursorFlashTime(0);		// else the caret is only in some pictures
			w->show();
			QVERIFY(QTest::qWaitForWindowActive(w.get()));
			w->setFocus();
			QVERIFY(w->hasFocus());
		}

		const QImage ours = w->grab().toImage();
		const bool area = kind == "text area";		// Fusion has no highlight for it
		if (field && (look == "dark" || look == "dark, disabled" || (area && look == "dark with focus")))
		{
			// The best of the outermost pixels, as a spin box leaves a line free above and below. With a scale like 1.25 the frame can cover even that one only in
			// part: 2.5 was the least seen. Fusion's frame has less than 1.1.
			const qreal ratio = ours.devicePixelRatio();
			const int deep = qCeil(2 * ratio);
			const double least = ratio == qRound(ratio) ? 3 : 2;
			const int right = ours.width() - 1, bottom = ours.height() - 1, x = right / 2, y = bottom / 2;
			const struct { QPoint from, step; } sides[] = { { { 0, y }, { 1, 0 } }, { { right, y }, { -1, 0 } }, { { x, 0 }, { 0, 1 } }, { { x, bottom }, { 0, -1 } } };
			for (auto& side : sides)
				for (QPalette::ColorRole role : { QPalette::Base, QPalette::Window })
				{
					double contrast = 0;
					for (int i = 0; i < deep; ++i)
						contrast = qMax(contrast, Contrast(ours.pixelColor(side.from + i * side.step), pal.color(role)));
					// Disabled is faint, but there
					QVERIFY2(look != "dark, disabled" ? contrast >= least : contrast > 1.2 && contrast < 2,
						qPrintable(QString("%1 from %2, %3").arg(contrast).arg(side.from.x()).arg(side.from.y())));
				}
		}
		else
		{
			w->setStyle(fusion.get());
			QCOMPARE(ours, w->grab().toImage());
		}
	}

	void listsCutWithEllipsis_data()
	{
		QTest::addColumn<bool>("cut");
		for (const char * kind : { "text", "with an icon", "right to left", "right to left with an icon" })
			QTest::newRow(kind) << true;
		for (const char * kind : { "room for all", "room for all with an icon", "editable" })
			QTest::newRow(kind) << false;
	}

	void listsCutWithEllipsis()
	{
		QFETCH(bool, cut);
		const QString kind = QTest::currentDataTag();
		const QString text = "Non-Precision (US)";
		std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));		// before the box, which must go first
		QComboBox box;
		box.setPalette(QPalette(QColor(239, 239, 239)));		// in the dark an editable one has the frame of a field
		QPixmap red(box.iconSize());
		red.fill(Qt::red);
		const bool icon = kind.contains("icon");
		box.addItem(icon ? QIcon(red) : QIcon(), text);
		box.setEditable(kind == "editable");
		box.setLayoutDirection(kind.startsWith("right to left") ? Qt::RightToLeft : Qt::LeftToRight);
		box.resize(kind.startsWith("room") ? box.sizeHint().width() : 110, box.sizeHint().height());

		const QImage ours = box.grab().toImage();
		box.setStyle(fusion.get());
		if (cut)
		{
			QStyleOptionComboBox option;
			option.initFrom(&box);
			const int room = fusion->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, &box).width() - 2 - (icon ? box.iconSize().width() + 4 : 0);
			const QString elided = box.fontMetrics().elidedText(text, Qt::ElideRight, room);
			QVERIFY(elided != text);
			box.setItemText(0, elided);
		}
		QPixmapCache::clear();			// Fusion keeps the picture of the box there, for all styles
		QCOMPARE(ours, box.grab().toImage());
	}
#endif

	void sharedContextNeedsNoWindow()
	{
		XQt_MakeSharedCurrent();
		QVERIFY(QOpenGLContext::currentContext() != nullptr);
		QCOMPARE(QOpenGLContext::currentContext()->surface()->surfaceClass(), QSurface::Offscreen);
		QVERIFY(glGetString(GL_EXTENSIONS) != nullptr);

		QOpenGLFramebufferObject fbo(16, 16);		// on Linux the context has no framebuffer of its own
		QVERIFY(fbo.bind());
		glPushAttrib(GL_VIEWPORT_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
		glViewport(0, 0, 16, 16);
		glClearColor(0, 0, 1, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glColor3f(1, 0, 0);
		glBegin(GL_TRIANGLES);
		glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(0, 1);
		glEnd();
		glPopAttrib();
		unsigned char middle[4] = { 0 }, corner[4] = { 0 };
		glReadPixels(8, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, middle);
		glReadPixels(0, 15, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner);
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
		QCOMPARE(QColor(middle[0], middle[1], middle[2]), QColor(255, 0, 0));
		QCOMPARE(QColor(corner[0], corner[1], corner[2]), QColor(0, 0, 255));
	}

	void checkGLPassesAndCleansUp()
	{
		XQt_MakeSharedCurrent();
		QVERIFY(QOpenGLContext::currentContext() != nullptr);
		string err; QVERIFY2(XQt_CheckGL(err), err.c_str());

		QOpenGLFramebufferObject fbo(16, 16);
		QVERIFY(fbo.bind());
		QVERIFY2(XQt_CheckGL(err), err.c_str());
		GLint bound = 0;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
		QCOMPARE(GLuint(bound), fbo.handle());
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
		fbo.bind();		// CheckGL's framebuffer made Qt forget that this one is bound; now Qt releases it
	}

	void sharedContextFormat()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * ctx = QOpenGLContext::currentContext();
		QVERIFY(ctx != nullptr);
		QVERIFY(!ctx->isOpenGLES());
		QVERIFY(QOpenGLContext::areSharing(ctx, QOpenGLContext::globalShareContext()));		// as all QOpenGLWidgets do
		QSurfaceFormat got = ctx->format();
		// Not checked: WED never draws into the offscreen surface, and widgets have a depth buffer of their own.
		qInfo("shared context got depth %d, stencil %d", got.depthBufferSize(), got.stencilBufferSize());
#if !APL
		QCOMPARE(got.profile(), QSurfaceFormat::CompatibilityProfile);
#endif
		QSurfaceFormat want = QSurfaceFormat::defaultFormat();
		QCOMPARE(want.renderableType(), QSurfaceFormat::OpenGL);
		QCOMPARE(want.depthBufferSize(), 24);
		QCOMPARE(want.stencilBufferSize(), 8);
		GLint align = 0;
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);		// WED uploads tightly packed RGB images
		QCOMPARE(align, 1);
	}

	void makeSharedCurrentAfterDoneCurrent()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * shared = QOpenGLContext::currentContext();
		QVERIFY(shared != nullptr);
		shared->doneCurrent();
		QVERIFY(QOpenGLContext::currentContext() == nullptr);

		XQt_MakeSharedCurrent();
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QVERIFY(glGetString(GL_VERSION) != nullptr);
		XQt_MakeSharedCurrent();		// again, now that it is current
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	}

	void makeSharedCurrentAfterAnotherContext()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * shared = QOpenGLContext::currentContext();
		QOffscreenSurface surface;
		surface.create();
		QOpenGLContext other;
		other.setShareContext(QOpenGLContext::globalShareContext());
		QVERIFY(other.create());
		QVERIFY(other.makeCurrent(&surface));

		GLuint tex = 0;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glFlush();
		XQt_MakeSharedCurrent();
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QVERIFY(glIsTexture(tex));
		glDeleteTextures(1, &tex);
	}

	void numericLocaleIsC()
	{
		QCOMPARE(atof("1.5"), 1.5);
		QCOMPARE(string(setlocale(LC_ALL, nullptr)), string("C"));
	}

	void quitBeforeRunIsNotLost()
	{
		QTimer watchdog;
		connect(&watchdog, &QTimer::timeout, [] { QCoreApplication::exit(99); });
		watchdog.start(5000);
		XQt_Quit();
		QCOMPARE(XQt_Run(), 0);		// must return at once
		watchdog.stop();

		// The early quit must not leave Qt in a state where nested loops end at once, or hit the next XQt_Run.
		QEventLoop loop;
		QTimer::singleShot(0, &loop, [&] { loop.exit(7); });
		QCOMPARE(loop.exec(), 7);
		bool ran = false;
		QTimer::singleShot(0, [&] { ran = true; XQt_Quit(); });
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(ran);
	}

	void quitFromTimerInNestedLoop()
	{
		bool nested_ended = false;
		QTimer::singleShot(0, [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, [] { XQt_Quit(); });
			loop.exec();
			nested_ended = true;
		});
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(nested_ended);
	}

	void quitEventAsksFirst()
	{
		int asked = 0;
		bool still_running = false;
		XQtCallbacks cb;
		cb.try_quit = [&] { ++asked; };		// the app refuses
		XQt_SetCallbacks(cb);
		QWidget w;							// Qt's own handling would close it
		w.show();
		QTimer::singleShot(0, [] { QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit)); });
		QTimer::singleShot(200, [&] { still_running = asked == 1 && w.isVisible(); XQt_Quit(); });
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(still_running);
		QCOMPARE(asked, 1);
	}

	void quitWhileAskedDoesNotAskAgain()	// a second Dock quit while the "save changes?" dialog is open
	{
		int asked = 0;
		bool inner_accepted = true;
		XQtCallbacks cb;
		cb.try_quit = [&]
		{
			if (++asked > 1) return;
			QEventLoop dialog;
			QTimer::singleShot(0, &dialog, [&]
			{
				QEvent again(QEvent::Quit);
				QCoreApplication::sendEvent(qApp, &again);
				inner_accepted = again.isAccepted();
				dialog.exit();
			});
			dialog.exec();						// the user cancels
		};
		XQt_SetCallbacks(cb);
		QEvent first(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &first);
		QCOMPARE(asked, 1);
		QVERIFY(!inner_accepted);
		QVERIFY(!first.isAccepted());

		QEvent later(QEvent::Quit);				// a cancelled quit can be asked again
		QCoreApplication::sendEvent(qApp, &later);
		QCOMPARE(asked, 2);
	}

	void quitEventReply()		// what the Mac's Dock gets to see
	{
		XQtCallbacks cb;
		cb.try_quit = [] { };
		XQt_SetCallbacks(cb);
		QEvent refused(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &refused);
		QVERIFY(!refused.isAccepted());

		cb.try_quit = [] { XQt_Quit(); };
		XQt_SetCallbacks(cb);
		QEvent agreed(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &agreed);
		QVERIFY(agreed.isAccepted());
		QCOMPARE(XQt_Run(), 0);
	}

	void quitEventWithoutCallbackQuits()
	{
		QTimer::singleShot(0, [] { QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit)); });
		QCOMPARE(XQt_Run(), 0);
	}

#if IBM
	void sessionEndAsksFirst()		// logging out of Windows
	{
		int asked = 0;
		bool agree = false;
		XQtCallbacks cb;
		cb.try_quit = [&] { ++asked; if (agree) XQt_Quit(); };
		XQt_SetCallbacks(cb);
		QWidget w;							// Qt must not close it on its own
		w.show();
		HWND wnd = (HWND) w.winId();
		QCOMPARE(SendMessageW(wnd, WM_QUERYENDSESSION, 0, 0), LRESULT(FALSE));
		QCOMPARE(asked, 1);
		QVERIFY(w.isVisible());
		SendMessageW(wnd, WM_ENDSESSION, FALSE, 0);		// Windows tells that the logout is off

		agree = true;
		QCOMPARE(SendMessageW(wnd, WM_QUERYENDSESSION, 0, 0), LRESULT(TRUE));
		SendMessageW(wnd, WM_ENDSESSION, FALSE, 0);		// else Qt ignores all real keys and clicks from here on
		QCOMPARE(asked, 2);
		QVERIFY(w.isVisible());
		QCOMPARE(XQt_Run(), 0);
	}
#endif

	void fileOpenEvent()
	{
		vector<string> got;
		QFileOpenEvent e(QString::fromUtf8("/tmp/\xC3\xBC \xE6\xBC\xA2.xml"));
		QCoreApplication::sendEvent(qApp, &e);			// no callback: ignored
		XQtCallbacks cb;
		cb.open_files = [&](const vector<string>& files) { got.insert(got.end(), files.begin(), files.end()); };
		XQt_SetCallbacks(cb);
		QCoreApplication::sendEvent(qApp, &e);
		QCOMPARE(got.size(), size_t(1));
		QCOMPARE(got[0], string("/tmp/\xC3\xBC \xE6\xBC\xA2.xml"));
	}

	void lastWindowDoesNotQuit() { QVERIFY(!QApplication::quitOnLastWindowClosed()); }
};

REGISTER_QT_TEST(AppTests)
#include "test_app.moc"
