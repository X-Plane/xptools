#include "XQtApp.qt.h"
#include "XQtKeys.qt.h"
#include "XWin.qt.h"

#include <QAccessibilityHints>
#include <QApplication>
#include <QFileOpenEvent>
#include <QMimeData>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProxyStyle>
#include <QSessionManager>
#include <QStyleHints>
#if LIN
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>
#endif
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionSpinBox>
#include <QToolTip>
#include <locale.h>
#if APL
#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#endif

#if !APL
string	XQt_InitGlew(void);		// XQtGlew.qt.cpp
#endif

static QApplication *		sApp = nullptr;
static QOffscreenSurface *	sSurface = nullptr;
static QOpenGLContext *		sContext = nullptr;		// null if we couldn't get one
static string				sGLError;				// why GL can't be used, as far as XQt_Init saw it

static XQtCallbacks			sCallbacks;
static bool					sRunning = false;		// inside XQt_Run
static bool					sAsking = false;		// inside try_quit, which may show a "save changes?" dialog
static bool					sQuit = false;			// XQt_Quit was called; XQt_Run takes it back when it returns

// True if the app agreed to quit. A request that comes in while the app is still being asked is refused.
static bool	AskToQuit(void)
{
	if (!sQuit && !sAsking && XWin::IsBusy())
		XWinQt_QuitLater();				// a logout comes past XWin's filter
	else if (!sQuit && !sAsking)
	{
		struct StAsking {
			 StAsking() { sAsking = true; }
			~StAsking() { sAsking = false; }
		} asking;
		std::function<void()> try_quit = sCallbacks.try_quit;	// a copy: the callback may change the callbacks
		if (try_quit)	try_quit();
		else			XQt_Quit();
	}
	return sQuit;
}

#if LIN
// Fusion, with changes. It draws the frames of check boxes, radio buttons, text fields, spin boxes and text areas in a shade of the window's colour, hard to
// see in dark mode, and no palette role changes only that.
class	XQtStyle : public QProxyStyle {
public:
	using QProxyStyle::QProxyStyle;

	void	drawPrimitive(PrimitiveElement element, const QStyleOption * option, QPainter * painter, const QWidget * widget) const override
	{
		if (element == PE_IndicatorCheckBox || element == PE_IndicatorRadioButton)		// lists and menus draw theirs with these too
		{
			// A frame with the focus gets the highlight colour, so ask for that one, in a grey
			const QStyleOptionButton * button = qstyleoption_cast<const QStyleOptionButton *>(option);
			const State focus = State_HasFocus | State_KeyboardFocusChange;
			if (button && (button->state & focus) != focus && !HighContrast())
			{
				const QColor base = button->palette.color(QPalette::Base), text = button->palette.color(QPalette::Text);
				if (base.lightness() < text.lightness())
				{
					QStyleOptionButton grey(*button);
					grey.state |= focus;
					QColor frame = text;		// if it is disabled: that text is pale already
					if (button->state & State_Enabled)
						frame.setRgb((base.red() + text.red()) / 2, (base.green() + text.green()) / 2, (base.blue() + text.blue()) / 2);
					grey.palette.setColor(QPalette::Highlight, frame.lighter(125));		// Fusion makes it darker by as much
					QProxyStyle::drawPrimitive(element, &grey, painter, widget);
					return;
				}
			}
		}
		else if (element == PE_FrameLineEdit)
		{
			if (!(option->state & State_HasFocus) && DrawFrame(option, painter, option->rect, 2)) return;
		}
		// All frames come here, those of tables, lists and scroll areas too. Fusion has no highlight for the focus here, so a text area keeps ours.
		else if (element == PE_Frame && qobject_cast<const QPlainTextEdit *>(widget))
		{
			if (DrawFrame(option, painter, option->rect, 0)) return;
		}
		QProxyStyle::drawPrimitive(element, option, painter, widget);
	}

	// Fusion draws a spin box in one go, so ours goes over its frame
	void	drawComplexControl(ComplexControl control, const QStyleOptionComplex * option, QPainter * painter, const QWidget * widget) const override
	{
		QProxyStyle::drawComplexControl(control, option, painter, widget);
		const QStyleOptionSpinBox * box = control == CC_SpinBox ? qstyleoption_cast<const QStyleOptionSpinBox *>(option) : nullptr;
		if (box && box->frame && !(box->state & State_HasFocus))	DrawFrame(box, painter, box->rect.adjusted(0, 1, 0, -1), 2);
	}

