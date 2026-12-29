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
#include <QFileDialog>
#include <QPalette>
#include <QProcess>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QUrl>
#include <private/qguiapplication_p.h>
#include <qpa/qplatformdialoghelper.h>
#include <qpa/qplatformtheme.h>

static const char * kService = "org.freedesktop.portal.Desktop", * kPath = "/org/freedesktop/portal/desktop",
	* kSettings = "org.freedesktop.portal.Settings", * kAppearance = "org.freedesktop.appearance";

// ---- The portal: XWinQtTest --fake-portal <colour scheme> <normal, silent, slow or old>. The title of a file dialog says what to do with it.

static bool	Own(QDBusConnection bus)		// takes the name, also from another
{
	const auto reply = bus.interface()->registerService(kService, QDBusConnectionInterface::ReplaceExistingService, QDBusConnectionInterface::AllowReplacement);
	return reply.isValid() && reply.value() == QDBusConnectionInterface::ServiceRegistered;
}

class FakePortal : public QDBusVirtualObject {
public:
	uint	scheme = 0;		// 0 none, 1 dark, 2 light
	QString	manner;

	QStringList	open;		// requests without an answer yet, by their paths
	int		refuse = 0;		// so many questions for them

	QString	introspect(const QString& path) const override		// the real one lists them too
	{
		QString nodes;
		for (const QString& o : open)
			if (o.section('/', 0, -2) == path) nodes += "<node name=\"" + o.section('/', -1) + "\"/>";
		return nodes;
	}

	void	Answer(QDBusConnection bus, const QString& request, uint code, const QVariantMap& results)
	{
		open.removeOne(request);
		QDBusMessage response = QDBusMessage::createSignal(request, "org.freedesktop.portal.Request", "Response");
		response << code << results;
		bus.send(response);
	}

