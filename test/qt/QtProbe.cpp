// Checks one thing: does this Qt build give WED a window with fixed-function OpenGL? Draws a triangle in a
// QOpenGLWidget, prints what it got as one line of JSON and exits. Exit code 0 means the triangle was drawn.

#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLContext>
#include <QOpenGLWidget>
#include <QPluginLoader>
#include <QStyle>
#include <QTimer>
#include <QWindow>
#include <stdio.h>

class ProbeWidget : public QOpenGLWidget {
public:
	int			mError = -1;
	QString		mVersion;
	QString		mRenderer;

protected:
	void paintGL() override
	{
		mVersion = (const char *) glGetString(GL_VERSION);
		mRenderer = (const char *) glGetString(GL_RENDERER);
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glColor3f(1, 0, 0);
		glBegin(GL_TRIANGLES);
		glVertex2f(-0.9f, -0.9f);
		glVertex2f( 0.9f, -0.9f);
		glVertex2f( 0.0f,  0.9f);
		glEnd();
		mError = glGetError();
	}
};

// Without this plugin Qt still runs on Wayland, but has no title bar on compositors that expect the app to draw it.
static bool has_decoration_plugin()
{
	for (const QStaticPlugin& p : QPluginLoader::staticPlugins())
		if (p.metaData().value("IID").toString().contains("QWaylandDecorationFactoryInterface"))
			return true;
	return false;
}

int main(int argc, char ** argv)
{
#if LIN
	if (!qEnvironmentVariableIsSet("FONTCONFIG_PATH"))			qputenv("FONTCONFIG_PATH", "/etc/fonts");
	if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))			qputenv("QT_QPA_PLATFORM", "wayland;xcb");
	if (!qEnvironmentVariableIsSet("QT_XCB_GL_INTEGRATION"))	qputenv("QT_XCB_GL_INTEGRATION", "xcb_egl");
#endif
	QSurfaceFormat format;
	format.setRenderableType(QSurfaceFormat::OpenGL);
#if APL
	format.setVersion(2, 1);
#else
	format.setProfile(QSurfaceFormat::CompatibilityProfile);
#endif
	format.setDepthBufferSize(24);
	QSurfaceFormat::setDefaultFormat(format);

	QApplication app(argc, argv);
	ProbeWidget w;
	w.setWindowTitle("QtProbe");
	w.resize(200, 200);

	QObject::connect(&w, &QOpenGLWidget::frameSwapped, &app, [&]
	{
		QImage frame = w.grabFramebuffer();
		bool drawn = frame.pixelColor(frame.width() / 2, frame.height() / 2) == QColor(255, 0, 0);
		QJsonObject out {
			{ "platform",			QGuiApplication::platformName() },
			{ "gl_version",			w.mVersion },
			{ "gl_renderer",		w.mRenderer },
			{ "is_gles",			w.context()->isOpenGLES() },
			{ "gl_error",			w.mError },
			{ "drawn",				drawn },
			// False when the Wayland compositor draws the title bar: Qt is not told about it then.
			{ "decorations",		w.windowHandle()->frameMargins().top() > 0 },
			{ "decoration_plugin",	has_decoration_plugin() },
			{ "style",				QApplication::style()->name() }
		};
		printf("%s\n", QJsonDocument(out).toJson(QJsonDocument::Compact).constData());
		fflush(stdout);
		app.exit(w.mError == 0 && drawn ? 0 : 1);
	}, Qt::SingleShotConnection);

	QTimer::singleShot(30000, &app, [&]
	{
		fprintf(stderr, "QtProbe: no frame drawn after 30 s (platform %s)\n", qPrintable(QGuiApplication::platformName()));
		app.exit(2);
	});

	w.show();
	return app.exec();
}