	// Fusion cuts a text off where the room ends. So give it one that fits. And the ">>" of a tool bar is a dark picture, hard to see in dark mode.
	void	drawControl(ControlElement element, const QStyleOption * option, QPainter * painter, const QWidget * widget) const override
	{
		const QStyleOptionComboBox * box = element == CE_ComboBoxLabel ? qstyleoption_cast<const QStyleOptionComboBox *>(option) : nullptr;
		if (box && !box->editable)
		{
			QStyleOptionComboBox cut(*box);
			int room = proxy()->subControlRect(CC_ComboBox, box, SC_ComboBoxEditField, widget).width() - 2;		// what Fusion leaves free at the sides
			if (!box->currentIcon.isNull())	room -= box->iconSize.width() + 4;
			cut.currentText = box->fontMetrics.elidedText(box->currentText, Qt::ElideRight, qMax(room, 0));
			QProxyStyle::drawControl(element, &cut, painter, widget);
			return;
		}
		const QStyleOptionToolButton * button = element == CE_ToolButtonLabel ? qstyleoption_cast<const QStyleOptionToolButton *>(option) : nullptr;
		if (button && widget && widget->objectName() == "qt_toolbar_ext_button")
		{
			QPixmap arrows = button->icon.pixmap(button->rect.size().boundedTo(button->iconSize), painter->device()->devicePixelRatio());
			if (!arrows.isNull())
			{
				QPainter tint(&arrows);
				tint.setCompositionMode(QPainter::CompositionMode_SourceIn);		// keeps the shape
				tint.fillRect(arrows.rect(), button->palette.color(QPalette::ButtonText));
			}
			QStyleOptionToolButton tinted(*button);
			tinted.icon = arrows;
			QProxyStyle::drawControl(element, &tinted, painter, widget);
			return;
		}
		QProxyStyle::drawControl(element, option, painter, widget);
	}

	// Fusion shows the list of a combo box as a menu over the box, with all rows and as high as the screen. But on Wayland Qt can't know that a panel of the desktop takes some
	// of that, and rows end up outside. So it is an ordinary list below the box, with QComboBox::maxVisibleItems and a scroll bar, as in the styles of Windows.
	int		styleHint(StyleHint hint, const QStyleOption * option, const QWidget * widget, QStyleHintReturn * data) const override
	{
		return hint == SH_ComboBox_Popup ? 0 : QProxyStyle::styleHint(hint, option, widget, data);
	}

private:
	// With high contrast Fusion takes the colour of the text, which is better still
	static bool	HighContrast(void)
	{
		return QGuiApplication::styleHints()->accessibility()->contrastPreference() == Qt::ContrastPreference::HighContrast;
	}

	// The frame of a field on a dark base. False if Fusion's is to be seen. So it is for fields and spin boxes with the focus: it has the highlight then.
	static bool	DrawFrame(const QStyleOption * field, QPainter * painter, const QRect& frame, int radius)
	{
		const QColor base = field->palette.color(QPalette::Base), text = field->palette.color(QPalette::Text);
		if (base.lightness() >= text.lightness() || HighContrast()) return false;
		painter->save();
		painter->setRenderHint(QPainter::Antialiasing);
		painter->translate(0.5, 0.5);
		painter->setPen(QColor((3 * base.red() + 2 * text.red()) / 5, (3 * base.green() + 2 * text.green()) / 5, (3 * base.blue() + 2 * text.blue()) / 5));
		painter->setBrush(Qt::NoBrush);
		painter->drawRoundedRect(frame.adjusted(0, 0, -1, -1), radius, radius);
		painter->restore();
		return true;
	}
};

// Some of Qt's colours for the desktop are fixed ones: old light ones if KDE's settings contain none, as when nobody chose a scheme, and Fusion's on other
// desktops, which stay as they were at the start when light and dark change (Qt 6.12). Take the style's then: they are always for the present scheme.
static void	TakeColorsOfStyle(void)
{
	static bool replaced = false;
	if (replaced)	QApplication::setPalette(QPalette());		// back to Qt's choice, to see what that is now
	const QPalette now = QApplication::palette();
	const struct { QColor button, window, text; } fixed[] = {
		{ QColor(223, 220, 217), QColor(214, 210, 208), Qt::black },			// qkdetheme.cpp
		{ QColor(239, 239, 239), QColor(239, 239, 239), Qt::black },			// qt_fusionPalette, light and dark
		{ QColor(50, 50, 50), QColor(50, 50, 50), QColor(240, 240, 240) } };
	replaced = false;
	for (auto& f : fixed)
		replaced |= now.color(QPalette::Button) == f.button && now.color(QPalette::Window) == f.window && now.color(QPalette::Text) == f.text;
	if (replaced)
	{
		const QPalette ours = QApplication::style()->standardPalette();
		QApplication::setPalette(ours);
		QToolTip::setPalette(ours);
	}
}