	bool	handleMessage(const QDBusMessage& m, const QDBusConnection& c) override
	{
		QDBusConnection bus(c);
		const QVariantList args = m.arguments();
		auto answer = [this, &bus](const QDBusMessage& reply)
		{
			if (manner == "silent") return;
			QTimer::singleShot(manner == "slow" ? 700 : 0, this, [bus, reply]() mutable { bus.send(reply); });
		};
		if (m.member() == "Introspect")
		{
			if (refuse-- <= 0) return false;		// introspect() does it
			bus.send(m.createErrorReply(QDBusError::Failed, "as asked"));
		}
		else if (m.member() == "ReadAll")
		{
			const QMap<QString, QVariantMap> all { { kAppearance, { { "color-scheme", scheme } } } };
			answer(m.createReply(QVariant::fromValue(all)));
		}
		else if (m.member() == "Get")
			answer(m.createReply(QVariant::fromValue(QDBusVariant(manner == "old" ? 2u : 4u))));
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
			const QString requests = QString(kPath) + "/request/" + m.service().mid(1).replace('.', '_') + '/', request = requests + options["handle_token"].toString();
			if (title == "refused")	refuse = 1;
			if (title == "unlisted")	QTimer::singleShot(700, this, [this, request] { open << request; });		// as while the real one still starts its other part
			else						open << request;
			bus.send(m.createReply(QVariant::fromValue(QDBusObjectPath(request))));
			if (title == "other" || title == "refused" || title == "unlisted") QTimer::singleShot(300, this, [this, bus, requests] { Answer(bus, requests + "t", 0, QVariantMap()); });		// as for a link to a help page
			const bool late = title != "broken" && title != "busy" && title != "empty" && title != "quick";		// as a user would, or after the time in which a failure is noticed. So the picker is open for many ticks
			QTimer::singleShot(title == "refused" || title == "unlisted" ? 2500 : late ? 900 : title == "busy" ? 0 : title == "quick" ? 300 : 100, this, [this, bus, title, folder, request, multiple = options["multiple"].toBool()]() mutable
			{
				if (title == "die") _Exit(0);
				if (title == "takeover")
				{
					Own(QDBusConnection::connectToBus(QDBusConnection::SessionBus, "another"));
					return;
				}
				QStringList uris;
				for (const char * name : { "a \xC3\xBC%20#.dat", "b.dat" })
					if (title != "empty" && (uris.isEmpty() || multiple))
						uris << QString::fromUtf8(QUrl::fromLocalFile(folder + '/' + QString::fromUtf8(name)).toEncoded());
				Answer(bus, request, title == "cancel" ? 1 : title == "broken" || title == "busy" ? 2 : 0, { { "uris", uris } });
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
	portal.manner = argv[3];
	QDBusConnection bus = QDBusConnection::sessionBus();
	if (!bus.registerVirtualObject(kPath, &portal, QDBusConnection::SubPath) || !Own(bus)) return 1;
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
	const QPlatformTheme * theme = QGuiApplicationPrivate::platformTheme();
	const bool native = theme->usePlatformNativeDialog(QPlatformTheme::FileDialog);
	if (mode == "theme")
		printf("%s, variable=%s\n", native ? "portal" : "own", qgetenv("QT_QPA_PLATFORMTHEME").constData());
	else if (mode == "look")
		PrintColors();
	else if (mode == "colors")
	{
		PrintColors();
		const Qt::ColorScheme expected[] = { Qt::ColorScheme(atoi(getenv("PORTAL_TEST_NONE"))), Qt::ColorScheme::Dark, Qt::ColorScheme::Light };
		for (uint scheme : { 1, 0, 1, 2 })
		{
			QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, "org.test", "SetScheme");
			m << scheme;
			QDBusConnection::sessionBus().call(m);
			if (!QTest::qWaitFor([&] { return QGuiApplication::styleHints()->colorScheme() == expected[scheme]; })) printf("not in time: ");
			PrintColors();
		}
	}
	else
	{
		ParentWin w;
		w.SetTimerInterval(0.02);
		if (!QTest::qWaitForWindowActive(QApplication::topLevelWidgets().value(0))) printf("the window is not active\n");
		// Qt asks for the version of the portal when it starts, and takes the answer in the event loop
		if (!native || !QTest::qWaitFor([&] { return std::unique_ptr<QPlatformDialogHelper>(theme->createPlatformDialogHelper(QPlatformTheme::FileDialog)) != nullptr; }))
			printf("no portal\n");

		QTimer look;
		int before = -1;				// ticks when Qt's own dialog was first seen open
		QElapsedTimer open;
		QObject::connect(&look, &QTimer::timeout, [&]
		{
			QFileDialog * d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
			if (!d || d->testAttribute(Qt::WA_DontShowOnScreen)) return;
			if (before < 0) { before = w.ticks; open.start(); }
			if (w.ticks < before + 3 && open.elapsed() < 5000) return;		// the timer must run while it is open, however late that was
			if (w.ticks < before + 3) printf("the timer stands still: ");
			look.stop();
			printf("own dialog \"%s\" %s\n", qPrintable(d->windowTitle()), d->directory().path().toUtf8().constData());
			d->reject();
		});
		look.start(50);

		if (mode == "busy") QTimer::singleShot(0, [] { QThread::msleep(700); });		// the answer is there before Qt listens for it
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
		printf("timer %s, busy %d\n", w.ticks > 2 ? "ran" : "stood still", XWin::IsBusy());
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

	void	Start(int scheme, const char * manner = "normal", Qt::ColorScheme none = Qt::ColorScheme::Unknown)		// none: what Qt makes of 0
	{
		mEnv.insert("PORTAL_TEST_NONE", QString::number(int(none)));
		mPortal.setProcessEnvironment(mEnv);
		mPortal.start(QCoreApplication::applicationFilePath(), { "--fake-portal", QString::number(scheme), manner });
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
		lines.removeIf([](const QString& s) { return s.startsWith("I/") || s.startsWith("W/The desktop portal"); });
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
		for (const char * name : { "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE", "KDE_SESSION_VERSION", "KDE_FULL_SESSION", "SSH_CONNECTION" }) mEnv.remove(name);
		mEnv.insert("XDG_CURRENT_DESKTOP", "GNOME");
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
		QTest::newRow("quick")	<< "OpenFile \"quick\" button=Choose multiple=0 directory=0"	<< QStringList { "result 1 DIR" + a };
		// The answer to another request comes first: as it is; the portal then fails to say what is open; or it doesn't have ours in its list yet
		for (const char * how : { "other", "refused", "unlisted" })
			QTest::newRow(how)	<< QString("OpenFile \"%1\" button=Choose multiple=0 directory=0").arg(how) << QStringList { "result 1 DIR" + a };
		QTest::newRow("cancel")	<< "OpenFile \"cancel\" button=Choose multiple=0 directory=0"	<< QStringList { "result 0 " };
		// Those that don't work, with Qt's own dialog after them: refused, can't be shown, the same while WED is busy, "accepted" without a file, the portal ends, another takes its place
		for (const char * how : { "fail", "broken", "busy", "empty", "die", "takeover" })
			QTest::newRow(how)	<< QString("OpenFile \"%1\" button=Choose multiple=0 directory=0").arg(how) << QStringList { QString("own dialog \"%1\" DIR").arg(how), "result 0 " };
	}

	void picks()
	{
		QFETCH(QString, asked);
		QFETCH(QStringList, got);
		Start(0);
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
		if (kde)
		{
			mEnv.insert("XDG_CURRENT_DESKTOP", "KDE");
			mEnv.insert("KDE_SESSION_VERSION", "6");
		}
		Start(start, "normal", kde ? Qt::ColorScheme::Light : Qt::ColorScheme::Unknown);
		if (QTest::currentTestFailed()) return;
		const QString dark = "dark #323232", light = "light #efefef", none = kde ? light : "none #efefef";
		QCOMPARE(Client("colors"), QStringList({ start ? dark : none, dark, none, dark, light }));
	}

	// However Qt comes to its KDE theme
	void keepsTheColoursOfKDE_data()
	{
		QTest::addColumn<QStringList>("env");
		QTest::newRow("Plasma")			<< QStringList { "XDG_CURRENT_DESKTOP=KDE" };
		QTest::newRow("full session")	<< QStringList { "XDG_CURRENT_DESKTOP=", "KDE_FULL_SESSION=true" };
		QTest::newRow("lower case")		<< QStringList { "XDG_CURRENT_DESKTOP=kde" };
		QTest::newRow("by its name")	<< QStringList { "QT_QPA_PLATFORMTHEME=kde" };
	}

	void keepsTheColoursOfKDE()
	{
		QFETCH(QStringList, env);
		mEnv.insert("KDE_SESSION_VERSION", "6");
		for (const QString& e : env)
			if (e.endsWith('='))	mEnv.remove(e.section('=', 0, 0));
			else					mEnv.insert(e.section('=', 0, 0), e.section('=', 1));
		QFile file(mDir->filePath("kdeglobals"));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("[General]\nColorScheme=BreezeDark\n[Colors:Button]\nBackgroundNormal=49,54,59\n[Colors:Window]\nBackgroundNormal=1,2,3\n");
		file.close();
		Start(1, "normal", Qt::ColorScheme::Dark);
		if (QTest::currentTestFailed()) return;
		const QStringList colors = Client(QTest::currentDataTag() == QByteArray("by its name") ? "look" : "colors");
		QVERIFY(!colors.isEmpty());
		for (const QString& c : colors) QVERIFY2((c.endsWith("#010203") && !c.startsWith("not")), qPrintable(colors.join(", ")));
	}

	void usesOnlyAGoodPortal_data()
	{
		QTest::addColumn<QString>("manner");
		QTest::addColumn<QString>("variable");
		QTest::addColumn<QString>("theme");
		QTest::newRow("normal")			<< "normal"	<< ""							<< "portal, variable=";		// not for the programs that we start
		QTest::newRow("slow")			<< "slow"	<< ""							<< "portal, variable=";
		QTest::newRow("silent")			<< "silent"	<< ""							<< "own, variable=";
		QTest::newRow("no folders")		<< "old"	<< ""							<< "own, variable=";
		QTest::newRow("none")			<< ""		<< ""							<< "own, variable=";
		QTest::newRow("ssh")			<< "normal"	<< "SSH_CONNECTION=1"			<< "own, variable=";
		QTest::newRow("the user's")		<< "normal"	<< "QT_QPA_PLATFORMTHEME=mine"	<< "own, variable=mine";
	}

	void usesOnlyAGoodPortal()
	{
		QFETCH(QString, manner);
		QFETCH(QString, variable);
		if (!manner.isEmpty()) Start(0, manner.toUtf8());
		if (QTest::currentTestFailed()) return;
		if (!variable.isEmpty()) mEnv.insert(variable.section('=', 0, 0), variable.section('=', 1));
		QElapsedTimer clock;
		clock.start();
		QTEST(Client("theme").join("|"), "theme");
		QVERIFY2(clock.elapsed() < 15000, qPrintable(QString::number(clock.elapsed())));		// Qt itself would wait for 25 s
	}
};

REGISTER_QT_TEST(PortalTests)
#include "test_portal.moc"

#endif
