// The desktop portal on Linux: native file pickers, light and dark. Each test has a D-Bus of its own with a portal of ours on it, and
// runs WED's code in a second process there, as Qt looks for the portal at start-up. So the user's own portal has no part in this.

#include "XWinQtTest.h"

#if LIN

#include "PlatformUtils.h"
#include "XQtApp.qt.h"
#include "XWin.h"
#include <QtTest>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QPalette>
#include <QProcess>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QUrl>

static const char * kService = "org.freedesktop.portal.Desktop", * kPath = "/org/freedesktop/portal/desktop",
	* kSettings = "org.freedesktop.portal.Settings", * kAppearance = "org.freedesktop.appearance", * kRequest = "/org/freedesktop/portal/desktop/request/1";

// ---- The portal: XWinQtTest --fake-portal <colour scheme>. The title of a file dialog says what to do with it.

class FakePortal : public QDBusVirtualObject {
public:
	uint	scheme = 0;		// 0 none, 1 dark, 2 light

	QString	introspect(const QString&) const override { return QString(); }

	bool	handleMessage(const QDBusMessage& m, const QDBusConnection& c) override
	{
		QDBusConnection bus(c);
		const QVariantList args = m.arguments();
		if (m.member() == "ReadAll")
		{
			const QMap<QString, QVariantMap> all { { kAppearance, { { "color-scheme", scheme } } } };
			bus.send(m.createReply(QVariant::fromValue(all)));
		}
		else if (m.member() == "Get")
			bus.send(m.createReply(QVariant::fromValue(QDBusVariant(4u))));
		else if (m.member() == "SetScheme")
		{
			scheme = args[0].toUInt();
			bus.send(m.createReply());
			QDBusMessage changed = QDBusMessage::createSignal(kPath, kSettings, "SettingChanged");
			changed << kAppearance << "color-scheme" << QVariant::fromValue(QDBusVariant(scheme));
			bus.send(changed);
		}
		else if (m.member() == "OpenFile" || m.member() == "SaveFile")
		{
			const QString parent = args[0].toString(), title = args[1].toString();
			const QVariantMap options = qdbus_cast<QVariantMap>(args[2]);
			const QString folder = QFile::decodeName(options["current_folder"].toByteArray().constData());
			printf("portal: %s \"%s\" button=%s multiple=%d directory=%d modal=%d parent=%s folder=%s\n", qPrintable(m.member()), title.toUtf8().constData(),
				options["accept_label"].toString().toUtf8().constData(), options["multiple"].toBool(), options["directory"].toBool(), options["modal"].toBool(),
				qPrintable(parent.section(':', 0, 0)), folder.toUtf8().constData());
			if (title == "fail")
			{
				bus.send(m.createErrorReply(QDBusError::Failed, "as asked"));
				return true;
			}
			bus.send(m.createReply(QVariant::fromValue(QDBusObjectPath(kRequest))));
			QTimer::singleShot(300, this, [bus, title, folder, multiple = options["multiple"].toBool()]() mutable
			{
				if (title == "die") _Exit(0);
				QStringList uris;
				for (const char * name : { "a \xC3\xBC%20#.dat", "b.dat" })
					if (uris.isEmpty() || multiple)
						uris << QString::fromUtf8(QUrl::fromLocalFile(folder + '/' + QString::fromUtf8(name)).toEncoded());
				QDBusMessage response = QDBusMessage::createSignal(kRequest, "org.freedesktop.portal.Request", "Response");
				response << (title == "cancel" ? 1u : 0u) << QVariantMap { { "uris", uris } };
				bus.send(response);
			});
		}
		else
			return false;
		return true;
	}
};

int	RunFakePortal(int argc, char ** argv)
{
	QCoreApplication app(argc, argv);
	qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
	FakePortal portal;
	portal.scheme = atoi(argv[2]);
	QDBusConnection bus = QDBusConnection::sessionBus();
	if (!bus.registerVirtualObject(kPath, &portal, QDBusConnection::SubPath) || !bus.registerService(kService)) return 1;
	printf("ready\n");
	return app.exec();
}

// ---- WED's side: XWinQtTest --portal-client <mode>, after XQt_Init

class ParentWin : public XWin {
public:
	ParentWin(void) : XWin(0, "Parent", xwin_style_visible, 50, 50, 200, 150) { }

	int		ticks = 0;		// while busy