// On Wayland Qt 6.12.1 can have the wrong focus window until another one gets the keyboard. If the keyboard leaves a window and comes back before Qt has
// handled the first, Qt drops the second, as that window still has the focus for it (QWaylandDisplay::handleWaylandSync). Then no window has the focus, or
// the one that had the keyboard in between: a popup that is only hidden by now. The compositor sees nothing wrong, so asking for the focus doesn't help. But
// Qt's plugin does know which window has the keyboard. A child window that is a QWindow of its own would lose the focus to its parent here; WED has none.
// The other way round it stays wrong: if the keyboard goes to another program before Qt has handled that a window got it, that one keeps the focus for Qt,
// and popups don't close. That does no harm.
static void	RepairFocus(QWindow * focus)
{
	if (focus && focus->handle() && focus->handle()->isActive()) return;
	for (QWindow * w : QGuiApplication::topLevelWindows())
		if (w->isVisible() && w->handle() && w->handle()->isActive())		// a popup just hidden has the keyboard until the compositor takes it
		{
			QWindowSystemInterface::handleFocusWindowChanged(w, Qt::ActiveWindowFocusReason);
			return;
		}
}

// Qt's theme with the portal's file dialogs asks the portal both of this when it starts, and waits 25 seconds for a portal that never answers. So ask
// first, with less patience. Before version 3 the portal can't pick folders.
static bool	PortalAnswers(void)
{
	const QString name = "XQt_portal";
	bool good = false;
	{
		QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, name);
		auto ask = [&bus](const char * interface, const char * method, const QVariantList& args)
		{
			QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", interface, method);
			m.setArguments(args);
			return bus.asyncCall(m, 2000);		// both at the same time
		};
		if (bus.isConnected())
		{
			QDBusPendingReply<QDBusVariant> version = ask("org.freedesktop.DBus.Properties", "Get", { "org.freedesktop.portal.FileChooser", "version" });
			QDBusPendingCall settings = ask("org.freedesktop.portal.Settings", "ReadAll", { QStringList("org.freedesktop.appearance") });
			version.waitForFinished();
			settings.waitForFinished();
			good = version.isValid() && version.value().variant().toUInt() >= 3 && !settings.isError();
		}
	}
	QDBusConnection::disconnectFromBus(name);
	return good;
}
#endif

class	XQtApplication : public QApplication {
public:
	XQtApplication(int& argc, char ** argv) : QApplication(argc, argv)
	{
#if QT_CONFIG(sessionmanager)
		// Logout on Windows and X11. The Mac sends a Quit event instead.
		connect(this, &QGuiApplication::commitDataRequest, this, [](QSessionManager& manager)
		{
			if (manager.allowsInteraction())		// if not, we may not show a "save changes?" dialog
			{
				if (!AskToQuit())
					manager.cancel();
				manager.release();
			}
		}, Qt::DirectConnection);
#endif
	}

protected:
	bool	event(QEvent * e) override
	{
		switch(e->type()) {
		case QEvent::Quit:
			// Never on to Qt, which closes one window after the other until one refuses.
			e->setAccepted(AskToQuit());
			return true;
		case QEvent::FileOpen:
			{
				QString file = static_cast<QFileOpenEvent *>(e)->file();
				std::function<void(const vector<string>&)> open_files = sCallbacks.open_files;
				if (open_files && !file.isEmpty())
					open_files(vector<string>(1, file.toStdString()));
			}
			return true;
#if LIN
		case QEvent::ThemeChange:
			TakeColorsOfStyle();
			return QApplication::event(e);
#endif
		default:
			return QApplication::event(e);
		}
	}
};

static void	MakeSharedContext(void)
{
	sSurface = new QOffscreenSurface;
	sSurface->setFormat(QSurfaceFormat::defaultFormat());
	sSurface->create();

	sContext = new QOpenGLContext;
	sContext->setFormat(QSurfaceFormat::defaultFormat());
	sContext->setShareContext(QOpenGLContext::globalShareContext());
	if (!sContext->create() || !sContext->makeCurrent(sSurface))
	{
		delete sContext;
		sContext = nullptr;
		sGLError = "OpenGL could not be started.";
		return;
	}

#if !APL
	string err = XQt_InitGlew();
	if (!err.empty())
		sGLError = "OpenGL functions could not be loaded: " + err;
#endif
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);		// as in the contexts of the windows
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
}

void	XQt_Init(int& argc, char ** argv)
{
#if LIN
	// Conan's static fontconfig looks in the wrong folder. GL goes through EGL on X11 too, as GLEW is built for EGL.
	if (!qEnvironmentVariableIsSet("FONTCONFIG_PATH"))			qputenv("FONTCONFIG_PATH", "/etc/fonts");		// stays: fontconfig reads it again when fonts are installed
	const bool platform = !qEnvironmentVariableIsSet("QT_QPA_PLATFORM"), egl = !qEnvironmentVariableIsSet("QT_XCB_GL_INTEGRATION");
	if (platform)												qputenv("QT_QPA_PLATFORM", "wayland;xcb");
	if (egl)													qputenv("QT_XCB_GL_INTEGRATION", "xcb_egl");
	// The desktop's own file dialogs, through its portal. All else in this theme is that of Qt's theme for the desktop.
	// Not over ssh -X, where the dialog could open on the screen of the other machine.
	const bool portal = !qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME") && !qEnvironmentVariableIsSet("SSH_CONNECTION") && PortalAnswers();
	if (portal)													qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
#endif

#if APL
	// AppKit adds these items to the Edit menu again each time Qt sets the menu bar. Registered defaults aren't saved.
	const void * keys[] = { CFSTR("NSDisabledCharacterPaletteMenuItem"), CFSTR("NSDisabledDictationMenuItem") };
	const void * values[] = { kCFBooleanTrue, kCFBooleanTrue };
	CFDictionaryRef dict = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	id defaults = ((id (*)(id, SEL)) objc_msgSend)((id) objc_getClass("NSUserDefaults"), sel_registerName("standardUserDefaults"));
	((void (*)(id, SEL, CFDictionaryRef)) objc_msgSend)(defaults, sel_registerName("registerDefaults:"), dict);
	CFRelease(dict);
#endif

	// These must be set before the QApplication is made
	QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
#if !APL	// Menus stay in the window. A global menu bar, over D-Bus, tells when a menu opens but not when it closes, and we would stay busy
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeMenuBar);
#endif
	QSurfaceFormat format;
	format.setRenderableType(QSurfaceFormat::OpenGL);		// else EGL may choose OpenGL ES, which has no glBegin
#if APL
	format.setVersion(2, 1);
#else
	format.setProfile(QSurfaceFormat::CompatibilityProfile);
#endif
	format.setDepthBufferSize(24);
	format.setStencilBufferSize(8);
	QSurfaceFormat::setDefaultFormat(format);

	sApp = new XQtApplication(argc, argv);
	setlocale(LC_ALL, "C");			// Qt sets the user's; we read and write numbers with C functions
	QApplication::setQuitOnLastWindowClosed(false);
	// Windows rolls the list of a combo box out in 150 ms. Until then it is no popup: a key goes to the box, and a click to what is behind the list
	QApplication::setEffectEnabled(Qt::UI_AnimateCombo, false);
	XQtKeyTracker::Get();			// from now on it must see every key press
#if LIN
	QApplication::setStyle(new XQtStyle("Fusion"));
	TakeColorsOfStyle();
	if (QGuiApplication::platformName().startsWith("wayland")) QObject::connect(sApp, &QGuiApplication::focusWindowChanged, sApp, RepairFocus);
#endif

	MakeSharedContext();
#if LIN
	// Not for the programs that we start. Qt has read them by now, the last one for the first context.
	if (platform)	qunsetenv("QT_QPA_PLATFORM");
	if (portal)		qunsetenv("QT_QPA_PLATFORMTHEME");
	if (egl)		qunsetenv("QT_XCB_GL_INTEGRATION");
#endif

	LOG_MSG("I/Qt %s on %s\n", qVersion(), qPrintable(QGuiApplication::platformName()));
#if LIN
	LOG_MSG("I/Qt file dialogs: %s\n", portal ? "the desktop portal's" : "Qt's own, or those of QT_QPA_PLATFORMTHEME");
#endif
	if (sContext)
	{
		LOG_MSG("I/Qt OpenGL %s, %s, %s profile%s\n", (const char *) glGetString(GL_VERSION), (const char *) glGetString(GL_RENDERER),
			sContext->format().profile() == QSurfaceFormat::CompatibilityProfile ? "compatibility" :
			sContext->format().profile() == QSurfaceFormat::CoreProfile ? "core" : "no",
			sContext->isOpenGLES() ? ", ES" : "");
	}
	if (!sGLError.empty())
	{
		LOG_MSG("E/Qt %s\n", sGLError.c_str());
	}
	LOG_FLUSH();
}