	void	Timer(void) override						{ if (IsBusy()) ++ticks; }
	bool	Closed(void) override						{ return false; }
	void	Resized(int, int) override					{ }
	void	Update(XContext) override					{ }
	void	Activate(void) override						{ }
	void	ClickDown(int, int, int) override			{ }
	void	ClickUp(int, int, int) override				{ }
	void	ClickDrag(int, int, int) override			{ }
	void	ClickMove(int, int) override				{ }
	void	MouseWheel(int, int, int, int) override		{ }
	void	DragEnter(int, int) override				{ }
	void	DragOver(int, int) override					{ }
	void	DragLeave(void) override					{ }
	void	ReceiveFiles(const vector<string>&, int, int) override	{ }
	int		KeyPressed(uint32_t, long, long, long) override			{ return 1; }
	int		HandleMenuCmd(xmenu, int) override						{ return 0; }
};

static void	PrintColors(void)
{
	const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
	printf("%s %s\n", scheme == Qt::ColorScheme::Dark ? "dark" : scheme == Qt::ColorScheme::Light ? "light" : "none",
		qPrintable(QApplication::palette().color(QPalette::Window).name()));
}

int	PortalClient(const string& mode)
{
	if (mode == "variable")
		printf("theme=%s\n", qgetenv("QT_QPA_PLATFORMTHEME").constData());
	else if (mode == "colors")
	{
		PrintColors();
		for (uint scheme : { 1, 0, 1, 2 })
		{
			QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, "org.test", "SetScheme");
			m << scheme;
			QDBusConnection::sessionBus().call(m);
			QTest::qWait(300);
			PrintColors();
		}
	}
	else
	{
		ParentWin w;
		w.SetTimerInterval(0.02);
		if (!QTest::qWaitForWindowActive(QApplication::topLevelWidgets().value(0))) printf("the window is not active\n");
		QTest::qWait(300);			// Qt asks for the version of the portal when it starts, and takes the answer in the event loop

		const string folder = getenv("PORTAL_TEST_FOLDER");
		char path[1024] = "old";
		if (mode == "multi")
		{
			char * list = GetMultiFilePathFromUser("multi", "Choose", 0, folder.c_str());
			for (const char * p = list; p && *p; p += strlen(p) + 1) printf("got %s\n", p);
			free(list);
		}
		else
		{
			const int type = mode == "save" ? getFile_Save : mode == "folder" ? getFile_PickFolder : getFile_Open;
			const int result = GetFilePathFromUser(type, mode.c_str(), "Choose", 0, path, sizeof(path), folder.c_str());
			printf("result %d %s\n", result, path);
		}
		printf("timer %s, busy %d\n", w.ticks > 5 || mode == "fail" ? "ran" : "stood still", XWin::IsBusy());
		w.SetTimerInterval(0);
	}
	fflush(stdout);
	XQt_Shutdown();
	return 0;
}

// ---- The tests

class PortalTests : public QObject {
	Q_OBJECT

	std::unique_ptr<QTemporaryDir>	mDir;
	QProcess						mBus, mPortal;
	QProcessEnvironment				mEnv;

	void	Start(const char * desktop, int scheme)
	{
		mEnv.insert("XDG_CURRENT_DESKTOP", desktop);
		mPortal.setProcessEnvironment(mEnv);
		mPortal.start(QCoreApplication::applicationFilePath(), { "--fake-portal", QString::number(scheme) });
		while (!mPortal.canReadLine()) QVERIFY(mPortal.waitForReadyRead(10000));
		QCOMPARE(mPortal.readLine(), "ready\n");
	}