void	XQt_Shutdown(void)
{
	sCallbacks = XQtCallbacks();
	XWinQtImpl::DeleteAll();
	// The context needs its surface, and both need the QApplication.
	if (sContext && QOpenGLContext::currentContext() == sContext)
		sContext->doneCurrent();
	delete sContext;	sContext = nullptr;
	delete sSurface;	sSurface = nullptr;
	delete sApp;		sApp = nullptr;
}

void	XQt_SetCallbacks(const XQtCallbacks& cb)
{
	sCallbacks = cb;
}

#if LIN
void	XQt_SetIcon(const char * begin, const char * end)
{
	QPixmap icon;
	if (icon.loadFromData((const uchar *) begin, end - begin))
		QApplication::setWindowIcon(icon);
}
#endif

int		XQt_Run(void)
{
	int result = 0;
	if (!sQuit)
	{
		sRunning = true;
		result = QApplication::exec();
		sRunning = false;
	}
	sQuit = false;
	return result;
}

void	XQt_QuitAfterLastWindow(void)
{
	QApplication::setQuitOnLastWindowClosed(true);		// XWinQtImpl::RequestClose looks at it
}

vector<string>	XQt_Arguments(void)
{
	vector<string> args;
	for (const QString& a : QCoreApplication::arguments().mid(1))
		args.push_back(a.toStdString());
	return args;
}

void	XQt_Quit(void)
{
	sQuit = true;
	// Not quit(): that sends the Quit event, which asks. And not before exec(): Qt would forget it there, but until
	// then end every nested event loop at once.
	if (sRunning)
		QCoreApplication::exit(0);
}

bool	XQt_IsQuitting(void)
{
	return sQuit && sRunning;
}

void	XQt_MakeSharedCurrent(void)
{
	// Ask Qt each time: its widgets change the current context behind our back.
	if (sContext && QOpenGLContext::currentContext() != sContext)
		if (!sContext->makeCurrent(sSurface))
		{
			LOG_MSG("E/Qt can't make the shared OpenGL context current\n"); LOG_FLUSH();
		}
}

// Tries fixed-function drawing in the current context.
static bool	CanDraw(void)
{
	GLint old_fbo = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old_fbo);
	bool ok = false;
	{
		QOpenGLFramebufferObject fbo(16, 16);		// the offscreen surface may have nothing to draw into (EGL)
		if (fbo.bind())
		{
			for (int n = 0; n < 10 && glGetError() != GL_NO_ERROR; ++n) { }		// errors from before
			glBegin(GL_TRIANGLES);
			glEnd();
			ok = glGetError() == GL_NO_ERROR;
		}
	}
	// Only now: Qt binds framebuffer 0 when it deletes one that was bound.
	QOpenGLContext::currentContext()->functions()->glBindFramebuffer(GL_FRAMEBUFFER, old_fbo);
	return ok;
}

bool	XQt_CheckGL(string& outError)
{
	XQt_MakeSharedCurrent();
	if (!sGLError.empty())
	{
		outError = sGLError;
		return false;
	}
	if (!sContext || QOpenGLContext::currentContext() != sContext)
	{
		outError = "OpenGL could not be started.";
		return false;
	}

	if (sContext->isOpenGLES() ||
		glGetString(GL_EXTENSIONS) == nullptr ||		// null in a core profile
		!sContext->functions()->hasOpenGLFeature(QOpenGLFunctions::Framebuffers) ||
		!CanDraw())
	{
		const char * version = (const char *) glGetString(GL_VERSION);
		outError = string("The graphics driver does not offer the OpenGL functions that are needed (it has OpenGL ") +
				   (version ? version : "?") + "). Installing the driver of the graphics card's maker may help.";
		return false;
	}
	outError.clear();
	return true;
}

// Not hasText(): that is also true for files and links.
bool	XQt_HasMime(const QMimeData * data, const string& mime)
{
	return data && !mime.empty() && data->hasFormat(QString::fromStdString(mime));
}

string	XQt_GetMime(const QMimeData * data, const string& mime)
{
	if (!XQt_HasMime(data, mime)) return string();
	if (mime == "text/plain") return data->text().toStdString();		// whatever encoding the other program uses
	return data->data(QString::fromStdString(mime)).toStdString();
}