	// What the program prints for itself, without the log of the start
	QStringList	Client(const QString& mode)
	{
		QProcess p;
		p.setProcessEnvironment(mEnv);
		p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
		p.start(QCoreApplication::applicationFilePath(), { "--portal-client", mode });
		if (!p.waitForFinished(20000))
		{
			p.kill();
			p.waitForFinished();
			return { "hangs" };
		}
		QStringList lines = QString::fromUtf8(p.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
		lines.removeIf([](const QString& s) { return s.startsWith("I/") || s.startsWith("W/The desktop portal has ended"); });
		return lines;
	}

	QString	Asked(void)
	{
		mPortal.waitForReadyRead(500);
		return QString::fromUtf8(mPortal.readAllStandardOutput()).trimmed();
	}

private Q_SLOTS:

	void init()
	{
		if (QStandardPaths::findExecutable("dbus-daemon").isEmpty()) QSKIP("needs dbus-daemon");
		mDir.reset(new QTemporaryDir);
		QFile conf(mDir->filePath("bus.conf"));			// without service files, so nothing else starts on it
		QVERIFY(conf.open(QIODevice::WriteOnly));
		conf.write("<busconfig><type>session</type><listen>unix:dir=" + QFile::encodeName(mDir->path()) + "</listen><auth>EXTERNAL</auth>"
			"<policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>");
		conf.close();
		mBus.start("dbus-daemon", { "--config-file=" + conf.fileName(), "--nofork", "--print-address" });
		while (!mBus.canReadLine()) QVERIFY(mBus.waitForReadyRead(10000));

		mEnv = QProcessEnvironment::systemEnvironment();
		mEnv.insert("DBUS_SESSION_BUS_ADDRESS", QString::fromUtf8(mBus.readLine()).trimmed());
		mEnv.insert("XDG_CONFIG_HOME", mDir->path());
		mEnv.insert("XDG_CONFIG_DIRS", mDir->path());
		mEnv.insert("PORTAL_TEST_FOLDER", mDir->path());
		for (const char * name : { "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE", "KDE_SESSION_VERSION" }) mEnv.remove(name);
	}

	void cleanup()
	{
		for (QProcess * p : { &mPortal, &mBus })
			if (p->state() != QProcess::NotRunning) { p->kill(); p->waitForFinished(); }
		mPortal.readAll();
	}

	void picks_data()
	{
		QTest::addColumn<QString>("asked");
		QTest::addColumn<QStringList>("got");
		const QString a = QString::fromUtf8("/a \xC3\xBC%20#.dat");
		QTest::newRow("open")	<< "OpenFile \"open\" button=Choose multiple=0 directory=0"		<< QStringList { "result 1 DIR" + a };
		QTest::newRow("multi")	<< "OpenFile \"multi\" button=Choose multiple=1 directory=0"	<< QStringList { "got DIR" + a, "got DIR/b.dat" };
		QTest::newRow("folder")	<< "OpenFile \"folder\" button=Choose multiple=0 directory=1"	<< QStringList { "result 1 DIR" + a };
		QTest::newRow("save")	<< "SaveFile \"save\" button=Choose multiple=0 directory=0"		<< QStringList { "result 1 DIR" + a };
		QTest::newRow("cancel")	<< "OpenFile \"cancel\" button=Choose multiple=0 directory=0"	<< QStringList { "result 0 " };
		QTest::newRow("fail")	<< "OpenFile \"fail\" button=Choose multiple=0 directory=0"		<< QStringList { "result 0 " };
		QTest::newRow("die")	<< "OpenFile \"die\" button=Choose multiple=0 directory=0"		<< QStringList { "result 0 " };
	}

	void picks()
	{
		QFETCH(QString, asked);
		QFETCH(QStringList, got);
		Start("GNOME", 0);
		if (QTest::currentTestFailed()) return;
		const QStringList lines = Client(QTest::currentDataTag());
		got.replaceInStrings("DIR", mDir->path());
		QCOMPARE(lines, got << "timer ran, busy 0");
		const QString parent = QGuiApplication::platformName() == "xcb" ? "x11" : "wayland";
		QCOMPARE(Asked(), "portal: " + asked + " modal=1 parent=" + parent + " folder=" + mDir->path());
	}

	// Qt's GNOME theme never makes new colours, and KDE's has fixed ones if the settings contain none
	void followsLightAndDark_data()
	{
		QTest::addColumn<bool>("kde");
		QTest::addColumn<int>("start");
		for (bool kde : { false, true })
			for (int start : { 0, 1 })
				QTest::addRow("%s, %s at the start", kde ? "KDE without colours" : "GNOME", start ? "dark" : "light") << kde << start;
	}

	void followsLightAndDark()
	{
		QFETCH(bool, kde);
		QFETCH(int, start);
		if (kde) mEnv.insert("KDE_SESSION_VERSION", "6");
		Start(kde ? "KDE" : "GNOME", start);
		if (QTest::currentTestFailed()) return;
		const QString dark = "dark #323232", light = "light #efefef", none = kde ? light : "none #efefef";
		QCOMPARE(Client("colors"), QStringList({ start ? dark : none, dark, none, dark, light }));
	}

	void variableIsNotInherited()
	{
		QCOMPARE(Client("variable"), QStringList("theme="));
		mEnv.insert("QT_QPA_PLATFORMTHEME", "mine");
		QCOMPARE(Client("variable"), QStringList("theme=mine"));
	}
};

REGISTER_QT_TEST(PortalTests)
#include "test_portal.moc"

#endif
