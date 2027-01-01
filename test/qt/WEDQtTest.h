// What all files of WEDQtTest share: includes, helpers, and the two classes of tests. Their order here is the order in which they run, and it matters: see
// docs/superpowers/qt-widgets/test-costs.md. A new test gets a line here, among those it belongs to, and its code in the file for its area, WEDQtTest_*.cpp.

#ifndef WEDQTTEST_H
#define WEDQTTEST_H

// HAS_GATEWAY comes from XDefs.h, which moc doesn't read: with #if round the line of a test here, moc leaves it out and it never runs. Put it into the test.
#if HAS_GATEWAY
#include "FakeGateway.h"
#include <curl/curl.h>
#include "curl_http.h"
#endif
#include "ActiveWindow.h"
#include "NeedPopups.h"
#include "NestedLoop.h"
#include "XQtApp.qt.h"
#include <climits>
#include <cmath>
#include <cstdarg>
#include <future>
#include <limits>
#include <iomanip>
#include <sstream>
#include <QRegularExpression>
#include <QtTest>
#include <QAbstractItemModelTester>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QAccessible>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QDockWidget>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QOpenGLWidget>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSpinBox>
#include <QThread>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTabBar>
#include <QTableView>
#include <QTextDocumentFragment>
#include <QTreeView>
#include <QVBoxLayout>
#include <QInputMethodEvent>
#include <QWheelEvent>
#if !IBM
#include <cxxabi.h>
#include <execinfo.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if LIN
#include <sys/inotify.h>
#include <sys/prctl.h>
#include <sys/xattr.h>
#endif
#if defined(__SANITIZE_ADDRESS__)		// GCC and MSVC
#define WITH_ASAN 1
#elif defined(__has_feature)			// clang
#define WITH_ASAN __has_feature(address_sanitizer)
#endif
#include "XQtKeys.qt.h"
#include "XWin.qt.h"
#include "GUI_Application.h"
#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Listener.h"
#include "GUI_Menus.h"
#include "GUI_Messages.h"
#include "GUI_PixelScale.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_Window.h"
#include "PlatformUtils.h"
#include "WED_AptIE.h"
#include "WED_DSFExport.h"
#include "WED_FileCache.h"
#include "WED_GatewayExport.h"
#include "WED_HierarchyModel.qt.h"
#include "WED_HierarchyPanel.h"
#include "WED_LibraryMgr.h"
#include "WED_MapToolNew.h"
#include "WED_Messages.h"
#include "WED_SignWidget.qt.h"
#include "WED_MapFrame.h"
#include "WED_ToolOption.qt.h"
#include "WED_Map.h"
#include "WED_MapPreviewPane.h"
#include "WED_MapPreviewWindow.h"
#include "WED_MarqueeTool.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyModel.qt.h"
#include "WED_PropertyPanel.h"
#include "WED_SceneryImport.h"
#include "WED_SceneryPackExport.h"
#include "WED_SearchTable.qt.h"
#include "WED_TCE.h"
#include "WED_TextureEditor.qt.h"
#include "WED_AirportChain.h"
#include "WED_AirportNode.h"
#include "WED_AirportSign.h"
#include "WED_EnumSystem.h"
#include "WED_Taxiway.h"
#include "WED_ToolUtils.h"
#include "ITexMgr.h"
#include "TexUtils.h"
#include "WED_Url.h"
#include "WED_Validate.h"
#include "WED_VertexTool.h"
#include "WED_ValidateList.h"
#include <QAbstractEventDispatcher>
#include <QDeadlineTimer>
#include <QLoggingCategory>
#include <QMetaEnum>
#include <QMimeData>
#include <QPaintEvent>
#include <QProcess>
#include <QScopeGuard>
#include <atomic>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <memory>
#include <optional>
#include <thread>
#if APL
#include <private/qcore_mac_p.h>
#endif
#include <private/qhighdpiscaling_p.h>
#include <private/qmainwindowlayout_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>

extern FILE * gLogFile;
extern int kDefaultDocSize[4];

// Qt's own looks every 50 ms, and nearly every test waits like this several times. The time limits stay, but by the clock: Qt counts its looks,
// and on the Mac one of 5 ms takes 32, so two waits that fail would reach the watchdog.
#undef QTRY_IMPL
#define QTRY_UNTIL(expr, limit) \
	for (QDeadlineTimer qtry_until(limit); !qtry_until.hasExpired() && !QTest::currentTestResolved() && !(expr); ) QTest::qWait(5);
#define QTRY_IMPL(expr, limit) \
	const std::chrono::milliseconds qtry_limit { limit }; \
	if (!(expr)) QTest::qWait(0); \
	QTRY_UNTIL(expr, qtry_limit) \
	if (!QTest::currentTestResolved() && !(expr)) \
	{ \
		QTRY_UNTIL(expr, 2 * qtry_limit) \
		if (expr) QFAIL("it took longer than the time limit: " #expr); \
	}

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

// The OpenGL area with the widgets that lie on it, drawn now
inline Picture	GrabContent(XWin * win)
{
	Picture all, p;
	win->GrabWindow(all.w, all.h, all.rgba);
	int b[4], w, h;
	win->GetContentRect(b, w, h);
	p.w = b[2] - b[0];
	p.h = b[3] - b[1];
	for (int y = all.h - b[3]; y < all.h - b[1]; ++y)
	{
		const auto row = all.rgba.begin() + (size_t(y) * all.w + b[0]) * 4;
		p.rgba.insert(p.rgba.end(), row, row + size_t(p.w) * 4);
	}
	return p;
}

inline const int kBounds[4] = { 50, 50, 450, 350 };

class TestWindow : public GUI_Window {
public:
	TestWindow(const int bounds[4] = kBounds) : GUI_Window("WEDQtTest", xwin_style_resizable | xwin_style_visible, bounds, nullptr) { }

	using GUI_Window::KeyPressed;
	int		HandleKeyPress(uint32_t ch, int vk, GUI_KeyFlags flags) override	{ keys.push_back({ (int) ch, vk, flags }); return 1; }

	vector<vector<int> >	keys;

	Picture		Capture(void)			// empty if it never opens
	{
		return QTest::qWaitFor([&] { return mImpl->ready; }) ? GrabContent(this) : Picture();
	}
};

enum { cmd_Sub = GUI_APP_MENUS };

class TestApp : public GUI_Application {
public:
	TestApp(int& argc, char ** argv) : GUI_Application(argc, argv) { }		// never deleted: that would end Qt

	void	AboutBox(void) override						{ log << "about"; }
	void	Preferences(void) override					{ log << "prefs"; }
	bool	CanQuit(void) override						{ log << "can quit?"; return false; }
	void	OpenFiles(const vector<string>&) override	{ }

	QStringList	log;
};

// On Wayland a popup needs the serial number of a real click or key. After a synthetic one Qt opens it all the same, but closes
// it right away. This keeps it open until Stop().
class KeepPopup : public QObject {
public:
	KeepPopup()			{ if (QGuiApplication::platformName().startsWith("wayland")) qApp->installEventFilter(this); }
	void	Stop(void)	{ qApp->removeEventFilter(this); }
	bool	eventFilter(QObject * o, QEvent * e) override
	{
		QWindow * w = e->type() == QEvent::Close ? qobject_cast<QWindow *>(o) : nullptr;
		return w && w->type() == Qt::Popup;
	}
};

// In a dialog with a WED_SearchTable
inline void	Search(QWidget * dialog, const QString& text)		{ dialog->findChild<QLineEdit *>("search")->setText(text); }

inline QModelIndex	Row(QWidget * dialog, const QString& text, int column = 0)	// the row in the view that has this text there
{
	const QAbstractItemModel * rows = dialog->findChild<QTreeView *>("list")->model();
	for (int row = 0; row < rows->rowCount(); ++row)
		if (rows->index(row, column).data().toString() == text) return rows->index(row, column);
	return QModelIndex();
}

// The part of it that a click reaches. With only a trackpad the Mac's scroll bars lie over the view after it has scrolled, and take the clicks there until they have faded.
inline QRect	Uncovered(const QAbstractItemView * view, const QRect& in)
{
	QRect free = view->viewport()->rect();
	for (const QScrollBar * bar : { view->horizontalScrollBar(), view->verticalScrollBar() })
	{
		if (!bar->isVisible()) continue;
		const QPoint at = view->viewport()->mapFromGlobal(bar->mapToGlobal(QPoint(0, 0)));
		if (bar->orientation() == Qt::Horizontal)	free.setBottom(min(free.bottom(), at.y() - 1));
		else										free.setRight(min(free.right(), at.x() - 1));
	}
	// Without bars over the view a row has to be in view as WED has scrolled to it, not only a bit of it
	const bool scrolled = free != view->viewport()->rect() || (free.top() <= in.center().y() && in.center().y() <= free.bottom());
	if (scrolled && !(in & free).isEmpty()) return in & free;
	QTest::qFail("too little of it is in view and beside the scroll bars, so a click would go elsewhere", __FILE__, __LINE__);
	return QRect(-1000, -1000, 1, 1);
}

inline void	ClickRow(QWidget * dialog, const QString& text, Qt::KeyboardModifiers m = Qt::NoModifier, int column = 0)
{
	QTreeView * list = dialog->findChild<QTreeView *>("list");
	const QModelIndex at = Row(dialog, text, column);
	QVERIFY2(at.isValid(), qPrintable(text));
	list->scrollTo(at);
	QTest::mouseClick(list->viewport(), Qt::LeftButton, m, list->visualRect(at).center());
}

inline void	DoubleClickRow(QWidget * dialog, const QString& text, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers m = Qt::NoModifier)	// with both presses
{
	QTreeView * list = dialog->findChild<QTreeView *>("list");
	const QModelIndex at = Row(dialog, text);
	QVERIFY2(at.isValid(), qPrintable(text));
	list->scrollTo(at);
	const QPoint pos = list->visualRect(at).center();
	QTest::mouseClick(list->viewport(), button, m, pos);
	QTest::mouseDClick(list->viewport(), button, m, pos);
}

inline QPushButton *	Button(QWidget * dialog, const QString& text)
{
	for (QPushButton * b : dialog->findChildren<QPushButton *>()) if (b->text() == text) return b;
	return nullptr;
}

// How often the helpers ran and how long, since this was last said. For run_wed_tests_here.py, which adds it up. Front is also a part of NewDoc, and counts in both. A row that crashes says nothing.
struct Spent {
	struct Sum { int times = 0; double ms = 0; };
	static inline map<string, Sum>	sums;
	const char *	what = nullptr;
	QElapsedTimer	clock;

	explicit Spent(const char * w) : what(w)	{ clock.start(); }
	~Spent()
	{
		Sum& s = sums[what];
		++s.times;
		s.ms += clock.nsecsElapsed() / 1e6;
	}
	static void	Say(void)
	{
		if (qEnvironmentVariableIsSet("WEDQTTEST_SAY_ROWS"))
			for (auto& [name, s] : sums) fprintf(stderr, "SPENT  : %s %d %.1f\n", name.c_str(), s.times, s.ms);
		sums.clear();
	}
};

inline QString	ThisProgram(void)		// also without a QApplication. On the Mac GetApplicationPath is the folder of the bundle.
{
	return QString::fromStdString(GetApplicationPath()) + (APL ? "/Contents/MacOS/WEDQtTest" : "");
}

// What WED logs while this is there
class LogCatcher {
	QTemporaryFile	mFile;
	FILE *			mBefore = gLogFile;
public:
	LogCatcher(void)
	{
		if (!mFile.open()) qFatal("no file for the log");
		gLogFile = fopen(mFile.fileName().toUtf8().constData(), "w");
	}
	~LogCatcher()			{ fclose(std::exchange(gLogFile, mBefore)); }
	QByteArray	Text(void)	{ fflush(gLogFile); return mFile.readAll(); }
};

class WEDTests : public QObject {
	Q_OBJECT

private Q_SLOTS:
	void init();
	void cleanup();
	void stateResetEachFrame();
	void keysArriveOnce();
	static QString	Colors(const Picture& p);			// where they change, along the bottom, the top and the left edge
	void captureIsLogicalSize();
	void hiddenWindowKeepsItsPlace();
	void sizeToStoreWithPanel();
	void fontMetricsUnchanged();
	void scaleChangeRealigns();
	void menusAndCommands();
	void agentDoubleClicks();
	void zoomPanesIgnoreHorizontalWheel();
	void crashIsReported_data(); void crashIsReported();
	void appCommandsReachTheApplication_data(); void appCommandsReachTheApplication();
	void searchTable();
	void searchTableDoubleClick();
	void searchTableKeys();
	void searchTableWithAllSelected();
	void uploadOnlyToThisComputerInTests();
	void sendingAsksTheGuard();
	void deletesFolderButNotWhatIsLinked();
	void cacheCleanUpStaysInItsFolder();
	void cacheKeepsFilesIfItCantListThem();
	void lostDisplayIsAnError();
	void quitDuringDownload();
	void lostDisplayDuringUpload();
	void emptyCacheOptionIsRefused_data(); void emptyCacheOptionIsRefused();
};

// ---------------------------------------------------------------------------------------------------------------------
// The running WED

#include "WED_Application.h"
#include "WED_Document.h"
#include "FileUtils.h"
#include "WED_PackageMgr.h"
#include "WED_StartWindow.h"
#include "GUI_Resources.h"
#include "WED_Assert.h"
#include <json/json.h>
#include "GUI_Commander.h"
#include "GUI_Prefs.h"
#include "IGIS.h"
#include "WED_Airport.h"
#include "WED_DocumentWindow.h"
#include "DSF2Text.h"
#include "DSFLib.h"
#include "WED_DSFImport.h"
#include "WED_DrapedOrthophoto.h"
#include "WED_ExclusionZone.h"
#include "WED_TerPlacement.h"
#include "WED_FacadeNode.h"
#include "WED_FacadePlacement.h"
#include "WED_ForestPlacement.h"
#include "WED_TextureBezierNode.h"
#include "WED_TextureNode.h"
#include "WED_RoadEdge.h"
#include "WED_GatewayExport.h"
#include "WED_LibraryPreviewWidget.qt.h"
#include "WED_GatewayImport.h"
#include "WED_MetadataUpdate.h"
#include "WED_Runway.h"
#include "WED_Download.qt.h"
#include "WED_Globals.h"
#include "WED_Group.h"
#include "WED_GroupCommands.h"
#include "WED_MCPDocJson.h"
#include "WED_MCPHeadless.h"
#include "WED_MCPServer.h"
#include "WED_MetaDataDefaults.h"
#include "WED_Menus.h"
#include "WED_MapPane.h"
#include "IDocPrefs.h"
#include "WED_ObjPlacement.h"
#include "WED_RampPosition.h"
#include "WED_TowerViewpoint.h"
#include "WED_FastBuffer.h"
#include "WED_ResourceMgr.h"
#include "WED_OrthoExport.h"
#include "WED_PropertyEdit.h"
#include "WED_Thing.h"
#include "WED_ToolUtils.h"
#include "WED_UndoMgr.h"
#include "WED_Version.h"
#include "WED_XMLWriter.h"
#include "WED_HierarchyUtils.h"
#include "unzip.h"

// When a window has drawn its first frame
std::chrono::steady_clock::time_point	DrawnAt(GUI_Window& window);
void	DrawnEarlier(GUI_Window& window, std::chrono::steady_clock::duration by);		// as if it was so much longer ago

// Answers to dialogs. The save prompts take theirs from the list, then "discard".
inline int			sSavePrompts = 0;
inline vector<int>	sSaveAnswers;
inline QStringList	sAlerts;
inline QStringList	sQuestions;				// each with two buttons
inline vector<int>	sAnswers;				// to them, then sConfirmAnswer
inline int			sConfirmAnswer = 0;		// "no"
inline QStringList	sAlertsInCommand;		// those that came while a document had a command open
inline vector<bool>	sConfirmInCommand;		// for each of them: whether a document had a command open
inline QString		sOption;				// the third button of the last one
inline std::function<void()>	sWhileAsked;	// called for each question
inline std::function<void()>	sWhileTold;		// and for each alert
inline int			sFolderAsked = 0;			// file pickers
inline string		sFolderAnswer;				// "" = cancelled
inline std::function<void()>	sWhilePicking;	// while one is open
inline QStringList	sFilesAnswer;				// to the picker for several files; empty = cancelled

#if HAS_GATEWAY
inline FakeGateway *	sGateway = nullptr;		// null in tests without a running WED
#endif

inline bool	IsCommandOpen(void)				// in any document
{
	for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
	{
		WED_Document * d; WED_DocumentWindow * w; string package;
		WED_StartWindow::GetNthOpenDocument(n, d, w, package);
		if (d->GetUndoMgr()->IsCommandOpen()) return true;
	}
	return false;
}

inline const PlatformModalHooks kHooks = {
	[](int, const char *, const char *, char * path, int size, const char *)
	{
		++sFolderAsked;
		if (sWhilePicking) sWhilePicking();
		if (sFolderAnswer.empty()) return 0;
		snprintf(path, size, "%s", sFolderAnswer.c_str());
		return 1;
	},
	[](const char *, const char *, const char *) -> char *			// each path ends with a 0, and one more is at the end
	{
		if (sFilesAnswer.isEmpty()) return nullptr;
		const QByteArray all = sFilesAnswer.join(QChar(0)).toUtf8() + QByteArray(2, 0);
		return (char *) memcpy(malloc(all.size()), all.constData(), all.size());
	},
	[](const char * msg)
	{
		sAlerts << msg;
		if (IsCommandOpen()) sAlertsInCommand << msg;
		if (sWhileTold) sWhileTold();
	},
	[](const char * msg, const char *, const char *, const char * option) -> int
	{
		sQuestions << msg;
		sOption = option;
		sConfirmInCommand.push_back(IsCommandOpen());
		if (sWhileAsked) sWhileAsked();
		if (sAnswers.empty()) return sConfirmAnswer;
		return std::exchange(sAnswers, vector<int>(sAnswers.begin() + 1, sAnswers.end())).front();
	},
	[](const char *, const char *) -> int
	{
		++sSavePrompts;
		if (sSaveAnswers.empty()) return close_Discard;
		int a = sSaveAnswers.front();
		sSaveAnswers.erase(sSaveAnswers.begin());
		return a;
	}
};

inline bool			sQuitTested = false;	// a test has made WED quit
inline string		sPrefsFile;
inline QString		sScratch;

inline vector<XWinQtImpl *>	Windows(void)
{
	vector<XWinQtImpl *> all;
	for (QWidget * w : QApplication::topLevelWidgets())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(w))
			if (im->owner)
				all.push_back(im);
	return all;
}

template<class T> T *	FindWindow_(void)
{
	for (XWinQtImpl * im : Windows())
		if (T * w = dynamic_cast<T *>(im->owner))
			return w;
	return nullptr;
}

inline XWinQtImpl *	ImplOf(XWin * w)
{
	for (XWinQtImpl * im : Windows())
		if (im->owner == w) return im;
	return nullptr;
}

inline QDialog *	AnyDialog(void)				// that is shown
{
	for (QWidget * w : QApplication::topLevelWidgets())
		if (QDialog * d = qobject_cast<QDialog *>(w); d && d->isVisible()) return d;
	return nullptr;
}

inline QDialog *	ShownDialog(void)			// null if there is none, or more than one
{
	QDialog * found = nullptr;
	for (QWidget * w : QApplication::topLevelWidgets())
		if (QDialog * d = qobject_cast<QDialog *>(w); d && d->isVisible())
		{
			if (found) return nullptr;
			found = d;
		}
	return found;
}

inline void	CloseBox(QWidget * window)
{
	QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(window->windowHandle());
}
inline void	CloseBox(XWin * w)		{ CloseBox(ImplOf(w)); }
inline WED_file_cache_response	Loading(float progress)
{
	return WED_file_cache_response(progress, "", cache_error_type_none, "", cache_status_downloading);
}

#if HAS_GATEWAY
// The MCP server in this WED, and a client for it. While it lives, what no tool has caused shows a real dialog.
struct MCP {
	int		port = 0;

	MCP(WED_StartWindow * start)
	{
		gPlatformModalHooks = nullptr;
		for (int n = 0; n < 20 && !port; ++n)
		{
			httplib::Server probe;									// for a number that is free: WED must be told one
			const int wanted = probe.bind_to_any_port("127.0.0.1");
			probe.stop();
			if (WED_MCP_Start(wanted, start)) port = wanted;
		}
	}
	~MCP()
	{
		WED_MCP_Stop();
		WED_MCPHeadless_AddAnswers(Json::Value(Json::arrayValue), true);		// none are left for the next one
		gPlatformModalHooks = &kHooks;
	}
	Json::Value	Ask(const char * method, const string& params) const		// events go on meanwhile
	{
		std::future<string> answer = std::async(std::launch::async, [this, body = string(R"({"jsonrpc": "2.0", "id": 1, "method": ")") + method + R"(", "params": )" + params + "}"]
		{
			httplib::Client client("127.0.0.1", port);
			client.set_read_timeout(30);
			httplib::Result res = client.Post("/mcp", body, "application/json");
			return res ? res->body : string();
		});
		// Not qWaitFor: on the Mac Qt can lose its timers in processEvents(), and a dialog that opens from there would have none
		const QDeadlineTimer limit(40000);
		QEventLoop loop;
		QTimer check;
		QObject::connect(&check, &QTimer::timeout, [&] { if (limit.hasExpired() || answer.wait_for(std::chrono::seconds(0)) == std::future_status::ready) loop.quit(); });
		check.start(5);
		loop.exec();
		if (answer.wait_for(std::chrono::seconds(0)) != std::future_status::ready) WED_MCP_Stop();
		Json::Value json;
		std::istringstream(answer.get()) >> json;
		return json["result"];
	}
	// The JSON of the result, with the dialogs that WED has answered as "alerts"
	Json::Value	Call(const string& tool, const string& arguments = "{}") const
	{
		Json::Value json;
		const Json::Value result = Ask("tools/call", R"({"name": ")" + tool + R"(", "arguments": )" + arguments + "}");
		for (const Json::Value& item : result["content"])
		{
			const string text = item["text"].asString();
			if (text.find("alerts: ") == 0)	std::istringstream(text.substr(8)) >> json["alerts"];
			else							std::istringstream(text) >> json;
		}
		return json;
	}
	int		Queued(void) const		{ return Call("get_state")["pending_dialog_answers"].size(); }
};
#endif

// From GUI coordinates to those of the QWindow, which has the menu bar too
inline QPoint	FromGUI(XWin * w, int x, int y)
{
	XWinQtImpl * im = ImplOf(w);
	return im->content->mapTo(im, QPoint(x, im->size[1] - 1 - y));
}

inline QRect	ContentRect(const XWinQtImpl * im)			// in the window
{
	return QRect(im->content->mapTo(im, QPoint(0, 0)), im->content->size());
}

// The functions of QTest call processEvents() without an XWinQtBusy. If a loop was told to end just before, that takes its wake-up.
inline void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }

inline void	Later(int ms, std::function<void()> f)		{ QTimer::singleShot(ms, qApp, [f] { f(); WakeLoops(); }); }

#if LIN
extern "C" int wl_display_roundtrip(struct wl_display *);
#endif
inline void	WaitForCompositor(void)							// Wayland only: until it has handled what WED has sent, and Qt has what it sent before that
{
#if LIN
	wl_display_roundtrip(qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->display());
#endif
}

// For a popup that has just been asked for: true if it opens and stays. On Wayland the compositor may give it the keyboard some time later, and if that comes when
// the popup is closed again, it looks like a change of window. KWin 5.24 often doesn't do it at all, so this waits only until the compositor has answered.
[[nodiscard]] inline bool	PopupStays(std::function<bool(void)> is_open)
{
	const bool wayland = QGuiApplication::platformName() == "wayland";
	const auto popup = [&] { return is_open() ? QApplication::activePopupWidget() : nullptr; };
	if (!QTest::qWaitFor([&] { return popup() && (!wayland || popup()->windowHandle()->isExposed()); })) return false;
	for (int n = 0; wayland && n < 2; ++n)						// for its picture, and for what Qt asks back when it gets the keyboard
	{
		QCoreApplication::processEvents();
		WaitForCompositor();
	}
	QTest::qWait(50);
	return popup();												// not isExposed() again: that is false for a moment when it draws itself anew with the keyboard
}

struct Doc {
	string					name;
	WED_Document *			d = nullptr;
	WED_DocumentWindow *	w = nullptr;

	QWindow *	Window(void) const	{ return ImplOf(w)->windowHandle(); }
	string		File(void) const	{ return d->GetFilePath(); }
	bool		IsOpen(void) const
	{
		for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
		{
			WED_Document * doc; WED_DocumentWindow * win; string package;
			WED_StartWindow::GetNthOpenDocument(n, doc, win, package);
			if (package == name) return true;
		}
		return false;
	}
	string		Content(void) const
	{
		map<int, Json::Value> names;
		return WED_MCP_DumpTree(d->GetRoot(), WED_MCPDumpOptions(), names).toStyledString();
	}
	WED_Thing *	Find(const string& what, WED_Thing * in = nullptr) const
	{
		if (!in) in = d->GetRoot();
		string n;
		in->GetName(n);
		if (n == what) return in;
		for (int i = 0; i < in->CountChildren(); ++i)
			if (WED_Thing * t = Find(what, in->GetNthChild(i))) return t;
		return nullptr;
	}
	void		Select(const string& what) const
	{
		WED_Thing * t = Find(what);
		ISelection * sel = WED_GetSelect(d);
		t->StartOperation("Select");
		sel->Select(t);
		t->CommitOperation();
	}
	void		Key(int key, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::keyClick(Window(), Qt::Key(key), m); }
	void		Type(const char * text) const
	{
		for (; *text; ++text) QTest::keyClick(Window(), *text);
	}
	QPoint		At(int x, int y) const			{ return FromGUI(w, x, y); }
};

inline Qt::KeyboardModifiers	Modifiers(int flags)
{
	Qt::KeyboardModifiers m;
	if (flags & gui_ShiftFlag)		m |= Qt::ShiftModifier;
	if (flags & gui_ControlFlag)	m |= Qt::ControlModifier;
	if (flags & gui_OptionAltFlag)	m |= Qt::AltModifier;
	return m;
}

inline void	ForEachKey(const vector<XMenuModel *>& menus, std::function<void(const XMenuEntry&)> f)
{
	for (XMenuModel * m : menus)
		for (const XMenuEntry e : m->items)		// a copy: the command may change the menus
		{
			if (e.submenu)			ForEachKey({ e.submenu }, f);
			if (e.key && e.cmd)		f(e);
		}
}

// One command
inline void	WED_SetProperty(WED_Thing * thing, const char * name, int value)
{
	PropertyVal_t val;
	val.prop_kind = prop_Bool;
	val.int_val = value;
	thing->StartCommand("Set property");
	thing->SetNthProperty(thing->FindProperty(name), val);
	thing->CommitCommand();
}

#define FILL(doc)	do { Fill(doc); if (QTest::currentTestFailed()) return; } while (0)

struct ButtonLayout : QProxyStyle {
	int layout;														// -1: that of the style below
	ButtonLayout(int l, QStyle * base = nullptr) : QProxyStyle(base), layout(l) { }
	int	styleHint(StyleHint h, const QStyleOption * o, const QWidget * w, QStyleHintReturn * r) const override { return h == SH_DialogButtonLayout && layout >= 0 ? layout : QProxyStyle::styleHint(h, o, w, r); }
};

// A Qt panel in a document's window, with a text field and a widget that uses no keys
struct TestPanel {
	WED_DocumentWindow *			w;
	QPointer<QWidget>				box;
	QLineEdit *						field;
	QWidget *						plain;
	std::unique_ptr<GUI_QtFocus>	focus;

	TestPanel(const Doc& doc, const char * id = "test") : w(doc.w), box(new QWidget), field(new QLineEdit), plain(new QWidget)
	{
		plain->setFocusPolicy(Qt::StrongFocus);
		plain->setMinimumSize(100, 100);
		QVBoxLayout * column = new QVBoxLayout(box);
		column->addWidget(field);
		column->addWidget(plain);
		w->AddPanel(id, "Test", xwin_panel_left, 200, box);
		focus.reset(new GUI_QtFocus(w, box));
		QTest::qWait(100);
	}
	// Through the window, as a real one: Qt moves its focus before it sends the press
	void	Click(QWidget * widget) const
	{
		QWidget * window = widget->window();
		QTest::mouseClick(window->windowHandle(), Qt::LeftButton, Qt::NoModifier, widget->mapTo(window, widget->rect().center()));
	}
	void	ClickMap(void) const
	{
		int b[4];
		w->GetMapPane()->GetMap()->GetBounds(b);
		QTest::mouseClick(ImplOf(w)->windowHandle(), Qt::LeftButton, Qt::NoModifier, FromGUI(w, (b[0] + b[2]) / 2, (b[1] + b[3]) / 2));
	}
};

inline QToolButton *	StripButtonOf(QDockWidget * dock)		// at the edge of the window
{
	for (QToolBar * strip : dock->parentWidget()->findChildren<QToolBar *>())
		for (QToolButton * b : strip->findChildren<QToolButton *>())
			if (b->text() == dock->windowTitle()) return b;
	return nullptr;
}

inline void	ToFront(QDockWidget * dock)					// if another tab covers it
{
	if (!dock || dock->isHidden() || dock->widget()->isVisible()) return;
	dock->raise();
	QTRY_VERIFY(dock->widget()->isVisible());
}

// The library panel of a document. Brings it to the front.
struct Library {
	QDockWidget *	dock;
	QLineEdit *		field = nullptr;
	QComboBox *		packs = nullptr;
	QTreeView *		list = nullptr;

	explicit Library(const Doc& doc) : dock(ImplOf(doc.w)->findChild<QDockWidget *>("library"))
	{
		if (!dock) return;
		ToFront(dock);
		field = dock->findChild<QLineEdit *>();
		packs = dock->findChild<QComboBox *>();
		list = dock->findChild<QTreeView *>();
	}
	bool		IsThere(void) const		{ return field && packs && list; }
	QStringList	Rows(void) const					// that aren't in a closed folder
	{
		QStringList rows;
		for (QModelIndex i = list->model()->index(0, 0); i.isValid(); i = list->indexBelow(i)) rows << i.data().toString();
		return rows;
	}
	bool		IsSelected(const char * name) const	{ return list->selectionModel()->isSelected(Index(name)); }
	QModelIndex	Index(const char * name) const		// the first of them, if it isn't in a closed folder
	{
		QModelIndex i = list->model()->index(0, 0);
		while (i.isValid() && i.data().toString() != name) i = list->indexBelow(i);
		return i;
	}
	QRect		Cell(const char * name) const
	{
		list->scrollTo(Index(name));
		return list->visualRect(Index(name));
	}
	// Through the window, as a real one: Qt moves its focus before it sends the press
	static void	Click(QWidget * widget, const QPoint& p, Qt::KeyboardModifiers m = Qt::NoModifier)
	{
		QTest::mouseClick(widget->window()->windowHandle(), Qt::LeftButton, m, widget->mapTo(widget->window(), p));
	}
	void		Pick(const char * name, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ Click(list->viewport(), Cell(name).center(), m); }
	void		Toggle(const char * name) const		// its triangle
	{
		const QRect r = Cell(name);
		Click(list->viewport(), QPoint(r.left() - list->indentation() / 2, r.center().y()));
	}
	QToolButton *	StripButton(void) const		{ return StripButtonOf(dock); }
	bool		ClickStrip(void) const
	{
		QToolButton * b = StripButton();
		// In the strip of another side it lies on the first one there until Qt has placed it
		if (!b || !QTest::qWaitFor([b] { return b->window()->childAt(b->mapTo(b->window(), b->rect().center())) == b; })) return false;
		Click(b, b->rect().center());
		return true;
	}
	Qt::DockWidgetArea	Side(void) const	{ return static_cast<QMainWindow *>(dock->parentWidget())->dockWidgetArea(dock); }
	// With the preview, which else still takes the room, and the hierarchy, as a tab behind the library: at the right else four would lie below each other. If the library floats, both are closed: of two floating windows the wrong one can be active.
	void		Place(const QString& where) const
	{
		QMainWindow * w = static_cast<QMainWindow *>(dock->parentWidget());
		QDockWidget * preview = w->findChild<QDockWidget *>("library_preview"), * hierarchy = w->findChild<QDockWidget *>("hierarchy");
		if (where == "floating")
		{
			hierarchy->close();
			preview->close();
			dock->setFloating(true);
			return;
		}
		for (QDockWidget * d : { dock, preview })
		{
			if (where == "right")	w->addDockWidget(Qt::RightDockWidgetArea, d);
			if (where == "bottom")	w->addDockWidget(Qt::BottomDockWidgetArea, d);
			if (where == "closed")	d->close();
		}
		if (where == "closed") hierarchy->close();
		if (where == "right" || where == "bottom")
		{
			w->tabifyDockWidget(dock, hierarchy);
			dock->raise();
			QTRY_VERIFY(!hierarchy->widget()->isVisible());	// Qt places both later
		}
	}
};

// The names of the undo steps that this makes, the oldest first. Also of one that changes nothing. Only for documents with less than 100 steps.
inline QStringList	NewSteps(const Doc& doc, std::function<void(void)> what)
{
	vector<string> before, after;
	doc.d->GetUndoMgr()->GetUndoNames(before);
	what();
	QTest::qWait(50);
	doc.d->GetUndoMgr()->GetUndoNames(after);
	QStringList names;
	for (size_t n = before.size(); n < after.size(); ++n) names.prepend(QString::fromStdString(after[n - before.size()]));
	return names;
}

// The tree of a document. Brings it to the front.
struct Hierarchy {
	Doc						doc;
	QDockWidget *			dock;
	QLineEdit *				search = nullptr;
	QTreeView *				list = nullptr;
	WED_HierarchyModel *	model = nullptr;

	explicit Hierarchy(const Doc& d) : doc(d), dock(ImplOf(d.w)->findChild<QDockWidget *>("hierarchy"))
	{
		if (!dock) return;
		ToFront(dock);
		search = dock->findChild<QLineEdit *>();
		list = dock->findChild<QTreeView *>();
		model = static_cast<WED_HierarchyModel *>(list->model());
	}
	void		CoverLibrary(void) const			// puts it there, as a tab in front
	{
		static_cast<QMainWindow *>(dock->parentWidget())->tabifyDockWidget(ImplOf(doc.w)->findChild<QDockWidget *>("library"), dock);
		ToFront(dock);
		QTest::qWait(50);
	}
	QModelIndex	Row(const string& name, int column = 0) const	{ return model->Find(doc.Find(name)->GetID(), column); }
	QStringList	Rows(void) const					// that aren't in a closed folder
	{
		QStringList rows;
		for (QModelIndex i = model->index(0, 0); i.isValid(); i = list->indexBelow(i)) rows << i.data().toString();
		return rows;
	}
	QPoint		At(const string& name, int column = 0) const		// in the window
	{
		list->scrollTo(Row(name, column));
		return list->viewport()->mapTo(ImplOf(doc.w), Uncovered(list, list->visualRect(Row(name, column))).center());
	}
	void		Click(const string& name, int column = 0, Qt::KeyboardModifiers m = Qt::NoModifier, Qt::MouseButton button = Qt::LeftButton) const
	{
		QTest::mouseClick(doc.Window(), button, m, At(name, column));
	}
	QPoint		BelowRows(int x) const				// in the empty area, in the window. x in the view.
	{
		QModelIndex last = model->index(0, 0);
		while (list->indexBelow(last).isValid()) last = list->indexBelow(last);
		return list->viewport()->mapTo(ImplOf(doc.w), QPoint(x, list->visualRect(last).bottom() + 20));
	}
	QLineEdit *	Editor(void) const					// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : list->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	void		Edit(const string& name) const		{ Edit(doc.Find(name)->GetID()); }
	void		Edit(int id) const					// selects it too
	{
		list->scrollTo(model->Find(id));
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, list->viewport()->mapTo(ImplOf(doc.w), Uncovered(list, list->visualRect(model->Find(id))).center()));
		QTest::keyClick(doc.Window(), APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(Editor());
	}
	bool		IsInView(const string& name) const	// not in a closed folder
	{
		const QRect row = list->visualRect(Row(name));
		return !row.isEmpty() && list->viewport()->rect().contains(row.center());
	}
	static set<string>	Names(const Doc& doc, const set<int>& ids)
	{
		set<string> names;
		for (int id : ids)
		{
			string name;
			dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id))->GetName(name);
			names.insert(name + " " + to_string(id));
		}
		return names;
	}
	set<string>	Selected(void) const				// in the document, with their IDs
	{
		vector<ISelectable *> all;
		WED_GetSelect(doc.d)->GetSelectionVector(all);
		set<int> ids;
		for (ISelectable * s : all) ids.insert(s->GetSelectionID());
		return Names(doc, ids);
	}
	set<string>	Marked(void) const	{ return Names(doc, model->GetIDs(list->selectionModel()->selection())); }		// in the tree
	bool		IsOnly(const string& name) const	{ return Marked() == Names(doc, { doc.Find(name)->GetID() }) && Selected() == Marked(); }
};

// The panels as they are at first
struct Panels {
	XWinQtImpl *	im;
	QDockWidget *	library, * preview, * tree, * properties;
	explicit Panels(const Doc& doc) : im(ImplOf(doc.w)), library(im->findChild<QDockWidget *>("library")), preview(im->findChild<QDockWidget *>("library_preview")),
		tree(im->findChild<QDockWidget *>("hierarchy")), properties(im->findChild<QDockWidget *>("properties"))	{ }
	QList<QDockWidget *>	All(void) const		{ return { library, preview, tree, properties }; }
	QString		Places(void) const
	{
		QString all = QString("content %1").arg(QTest::toString(ContentRect(im)));
		for (QDockWidget * d : All()) all += QString(", %1 %2%3").arg(d->objectName(), QTest::toString(d->geometry()), d->isVisible() ? "" : " hidden");
		return all;
	}
	int			Wanted(void) const	{ return properties->widget()->sizeHint().width() + 2 * properties->style()->pixelMetric(QStyle::PM_DockWidgetFrameWidth); }
	bool		TabsInView(void) const						// all seven, without the arrows
	{
		const QTabBar * tabs = properties->widget()->findChild<QTabBar *>("mode");
		for (int n = 0; n < tabs->count(); ++n) if (!tabs->rect().contains(tabs->tabRect(n))) return false;
		return tabs->count() == 7 && tabs->width() >= tabs->sizeHint().width();
	}
	bool		IsWanted(void) const	{ return TabsInView() && abs(properties->width() - Wanted()) <= 1; }		// as wide as what is in there needs, and no wider
	bool		AllInside(void) const						// and none lies on another one
	{
		for (QDockWidget * d : All())
		{
			if (!d->isVisible() || d->isFloating() || !im->rect().contains(d->geometry()) || d->geometry().intersects(ContentRect(im))) return false;
			for (QDockWidget * other : All()) if (other != d && other->geometry().intersects(d->geometry())) return false;
		}
		return im->rect().contains(ContentRect(im));
	}
	bool		AtFirst(double share = 0.5) const			// the library and its preview at the left, the hierarchy and the properties at the right
	{
		const int all = im->content->height();
		return AllInside() && im->dockWidgetArea(library) == Qt::LeftDockWidgetArea && im->dockWidgetArea(tree) == Qt::RightDockWidgetArea &&
			preview->y() > library->geometry().bottom() && properties->y() > tree->geometry().bottom() && preview->x() == library->x() && properties->x() == tree->x() &&
			preview->width() == library->width() && properties->width() == tree->width() &&
			abs(preview->height() - all * 0.4) <= 10 && abs(properties->height() - all * share) <= 10;
	}
};

// Notes the arrows and the cells that a view draws
struct ArrowsAndCells : QProxyStyle {
	using QProxyStyle::QProxyStyle;
	mutable vector<QRect>					arrows;
	mutable vector<QStyleOptionViewItem>	cells;
	void	drawPrimitive(PrimitiveElement e, const QStyleOption * o, QPainter * p, const QWidget * w) const override
	{
		if (e == PE_IndicatorArrowDown) arrows.push_back(o->rect);
		QProxyStyle::drawPrimitive(e, o, p, w);
	}
	void	drawControl(ControlElement e, const QStyleOption * o, QPainter * p, const QWidget * w) const override
	{
		if (e == CE_ItemViewItem)
			if (const QStyleOptionViewItem * cell = qstyleoption_cast<const QStyleOptionViewItem *>(o)) cells.push_back(*cell);
		QProxyStyle::drawControl(e, o, p, w);
	}
};
// Empty if the picture is in a cell dot for dot, at most 20 dots from its left edge. Else where it is most like it, and the first dot that isn't.
inline QString	NotInCell(const QPixmap& drawn, const QPixmap& picture)
{
	const QImage cell = drawn.toImage().convertToFormat(QImage::Format_RGB32), want = picture.toImage().convertToFormat(QImage::Format_RGB32);
	int least = INT_MAX;
	QString best = "no room for it";
	for (int y = 0; y <= cell.height() - want.height(); ++y)
		for (int x = 0; x < min(20, cell.width() - want.width() + 1); ++x)
		{
			int differ = 0;
			QPoint first;
			for (int v = 0; v < want.height(); ++v)
				for (int h = 0; h < want.width(); ++h)
					if (cell.pixel(x + h, y + v) != want.pixel(h, v) && !differ++) first = QPoint(h, v);
			if (!differ) return QString();
			if (differ >= least) continue;
			least = differ;
			best = QString("most alike at %1, %2, where %3 dots differ, first %4, %5: %6 instead of %7").arg(x).arg(y).arg(differ).arg(first.x()).arg(first.y())
				.arg(cell.pixel(x + first.x(), y + first.y()), 0, 16).arg(want.pixel(first), 0, 16);
		}
	return QString("the cell is %1 x %2, the picture %3 x %4, %5").arg(cell.width()).arg(cell.height()).arg(want.width()).arg(want.height()).arg(best);
}

// Gives the keyboard to a window, or with null to another program
inline void	KeyboardTo(QWindow * to)
{
	QEvent away(QEvent::ApplicationDeactivate);
	if (APL && !to) QCoreApplication::sendEvent(qApp, &away);		// closes the popups. There Qt's plugin does that first (QCocoaWindow::windowDidResignKey), elsewhere it comes of the next line.
	QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
}

// The cells of a table or a tree and their editors, in whatever window it is
template<class View> struct EditorsIn {
	View *					table = nullptr;

	QWindow *	Window(void) const		{ return table->window()->windowHandle(); }
	// A table that was just filled gets its scroll bars when it lays out its rows, one maybe an event later. A row that was scrolled to before can be under one.
	[[nodiscard]] bool	LayOut(void) const					// false if the scroll bars never settle
	{
		table->visualRect(table->model()->index(0, 0));
		for (int n = 0; n < 10; ++n)
		{
			const QSize was = table->viewport()->size();
			QTest::qWait(0);
			if (table->viewport()->size() == was) return true;
		}
		return false;
	}
	QPoint		At(const QModelIndex& at) const				// in the window. For a check box the box, else the middle of what shows.
	{
		table->scrollTo(at);
		QStyleOptionViewItem cell;
		cell.initFrom(table);
		cell.widget = table;
		cell.rect = table->visualRect(at);
		if (!at.data(Qt::CheckStateRole).isValid()) return table->viewport()->mapTo(table->window(), Uncovered(table, cell.rect).center());
		cell.features |= QStyleOptionViewItem::HasCheckIndicator;
		return table->viewport()->mapTo(table->window(), Uncovered(table, table->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &cell, table)).center());
	}

	// The box of a choice, and its list, which is a popup
	QComboBox *	Box(void) const			{ return qobject_cast<QComboBox *>(WED_GetCellEditor(table)); }
	static QWidget *	List(void)		{ return QApplication::activePopupWidget(); }
	// keyClick would go on with a window that is gone by then. to_window: as the Mac sends it, and a Wayland compositor may: there Qt can't take the
	// keyboard for a popup. On X11 and Windows it does (grabForPopup in qapplication.cpp).
	void		ListKey(int key, Qt::KeyboardModifiers m = Qt::NoModifier, bool to_window = false) const
	{
		if (!List()) return;
		qt_handleKeyEvent((to_window ? Window() : List()->windowHandle()), QEvent::KeyPress, key, m);
		qt_handleKeyEvent(Window(), QEvent::KeyRelease, key, m);
	}
	[[nodiscard]] bool	Lists(std::function<void(void)> open) const			// true if this opens the list
	{
		KeepPopup keep;
		open();
		if (!PopupStays([&] { return Box() && Box()->view()->window() == List(); })) return false;
		Box()->view()->setCurrentIndex(Box()->model()->index(Box()->currentIndex(), 0));		// the system can say that its mouse is over another one
		return true;
	}
	// The editor in a popup, and the list with check boxes in it
	WED_PopupEditor *	Popup(void) const		{ return dynamic_cast<WED_PopupEditor *>(WED_GetCellEditor(table)); }
	QListWidget *		Ticks(void) const		{ return Popup() ? qobject_cast<QListWidget *>(Popup()->Content()) : nullptr; }
	[[nodiscard]] bool	Pops(std::function<void(void)> open) const			// true if this opens the popup
	{
		KeepPopup keep;
		open();
		return PopupStays([&] { return Popup() && Popup()->Content()->window() == List(); });
	}
	WED_SignWidget *	Sign(void) const	{ return Popup() ? dynamic_cast<WED_SignWidget *>(Popup()->Content()) : nullptr; }
	void		TypeSign(const char * text) const		// into the popup
	{
		for (; *text && List(); ++text) QTest::keyClick(List()->windowHandle(), *text);
	}
	QStringList	Ticked(void) const
	{
		QStringList all;
		for (int n = 0; Ticks() && n < Ticks()->count(); ++n)
			if (Ticks()->item(n)->checkState() == Qt::Checked) all << Ticks()->item(n)->text();
		return all;
	}
	QListWidgetItem *	TickItem(const char * name) const	{ return Ticks()->findItems(name, Qt::MatchExactly).value(0); }
	QPoint		TickAt(const char * name) const						// in the popup: on the check box
	{
		QListWidget * list = Ticks();
		list->scrollToItem(TickItem(name));
		const QRect row = Uncovered(list, list->visualItemRect(TickItem(name)));
		return list->viewport()->mapTo(List(), QPoint(row.left() + 10, row.center().y()));
	}
	void		Tick(const char * name, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::mouseClick(List()->windowHandle(), Qt::LeftButton, m, TickAt(name)); }
	// On Wayland the window has the keyboard back only some time after a list is closed
	[[nodiscard]] bool	HasFocus(void) const	{ return QTest::qWaitFor([&] { return table->hasFocus() && QGuiApplication::focusWindow() == Window(); }); }
	[[nodiscard]] bool	IsClosed(void) const	// and the window has the keyboard again
	{
		return QTest::qWaitFor([&] { return !List() && !WED_GetCellEditor(table) && QGuiApplication::focusWindow() == Window(); });
	}
	void		Pick(int row, Qt::KeyboardModifiers m = Qt::NoModifier) const	// with the mouse. It has to come from somewhere else, as Qt takes a click right after the opening one for a double click.
	{
		QAbstractItemView * view = Box()->view();
		const QModelIndex at = view->model()->index(row, 0);
		view->scrollTo(at);
		QWindow * list = List()->windowHandle();
		const QPoint to = view->viewport()->mapTo(List(), view->visualRect(at).center());
		QTest::mouseMove(list, to + QPoint(40, 0));
		QTest::mouseMove(list, to);
		auto button = [&](QEvent::Type type, Qt::MouseButtons down)			// and nothing from the event loop yet
		{
			QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(list, to, list->mapToGlobal(to), down, Qt::LeftButton, type, m);
		};
		button(QEvent::MouseButtonPress, Qt::LeftButton);
		button(QEvent::MouseButtonRelease, Qt::NoButton);
	}
	// As a real mouse: what the window gets first goes to a popup as soon as one is open, and as a plain press. QTest::mouseDClick sends all to the window.
	void		Button(QEvent::Type type, const QPoint& at, ulong time) const
	{
		QWindow * to = List() ? List()->windowHandle() : Window();
		const QPoint global = table->window()->mapToGlobal(at);
		qt_handleMouseEvent(to, to->mapFromGlobal(global), global, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::LeftButton, type, Qt::NoModifier, int(time));
		QTest::lastMouseTimestamp = max(QTest::lastMouseTimestamp, int(time));
	}
	void		Click(const QPoint& at, ulong time) const
	{
		Button(QEvent::MouseButtonPress, at, time);
		Button(QEvent::MouseButtonRelease, at, time);
	}
	static ulong	NextTime(void)			{ return QTest::lastMouseTimestamp + 2 * QApplication::doubleClickInterval(); }		// no double click with the one before
	void		DoubleClick(const QPoint& at) const
	{
		const ulong time = NextTime();
		Click(at, time);
		Click(at, time + 50);
		QTest::lastMouseTimestamp = int(NextTime());
	}
};
using CellEditors = EditorsIn<WED_PropertyView>;

// The table of properties in a window of its own, with a field beside it for the focus
struct PropertyTable : public CellEditors {
	Doc						doc;
	QWidget					window;
	QLineEdit *				away;
	WED_PropertyModel *		model;

	PropertyTable(const Doc& d, const QSize& size) : doc(d), away(new QLineEdit), model(new WED_PropertyModel(d.d->GetArchive(), d.d, &window))
	{
		table = new WED_PropertyView(model);
		QVBoxLayout * column = new QVBoxLayout(&window);
		column->addWidget(away);
		column->addWidget(table);
		window.resize(size);
		model->Fill();
	}
	QModelIndex	Find(const string& name, int column = 0) const	{ return model->Find(model->GetID(column), name); }
	QPoint		At(const string& name, int column = 0) const	{ return CellEditors::At(Find(name, column)); }
	void		Cell(const string& name, int column = 0, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::mouseClick(window.windowHandle(), Qt::LeftButton, m, At(name, column)); }
	void		DoubleClick(const string& name, int column = 0) const	{ CellEditors::DoubleClick(At(name, column)); }
	void		Key(int key, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::keyClick(window.windowHandle(), Qt::Key(key), m); }
	void		Type(const char * text) const	{ for (; *text; ++text) QTest::keyClick(window.windowHandle(), *text); }
	void		Leave(void) const		{ QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, away->geometry().center()); }
	QLineEdit *	Editor(void) const											// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : table->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	string		Current(void) const		{ return table->currentIndex().isValid() ? model->GetName(table->currentIndex().row()) : string(); }

	void		HeldKey(int key, Qt::KeyboardModifiers m = Qt::NoModifier, const char * text = "") const		// repeats, to whatever has the keyboard
	{
		for (int n = 0; n < 5; ++n)									// an odd number, as two ticks are none
		{
			QWindow * to = List() ? List()->windowHandle() : window.windowHandle();
			qt_handleKeyEvent(to, QEvent::KeyPress, key, m, text, true);
			QTest::qWait(10);
		}
	}
	static void	ClickNow(QWindow * w, const QPoint& at, Qt::KeyboardModifiers m = Qt::NoModifier)		// and nothing from the event loop yet
	{
		for (bool down : { true, false })
			QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(w, at, w->mapToGlobal(at), down ? Qt::LeftButton : Qt::NoButton, Qt::LeftButton, down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, m);
	}
	void		Compose(const char * begun, const char * done) const	// what an input method sends, as for a dead key
	{
		QInputMethodEvent e(begun, {});
		e.setCommitString(done);
		QCoreApplication::sendEvent(table, &e);
	}
};

// The library's preview, a panel of its own
struct Preview {
	QDockWidget *		dock;
	QOpenGLWidget *		view = nullptr;
	QPushButton *		variant = nullptr;
	QLabel *			info = nullptr;
	QLabel *			hint = nullptr;

	explicit Preview(const Doc& doc) : dock(ImplOf(doc.w)->findChild<QDockWidget *>("library_preview"))
	{
		if (!dock) return;
		view = dock->widget()->findChild<QOpenGLWidget *>();
		variant = dock->widget()->findChild<QPushButton *>();
		info = dock->widget()->findChild<QLabel *>("info");
		hint = dock->widget()->findChild<QLabel *>("hint");
	}
	string	Shows(void) const	{ return static_cast<WED_LibraryPreviewWidget *>(dock->widget())->GetResource(); }
	void	Drag(Qt::MouseButton button, const QPoint& from, const QPoint& to) const
	{
		QWidget * window = view->window();
		QTest::mousePress(window->windowHandle(), button, Qt::NoModifier, view->mapTo(window, from));
		QTest::mouseMove(window->windowHandle(), view->mapTo(window, to));
		QTest::mouseRelease(window->windowHandle(), button, Qt::NoModifier, view->mapTo(window, to));
	}
};

struct KeepSettings {								// puts the preferences back at its end
	int		feet = gIsFeet, dms = gInfoDMS, size = gFontSize, ortho = gOrthoExport, moderator = gModeratorMode;
	string	url = gCustomSlippyMap;
	~KeepSettings()
	{
		gIsFeet = feet; gInfoDMS = dms; gFontSize = size; gOrthoExport = ortho; gModeratorMode = moderator; gCustomSlippyMap = url;
		XQt_MakeSharedCurrent();
		GUI_SetFontSizes(size);
		WED_Document::WriteGlobalPrefs();
	}
};

// How long actions take, in times that of a fixed piece of work of the same kind, only with Qt. So it doesn't matter how fast the machine is just now.
// An action may take 1.6 times as long as "usual". Other compilers get twice that, as their code may differ.
// Accessibility is off meanwhile. On Windows any program that looks at our windows turns it on, and a tree of Qt then makes a list of all that is selected,
// at each change of that: 27 ms for 50000 rows.
struct Timing {
	std::function<double(void)>	measure;			// does that work. ms
	std::function<void(void)>	draw;				// what still belongs to each action
	string						title;
	double						unit;
	map<string, double>			best, limit;
	bool						accessible = false;	// it was on

	Timing(std::function<double(void)> m, const string& t, std::function<void(void)> d = [] { }) : measure(m), draw(d), title(t)
	{
		NotAccessible();
		unit = measure();
	}
	~Timing()		{ if (accessible) QAccessible::setActive(true); }
	void		NotAccessible(void)
	{
		if (!QAccessible::isActive()) return;
		accessible = true;
		QAccessible::setActive(false);
	}
	void		Time(const string& what, double usual, std::function<void(void)> f)
	{
		NotAccessible();								// each time, as it can come back
		QElapsedTimer clock;
		clock.start();
		f();
		const double work = clock.nsecsElapsed() / 1e6;
		draw();
		const double all = clock.nsecsElapsed() / 1e6, before = unit;
		unit = measure();
		const double times = all / min(before, unit);
		fprintf(stderr, "TIME   : %6.1f ms, %.1f of them to draw, %.2f times the measure (%.1f ms): %s, %s\n", all, all - work, times, min(before, unit), what.c_str(), title.c_str());
		best[what] = best.count(what) ? min(best[what], times) : times;
		limit[what] = max(usual, 1.0) * 1.6 * (qEnvironmentVariableIsSet("CI") ? 2 : 1);
	}
	QStringList	Slow(void) const
	{
		QStringList all;
		for (auto& [what, times] : best) if (times > limit.at(what)) all << QString("%1: %2 times the measure, not %3").arg(QString::fromStdString(what)).arg(times).arg(limit.at(what));
		return all;
	}
	// Again if something was slow: it can be the machine. A laptop's processor ran at 1 GHz instead of 4 for 0.2 to 0.5 s now and then, and the
	// measures before and after such an action know nothing of it. Three times in a row that hit the same action, so each round starts later.
	bool		Again(int round) const
	{
		if (round && (round == 8 || Slow().isEmpty())) return false;
		QThread::msleep(200 * round);
		return true;
	}
};

struct Paints : public QObject {					// Qt sends them to an OpenGL widget only if its own picture is out of date
	int		count = 0;
	QRect	all_of;									// if set, only those that draw all of this. A scroll bar that fades draws its own strip.
	bool	eventFilter(QObject *, QEvent * e) override
	{
		if (e->type() == QEvent::Paint && (all_of.isNull() || QRegion(all_of).subtracted(static_cast<QPaintEvent *>(e)->region()).isEmpty())) ++count;
		return false;
	}
};

#if LIN
// How often something has read the list of files in a folder: that is how WED looks for a file in other upper and lower case
struct FolderReads {
	int				fd = inotify_init1(IN_NONBLOCK);
	QByteArray		error;							// why it can't count, else empty

	explicit FolderReads(const QString& folder)
	{
		if (fd < 0)
			error = QByteArray("inotify_init1: ") + strerror(errno) + (errno == EMFILE ? ". All programs of the user share fs.inotify.max_user_instances" : "");
		else if (inotify_add_watch(fd, qPrintable(folder), IN_OPEN | IN_CLOSE_NOWRITE | IN_ONLYDIR) < 0)		// closing too: of several equal events in a row Linux keeps one
			error = QByteArray("inotify_add_watch: ") + strerror(errno);
	}
	~FolderReads()		{ if (fd >= 0) close(fd); }
	int				Count(void)						// since the last call
	{
		alignas(inotify_event) char events[65536];
		int count = 0;
		for (ssize_t size; (size = read(fd, events, sizeof(events))) > 0; )
			for (const char * at = events; at < events + size; at += sizeof(inotify_event) + ((const inotify_event *) at)->len)
			{
				const inotify_event * e = (const inotify_event *) at;
				count += (e->mask & IN_OPEN) && (e->mask & IN_ISDIR) && !e->len;
			}
		return count;
	}
};
#endif

// Another scenery pack with a library, as long as this exists
struct ExtraLibrary {
	QDir			dir;

	ExtraLibrary(std::initializer_list<pair<const char *, QByteArray> > files, const char * folder = "Custom Scenery/ExtraLib") :
		dir(sScratch + "/xp/" + folder)
	{
		dir.mkpath(".");
		for (auto& f : files)
		{
			QFile file(dir.filePath(f.first));
			if (file.open(QIODevice::WriteOnly)) file.write(f.second);
		}
		gPackageMgr->Rescan(true);
	}
	~ExtraLibrary()		{ dir.removeRecursively(); gPackageMgr->Rescan(true); }
};

// The texture editor in a window of its own, with an orthophoto that has a texture, and the vertex tool
struct TextureWindow {
	ExtraLibrary			extra;
	Doc						doc;
	QWidget					window;
	QPushButton *			away;
	WED_TextureEditor *		editor;
	QOpenGLWidget *			canvas = nullptr;
	Paints					paints;

	explicit TextureWindow(std::function<Doc(void)> open) :
		extra({
			{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/t/photo.pol photo.pol\nEXPORT test/t/lost.pol lost.pol\nEXPORT test/t/plain.pol plain.pol\n" },
			{ "photo.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP photo.png\nSCALE 10 10\n#subtex 0 0 0.5 0.5\n" },
			{ "plain.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP photo.png\nSCALE 10 10\n" },
			{ "lost.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP nowhere.png\nSCALE 10 10\n" } }),
		doc((WriteTexture(), open())), away(new QPushButton("Away")), editor(new WED_TextureEditor(doc.d->GetArchive(), doc.d))
	{
		QVBoxLayout * column = new QVBoxLayout(&window);
		column->addWidget(away);
		column->addWidget(editor);
		canvas = editor->findChild<QOpenGLWidget *>();
		canvas->installEventFilter(&paints);
		window.resize(520, 440);
	}
	void	WriteTexture(void) const								// isn't square
	{
		QImage image(128, 64, QImage::Format_RGB32);
		image.fill(Color());
		if (!image.save(extra.dir.filePath("photo.png"))) qFatal("no texture");
	}
	static QColor	Color(void)			{ return QColor(200, 80, 40); }
	static bool		IsPhoto(const QColor& c)	{ return abs(c.red() - 200) + abs(c.green() - 80) + abs(c.blue() - 40) < 20; }		// it can be compressed
	static string	Photo(const char * name, const char * resource, double low, double high, double lon = -71.02, bool bounds = false)		// bounds: the ones of the texture too, so it is draped automatically
	{
		Json::Value photo, ring;
		photo["class"] = "WED_DrapedOrthophoto";
		photo["props"]["hierarchy.name"] = name;
		photo["props"]["draped_orthophoto.resource"] = resource;
		if (bounds)
			for (const char * side : { "top", "right", "bottom", "left" }) photo["props"][string("draped_orthophoto.tex_") + side] = side[0] == 't' || side[0] == 'r' ? high : low;
		ring["class"] = "WED_Ring";
		for (int n = 0; n < 4; ++n)
		{
			Json::Value p;
			const bool east = n == 1 || n == 2, north = n > 1;
			p["class"] = "WED_TextureNode";
			p["props"]["point.latitude"] = 42.01 + north * 0.01;
			p["props"]["point.longitude"] = lon + east * 0.01;
			p["props"]["texture_node.s"] = east ? high : low;
			p["props"]["texture_node.t"] = north ? high : low;
			ring["children"].append(p);
		}
		photo["children"].append(ring);
		Json::Value all;
		all.append(photo);
		return all.toStyledString();
	}
	QToolButton *	Tool(const char * name) const
	{
		for (QToolButton * b : editor->findChildren<QToolButton *>()) if (b->text() == name) return b;
		return nullptr;
	}
	QPoint	UV(double s, double t) const								// where the window shows it, if it shows all from 0 to 1
	{
		const double side = qMin(canvas->width(), canvas->height());
		return canvas->mapTo(&window, QPointF(canvas->width() / 2.0 + (s - 0.5) * side, canvas->height() / 2.0 - (t - 0.5) * side)).toPoint();
	}
	QColor	At(double s, double t) const
	{
		const QImage image = canvas->grabFramebuffer();
		const QPointF p = canvas->mapFrom(&window, QPointF(UV(s, t))) * canvas->devicePixelRatioF();
		return image.pixelColor(p.toPoint());
	}
	void	Press(const QPoint& at, Qt::MouseButton b = Qt::LeftButton)		{ QTest::mousePress(window.windowHandle(), b, Qt::NoModifier, at); }
	void	Release(const QPoint& at, Qt::MouseButton b = Qt::LeftButton)	{ QTest::mouseRelease(window.windowHandle(), b, Qt::NoModifier, at); }
	void	Move(const QPoint& from, const QPoint& to)
	{
		for (int n = 1; n <= 4; ++n) QTest::mouseMove(window.windowHandle(), from + (to - from) * n / 4);
	}
	void	Drag(const QPoint& from, const QPoint& to, Qt::MouseButton b = Qt::LeftButton)
	{
		Press(from, b);
		Move(from, to);
		Release(to, b);
	}
	QString	Hint(void) const
	{
		QLabel * hint = editor->findChild<QLabel *>("hint");
		return hint->isVisible() ? hint->text() : QString();
	}
};

// The properties panel of a document
struct Properties : public CellEditors {
	Doc						doc;
	QPointer<QDockWidget>	dock;
	QTabBar *				mode = nullptr;
	WED_TextureEditor *		texture = nullptr;
	WED_PropertyModel *		model = nullptr;

	explicit Properties(const Doc& d) : doc(d)	{ In(ImplOf(d.w)->findChild<QDockWidget *>("properties")); }
	bool		IsRight(void) const								// filled for what is selected now
	{
		QWidget view;
		WED_PropertyModel now(doc.d->GetArchive(), doc.d, &view);
		now.Fill();
		if (now.rowCount() != model->rowCount() || now.columnCount() != model->columnCount()) return false;
		for (int n = 0; n < now.rowCount(); ++n) if (now.GetName(n) != model->GetName(n)) return false;
		for (int n = 0; n < now.columnCount(); ++n) if (now.GetID(n) != model->GetID(n)) return false;
		return true;
	}
	QModelIndex	Find(const char * thing, const string& name) const	{ return model->Find(doc.Find(thing)->GetID(), name); }
	void		Click(const char * thing, const string& name, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::mouseClick(Window(), Qt::LeftButton, m, At(Find(thing, name))); }
	void		Mode(int n) const
	{
		if (mode->rect().contains(mode->tabRect(n)))	QTest::mouseClick(mode->window()->windowHandle(), Qt::LeftButton, Qt::NoModifier, mode->mapTo(mode->window(), mode->tabRect(n).center()));
		else											mode->setCurrentIndex(n);		// one would have to scroll there
	}
	QLineEdit *	Field(void) const			{ return qobject_cast<QLineEdit *>(WED_GetCellEditor(table)); }
	bool		Type(const char * thing, const string& name, const char * text) const		// opens the field, and leaves it open
	{
		QTest::qWait(10);									// a table that was just filled has the places of its rows only then
		Click(thing, name);
		if (!Field()) return false;
		Field()->selectAll();
		for (const char * c = text; *c; ++c) QTest::keyClick(Window(), *c);
		return Field() && Field()->text() == text;
	}
	string		Current(void) const			// "thing: property"
	{
		const QModelIndex at = table->currentIndex();
		return at.isValid() ? model->headerData(at.column(), Qt::Horizontal, Qt::DisplayRole).toString().toStdString() + ": " + model->GetName(at.row()) : string();
	}
	// Opens the field with all of its text selected
	void		Edit(const char * thing, const string& name) const
	{
		QTRY_VERIFY(IsRight());
		QVERIFY(Find(thing, name).isValid());
		QTest::qWait(10);									// see Type
		Click(thing, name);
		QVERIFY(Field());
		Field()->selectAll();
	}
	// Gives a cell this value as a user does: a word or a number, yes/no, or a list of choices
	void		Set(const char * thing, const string& name, const QVariant& value) const
	{
		QTRY_VERIFY(IsRight());
		const QModelIndex at = Find(thing, name);
		QVERIFY(at.isValid());
		const QVariant tick = at.data(Qt::CheckStateRole);
		KeepPopup keep;
		QVERIFY(LayOut());
		if (!tick.isValid() || (tick.toInt() == Qt::Checked) != value.toBool()) Click(thing, name);
		if (tick.isValid()) return;
		const QStringList choices = value.toStringList();
		if (Field())
		{
			Field()->selectAll();
			for (QChar c : value.toString()) qt_handleKeyEvent(Window(), QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString(c));
			QTest::keyClick(Window(), Qt::Key_Return);
		}
		else if (Box())
		{
			QVERIFY(Lists([] { }));
			const int row = Box()->findText(choices.value(0));
			QVERIFY(row >= 0);
			Pick(row);
		}
		else if (Sign())
		{
			QVERIFY(Pops([] { }));
			for (int n = 0; n < 5; ++n) ListKey(Qt::Key_Backspace);
			ListKey(value.toString().contains("@Y") ? Qt::Key_Y : Qt::Key_L, Qt::AltModifier);
			TypeSign(QByteArray(1, value.toString().back().toLatin1()).constData());
			ListKey(Qt::Key_Return);
		}
		else
		{
			QVERIFY(Pops([] { }) && Ticks());
			for (int n = 0; n < Ticks()->count(); ++n)
			{
				const QByteArray choice = Ticks()->item(n)->text().toUtf8();
				if ((Ticks()->item(n)->checkState() == Qt::Checked) != choices.contains(choice)) Tick(choice.constData());
			}
			ListKey(Qt::Key_Return);
		}
		QVERIFY(IsClosed());
	}
protected:
	Properties(void) { }
	void		In(QDockWidget * d)
	{
		dock = d;
		mode = dock->findChild<QTabBar *>("mode");
		for (QWidget * w : dock->findChildren<QWidget *>())
		{
			if (!table) table = dynamic_cast<WED_PropertyView *>(w);
			if (!texture) texture = dynamic_cast<WED_TextureEditor *>(w);
		}
		model = static_cast<WED_PropertyModel *>(table->model());
	}
};

// One in a window of its own. Its parent takes all commands, unless a test says otherwise.
struct PropertyPanel : public Properties {
	struct Commands : public GUI_Commander {
		Commands(void) : GUI_Commander(nullptr) { }
		int		HandleCommand(int command) override
		{
			all.push_back(command);
			if (on_command) on_command(command);
			return takes;
		}
		int		CanHandleCommand(int, string&, int&) override	{ return can; }
		vector<int>							all;
		std::function<void(int command)>	on_command;
		int									can = 1, takes = 1;
	};
	Commands				commands;
	TestWindow *			window;
	WED_PropertyPanel *		panel;
	int						resets = 0;

	explicit PropertyPanel(const Doc& d, int start = tab_Selection)
	{
		doc = d;
		const int bounds[4] = { 50, 50, 850, 650 };
		window = new TestWindow(bounds);
		panel = new WED_PropertyPanel(window, &commands, d.d->GetArchive(), d.d, start, 0);
		In(ImplOf(window)->findChild<QDockWidget *>("properties"));
		QObject::connect(model, &QAbstractItemModel::modelReset, table, [this] { ++resets; });
	}
	~PropertyPanel()
	{
		delete panel;
		delete window;
	}
};

inline string	NewPackage(void)
{
	string name;
	gPackageMgr->GetNthPackageName(gPackageMgr->CreateNewCustomPackage(), name);
	return name;
}

// The start window
struct Start {
	XWinQtImpl *		im;
	QPushButton *		choose_first = Find<QPushButton>("choose_first");
	QPushButton *		choose_folder = Find<QPushButton>("choose_folder");
	QPushButton *		new_package = Find<QPushButton>("new_package");
	QPushButton *		open_package = Find<QPushButton>("open_package");
	QLabel *			folder = Find<QLabel>("folder");
	QLabel *			text = Find<QLabel>("text");
	QTreeView *			list = Find<QTreeView>("packages");

	explicit Start(XWin * w) : im(ImplOf(w))
	{
		list->setStyleSheet("activate-on-singleclick: 0");		// whatever the desktop is set to
		Front();
	}
	template<class T> T *	Find(const char * name) const
	{
		T * found = im->findChild<T *>(name);
		if (!found) qFatal("the start window has no %s", name);
		return found;
	}
	void		Front(void) const
	{
		QCoreApplication::processEvents();		// Windows may have said more than Qt has read yet. If a document has just closed, all this still shows the state before it opened.
		if (QGuiApplication::focusWindow() != im->windowHandle())		// else KWin can take the focus away from it on X11
		{
			im->raise();
			im->activateWindow();
		}
		QVERIFY(QTest::qWaitForWindowActive(im->windowHandle()));
		QTRY_COMPARE(QApplication::activeWindow(), im);
	}
	int			Row(const string& name) const
	{
		for (int row = 0; row < list->model()->rowCount(); ++row)
			if (list->model()->index(row, 0).data().toString().toStdString() == name) return row;
		return -1;
	}
	QStringList	Names(void) const
	{
		QStringList names;
		for (int row = 0; row < list->model()->rowCount(); ++row) names << list->model()->index(row, 0).data().toString();
		return names;
	}
	QString		State(const string& name) const		{ return list->model()->index(Row(name), 2).data().toString(); }
	string		Selected(void) const
	{
		const QModelIndexList rows = list->selectionModel()->selectedRows();
		return rows.isEmpty() ? string() : rows[0].data().toString().toStdString();
	}
	QString		Path(const string& name) const		{ return QString::fromStdString(gPackageMgr->ComputePath(name, "")); }
	bool		IsFolder(const string& name) const	{ return QFileInfo(Path(name)).isDir(); }
	QPoint		At(const string& name, int column = 0) const
	{
		const QModelIndex at = list->model()->index(Row(name), column);
		list->scrollTo(at);
		return list->visualRect(at).center();
	}
	void		Pick(const string& name) const		{ QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, At(name)); }
	void		DoubleClick(const string& name) const	// the event loop runs between the clicks, as with a real mouse
	{
		const QPoint at = At(name);
		QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTest::qWait(30);
		QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	}
	void		StartEdit(const string& name) const		// a click on the selected row would hold F2 back
	{
		if (Selected() != name) Pick(name);
		QTest::keyClick(list, APL ? Qt::Key_Return : Qt::Key_F2);
	}
	QLineEdit *	Editor(void) const					// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : list->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	void		Rename(const string& name, const string& to) const
	{
		StartEdit(name);
		QVERIFY(Editor());
		Editor()->setText(QString::fromStdString(to));
		QTest::keyClick(Editor(), Qt::Key_Return);
	}
};

// Another X-Plane folder. The one from before comes back at its end.
struct OtherFolder {
	QTemporaryDir	dir;
	string			home;

	OtherFolder()
	{
		gPackageMgr->GetXPlaneFolder(home);
		const QDir root(dir.path());
		root.mkpath("Custom Scenery/Other one");
		root.mkpath("Resources/default scenery");
		QFile log(root.filePath("Log.txt"));
		if (log.open(QIODevice::WriteOnly)) log.write("X-Plane 12.3.4 (build 1)\n");
	}
	~OtherFolder()
	{
		WED_Document::TryCloseAll();
		gPackageMgr->SetXPlaneFolder(home);
	}
};

#if !IBM
inline int			sDiskFull = 0;				// how often a write has failed
inline bool			sFullForAMoment = false;
inline std::function<void()>	sWhileSaving;	// called when the first write fails, so in the middle of saving. May read files, not write any.

// Saving fails while this exists. Only call WED meanwhile, no event loop: the limits are for the whole program.
struct FailingDisk {
	bool			root = false;				// this user can write everywhere
	rlimit			size, open;
	FILE *			log = gLogFile;
	std::map<QString, QFile::Permissions>	before;

	FailingDisk(const QString& how, const QStringList& folders)
	{
		getrlimit(RLIMIT_FSIZE, &size);
		getrlimit(RLIMIT_NOFILE, &open);
		gLogFile = nullptr;						// the limit is for this file too
		sDiskFull = 0;
		rlimit less = size;
		less.rlim_cur = how == "full" ? 0 : 2000;
		sFullForAMoment = how == "full for a moment";
		signal(SIGXFSZ, [](int)					// comes from inside of write()
		{
			if (++sDiskFull == 1 && sWhileSaving) sWhileSaving();
			if (!sFullForAMoment) return;
			rlimit l;
			getrlimit(RLIMIT_FSIZE, &l);
			l.rlim_cur = l.rlim_max;
			setrlimit(RLIMIT_FSIZE, &l);
		});
		if (how.startsWith("full"))			setrlimit(RLIMIT_FSIZE, &less);
		if (how == "can't open")
		{
			less = open;
			less.rlim_cur = dup(0);				// the next free number
			::close(less.rlim_cur);
			setrlimit(RLIMIT_NOFILE, &less);
		}
		if (how.contains("read-only"))
			for (const QString& folder : folders)
			{
				if (how == "read-only") for (const QFileInfo& f : QDir(folder).entryInfoList(QDir::Files)) Protect(f.filePath(), QFile::ReadOwner);
				Protect(folder, QFile::ReadOwner | QFile::ExeOwner);
				root = root || QFileInfo(folder).isWritable();
			}
	}
	void	Protect(const QString& path, QFile::Permissions p)
	{
		before[path] = QFile::permissions(path);
		QFile::setPermissions(path, p);
	}
	~FailingDisk()
	{
		setrlimit(RLIMIT_FSIZE, &size);
		setrlimit(RLIMIT_NOFILE, &open);
		signal(SIGXFSZ, SIG_DFL);
		sWhileSaving = nullptr;
		gLogFile = log;
		for (auto& b : before) QFile::setPermissions(b.first, b.second);		// the folder comes first
	}
};
#endif

#if IBM
// As long as this exists, no other handle can read or write the bytes from there on. WED's reads and writes fail then, though it can open the file.
struct LockedBytes {
	HANDLE		file;
	OVERLAPPED	from = { };
	bool		locked;

	LockedBytes(const QString& path, DWORD first) :
		file(CreateFileW((const wchar_t *) path.utf16(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr))
	{
		from.Offset = first;
		locked = LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1 << 30, 0, &from);
	}
	~LockedBytes()		{ CloseHandle(file); }
};

// Another program that uses the file, and lets others only do what's in share
struct HeldFile {
	HANDLE		file;

	HeldFile(const QString& path, DWORD share) : file(CreateFileW((const wchar_t *) path.utf16(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr)) { }
	~HeldFile()			{ Release(); }
	bool	Works(void) const	{ return file != INVALID_HANDLE_VALUE; }
	void	Release(void)
	{
		if (Works()) CloseHandle(file);
		file = INVALID_HANDLE_VALUE;
	}
};
#endif

inline const char * const	kNewFile = "earth.wed.~wn", * const kOldFile = "earth.wed.~wo";		// only there while WED saves

inline bool	RunIcacls(const QStringList& args, QString * said = nullptr)		// permissions on Windows
{
	QProcess icacls;
	icacls.start("icacls", args);
	const bool ok = icacls.waitForFinished(10000) && icacls.exitStatus() == QProcess::NormalExit && icacls.exitCode() == 0;
	if (said) *said = QString::fromLocal8Bit(icacls.readAllStandardOutput());
	return ok;
}

// No new files in a folder while this exists, but those that are there can be changed
struct NoNewFiles {
	QString		folder;

	explicit NoNewFiles(const QString& f) : folder(f)
	{
#if IBM
		RunIcacls({ QDir::toNativeSeparators(folder), "/deny", "*S-1-1-0:(WD)" });
#else
		QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);
#endif
	}
	~NoNewFiles()
	{
#if IBM
		RunIcacls({ QDir::toNativeSeparators(folder), "/remove:d", "*S-1-1-0" });
#else
		QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
#endif
	}
	bool	Works(void) const
	{
		QFile f(folder + "/try.txt");
		if (!f.open(QIODevice::WriteOnly)) return true;
		f.remove();
		return false;
	}
};

inline std::function<void()>	sWhileWriting;		// called by a SaveHook, so in the middle of saving

// An object that takes part in the saving. In the file it's a group.
struct SaveHook : public WED_Group {
	SaveHook(WED_Archive * a) : WED_Group(a, a->NewID()) { }
	void	AddExtraXML(WED_XMLElement * e) override
	{
		WED_Group::AddExtraXML(e);
		if (sWhileWriting) sWhileWriting();
	}
	static void	AddTo(WED_Document * d)
	{
		WED_Thing * world = WED_GetWorld(d);
		world->StartCommand("Add a hook");
		SaveHook * hook = new SaveHook(world->GetArchive());
		hook->PostCtor();
		hook->SetName("Hook");
		hook->SetParent(world, world->CountChildren());
		world->CommitCommand();
	}
};

#define NEED_SCREEN(w, h) \
	do { const QSize has = QGuiApplication::primaryScreen()->availableGeometry().size(); \
		 if (has.width() < w || has.height() < h) \
			QSKIP(qPrintable(QString("NOT TESTED: the screen has room for %1 x %2, this needs %3 x %4").arg(has.width()).arg(has.height()).arg(w).arg(h))); } while (0)

// A binary DSF of its parts, so that each can be wrong. Numbers are little-endian, as on all platforms of WED.
template <class... T> QByteArray Packed(T... numbers)
{
	QByteArray all;
	(all.append((const char *) &numbers, sizeof(numbers)), ...);
	return all;
}

class RunningWEDTests : public QObject {
	Q_OBJECT

	typedef std::filesystem::path	Path;

	QTimer			mWatchdog;
	WED_StartWindow *	mStart = nullptr;
	set<Path>		mScenery;				// what is in Custom Scenery at the start
	int				mFailed = 0;
#if APL
	std::optional<QMacAutoReleasePool>	mPool;		// for each row. AppKit has one for each event, and all tests run in the same event: closed windows would stay to the end
#endif

	// The one that RunWED made, wherever WED's own is now: tests change that. Empty if a link would lead out of it.
	static Path	CustomScenery(void)
	{
		std::error_code err;
		const Path scratch = std::filesystem::canonical(sScratch.toStdU16String(), err);
		if (err) return Path();
		const Path folder = std::filesystem::canonical(scratch / "xp" / "Custom Scenery", err);
		return !err && folder == scratch / "xp" / "Custom Scenery" ? folder : Path();
	}
	static set<Path>	InCustomScenery(void)
	{
		set<Path> all;
		std::error_code err;
		for (const auto& f : std::filesystem::directory_iterator(CustomScenery(), err)) all.insert(f.path().filename());
		return all;
	}
	void	DeleteNewScenery(void);

	// For documents without a place of their own. Else they take that of the last one saved, so of another test, and it often fills the
	// screen: slow to draw without a graphics card. 0: as if WED has never saved one.
	static void	SetDefaultWindow(int w, int h)
	{
		const pair<const char *, int> prefs[] = { { "x_loc", 100 }, { "y_loc", 100 }, { "width", w }, { "height", h }, { "maximized", 0 },
			{ "main_split", w ? w / 5 : -1 }, { "main_split2", w ? w * 2 / 3 : -1 }, { "prop_split", h ? h / 2 : -1 }, { "prev_split", h ? h / 3 : -1 } };		// -1: the usual one
		for (auto& p : prefs) GUI_SetPrefString("doc_prefs", (string("window/") + p.first).c_str(), to_string(p.second).c_str());
		XQt_MakeSharedCurrent();				// it makes the fonts anew
		WED_Document::ReadGlobalPrefs();
	}

	Doc		NewDoc(void)
	{
		const Spent spent("NewDoc");
		Doc doc;
		gPackageMgr->Rescan();
		doc.name = NewPackage();
		gPackageMgr->Rescan();
		Open(doc);
		// It takes the last saved view, which can be so wide that points 60 pixels apart are the same one
		if (doc.w) doc.w->GetMapPane()->GetMap()->ZoomShowArea(-10, -10, 10, 10);
		return doc;
	}

	void	Open(Doc& doc)
	{
		mStart->OpenPackage(doc.name);
		for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
		{
			WED_Document * d; WED_DocumentWindow * w; string package;
			WED_StartWindow::GetNthOpenDocument(n, d, w, package);
			if (package == doc.name) { doc.d = d; doc.w = w; }
		}
		if (doc.w) Front(doc);
	}

	// Only makes sure that the document has the keyboard, and asks for it if need be. So it doesn't show that WED itself has activated the window.
	void	Front(const Doc& doc)
	{
		const Spent spent("Front");
		XWinQtImpl * im = ImplOf(doc.w);
		if (im->isMinimized()) im->setWindowState(im->windowState() & ~Qt::WindowMinimized);		// some window managers do that to it with its dialog
		const bool wayland = QGuiApplication::platformName() == "wayland";
		Paints paints;
		im->content->installEventFilter(&paints);
		if (!HasFocus(im)) im->raise();
		if (wayland) WaitForCompositor();								// under load KWin can say nothing for 13 s when the first windows open
		QTRY_VERIFY2(HasFocus(im) || AskForFocus(im), qPrintable(WhoHasFocus()));
		QTRY_VERIFY(im->ready && (QApplication::activeWindow() == im || AskForFocus(im)));		// a floating panel can become active after it
		// On Wayland Qt sleeps before each frame until KWin has shown the last one, 1/60 s. A window that has just opened has drawn by now, so one more would only cost that.
		if (!wayland || !paints.count || DrawnAt(*doc.w) == std::chrono::steady_clock::time_point()) WaitForFrame(doc);
		QTRY_VERIFY(QApplication::activeWindow() == im || AskForFocus(im));		// on X11 KWin can carry out late what Qt has asked for a dialog that opened just before
		QVERIFY(doc.w->IsFocusedChain());								// WED's own focus, which the keys follow
	}

	// For Qt a floating panel is also active while its window is, and on Wayland and Windows the other way round
	static bool	HasFocus(QWidget * window) { return QGuiApplication::focusWindow() == window->windowHandle(); }

	static QString	WhatIsOpen(void)				// for whoever can't look at the screen
	{
		auto name = [](const QWidget * w) { return w ? QString("%1 \"%2\"").arg(w->metaObject()->className(), w->objectName()) : QString("none"); };
		return QString("%1; widget with the focus: %2, popup: %3, modal: %4").arg(WhoHasFocus(), name(QApplication::focusWidget()), name(QApplication::activePopupWidget()),
			name(QApplication::activeModalWidget()));
	}
	static QString	WhoHasFocus(void)
	{
		QString all = "focus: " + (QGuiApplication::focusWindow() ? QGuiApplication::focusWindow()->title() : QString("no window")) + "; there are";
		for (QWindow * w : QGuiApplication::topLevelWindows())
			if (w->isVisible()) all += QString(" \"%1\" (%2%3)").arg(w->title(), w->isExposed() ? "" : "not exposed ", QDebug::toString(w->windowStates()));
		return all;
	}

	// For use in QTRY_VERIFY. Not each time it looks: a new request makes the last one void on Wayland, so if they come faster than KWin answers,
	// it carries out none.
	static bool	AskForFocus(QWidget * window)
	{
		static QElapsedTimer last;
		static QPointer<QWidget> asked;
		if (asked == window && last.isValid() && !last.hasExpired(250)) return false;
		window->activateWindow();
		asked = window;
		last.start();
		return false;
	}

	// Most systems activate a new window, but some time after it is there. If that comes only once the test has hidden or deleted it again, none is
	// active. On Wayland it stayed so for Qt although KWin had given the focus back, until RepairFocus in XQtApp.qt.cpp.
	static void	WaitForSystem(QWidget * window)
	{
		(void) QTest::qWaitFor([&] { return HasFocus(window); }, 1000);			// not all systems do
	}

	// Until nothing has drawn for so many ms. False if that never comes: then the counts say nothing about what the test does next.
	[[nodiscard]] static bool	WaitUntilStill(std::initializer_list<Paints *> all, int quiet = 100)
	{
		return QTest::qWaitFor([&]
		{
			for (Paints * p : all) p->count = 0;
			QTest::qWait(quiet);
			return std::none_of(all.begin(), all.end(), [](Paints * p) { return p->count; });
		});
	}

	static void	WaitForFrame(const Doc& doc)		// that shows what is there now
	{
		Paints paints;
		QWidget * content = ImplOf(doc.w)->content;
		content->installEventFilter(&paints);
		content->update();
		QVERIFY(QTest::qWaitFor([&] { return paints.count > 0; }));
	}
	[[nodiscard]] static bool	SystemHasAnswered(const Doc& doc, int ms);
	void	WaitUntilOpened(const Doc& doc);

	// An airport with a bit of everything that the tests need
	void	Fill(const Doc& doc)
	{
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		auto shape = [](const char * name, const char * cls, const char * ring, const char * node, double lat, double lon)
		{
			Json::Value v, r;
			v["class"] = cls;
			v["props"]["hierarchy.name"] = name;
			r["class"] = ring;
			if (string(ring) == "WED_AirportChain") r["extra"]["closed"] = true;
			for (int n = 0; n < 4; ++n)
			{
				Json::Value p;
				p["class"] = node;
				p["props"]["point.latitude"] = lat + (n / 2) * 0.001;
				p["props"]["point.longitude"] = lon + (n == 1 || n == 2) * 0.001;
				r["children"].append(p);
			}
			v["children"].append(r);
			return v;
		};
		Json::Value all, tower;
		all.append(shape("Taxi", "WED_Taxiway", "WED_AirportChain", "WED_AirportNode", 42.0, -71.0));
		all.append(shape("Hangar", "WED_FacadePlacement", "WED_FacadeRing", "WED_FacadeNode", 42.002, -71.0));
		tower["class"] = "WED_TowerViewpoint";
		tower["props"]["hierarchy.name"] = "Tower";
		tower["props"]["point.latitude"] = 42.004;
		tower["props"]["point.longitude"] = -71.0;
		all.append(tower);

		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		apt->StartCommand("Fill");
		bool ok = WED_MCP_InjectObjects(apt, 0, all, refs, ids, err);
		if (ok) apt->CommitCommand(); else apt->AbortCommand();
		QVERIFY2(ok, (err.code + ": " + err.message).c_str());
		WaitForFrame(doc);
	}

	// Gives the airport this ID and no codes of its own, and selects it
	void	SelectAirport(const Doc& doc, const string& id)
	{
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		for (int key : { wed_AddMetaDataICAO, wed_AddMetaDataFAA, wed_AddMetaDataLocal }) QVERIFY(!apt->ContainsMetaDataKey(key));
		apt->StartOperation("Select");
		apt->SetICAO(id);
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
	}
#define SELECT_AIRPORT(doc, id)	do { SelectAirport(doc, id); if (QTest::currentTestFailed()) return; } while (0)

	static void	CloseExtraWindows(const vector<XWinQtImpl *>& keep)
	{
		if (QWidget * p = QApplication::activePopupWidget()) p->close();
		for (XWinQtImpl * im : Windows())
			if (std::find(keep.begin(), keep.end(), im) == keep.end() && im->owner)
			{
				if (GUI_Destroyable * d = dynamic_cast<GUI_Destroyable *>(im->owner)) d->AsyncDestroy();
				else if (!dynamic_cast<WED_DocumentWindow *>(im->owner)) im->hide();
			}
		while (QDialog * d = AnyDialog()) delete d;
	}

	static QString	Backup(string file)			{ return QString::fromStdString(file.insert(file.size() - 4, ".bak")); }
	static QByteArray	ReadAll(const string& path)
	{
		QFile f(QString::fromStdString(path));
		return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
	}
	static void	CutFile(const string& path);		// in the middle, as after a full disk
	static map<QString, QByteArray>	Files(const QString& folder)
	{
		map<QString, QByteArray> all;
		for (const QString& f : QDir(folder).entryList(QDir::Files | QDir::Hidden)) all[f] = ReadAll((folder + "/" + f).toStdString());
		return all;
	}
	static int	CountUndos(const Doc& doc)
	{
		vector<string> names;
		doc.d->GetUndoMgr()->GetUndoNames(names);
		return names.size();
	}

	void	CloseAll(void)
	{
		const Spent spent("CloseAll");
		sSaveAnswers.clear();
		WED_Document::TryCloseAll();
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 0);
	}
	void	EveryShortcut(const Doc& doc);

	// If this starts a drag, Qt on Windows waits in GetMessage for a WM_MOUSEMOVE of this window, and until then no Qt timer runs. Where
	// nobody moves a real mouse, as in CI, that is forever. This one has no button, so the drag ends at once.
	static void	Move(QWindow * win, QPoint to)
	{
		QTest::mouseMove(win, to);
#if IBM
		QPoint p = QHighDpi::toNativeLocalPosition(to, win);
		PostMessageW((HWND) win->winId(), WM_MOUSEMOVE, 0, MAKELPARAM(p.x(), p.y()));
#endif
	}

	// Press, move and release, or only press and release. Everything after the press comes from timers, as it may start a nested
	// event loop. A popup that is left over gets closed.
	void	Gesture(const Doc& doc, QPoint from, QPoint to, bool escape, int delay = -1)		// delay: for Qt's clock, as in QTest
	{
		QPointer<QWindow> win = doc.Window();
		QTest::mouseMove(win, from);
		QTest::qWait(20);
		// One step every 30 ms, once the press has arrived. Each plans the next one first, as it may start a nested loop itself.
		struct Steps {
			std::function<void()>	next;
			int						n = 0;
			bool					over = false;
			std::weak_ptr<Steps>	self;
		};
		auto steps = std::make_shared<Steps>();
		steps->self = steps;
		const int moves = from != to ? 4 : 0, last = moves + 2;
		steps->next = [=, st = steps.get()]
		{
			std::shared_ptr<Steps> keep = st->self.lock();
			if (!keep || st->over || !win) return;
			Later(30, [keep] { keep->next(); });
			if (st->n == 0 && !XWin::IsBusy() && !QGuiApplication::mouseButtons()) return;		// a panel of Qt doesn't make WED busy
			int n = ++st->n;
			if (n <= moves)						Move(win, from + (to - from) * n / 4);
			else if (n == moves + 1 && escape)	QTest::keyClick(win, Qt::Key_Escape);
			else if (n == last)					QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, to, delay);
			else if (n > last)
				if (QWidget * p = QApplication::activePopupWidget()) QTest::keyClick(p, Qt::Key_Escape);
		};
		steps->next();
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, from, delay);
		bool done = QTest::qWaitFor([=] { return steps->n > last + 2; });
		steps->over = true;
		QVERIFY(done);
		QVERIFY(!gApplication->IsDeferring());
		QVERIFY(!XWin::IsBusy());
	}
	void	Click(const Doc& doc, QPoint p, int delay = -1)		{ Gesture(doc, p, p, false, delay); }

	// Opens the name in the properties, with all of the text selected
	void	EditName(const Doc& doc, const char * what)
	{
		doc.Select(what);
		Properties(doc).Edit(what, "Name");
	}

	static void	RoomForMap(const Doc& doc)						// and for the options of a tool above it
	{
		for (const char * id : { "hierarchy", "properties" }) ImplOf(doc.w)->findChild<QDockWidget *>(id)->close();
	}
	static void	ChooseTool(const Doc& doc, const string& name)
	{
		WED_MapPane * pane = doc.w->GetMapPane();
		for (int n = 0; n < pane->CountTools(); ++n)
			if (pane->GetNthTool(n) && pane->GetNthTool(n)->GetToolName() == name)
			{
				pane->SetCurrentTool(n);
				return;
			}
		QFAIL(name.c_str());
	}
	static PropertyVal_t	OptionOf(const Doc& doc, const char * name)			// of the current tool
	{
		WED_MapToolNew * tool = doc.w->GetMapPane()->GetNthTool(doc.w->GetMapPane()->GetCurrentTool());
		PropertyVal_t val;
		tool->GetNthProperty(tool->FindProperty(name), val);
		return val;
	}
	// Of the current tool, in the bar at the top. The control is the check box, list, field or button. Null if it isn't there (yet).
	static QWidget *	ControlOf(const Doc& doc, const string& name)
	{
		for (QWidget * o : ImplOf(doc.w)->findChild<QToolBar *>("tool_options")->findChildren<QWidget *>())
		{
			if (!dynamic_cast<WED_ToolOption *>(o)) continue;
			const QLabel * label = o->findChild<QLabel *>();
			const QCheckBox * check = o->findChild<QCheckBox *>();
			const QString text = label ? label->text() : check ? check->text() : QString(), title = QString::fromStdString(name);
			if (text == title || text.startsWith(title + " (")) return o->layout()->itemAt(o->layout()->count() - 1)->widget();		// a unit is behind the name
		}
		return nullptr;
	}
	// Its middle in the window. Null too if it is behind ">>".
	static QPoint	FindOption(const Doc& doc, const string& name)
	{
		const QWidget * control = ControlOf(doc, name);
		return control && control->isVisible() ? control->mapTo(ImplOf(doc.w), control->rect().center()) : QPoint();
	}
	// As a user would, if it is behind ">>" in a narrow window or on a small screen
	void	ShowOption(const Doc& doc, const string& name)
	{
		const QToolButton * more = ImplOf(doc.w)->findChild<QToolBar *>("tool_options")->findChild<QToolButton *>("qt_toolbar_ext_button");
		const auto seen = [&] { return !FindOption(doc, name).isNull(); };
		if (QTest::qWaitFor(seen, 1000)) return;
		QTRY_VERIFY(seen() || more->isVisible());
		if (seen()) return;
		const int room = ImplOf(doc.w)->width(), all = ImplOf(doc.w)->findChild<QToolBar *>("tool_options")->sizeHint().width();
		QVERIFY2(room < all && room < 1400, qPrintable(QString("\"%1\" is behind \">>\", but the window is %2 wide and the options %3").arg(QString::fromStdString(name)).arg(room).arg(all)));
		ClickOn(doc, more);
		QTRY_VERIFY(seen());
		QTest::qWait(400);										// it rolls out
	}
	// With the keyboard in a field of the current tool, and all of its text selected
	void	EditOption(const Doc& doc, const string& name)
	{
		ShowOption(doc, name);
		if (QTest::currentTestFailed()) return;
		Click(doc, FindOption(doc, name));
		doc.Key(Qt::Key_A, Qt::ControlModifier);
	}
	void	EditOption(const Doc& doc)
	{
		ChooseTool(doc, "Roads");
		EditOption(doc, "Name");
	}

	static bool	SyntheticDrags(void)			// the others want a real mouse button
	{
		return QGuiApplication::platformName() == "xcb";
	}

	static string	ReadFile(const string& path)
	{
		QFile f(QString::fromStdString(path));
		return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : string();
	}
	static string	Attribute(const string& xml, const string& pref)
	{
		size_t p = xml.find("<pref name=\"" + pref + "\" value=\"");
		if (p == string::npos) return "none";
		p = xml.find("value=\"", p) + 7;
		return xml.substr(p, xml.find('"', p) - p);
	}
	// Changes prefs in the file of a closed document
	static void	SetPrefs(const string& path, const map<string, string>& prefs)
	{
		string xml = ReadFile(path);
		for (auto& p : prefs)
		{
			string old = Attribute(xml, p.first);
			if (old != "none")
			{
				string line = "<pref name=\"" + p.first + "\" value=\"" + old + "\"/>";
				xml.erase(xml.find(line), line.size());
			}
			xml.insert(xml.find("<prefs>") + 7, "\n    <pref name=\"" + p.first + "\" value=\"" + p.second + "\"/>");
		}
		QFile f(QString::fromStdString(path));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(xml.data(), xml.size());
	}
	void	Quit(void)
	{
		bool sent = false;
		ForEachKey(gApplication->GetMenus(), [&](const XMenuEntry& e)
		{
			if (e.cmd != gui_Quit || sent) return;
			sent = true;
			QTest::keyClick(QGuiApplication::focusWindow(), Qt::Key(e.key), Modifiers(e.flags));
		});
		if (!sent) CloseBox(mStart);			// the same command
	}

private Q_SLOTS:
	void initTestCase();
	void init();
	void cleanup();
	void nothingIsOpenAfterTheTest_data(); void nothingIsOpenAfterTheTest();
	void packagesAreGoneAfterTheTest_data(); void packagesAreGoneAfterTheTest();
	void nothingLeavesThisComputer();
	void metadataComesFromTheCache();
	void uploadToThisComputerTakesNoProxy();
	void uploadIsNotRedirected_data(); void uploadIsNotRedirected();
	void uploadTimeouts();
	void uploadThatCannotConnect_data(); void uploadThatCannotConnect();
	void downloadWithWrongSize();
	void fakeGateway();
	void everyShortcutWithEmptySelection();
	void everyShortcutWithWrongSelection();
	void refusedArrowsInWED();
	void previewTakesItsOwnCommands();
	void gestureLeavesNothingBehind();
	void doubleClickFinishesShape();
	void dragFromTheProperties();
	void panelFocusEndsOldEdit();
	void textFieldKeepsItsKeys();
	void textFieldGetsEditCommands();
	void menuLettersAreUnique();
	void undoFromMenuGoesToFieldFirst();
	void focusReturnsToMap();
	void otherWindowKeepsTypedOption();
	void panelsOfTwoDocuments();
	void floatingPanelEndsEditOfItsDocument();
	void closeFromPanel();
	void doubleClickOpensPackage();
	void startActivatedAfterNextDocument();
	void focusComesBackOnWayland_data(); void focusComesBackOnWayland();
	void newAndOpenButtons();
	void renamePackage();
	void doubleClickEndsRename();
	void doubleClickAfterRename_data(); void doubleClickAfterRename();
	void newFileInPackage_data(); void newFileInPackage();
	void openEndsRename_data(); void openEndsRename();
	void commandsEndRename();
	void	SavedAsBackupOnly(const Doc& doc);
	void failedOpening_data(); void failedOpening();
	void fileWithoutWorld_data(); void fileWithoutWorld();
	void revertDamagedFile_data(); void revertDamagedFile();
	void repeatedNumber_data(); void repeatedNumber();
	static string	Tree(WED_Thing * t);
	static string	Selected(const Doc& doc)
	{
		vector<ISelectable *> sel;
		WED_GetSelect(doc.d)->GetSelectionVector(sel);
		set<string> names;
		for (ISelectable * i : sel)
		{
			WED_Thing * t = dynamic_cast<WED_Thing *>(i);
			string n = "nothing";
			if (t) t->GetName(n);
			names.insert(n.compare(0, 6, "Group ") == 0 ? "new" : n);
		}
		string s;
		for (const string& n : names) s += (s.empty() ? "" : " ") + n;
		return s;
	}
	static void	SelectAll(const Doc& doc, const string& names);
	void groupNestedSelection_data(); void groupNestedSelection();
	void groupAirportWithItsParts();
	void changedState_data(); void changedState();
	void failedSave_data(); void failedSave();
	void backupStaysGood_data(); void backupStaysGood();
	void diskGoesAwayWhileSaving();
	void failuresInARow_data(); void failuresInARow();
	void readErrorWhileOpening_data(); void readErrorWhileOpening();

	// ---- Saving puts a complete new file in the place of the old one. These run on every system, without limits for the process.

	static QString	Folder(const Doc& doc)		{ return QFileInfo(QString::fromStdString(doc.File())).path(); }
	static void	Change(const Doc& doc)			// what is saved then is in none of the last two files
	{
		static int n = 0;
		const char * names[3] = { "Tower", "Taxi", "Hangar" };
		doc.Select(names[++n % 3]);
	}
	static bool	IsComplete(const QByteArray& xml)	{ return xml.startsWith("<?xml") && xml.trimmed().endsWith("</doc>"); }
	static bool	Write(const QString& path, const QByteArray& what)
	{
		QFile f(path);
		return f.open(QIODevice::WriteOnly) && f.write(what) == what.size();
	}
	static void	SetReadOnly(const QString& path, bool on);
	static QStringList	NewFiles(const QString& folder)	{ return QDir(folder).entryList({ kNewFile + QString("*"), kOldFile + QString("*") }, QDir::AllEntries | QDir::Hidden | QDir::System); }
	void SaveTwice(Doc& doc);						// so there is a backup
	void savingLeavesCompleteFiles_data(); void savingLeavesCompleteFiles();
	void everyStepOfSaving_data(); void everyStepOfSaving();
	void backupIsRenewed_data(); void backupIsRenewed();
	void backupIsHeld_data(); void backupIsHeld();
	void fileIsHeld_data(); void fileIsHeld();
	void newFilesOfDeadSave();
	void twoDocumentsSave();
	void stepIsDoneButFails_data(); void stepIsDoneButFails();
	void fileCantBePutBack_data(); void fileCantBePutBack();
	void cantLookAtFiles();
	void diskCantSync_data(); void diskCantSync();
	void longPath_data(); void longPath();
	void noRightToReplace_data(); void noRightToReplace();
	void fileIsLink_data(); void fileIsLink();
	void otherUpperAndLowerCase();
	void newFileIsReplaced();
	void permissionsAreKept_data(); void permissionsAreKept();
	void accessListIsKept();
	void noNewFilesInFolder_data(); void noNewFilesInFolder();
	Doc OpenCopy(const map<QString, QByteArray>& files);
	void deadWhileWritingOver();
	void copyIsKeptIfWritingOverFails_data(); void copyIsKeptIfWritingOverFails();
	void backupIsTheSameFile();
	void errorIsTold();
	void folderCantSync();
	void filesOfTheUserStay();
	void fileChangedByOthers_data(); void fileChangedByOthers();
	void onlyContentTellsOfOthers_data(); void onlyContentTellsOfOthers();
	void fileThatCantBeReadIsKept_data(); void fileThatCantBeReadIsKept();
	void fileChangedByOthersInFolder_data(); void fileChangedByOthersInFolder();
	void leftFileIsNamed_data(); void leftFileIsNamed();
	void leftFileIsNamedWithoutQuestion();
	void namedFileStays_data(); void namedFileStays();
	void fileAppearsInNewPackage_data(); void fileAppearsInNewPackage();
	void crashFileIsComplete();
	void savingWithForeignName();
#undef SAVE_TWICE
	void unknownChoiceIsLeftOut();
	void unknownMembersAreTold();

	static QString	Attributes(std::function<void(WED_XMLElement&)> add)	// as they are in the file
	{
		const QTemporaryDir dir;
		const string path = dir.filePath("x.xml").toStdString();
		if (FILE * f = fopen(path.c_str(), "w"))
		{
			{ WED_XMLElement e("x", 0, f); add(e); }
			fclose(f);
		}
		return QString::fromUtf8(ReadAll(path)).trimmed();
	}
	void wholeNumbersInTheFile_data(); void wholeNumbersInTheFile();
	static string	OldDecimals(double value, int dec);
	void decimalsAreAsBefore();
	void largeDecimals_data(); void largeDecimals();
	void oddNumbersAreSaved();
	void openingWhileTheDiskIsAway();
	void missingFile_data(); void missingFile();
	void startEmptyAndImport();
	void unreadFileIsKept_data(); void unreadFileIsKept();
	void unreadFileInReadOnlyFolder();
	void failedSaveWithoutBackup();
	void importAtOpeningIsChanged();
	void renameToTakenFolder();
	void renameRefused();
	void readOnlySceneryFolder();
	void editMenuInRename();
	void editMenuInWidgetWindow_data(); void editMenuInWidgetWindow();
	void changeFolder();
	void folderBlockedByDocuments();
	void startWithoutFolder();
	void oddNames();
	void keysInPackageList();
	void listStaysWhereItIs();
	void closeDuringPopup();
	void closeDuringCellEdit();
	void downloadStates();
	void downloadCallbacks();
	void updateMetadata();
	void updateMetadataTwice();
	void updateMetadataFails_data(); void updateMetadataFails();
	void updateMetadataKeepsTypedText();
	void updateMetadataOfAnotherAirport();

	// Zulu, Mike and Alpha, so sorted by ID, by name and as in the file are three orders
	QString	AptFile(const QTemporaryDir& dir)
	{
		QByteArray text = "I\n1100 Version\n\n";
		int n = 0;
		for (const char * apt : { "XCCC Zulu", "XAAA Mike", "XBBB Alpha" })
		{
			const QByteArray lat = "4" + QByteArray::number(++n) + ".00000000";
			text += QByteArray("1 100 0 0 ") + apt + "\n100 45.00 1 0 0.25 0 2 0 09 " + lat + " -071.00000000 0 0 1 0 0 0 27 " +
				lat + " -070.98000000 0 0 1 0 0 0\n\n";
		}
		QFile file(dir.filePath("apt.dat"));
		if (file.open(QIODevice::WriteOnly)) file.write(text + "99\n");
		return file.fileName();
	}
	static QStringList	Airports(const Doc& doc, bool only_selected = false)		// their IDs, as in the document
	{
		QStringList ids;
		WED_Thing * world = WED_GetWorld(doc.d);
		for (int n = 0; n < world->CountChildren(); ++n)
			if (WED_Airport * apt = dynamic_cast<WED_Airport *>(world->GetNthChild(n)); apt && (!only_selected || WED_GetSelect(doc.d)->IsSelected(apt)))
			{
				string id;
				apt->GetICAO(id);
				ids << QString::fromStdString(id);
			}
		return ids;
	}
	QDialog *	ImportApt(const Doc& doc)
	{
		gApplication->MenuPicked(doc.w, wed_ImportApt);
		QDialog * dialog = ShownDialog();
		if (dialog)
		{
			dialog->findChild<QTreeView *>("list")->setStyleSheet("activate-on-singleclick: 1");		// as KDE can be set. A click only selects all the same.
			if (!QTest::qWaitForWindowFocused(dialog)) return nullptr;
		}
		return dialog;
	}
	void aptImport();
	void aptProblemsAreToldAfterTheImport_data(); void aptProblemsAreToldAfterTheImport();
	void aptImportKeepsTypedText();
	void gatewayAnswers();

#if HAS_GATEWAY
	static GatewayPack	MakePack(const string& icao, int id, const QByteArray& zip)
	{
		return { icao, id, vector<char>(zip.begin(), zip.end()) };
	}
	static CSVParser::CSVTable	Metadata(void)						// that of the fake Gateway
	{
		CSVParser::CSVTable table({ }, { });
		if (!WED_ReadMetadataCSV(gFileCache.url_to_cache_path(WED_MetadataCSVRequest()), table)) qFatal("no metadata");
		return table;
	}
	static QStringList	Files(const Doc& doc)						// in its package
	{
		return QDir(QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""))).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
	}
	static map<QString, QByteArray>	Contents(const Doc& doc)		// of the files in its package; folders have none
	{
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		map<QString, QByteArray> all;
		for (const QString& name : Files(doc))
		{
			QFile file(package.filePath(name));
			if (file.open(QIODevice::ReadOnly)) all[name] = file.readAll();
			else								all[name];
		}
		return all;
	}
	struct TempFolder {												// WED's temporary files go here while this lives
		QTemporaryDir	dir;
		const QByteArray name = IBM ? "TMP" : "TMPDIR", before = qgetenv(name);
		const bool		was_set = qEnvironmentVariableIsSet(name);
		TempFolder(const QString& in = ".")		{ qputenv(name, QDir::toNativeSeparators(QDir::cleanPath(dir.filePath(in))).toLocal8Bit()); }
		~TempFolder()							{ if (was_set) qputenv(name, before); else qunsetenv(name); }
		QStringList	Left(void) const			// also files that are deleted but still open: Windows doesn't delete those
		{
			QStringList left = QDir(dir.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
			for (const QFileInfo& open : QDir("/proc/self/fd").entryInfoList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot))		// Linux only
				if (open.symLinkTarget().startsWith(dir.path() + "/")) left << "open: " + open.symLinkTarget();
			return left;
		}
	};
	static bool	ImportPacks(const Doc& doc, const vector<GatewayPack>& packs, bool drop, string& error, int * bad_pack = nullptr)
	{
		set<int> groups;
		return WED_ImportGatewayPacks(doc.d, packs, drop, Metadata(), groups, error, bad_pack);
	}
	template<class T> static T *	FindKind(WED_Thing * in)			// the first one
	{
		if (T * t = dynamic_cast<T *>(in)) return t;
		for (int n = 0; n < in->CountChildren(); ++n)
			if (T * t = FindKind<T>(in->GetNthChild(n))) return t;
		return nullptr;
	}

	// An airport that the Gateway would take: warnings, no errors. It needs an ExtraLibrary with the object, as only X-Plane's own are allowed.
	#define X_PLANES_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/test/shed.obj shed.obj\nEXPORT lib/test/hangar.fac hangar.fac\nEXPORT lib/test/trees.for trees.for\n" }, \
								  { "shed.obj", "A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n" }, { "hangar.fac", "A\n800\nFACADE\n\nRING 1\n" }, \
								  { "trees.for", "A\n800\nFOREST\n\nTEXTURE trees.png\nSCALE_X 100\nSCALE_Y 100\nSPACING 10 10\nRANDOM 1 1\nTREE 0 0 50 50 25 100 5 10 0\n" } }, "Resources/default scenery/TestDefault"
	void	GatewayReady(const Doc& doc)
	{
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		SELECT_AIRPORT(doc, "XTST");
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		Json::Value all;
		QVERIFY(Json::Reader().parse(R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -70.99}}]},
			{"class": "WED_AirportBoundary", "props": {"hierarchy.name": "Boundary"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 41.998, "point.longitude": -71.0125}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 41.998, "point.longitude": -70.9875}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.002, "point.longitude": -70.9875}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.002, "point.longitude": -71.0125}}]}]},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj",
				"point.latitude": 42.001, "point.longitude": -71.0}}])", all));
		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		apt->StartCommand("Fill");
		const bool ok = WED_MCP_InjectObjects(apt, 0, all, refs, ids, err);
		if (ok)
		{
			apt->SetName("Test Airport");							// the word "Airport" is a warning
			apt->SetSceneryID(7);
			apt->CommitCommand();
		}
		else apt->AbortCommand();
		QVERIFY2(ok, (err.code + ": " + err.message).c_str());

		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		gExportTarget = wet_gateway;
		validation_error_vector problems;
		const validation_result_t result = WED_ValidateApt(doc.d, nullptr, apt, true, validate_only, &problems);
		for (auto& p : problems) QVERIFY2(p.err_code > warnings_start_here, p.msg.c_str());
		QCOMPARE(int(result), int(validation_warnings_only));
	}
#define GATEWAY_READY(doc)	do { GatewayReady(doc); if (QTest::currentTestFailed()) return; } while (0)

	// Empty, or what is wrong
	static string	AddTo(WED_Thing * in, const char * json, int at = 0)
	{
		Json::Value all;
		if (!Json::Reader().parse(json, all)) return "no JSON";
		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		in->StartCommand("Add");
		if (WED_MCP_InjectObjects(in, at, all, refs, ids, err))
		{
			in->CommitCommand();
			return string();
		}
		in->AbortCommand();
		return err.code + ": " + err.message;
	}
	// A facade that is in tile +42-072, while the handle of its curve is 0.261 degrees outside. The curve itself isn't, so the Gateway's validation finds no fault:
	// the airport isn't too large, and its boundary goes round the curve.
	static constexpr const char * kFacadeOutOfTile = R"([{"class": "WED_FacadePlacement", "props": {"hierarchy.name": "Long wall", "facade_placement.resource": "lib/test/hangar.fac"}, "children": [
		{"class": "WED_FacadeRing", "children": [
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.003, "point.longitude": -71.001, "point.split": true, "point.ctrl_longitude_hi": 0.262, "point.ctrl_latitude_hi": 0.0005}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.004, "point.longitude": -71.001, "point.split": true, "point.ctrl_longitude_lo": -0.262, "point.ctrl_latitude_lo": -0.0005}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.004, "point.longitude": -71.0775}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.003, "point.longitude": -71.0775}}]}]},
		{"class": "WED_AirportBoundary", "props": {"hierarchy.name": "More boundary"}, "children": [
			{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0025, "point.longitude": -71.0775}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0025, "point.longitude": -70.925}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0045, "point.longitude": -70.925}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0045, "point.longitude": -71.0775}}]}]}])";
	static constexpr const char * kPhoto = R"([{"class": "WED_DrapedOrthophoto", "props": {"hierarchy.name": "photo", "draped_orthophoto.resource": "photo.png"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02, "texture_node.s": 0, "texture_node.t": 0}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01, "texture_node.s": 1, "texture_node.t": 0}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01, "texture_node.s": 1, "texture_node.t": 1}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.02, "texture_node.s": 0, "texture_node.t": 1}}]}]}])";
	static constexpr const char * SIGNS = R"([
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@Y}C", "point.latitude": 42.011, "point.longitude": -71.001}},
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R,no-entry}ILS", "point.latitude": 42.012, "point.longitude": -71.001}},
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "not a sign", "point.latitude": 42.013, "point.longitude": -71.001}}])";
	static constexpr const char * kTrees = R"([{"class": "WED_ForestPlacement", "props": {"hierarchy.name": "Trees", "forest_placement.resource": "lib/test/trees.for", "forest_placement.closed": "Points"}, "children": [
				{"class": "WED_ForestRing", "children": [
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.012, "point.longitude": -71.018}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.012, "point.longitude": -71.012}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.018, "point.longitude": -71.012}}]}]}])";
	static constexpr const char * kTerrain = R"([{"class": "WED_TerPlacement", "props": {"hierarchy.name": "Hill", "ter_placement.Resource": "hill.tif"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.02, "point.longitude": -71.02}}]}]}])";

	// What an upload leaves alone
	struct State {
		string						content;
		vector<string>				undos;
		vector<ISelectable *>		selection;
		map<QString, QByteArray>	files;							// of the package, without the report of the validation
		int							target = gExportTarget;
		bool						changed;						// since it was saved

		explicit State(const Doc& doc) : content(doc.Content()), changed(doc.d->IsDirty())
		{
			doc.d->GetUndoMgr()->GetUndoNames(undos);
			WED_GetSelect(doc.d)->GetSelectionVector(selection);
			const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
			QDirIterator all(package.path(), QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
			while (all.hasNext())
			{
				const QString path = all.next();
				files[package.relativeFilePath(path)] = ReadAll(path.toStdString());
			}
			files.erase("validation_report.txt");
		}
	};
	static map<string, QByteArray>	Unzip(const QByteArray& zip)
	{
		map<string, QByteArray> all;
		QTemporaryDir dir;
		QFile file(dir.filePath("pack.zip"));
		if (!file.open(QIODevice::WriteOnly) || file.write(zip) != zip.size()) qFatal("no zip");
		file.close();
		unzFile z = unzOpen(file.fileName().toUtf8().constData());
		for (int r = z ? unzGoToFirstFile(z) : UNZ_ERRNO; r == UNZ_OK; r = unzGoToNextFile(z))
		{
			char name[1000];
			unz_file_info info;
			unzGetCurrentFileInfo(z, &info, name, sizeof(name), nullptr, 0, nullptr, 0);
			QByteArray data(info.uncompressed_size, 0);
			if (unzOpenCurrentFile(z) != UNZ_OK || unzReadCurrentFile(z, data.data(), data.size()) != data.size() || unzCloseCurrentFile(z) != UNZ_OK) data = "damaged";
			all[name] = data;
		}
		if (z) unzClose(z);
		return all;
	}
	static QStringList	Names(const map<string, QByteArray>& files)
	{
		QStringList names;
		for (auto& f : files) names << QString::fromStdString(f.first);
		return names;
	}
#endif
	void gatewayUploadRequest();
	void metadataRowLongerThanTheHeader();
	void gatewayUploadStops_data(); void gatewayUploadStops();

	static void	SetHidden(WED_Entity * e, bool hide = true)		// in a command
	{
		PropertyVal_t on;
		on.prop_kind = prop_Bool;
		on.int_val = hide;
		e->SetNthProperty(e->FindProperty("Hidden"), on);
	}
	void hiddenAirport();
	void exportThatGivesUp_data(); void exportThatGivesUp();
	void exportThatCannotWrite_data(); void exportThatCannotWrite();
	static QString FirstDifference(const QByteArray& now, const QByteArray& good);

	// Leaves the same value everywhere below on the stack, as other functions do by chance
	Q_NEVER_INLINE static void FillStack(int value)
	{
		volatile int old[0x8000];
		for (volatile int& i : old) i = value;
	}
	void terrainObjectIsTheSame_data(); void terrainObjectIsTheSame();
	void polThatBreaksOff();
	void polOfPng();
	void cropKeepsThePictures_data(); void cropKeepsThePictures();
	static QString	ShownPicture(const QString& package, const QString& pol, bool packed);
	static QColor	ColorOf(const QString& picture);					// of its upper part
	static bool		IsColor(const QColor& a, const QColor& b);		// a .dds isn't exact
	void newPictureShows_data(); void newPictureShows();
	static QMap<QString, QString>	PolsOf(const QString& package);
	void namesOfPicturesStay();
	void picturesOnADriveWithoutFileNumbers();
	void uploadTextsThatCannotBeWritten();
	void textToDSFThatCannotBeWritten();
	void dsfToTextThatCannotBeWritten_data(); void dsfToTextThatCannotBeWritten();
	void forestOnBrokenElevations_data(); void forestOnBrokenElevations();
	static QByteArray	ElevationTiff(quint32 format = 1);
	void treesWithoutElevation_data(); void treesWithoutElevation();
	void uploadTextOfTreesWithHeights();
	void textToDSFKeepsTreesInPlace_data(); void textToDSFKeepsTreesInPlace();
	void brokenElevations_data(); void brokenElevations();
	void brokenElevationsAreReadOnce();
	void brokenElevationsAreLoggedOnce();
	void brokenObjectsAreReadOnce_data(); void brokenObjectsAreReadOnce();
	static bool	Reads(const Doc& doc, const string& path);
#define GOOD_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n"
#define GOOD_AGP	"A\n1000\nAG_POINT\n\nTEXTURE x.png\nTILE 0 0 1 1\n"
	void missingFileIsAdded_data(); void missingFileIsAdded();
	void fileIsFinishedWhileItIsRead();
	void fileOpensOnlyWhileItIsRead();
	void agpWithMissingObject_data(); void agpWithMissingObject();
	void objectWithoutTriangles();
	void sizeOfObjectThatComesLater_data(); void sizeOfObjectThatComesLater();
	static WED_ObjPlacement *	AddObject(const Doc& doc, const char * resource);		// the last one in the world
	static WED_ObjPlacement *	LastObject(const Doc& doc);
	void sizeFollowsResource();
	void missingObjectsCostNothingToMeasure();
	void sizeOfObjectThatALibraryGets();
	void agpWithMissingFacades();

	#define FENCES	{ "new.fac", "A\n1000\nFACADE\n\nTEXTURE x.png\nRING 0\nFLOOR one\nSEGMENT 0\nMESH 0 0 0 3 3\nVERTEX 0 0 0 1 0 0 0 0\nVERTEX 0 3 0 1 0 0 0 1\nVERTEX 0 0 -2 1 0 0 1 0\nIDX 0 1 2\n" \
							"WALL 0 1000 0 360 one\nSPELLING 0\nROOF_HEIGHT 3\n" }, \
						{ "old.fac", "A\n800\nFACADE\n\nTEXTURE x.png\nRING 1\nWALL 0 1000 0 360\nSCALE 10 10\nLEFT 0 0.3\nCENTER 0.3 0.6\nRIGHT 0.6 1\nBOTTOM 0 0.3\nMIDDLE 0.3 0.6\nTOP 0.6 1\nROOF 0.5 0.5\n" }
	void damagedAgp_data(); void damagedAgp();
	void breakApartWithMissingObjects_data(); void breakApartWithMissingObjects();
	void upgradeJetwaysOfAgp_data(); void upgradeJetwaysOfAgp();
	void rewrittenObject_data(); void rewrittenObject();
	void facadesKeepTheirPlace();
	void facadeStartsWithoutGarbage();
	void undoBuffersAreAligned();
	void manyMissingFilesAreAdded();
	void elevationsWithoutPermission();
	void elevationsWithoutMemory();
	void terrainWithPictureFromElsewhere_data(); void terrainWithPictureFromElsewhere();
	void overlayThatFails();
	void zipOnFullDisk();
	void gatewayUploadAnswers();
	void gatewayUploadErrors_data(); void gatewayUploadErrors();
	void gatewayExportKeepsOtherDSFs_data(); void gatewayExportKeepsOtherDSFs();
	void exportDeletesOnlyItsOwnDSFs();
	void gatewayPackImport_data(); void gatewayPackImport();
	void gatewayPackImportFails_data(); void gatewayPackImportFails();
	void gatewayPackFailureKeepsUndo();
	void gatewayPackOddNumbers_data(); void gatewayPackOddNumbers();

	// Imports these lines, with an object behind them that must still come in. Null after a failure.
	WED_Thing *	ImportLines(const Doc& doc, const string& lines, bool binary = false, DSF_LeftOut * left_out = nullptr)
	{
		const QTemporaryDir dir;
		const string txt = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("in.dsf").toStdString();
		const string all = "PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\n"
			"OBJECT_DEF test/a/one.obj\nNETWORK_DEF test/roads.net\n"
			"POLYGON_DEF test/a.fac\nPOLYGON_DEF test/a.for\nPOLYGON_DEF test/a.pol\nPOLYGON_DEF test/a.ags\nPOLYGON_DEF test/a.lin\nPOLYGON_DEF test/a.str\nPOLYGON_DEF test/a.agb\n" +
			lines + "\nOBJECT 0 -70.995 41.002 90\n";
		QFile file(QString::fromStdString(txt));
		if (!file.open(QIODevice::WriteOnly) || file.write(all.c_str()) != qint64(all.size())) return nullptr;
		file.close();
		if (binary && !Text2DSF(txt.c_str(), dsf.c_str())) return nullptr;
		WED_Thing * wrl = WED_GetWorld(doc.d);
		wrl->StartOperation("Import DSF");
		WED_Group * group = WED_Group::CreateTyped(wrl->GetArchive());
		group->SetName("import");
		group->SetParent(wrl, wrl->CountChildren());
		const int result = binary ? DSF_Import(dsf.c_str(), group, left_out) : WED_ImportText(txt.c_str(), group, left_out);
		wrl->CommitOperation();
		return result == dsf_ErrOK ? group : nullptr;
	}
	vector<string>	ThingsInLines(const string& lines, bool binary = false);
	const vector<string>&	ThingsInGoodLines(const string& lines);
	static void	AddThings(WED_Thing * t, vector<string>& found);
	void dsfTextWrongOrder_data(); void dsfTextWrongOrder();
	void ringsWithoutPoints_data(); void ringsWithoutPoints();
	void openedWithoutLibrary_data(); void openedWithoutLibrary();
	void dsfTextInOrder_data(); void dsfTextInOrder();

	// A level of 1 comes out of a binary DSF as 0.99999999999999822 if the processor multiplies and adds in one step, as a Mac's does
	static double	FusedLevel(int level)	{ return std::fma((level + 32768) * 65537.0 * 65535.0, 1.0 / 4294967295.0, -32768.0); }
	void dsfFusedNumbers();
	void dsfToolFusedNumbers();
	void dsfUnknownNumbers_data(); void dsfUnknownNumbers();
	void dsfBadNumbers_data(); void dsfBadNumbers();
	void dsfUnreadPolygonIsLoggedOnce();
	void dsfHeadings_data(); void dsfHeadings();
	void dsfRoadWithCurves();
	void dsfShortNames();
	void dsfDoubledPointsTakeTheFirst();
	void dsfTextDoubledWalls();
	void dsfTextDoubledTextures();
	void dsfRoadFromShapePoint();
	void dsfLeftOutIsTold_data(); void dsfLeftOutIsTold();
	void sceneryLeftOutIsToldOnce();
	void importAtOpeningLeftOut();
	void sceneryWithDamagedDSF_data(); void sceneryWithDamagedDSF();
	void importRoadsLeftOut_data(); void importRoadsLeftOut();
	void gatewayPackLeftOut();
	void dsfTextRasterNotOpened_data(); void dsfTextRasterNotOpened();
	void gatewayPackWithRaster();
	void dsfToolRaster_data(); void dsfToolRaster();
	void damagedDSF_data(); void damagedDSF();
	void dsfIn7z();
	void rasterNames_data(); void rasterNames();
	void changedDSF();
	static QByteArray	DDSHeader(const char * kind, quint32 width, quint32 height, quint32 mips = 1, quint32 pitch = 0);		// kind: "RGB", or four letters
	static QByteArray	Jpeg(int parts, int width);						// 8 pixels high, all of one color
	void unusableOrthophoto();
	void damagedPictures_data(); void damagedPictures();
	void damagedTextures_data(); void damagedTextures();
	void dsfHeightsOfDrapedObjects();
	void dsfRoadNodesToText();
	void gatewayPackLeavesPackageAlone_data(); void gatewayPackLeavesPackageAlone();

#if HAS_GATEWAY
	static QWidget *	Page(QDialog * dialog)			{ return dialog->findChild<QStackedWidget *>("pages")->currentWidget(); }		// for Search, Row and so on
	static QString		Shown(QDialog * dialog)			{ return Page(dialog)->objectName(); }
	static QString		Text(QDialog * dialog)			{ return dialog ? dialog->findChild<QLabel *>("text")->text() : "the dialog is gone"; }
	static int			CountRequests(const string& what)
	{
		const vector<string> all = sGateway->Requests();
		return std::count(all.begin(), all.end(), what);
	}
	static void	AllowSingleClicks(QDialog * dialog)		// see ImportApt
	{
		for (QTreeView * list : dialog->findChildren<QTreeView *>("list")) list->setStyleSheet("activate-on-singleclick: 1");
	}
	QDialog *	ImportFromGateway(const Doc& doc)		// waits for the airports
	{
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		if (!dialog || !dialog->isModal()) return nullptr;
		// First the list: reading it can block the main thread for longer than the wait for the focus lasts, and what the system has sent is still unread then.
		if (!QTest::qWaitFor([&] { return dialog && Shown(dialog) == "airports"; }, 30000)) return nullptr;
		if (!QTest::qWaitForWindowFocused(dialog)) return nullptr;		// "Active" is true while its parent is
		AllowSingleClicks(dialog);
		return dialog;
	}
	static void	Choose(QDialog * dialog, const QStringList& ids)		// with a search for all of them
	{
		Search(Page(dialog), ids.join(' '));
		for (const QString& id : ids) ClickRow(Page(dialog), id, id == ids[0] ? Qt::NoModifier : Qt::ControlModifier);
	}
#endif
	void gatewayImportOne();

	static void	EachButtonLayout(const char * column)						// a function without arguments here would be a test
	{
		QTest::addColumn<int>(column);
		QTest::newRow("Windows")	<< int(QDialogButtonBox::WinLayout);
		QTest::newRow("Mac")		<< int(QDialogButtonBox::MacLayout);
		QTest::newRow("KDE")		<< int(QDialogButtonBox::KdeLayout);
		QTest::newRow("GNOME")		<< int(QDialogButtonBox::GnomeLayout);
	}
	static void	SetButtonLayout(QDialog * dialog, int layout);
	static QList<QRect>	Places(QDialog * dialog)							// of its buttons
	{
		QList<QRect> all;
		for (QPushButton * b : dialog->findChildren<QPushButton *>()) all << (b->isVisible() ? QRect(b->mapTo(dialog, QPoint()), b->size()) : QRect());
		return all;
	}
	static void	ClickTwice(const QPointer<QDialog>& dialog, QPushButton * b);	// at the same place, whatever is there then
	void gatewayImportClickTwice_data(); void gatewayImportClickTwice();
	void gatewayImportSeveral_data(); void gatewayImportSeveral();
	void gatewayImportFails_data(); void gatewayImportFails();
	void gatewayImportCantWrite();
	void gatewayImportOtherID();
	void gatewayImportLeftOut();
	void badMetadataIsEmpty();
	void gatewayImportBadMetadata();
	void gatewayImportFailsWithOneVersion();
	void gatewayImportCancel();
	void gatewayImportKeys();
	void gatewayImportWithFile();
	void gatewayImportModerator();
	void gatewayImportModeratorSkips();
	void gatewayImportMany();
	void gatewayImportBadList_data(); void gatewayImportBadList();
	void gatewayImportKeepsTypedText();
	void gatewayImportEndsWithItsDocument_data(); void gatewayImportEndsWithItsDocument();

#if HAS_GATEWAY
	QDialog *	ExportToGateway(const Doc& doc)								// waits until the form can be filled in
	{
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		if (!dialog || !dialog->isModal() || !QTest::qWaitForWindowFocused(dialog)) return nullptr;
		return QTest::qWaitFor([&] { return Text(dialog).startsWith("Airport metadata is ready.") || Text(dialog).contains("may have arrived"); }) ? dialog.data() : nullptr;
	}
	static void	FillIn(QDialog * dialog)
	{
		const char * texts[][2] = { { "user", "tester" }, { "password", "not-a-password" } };
		for (auto& t : texts)
		{
			QLineEdit * field = dialog->findChild<QLineEdit *>(t[0]);
			field->clear();													// they keep what an earlier test has typed
			QTest::keyClicks(field, t[1]);
		}
		QPlainTextEdit * comment = dialog->findChild<QPlainTextEdit *>("comment");
		comment->clear();
		QTest::keyClicks(comment, "First line");
		QTest::keyClick(comment, Qt::Key_Return);
		QTest::keyClicks(comment, "second");
	}
	static bool	IsFilledIn(QDialog * dialog)
	{
		return dialog->findChild<QLineEdit *>("user")->text() == "tester" && dialog->findChild<QLineEdit *>("password")->text() == "not-a-password" &&
			dialog->findChild<QPlainTextEdit *>("comment")->toPlainText() == "First line\nsecond";
	}
	static QString	Result(QDialog * dialog)		{ return dialog ? dialog->findChild<QPlainTextEdit *>("answer")->toPlainText() : "the dialog is gone"; }
	static void	HeldReturn(QWindow * window)								// what comes while the key stays down
	{
		for (int n = 0; n < 3; ++n)
		{
			QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r", true);
			QCoreApplication::sendEvent(window, &key);
			QTest::qWait(30);
		}
	}
#endif
	void gatewayExport();
	void gatewayExportClickTwice_data(); void gatewayExportClickTwice();
	void gatewayExportReturn();
	void gatewayExportRemembersUncertainUploads();
	void quitDuringUpload();
	void answerDuringTheQuit_data(); void answerDuringTheQuit();
	void uncertainUploadIsToldOnce();
	void gatewayExportKeepsMetadata();
	void gatewayExportHeldReturn();
	void gatewayExportFails_data(); void gatewayExportFails();
	void gatewayExportStops();
	void gatewayExportBadMetadata();
	void gatewayExportAirportGone_data(); void gatewayExportAirportGone();
	void gatewayExportOtherDocument();
	void gatewayExportKeepsTypedText();

	// Of a document that Fill has filled. Shows them and waits until the list is the active window.
	QDialog *	ShowProblems(const Doc& doc)
	{
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		validation_error_vector msgs;
		msgs.push_back(validation_error_t("Odd taxiway", warn_airport_name_style, doc.Find("Taxi"), apt));
		msgs.push_back(validation_error_t("Two are wrong", err_truck_custom, vector<WED_Thing *>{ doc.Find("Hangar"), doc.Find("Tower") }, apt));
		msgs.push_back(validation_error_t("Not in an airport", warn_airport_impossible_size, doc.Find("Tower"), nullptr));
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QDialog * dialog = ShownDialog();
		if (!dialog || !QTest::qWaitForWindowFocused(dialog)) return nullptr;
		dialog->findChild<QTreeView *>("list")->setStyleSheet("activate-on-singleclick: 1");		// see ImportApt
		return dialog;
	}
	static QString	Summary(QDialog * dialog)		{ return dialog->findChild<QLabel *>("summary")->text(); }
	static void	ClickProblem(QDialog * dialog, const QString& text, Qt::KeyboardModifiers m = Qt::NoModifier)	{ ClickRow(dialog, text, m, 2); }
	static QStringList	TabOrder(QDialog * dialog);				// of the buttons in the last row
	static bool	CancelIsLeftOfDefault(QDialog * dialog);
	void tabComesToCancelLast_data(); void tabComesToCancelLast();
	void tabComesToCancelLastGateway_data(); void tabComesToCancelLastGateway();
	void validateRowSelectsAndZooms();
	void validateRowAfterEdits();
	void validateClickKeepsTypedText_data(); void validateClickKeepsTypedText();
	void validateAgain();
	void validateAgainKeepsTheList();
	void validateFocusStaysInList_data(); void validateFocusStaysInList();
	void validateAgainWhileMinimized();
	void validateKeys();
	void validateOnExport();
	void gatewayAndValidateWindowsClose_data(); void gatewayAndValidateWindowsClose();
	void dialogEndsWithItsDocument_data(); void dialogEndsWithItsDocument();
	void aboutDialog();
	void dialogGoesWithItsWindow();
	void noCommandsUnderDialog();
	void settingsApplyAtOnce();
	void unitChangeEndsOpenEdits_data(); void unitChangeEndsOpenEdits();
	void libraryPicksTool();
	void libraryTellsMapAndPreview();
	void previewWithoutResource_data(); void previewWithoutResource();
	void previewLongTextIsCut();
	void previewDrag();
	void previewZoomsAsMap();
	void previewFollowsLibrary();
	void previewClickOnTile_data(); void previewClickOnTile();
	void previewIsDrawnForEachSelection();
	void previewIsDrawnInNewWindow();
	void previewBackgroundKeepsColor();
	void previewPanel_data(); void previewPanel();
	void previewSmallPanel();
	void previewTextIsBelowPicture();
	void closeInSelection_data(); void closeInSelection();
	void previewCloseInDrag_data(); void previewCloseInDrag();
	void libraryTakesArrows();
	void libraryModelIsSound();
	void treeModel();
	void treeModelFlagsAndIcons();
	void treeModelNames();
	void treeModelRangesAndDrops();
	void	OpenStored(Doc& doc, int width, int height, int split2, int prop_split, const char * layout = nullptr, bool maximized = false);		// layout null: that of the last window
	void rightPanels_data(); void rightPanels();
	void layoutOnSmallerScreen_data(); void layoutOnSmallerScreen();
	void newDocumentPanels_data(); void newDocumentPanels();
	void maximizedPanels_data(); void maximizedPanels();
	void onlyTheUsersLayoutIsStored_data(); void onlyTheUsersLayoutIsStored();
	void userLayoutComesBack_data(); void userLayoutComesBack();
	void bottomPanelComesBack();
	void panelsStayInTheSession_data(); void panelsStayInTheSession();
	void wideLayoutMaximizedLate();
	void maximizedBeforeQtKnows();
	void droppedBesideAnother_data(); void droppedBesideAnother();
	void closedInADrag_data(); void closedInADrag();
	void dragEndsBesideTheTitle();
	void dockedIntoTabs_data(); void dockedIntoTabs();
	void lowWindowKeepsItsHeight_data(); void lowWindowKeepsItsHeight();
	void treeSelects_data(); void treeSelects();
	static void	Send(QTreeView * list, QWidget * window, QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons, Qt::KeyboardModifiers m);
	static void	DragTo(QTreeView * list, QWidget * window, QPoint from, QPoint to, Qt::KeyboardModifiers m);		// not QTest::mouseMove, which knows no keys
	void treeSelectsWithTheMouse_data(); void treeSelectsWithTheMouse();
	void treeSelectsInOneStep_data(); void treeSelectsInOneStep();
	void treeWithoutRelease_data(); void treeWithoutRelease();
	void treeDropsNodesOnce_data(); void treeDropsNodesOnce();

	static bool	IsSet(WED_Thing * thing, const char * property)
	{
		PropertyVal_t val;
		thing->GetNthProperty(thing->FindProperty(property), val);
		return val.int_val;
	}
	void treeLocks();
	void treeDeletes_data(); void treeDeletes();

	static string	Objects(std::initializer_list<const char *> names)		// JSON. They need no airport.
	{
		string all;
		for (const char * name : names)
			all += string(all.empty() ? "" : ",") + "{\"class\": \"WED_ObjPlacement\", \"props\": {\"hierarchy.name\": \"" + name +
				"\", \"obj_placement.resource\": \"lib/test/shed.obj\", \"point.latitude\": 42.001, \"point.longitude\": -71.0}}";
		return all;
	}
	static string	AddShed(const Doc& doc);
	static QString	Outline(WED_Thing * in)						// "A" is the airport
	{
		QStringList kids;
		for (int n = 0; n < in->CountChildren(); ++n)
		{
			WED_Thing * t = in->GetNthChild(n);
			string name;
			t->GetName(name);
			kids << (dynamic_cast<WED_Airport *>(t) ? QString("A") : QString::fromStdString(name)) + (WED_IsFolder(t) ? "(" + Outline(t) + ")" : QString());
		}
		return kids.join(' ');
	}
	static QString	Outline(const Doc& doc)		{ return Outline(WED_GetWorld(doc.d)); }
	static QPoint	InRow(const Hierarchy& tree, const string& name, double height);
	static QPoint	InEmptyArea(const Hierarchy& tree)		{ return tree.list->viewport()->mapFrom(ImplOf(tree.doc.w), tree.BelowRows(60)); }
	void treeDrops_data(); void treeDrops();
	void treeEditsWhatIsSeen_data(); void treeEditsWhatIsSeen();
	void searchMarksOnlyHits();
	static void	SendKey(const Doc& doc, QEvent::Type type, int key, bool repeats = false, Qt::KeyboardModifiers m = Qt::NoModifier);
	static void	HoldKey(const Doc& doc, int key, int repeats, Qt::KeyboardModifiers m = Qt::NoModifier);
	void heldKeyIsOneStep();
	void walkIsOneStep();
	void clicksInProblemsAreSteps();
	void walkEnds_data(); void walkEnds();
	void walkKeepsTheRest();
	void joinWalkRefuses();
	void treeDropLine();
	void dropShowsWhereItWent();
	void dragOpensFolder();

	// With the window's own mouse events. All after the press comes from timers, as the drag runs an event loop.
	static void	DragRow(QWindow * window, QPoint from, QPoint to, Qt::KeyboardModifiers m = Qt::NoModifier, bool escape = false, std::function<void(void)> there = nullptr)
	{
		enum { moves = 6, look = moves + 2, end, done = end + 2 };
		QPointer<QWindow> win(window);
		int n = 0;
		std::function<void(void)> next = [&]
		{
			if (++n > done) return;
			Later(30, next);								// first, as this can start the event loop of the drag
			if (!win) return;
			if (n <= moves)				Move(win, from + (to - from) * n / moves);
			else if (n == look && there)	there();
			else if (n == end && escape)	QTest::keyClick(win, Qt::Key_Escape);
			else if (n == end + 1)		QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, to);
			else if (n == end && !escape)	QVERIFY(XWin::IsBusy());
		};
		QTest::mouseMove(win, from);
		QTest::mousePress(win, Qt::LeftButton, m, from);
		Later(30, next);
		QVERIFY(QTest::qWaitFor([&] { return n > done; }));
		QVERIFY(!XWin::IsBusy());
	}
	void openTimerEndsWithTheDrag();
	void dropInHierarchy_data(); void dropInHierarchy();
	void onlyTheLeftButtonDrags();
	static void	LoseRelease(const Doc& doc, QPoint at);			// a box takes it
	static QPoint	TriangleOfAirport(const Hierarchy& tree);
	void triangleAfterLostRelease();
	void noDragAfterLostRelease();
	void dropMovesWhatIsMarked();
	void dropFromOtherDocument();
	static double WorkOfThisThread(void);						// in ms
	void treeDragsWithARealMouse();
	void closeDuringTreeDrag_data(); void closeDuringTreeDrag();
	void quitDuringTreeDrag();
	void treeCommands_data(); void treeCommands();

	// Runs f while the context menu is open, that `open` opens. False if none came.
	static bool	WithMenu(std::function<void(void)> open, std::function<void(QMenu *)> f = [](QMenu *) { })
	{
		KeepPopup keep;
		bool seen = false;
		QTimer poll;
		connect(&poll, &QTimer::timeout, [&]
		{
			QMenu * menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
			if (!menu) return;
			if (!std::exchange(seen, true)) f(menu);
			keep.Stop();
			menu->close();									// if f hasn't
		});
		poll.start(30);
		open();
		return QTest::qWaitFor([] { return !QApplication::activePopupWidget(); }) && seen;
	}
	void treeExpandCollapse();

	static string	Towers(int count, const char * name)		// JSON
	{
		string all;
		for (int n = 0; n < count; ++n)
			all += string(n ? "," : "") + "{\"class\": \"WED_TowerViewpoint\", \"props\": {\"hierarchy.name\": \"" + name + to_string(n) + "\", \"point.latitude\": 42.0, \"point.longitude\": -71.0}}";
		return all;
	}
	void barsFadeFromLastRow();
	void treeFollowsMap();
	void clickDropsWhatHasNoRow();
	void treeFollowsDocument();

	static set<int>	ClosedIn(const string& file)			// the folders that a file has as closed
	{
		string xml = ReadFile(file);
		const size_t from = xml.find("<pref name=\"PropertyPane0/Closed\">");
		set<int> ids;
		if (from == string::npos) return ids;
		xml = xml.substr(from, xml.find("</pref>", from) - from);
		for (size_t p = 0; (p = xml.find("<item value=\"", p)) != string::npos; ++p) ids.insert(atoi(xml.c_str() + p + 13));
		return ids;
	}
	static void	SetClosedIn(const string& file, int id);		// 0: the file doesn't say
	static string	GroupOf(const char * name, const string& things)		// JSON
	{
		return string("{\"class\": \"WED_Group\", \"props\": {\"hierarchy.name\": \"") + name + "\"}, \"children\": [" + things + "]}";
	}
	void closedFoldersAreStored();
	void closeNewFolders();
	void treeSearch();
	void bigHierarchy_data(); void bigHierarchy();
	void missingObjectIsLookedForOnce();
	void bigTreeDrag();
	void hiddenTreeGetsNoKeys();
	void coveredEditorSaves();

	static QTabBar *	TabsOf(QDockWidget * dock)				// null if it isn't a tab
	{
		for (QTabBar * bar : static_cast<QMainWindow *>(dock->parentWidget())->findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
			for (int n = 0; n < bar->count(); ++n)
				if (bar->isVisible() && bar->tabText(n) == dock->windowTitle()) return bar;
		return nullptr;
	}
	static void	ClickTab(QDockWidget * dock)
	{
		QTabBar * tabs = TabsOf(dock);
		QVERIFY(tabs);
		for (int n = 0; n < tabs->count(); ++n)
			if (tabs->tabText(n) == dock->windowTitle()) Library::Click(tabs, tabs->tabRect(n).center());
	}
	static QDockWidget *	CoverWithLibrary(const Properties& p)			// puts it on top of the properties, as a tab beside them
	{
		QMainWindow * w = static_cast<QMainWindow *>(p.dock->parentWidget());
		QDockWidget * library = w->findChild<QDockWidget *>("library");
		w->addDockWidget(Qt::RightDockWidgetArea, library);
		w->tabifyDockWidget(p.dock, library);
		library->raise();
		(void) QTest::qWaitFor([&] { return !p.dock->widget()->isVisible(); });		// Qt places both later
		return library;
	}
	static void	ClickMap(const Doc& doc)
	{
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint at = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);		// not mouseClick: on Windows Qt posts a press that has closed a popup to the map, and that has to come before the release
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
	}
	void panelMapPanel();
	void alertTakesTheFocus();
	void treeRenames();
	void editorSurvivesTheMouse();
	void typedNameIsKept_data(); void typedNameIsKept();
	void typedValueIsKept_data(); void typedValueIsKept();
	void	TypedIsKept(bool table);							// without Return
	void ticksAreKept_data(); void ticksAreKept();
	void shortcutUnderPopup_data(); void shortcutUnderPopup();
	void nameIsKeptWhenRowsChange_data(); void nameIsKeptWhenRowsChange();
	void redoUnderEditor_data(); void redoUnderEditor();
	void undoUnderEditor_data(); void undoUnderEditor();
	void undoDropsTypedValue_data(); void undoDropsTypedValue();
	void selectionUnderEditor();
	void closeWithEditor_data(); void closeWithEditor();
	void quitWithTypedName();

	static string	RunwayInUse(void)						// JSON. By a sign, and by the route after RouteOnRunway. In a function, as moc stumbles over it outside.
	{
		return R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "N1", "point.latitude": 42.011, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "N2", "point.latitude": 42.012, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "Route"}, "sources": ["a", "b"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R}09-27", "point.latitude": 42.011, "point.longitude": -71.001}}])";
	}

	static void	RouteOnRunway(const Doc& doc)				// that of RunwayInUse
	{
		WED_Thing * route = doc.Find("Route");
		const int n = route->FindProperty("Runway");
		PropertyDict_t runways;
		route->GetNthPropertyDict(n, runways);
		PropertyVal_t val;
		val.prop_kind = prop_Enum;
		val.int_val = 0;
		for (auto& [value, name] : runways) if (name.first == "09/27") val.int_val = value;
		QVERIFY(val.int_val);
		route->StartCommand("Runway");
		route->SetNthProperty(n, val);
		route->CommitCommand();
	}

	static int	IdOf(const Doc& doc, const char * what)		// the first of this class in the airport. A route on a runway has the same name as that.
	{
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		for (int n = 0; n < apt->CountChildren(); ++n)
			if (string(apt->GetNthChild(n)->GetClass()) == what) return apt->GetNthChild(n)->GetID();
		return 0;
	}
	void namesNotToEdit();
	void treeSigns();
	void runwayRename_data(); void runwayRename();
	void runwayRenameAsks();
	void stillWindowDrawsNothing_data(); void stillWindowDrawsNothing();
	void treeHearsOfOtherWrites();
	void treeWaitsForTheAlert();
	void refusedNameIsNotShown();
	void writeEndsWithException();
	void abortTellsTheViews();
	void abortedWriteKeepsTheEditor();
	void orthophotoEditIsUndone_data(); void orthophotoEditIsUndone();

	static QByteArray	JsonOf(WED_Thing * thing)				// with all that is in it, without IDs
	{
		WED_MCPDumpOptions options;
		options.ids = false;
		map<int, Json::Value> names;
		return QByteArray::fromStdString(WED_MCP_DumpTree(thing, options, names).toStyledString());
	}

	static QString	ShortJson(const Json::Value& v)
	{
		if (v.isDouble()) return QString::number(v.asDouble(), 'g', 10);	// the last digits of a sine depend on the system
		return QString::fromStdString(Json::FastWriter().write(v)).trimmed();
	}
	// All that differs between two texts of JsonOf, as "<object>: <key> = <new value>". What has no name is "<its parent> [<number>]".
	static QStringList	Changes(const QByteArray& before, const QByteArray& after)
	{
		QStringList all;
		std::function<void(const Json::Value&, const Json::Value&, const QString&)> look = [&](const Json::Value& a, const Json::Value& b, const QString& at)
		{
			std::set<string> keys;
			for (const Json::Value * v : { &a, &b })
				for (const string& key : v->getMemberNames()) keys.insert(key);
			for (const string& key : keys)
			{
				const Json::Value &from = a[key], &to = b[key];
				if (from == to) continue;
				if (key == "children" && from.size() == to.size())
					for (Json::ArrayIndex n = 0; n < from.size(); ++n)
					{
						const QString name = QString::fromStdString(from[n]["props"]["hierarchy.name"].asString());
						look(from[n], to[n], name.isEmpty() || name == "unnamed entity" ? at + QString(" [%1]").arg(n) : name);
					}
				else if (from.isObject() && to.isObject())	look(from, to, at);
				else										all << at + ": " + QString::fromStdString(key) + " = " + ShortJson(to);
			}
		};
		Json::Value a, b;
		Json::Reader().parse(before.toStdString(), a);
		Json::Reader().parse(after.toStdString(), b);
		look(a, b, "World");
		return all;
	}
	void hiddenPropertiesAreDuplicated();
	void unknownKeyIsDuplicated();

	static string	ThingsToEdit(void)						// JSON. In a function, as moc stumbles over it outside.
	{
		return R"JSON([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt", "runway.center_lites": true}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "N1", "point.latitude": 42.011, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "N2", "point.latitude": 42.012, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "Route"}, "sources": ["a", "b"]},
			{"class": "WED_RoadNode", "ref": "c", "props": {"hierarchy.name": "R1", "point.latitude": 42.013, "point.longitude": -71.0}},
			{"class": "WED_RoadNode", "ref": "d", "props": {"hierarchy.name": "R2", "point.latitude": 42.014, "point.longitude": -71.0}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Road", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 3}, "sources": ["c", "d"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}A", "point.latitude": 42.011, "point.longitude": -71.001}},
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.0}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp", "ramp_start.traffic": ["Props"], "point.latitude": 42.005, "point.longitude": -71.0}},
			{"class": "WED_ATCFrequency", "props": {"hierarchy.name": "Ground", "atc_frequency.freq": 123.025}},
			{"class": "WED_PolygonPlacement", "props": {"hierarchy.name": "Apron", "polygon_placement.resource": "lib/test/apron.pol"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.006, "point.longitude": -71.0}},
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.006, "point.longitude": -71.001}},
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.007, "point.longitude": -71.001}}]}]},
			{"class": "WED_LinePlacement", "props": {"hierarchy.name": "Line", "line_placement.resource": "lib/test/own.lin"}, "children": [
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.008, "point.longitude": -71.0}},
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.008, "point.longitude": -71.001}}]},
			{"class": "WED_StringPlacement", "props": {"hierarchy.name": "Lights", "string_placement.resource": "lib/test/own.str"}, "children": [
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.009, "point.longitude": -71.0}},
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.009, "point.longitude": -71.001}}]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Marked", "taxiway.surface": "Asphalt"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.015, "point.longitude": -71.0, "markings.marking": ["Solid Yellow", "Taxiway Centerline Lights (Green)"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.015, "point.longitude": -71.001}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.016, "point.longitude": -71.001}}]}]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Mixed", "taxiway.surface": "Asphalt"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.017, "point.longitude": -71.0, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.017, "point.longitude": -71.001, "markings.marking": ["Broken Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.018, "point.longitude": -71.001, "markings.marking": ["Broken Yellow"]}}]}]}])JSON";
	}

	static WED_PropertyCell	CellOf(WED_Thing * t, const string& name)
	{
		WED_PropertyCell cell;
		if (!WED_ReadProperty(t, name, cell)) return WED_PropertyCell();
		return cell;
	}
	// A number, a text, true or false, or the names of choices. The kind of the result is -1 if one of them isn't there.
	static PropertyVal_t	ValueFor(WED_Thing * t, const string& name, const QVariant& v)
	{
		const WED_PropertyCell cell = CellOf(t, name);
		PropertyVal_t val;
		val.prop_kind = cell.info.prop_kind;
		if (val.prop_kind == prop_Enum || val.prop_kind == prop_EnumSet || val.prop_kind == prop_RoadType)
		{
			PropertyDict_t choices;
			WED_PropertyChoices(t, cell, choices);
			for (const QString& label : v.toStringList())
			{
				auto c = std::find_if(choices.begin(), choices.end(), [&](auto& choice) { return choice.second.first == label.toStdString(); });
				if (c == choices.end()) return PropertyVal_t();
				val.int_val = c->first;
				val.set_val.insert(c->first);
			}
		}
		else if (val.prop_kind == prop_Double)	val.double_val = v.toDouble();
		else if (v.typeId() == QMetaType::QString) val.string_val = v.toString().toStdString();
		else									val.int_val = v.toInt();
		return val;
	}
	static void	SelectAt(const Doc& doc, const vector<WED_Thing *>& things)
	{
		WED_GetWorld(doc.d)->StartOperation("Select");
		WED_GetSelect(doc.d)->Clear();
		for (WED_Thing * t : things) WED_GetSelect(doc.d)->Insert(t);
		WED_GetWorld(doc.d)->CommitOperation();
	}
	static void	SelectThings(const Doc& doc, const QStringList& names)
	{
		vector<WED_Thing *> things;
		for (const QString& name : names) things.push_back(doc.Find(name.toStdString()));
		SelectAt(doc, things);
	}
	static Json::Value	StoredIn(WED_Thing * in, const string& key)		// as in earth.wed.xml, of this thing or the first one in it that has this key
	{
		std::function<Json::Value(const Json::Value&)> look = [&](const Json::Value& v)
		{
			if (v["props"].isMember(key)) return v["props"][key];
			for (const Json::Value& child : v["children"])
				if (const Json::Value found = look(child); !found.isNull()) return found;
			return Json::Value();
		};
		Json::Value all;
		Json::Reader().parse(JsonOf(in).toStdString(), all);
		return look(all);
	}
	static bool	IsStored(WED_Thing * in, const QString& key, const QByteArray& json);
	void propertyWrites_data(); void propertyWrites();
	static QStringList	ForNodes(const QString& taxiway, int count, const QString& change);		// of its outer ring, as in Changes
	void propertyWritesToAll_data(); void propertyWritesToAll();
	static void	AllIn(WED_Thing * in, vector<WED_Thing *>& all);
	void writeChangesNothing();
	void linesAreCopied();
	void writeRespectsRules();
	static QString	PlainTip(const QAbstractItemModel& model, const QModelIndex& at);		// as one reads it
	void propertyModel();
	void propertyModelWrites();
	void propertyModelIsSound();

	void	Show(PropertyTable& t)							// and gives it the keyboard
	{
		t.window.show();
		QTRY_VERIFY2((HasFocus(&t.window) && QApplication::activeWindow() == &t.window) || AskForFocus(&t.window), qPrintable(WhoHasFocus()));
	}
	void paleTextHasColorOfTable();
	void openedFieldSavesNothing_data(); void openedFieldSavesNothing();
	void numbersAsTyped_data(); void numbersAsTyped();
	void checkBoxCells();
	void keysInTheTable();
	void pressEndsEditThatAsks();
	void endCellEdit();
	void keysThatLeaveAField_data(); void keysThatLeaveAField();
	void applyToAll();

	static string	ThingsToChoose(void)					// JSON. In a function, as moc stumbles over it outside.
	{
		return R"JSON([
			{"class": "WED_RoadNode", "ref": "e", "props": {"hierarchy.name": "R3", "point.latitude": 42.013, "point.longitude": -71.002}},
			{"class": "WED_RoadNode", "ref": "f", "props": {"hierarchy.name": "R4", "point.latitude": 42.014, "point.longitude": -71.002}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Lane", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 5}, "sources": ["e", "f"]},
			{"class": "WED_RoadNode", "ref": "g", "props": {"hierarchy.name": "R5", "point.latitude": 42.013, "point.longitude": -71.003}},
			{"class": "WED_RoadNode", "ref": "h", "props": {"hierarchy.name": "R6", "point.latitude": 42.014, "point.longitude": -71.003}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Unknown", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 99}, "sources": ["g", "h"]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Lined", "taxiway.surface": "Concrete"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.019, "point.longitude": -71.0, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.019, "point.longitude": -71.001, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.020, "point.longitude": -71.001, "markings.marking": ["Solid Yellow"]}}]}]}])JSON";
	}
	// The names of the roads are not in the order of their numbers
	#define ROADS_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/airport/lines/1_solid_yellow.lin line.lin\nEXPORT lib/test/roads.net roads.net\n" }, { "line.lin", "A\n850\nLINE_PAINT\n" }, \
							  { "roads.net", "A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n#VROAD secondary\nROAD_DRAPED 0 3 0 0\nROAD_DRAPE_CHOICE 0 7\n#VROAD primary\nROAD_DRAPED 0 5 0 0\nROAD_DRAPE_CHOICE 0 7\n" \
								"#VROAD local\nROAD_DRAPED 0 8 0 0\nROAD_DRAPE_CHOICE 0 7\n" } }, "Resources/default scenery/TestDefault"
	void	WithChoices(Doc& doc)							// needs ROADS_LIBRARY
	{
		doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToChoose().c_str()), string());
	}
	#define CHOICES(doc)	do { WithChoices(doc); if (QTest::currentTestFailed()) return; } while (0)
	void choices();
	void roadsWithoutSidewalks();
	void signModel_data(); void signModel();
	void signEdits();
	void signPicture();
	void signsInTheTable();
	void wideSign_data(); void wideSign();
	void signEditor();
	void signEnds_data(); void signEnds();

private:
	// The options of a tool: one property of each kind that a WED_ToolOption can edit, a set of several, and a list that can grow
	struct StOptions : public IPropertyObject {
		struct Option {
			PropertyInfo_t		info;
			PropertyVal_t		val;
			PropertyDict_t		choices;
			bool				is_length = false;		// as WED_PropDoubleTextMeters: val is in meters, and what the user sees in the unit of the moment
		};
		vector<Option>			all;
		int						writes = 0;
		std::function<void(int n)>	on_write;

		int		Add(int kind, const char * name)
		{
			Option o;
			o.info.prop_kind = o.val.prop_kind = kind;
			o.info.prop_name = name;
			o.info.can_edit = 1;
			if (kind == prop_Double) o.info.decimals = 2;
			if (kind == prop_Enum || kind == prop_EnumSet)
			{
				o.choices = { { 10, { "Asphalt", true } }, { 11, { "Concrete", true } }, { 12, { "Transparent, with a long name", true } } };
				o.info.domain = 1;
			}
			all.push_back(o);
			return int(all.size()) - 1;
		}
		StOptions()				// in the order of the names in kOptions
		{
			all[Add(prop_Bool, "Center")].val.int_val = 1;
			all[Add(prop_Enum, "Surface")].val.int_val = 10;
			all[Add(prop_EnumSet, "Markings")].info.exclusive = 1;
			all[Add(prop_Int, "Slop")].val.int_val = 7;
			Option& height = all[Add(prop_Double, "Height")];
			height.val.double_val = 10.123;
			height.info.units = "m";
			all[Add(prop_String, "Resource")].val.string_val = "lib/one.pol";
			all[Add(prop_EnumSet, "Departure")].val.set_val = { 10, 12 };
			all[Add(prop_TaxiSign, "Text")].val.string_val = "{@L}A";
		}
		int		FindProperty(const char * name) const override
		{
			for (size_t n = 0; n < all.size(); ++n) if (all[n].info.prop_name == name) return int(n);
			return -1;
		}
		int		CountProperties(void) const override								{ return int(all.size()); }
		void	GetNthPropertyInfo(int n, PropertyInfo_t& info) const override
		{
			info = all.at(n).info;
			if (all[n].is_length) info.units = gIsFeet ? "ft" : "m";
		}
		void	GetNthPropertyDict(int n, PropertyDict_t& dict) const override		{ dict = all.at(n).choices; }
		void	GetNthPropertyDictItem(int n, int e, string& item) const override	{ if (all.at(n).choices.count(e)) item = all.at(n).choices.at(e).first; }
		void	GetNthProperty(int n, PropertyVal_t& val) const override
		{
			val = all.at(n).val;
			if (all[n].is_length && gIsFeet) val.double_val *= MTR_TO_FT;
		}
		void	SetNthProperty(int n, const PropertyVal_t& val) override
		{
			all.at(n).val = val;
			if (all[n].is_length && gIsFeet) all[n].val.double_val *= FT_TO_MTR;
			++writes;
			if (on_write) on_write(n);
		}
		void	DeleteNthProperty(int) override										{ }
	};
	struct OptionWindow;

private Q_SLOTS:
	#define OPTION(o)																										\
		o.window.show();																									\
		QTRY_VERIFY2((HasFocus(&o.window) && QApplication::activeWindow() == &o.window) || AskForFocus(&o.window), qPrintable(WhoHasFocus()));	\
		o.away->setFocus()
	void optionWrites_data(); void optionWrites();
	void optionTyping();
	void optionUnitChange();
	void optionLists();
	void optionListClosedByAClick();
	void optionShowsWhatIsNotInTheList();
	void optionPopup();
	void optionPopupInANarrowBar();
	void optionSign();
	void optionPopupIsLost_data(); void optionPopupIsLost();
	void optionClickOfAnAgent();
	void optionMatches();
	void optionCheckKeepsTheFocus();
	void optionIsLost_data(); void optionIsLost();

private:
	struct StoredOptions;

	// What a WED wrote before lengths got their unit: in a new package, and after each option was changed over MCP. In meters.
	// Choices are stored as the numbers that they have in the running WED, so a new one in an enum changes those behind it.
	struct OptionInFile { const char * key, * usual, * other; };
	static const vector<OptionInFile>&	OptionsInFile(void)
	{
		static const vector<OptionInFile> all = {
			{ "Airport Beacon_Kind", "133", "135" },
			{ "Autogen_Autogen Height", "10.000000", "12.500000" },
			{ "Autogen_Resource", "", "lib/a b/one, two.ags" },
			{ "Boundary_.Markings", "", "138,160" },
			{ "Boundary_Lights", "", "160" },
			{ "Boundary_Markings", "", "138" },
			{ "Exclusion Polys_Exclusion", "", "174,176" },
			{ "Exclusion Zones_Exclusions", "", "175,177" },
			{ "Facades_Height", "10.000000", "17.250000" },
			{ "Facades_Pick Walls", "1", "0" },
			{ "Facades_Resource", "", "lib/a & \"b\".fac" },
			{ "Forests_Density", "1.000000", "0.750000" },
			{ "Forests_Resource", "", "lib/f.for" },
			{ "Helipad_Edge Lights", "16", "15" },
			{ "Helipad_Markings", "131", "131" },
			{ "Helipad_Roughness", "0.250000", "0.500000" },
			{ "Helipad_Shoulder", "86", "91" },
			{ "Helipad_Surface", "49", "30" },
			{ "Hole_.Markings", "", "138,160" },
			{ "Hole_Lights", "", "160" },
			{ "Hole_Markings", "", "138" },
			{ "Light Fixture_Approach Angle", "3.000000", "3.250000" },
			{ "Light Fixture_Fixture Type", "63", "64" },
			{ "Lines_Resource", "", "lib/l.lin" },
			{ "Objects_Object", "", "lib/o.obj" },
			{ "Objects_Show with", "810", "812" },
			{ "Objects_max Heading", "0.000000", "355.500000" },
			{ "Objects_min Heading", "0.000000", "10.500000" },
			{ "Polygons_Heading", "0.000000", "45.500000" },
			{ "Polygons_Resource", "", "lib/p.pol" },
			{ "Polygons_Use Texture Map - Orthophoto", "0", "1" },
			{ "Ramp Start_Airlines", "", "ual aal" },
			{ "Ramp Start_Equipment Type", "", "193,196" },
			{ "Ramp Start_Ramp Operation Type", "756", "758" },
			{ "Ramp Start_Ramp Start Type", "203", "204" },
			{ "Ramp Start_Size", "753", "751" },
			{ "Roads_Layer", "0", "1" },
			{ "Roads_Name", "N", "A 1" },
			{ "Roads_Resource", "lib/g10/roads.net", "lib/r.net" },
			{ "Roads_Slop", "10", "12" },
			{ "Roads_Type", "100", "55" },
			{ "Runway_Appch", "81", "74" },
			{ "Runway_Center", "1", "0" },
			{ "Runway_Dist", "1", "0" },
			{ "Runway_Edge", "7", "8" },
			{ "Runway_Marks", "119", "119" },
			{ "Runway_REIL", "10", "10" },
			{ "Runway_Rough", "0.250000", "0.100000" },
			{ "Runway_Shoulder", "86", "86" },
			{ "Runway_Surface", "49", "30" },
			{ "Runway_TDZL", "0", "1" },
			{ "Sealane_Buoys", "1", "0" },
			{ "Shapes_Property Text", "", "x=1" },
			{ "Sign_Size", "19", "18" },
			{ "Sign_Style", "24", "24" },
			{ "Sign_Text", "{@L}A", "{@Y}B{@@}{@R}1" },
			{ "Strings_Resource", "", "lib/s.str" },
			{ "Strings_Spacing", "5.000000", "7.500000" },
			{ "Taxi Routes_Allowed Vehicles", "208", "208" },
			{ "Taxi Routes_Arrival", "", "280,406" },
			{ "Taxi Routes_Departure", "", "280" },
			{ "Taxi Routes_ILS", "", "406" },
			{ "Taxi Routes_Name", "N", "B 2" },
			{ "Taxi Routes_Oneway", "1", "0" },
			{ "Taxi Routes_Runway", "477", "678" },
			{ "Taxi Routes_Size", "753", "751" },
			{ "Taxi Routes_Slop", "10", "15" },
			{ "Taxilines_.Markings", "", "138,160" },
			{ "Taxilines_Lights", "", "160" },
			{ "Taxilines_Markings", "", "138" },
			{ "Taxiway_.Markings", "", "138,160" },
			{ "Taxiway_Heading", "0.000000", "123.450000" },
			{ "Taxiway_Lights", "", "160" },
			{ "Taxiway_Markings", "", "138" },
			{ "Taxiway_Pavement", "49", "30" },
			{ "Taxiway_Roughness", "0.250000", "0.400000" },
			{ "Tower Viewpoint_Tower Height", "25.000000", "12.300000" },
			{ "Truck Destination_Truck Types", "", "212,218" },
			{ "Truck Parking_Baggage Cars", "3", "5" },
			{ "Truck Parking_Truck Type", "218", "212" },
			{ "Vertex_Show Node Numbers", "0", "1" },
			{ "Vertex_Snap To Vertices", "0", "1" },
			{ "Windsock_Lit", "0", "1" },
		};
		return all;
	}

	// New documents take the options of the last one saved. This gives them the defaults, and at its end what there was.
	struct DefaultOptions {
		map<string, string>		old;
		DefaultOptions()
		{
			map<string, string> none = { { "map_Taxi Routes_.", "" }, { "map_Truck Parking_.", "" } };
			for (auto& o : OptionsInFile()) none[string("map_") + o.key] = "";
			WED_Document::WriteGlobalPrefs();
			for (auto& p : none) old[p.first] = GUI_GetPrefString("doc_prefs", p.first.c_str(), "");
			Set(none);
		}
		~DefaultOptions()		{ Set(old); }
		static void	Set(const map<string, string>& prefs)
		{
			WED_Document::WriteGlobalPrefs();
			for (auto& p : prefs) GUI_SetPrefString("doc_prefs", p.first.c_str(), p.second.c_str());
			XQt_MakeSharedCurrent();
			WED_Document::ReadGlobalPrefs();
		}
	};

	static PropertyVal_t	OptionOf(const Doc& doc, const char * tool, const char * name)
	{
		ChooseTool(doc, tool);
		return OptionOf(doc, name);
	}
	static void	SetOption(const Doc& doc, const char * tool, const char * name, std::function<void(PropertyVal_t& val)> change);

private Q_SLOTS:
	void optionPrefs_data(); void optionPrefs();
	void optionPrefsUnits_data(); void optionPrefsUnits();
	void optionPrefsText_data(); void optionPrefsText();
	void optionPrefsHidden_data(); void optionPrefsHidden();
private:
	// A window with OpenGL content and the frame round it
	struct FrameWindow {
		StOptions						ten, one;			// their options
		TestWindow						w;
		XWinQtImpl *					im;
		vector<WED_MapFrame::Tool>		tools;
		std::unique_ptr<WED_MapFrame>	frame;
		vector<int>						clicked;
		vector<pair<float, float> >		tilted;

		explicit FrameWindow(const vector<WED_MapFrame::Tool>& more = {}, int width = 700, int height = 400) : w(vector<int>({ 50, 50, 50 + width, 50 + height }).data()), im(ImplOf(&w))
		{
			ten.all[ten.Add(prop_Enum, "Shoulder")].val.int_val = 11;
			ten.all[ten.Add(prop_Bool, "Last")].val.int_val = 0;
			one.all.resize(1);
			w.SetMinContentSize(200, 200);
			tools = { { "Ten", 't', &ten }, { "One", 0, &one }, { "Plain", 'p', nullptr } };
			tools.insert(tools.end(), more.begin(), more.end());
			frame.reset(new WED_MapFrame(&w, &w, tools));
			frame->on_tool = [this](int n) { clicked.push_back(n); };
			frame->on_tilt = [this](float x, float y) { tilted.push_back({ x, y }); };
		}
		QToolBar *		Bar(void) const			{ return im->findChild<QToolBar *>("tool_options"); }
		QToolButton *	More(void) const		{ return Bar() ? Bar()->findChild<QToolButton *>("qt_toolbar_ext_button") : nullptr; }
		QToolButton *	Button(const string& name) const
		{
			for (QToolButton * b : im->findChildren<QToolButton *>()) if (b->text().toStdString() == name) return b;
			return nullptr;
		}
		QList<WED_ToolOption *>	Options(void) const
		{
			QList<WED_ToolOption *> all;
			for (QWidget * o : Bar() ? Bar()->findChildren<QWidget *>() : QList<QWidget *>())
				if (WED_ToolOption * option = dynamic_cast<WED_ToolOption *>(o)) all << option;
			return all;
		}
		WED_ToolOption *	Option(const char * name) const		// the label or the box begins with it
		{
			for (WED_ToolOption * o : Options())
			{
				const QLabel * label = o->findChild<QLabel *>();
				const QCheckBox * check = o->findChild<QCheckBox *>();
				if ((label ? label->text() : check ? check->text() : QString()).startsWith(name)) return o;
			}
			return nullptr;
		}
		void	Only(const QStringList& names)			// hides the others
		{
			for (auto& o : ten.all)
				if (!names.contains(QString::fromStdString(o.info.prop_name))) o.info.prop_name = "." + o.info.prop_name;
		}
		void	Show(int n)						{ frame->ShowTool(n); Settle(); }
		void	Settle(void) const				// until the new options are there and all has its place, however long that takes
		{
			QTimer made;						// ends after the frame's own one, which makes the options
			made.setSingleShot(true);
			made.start(0);
			QTRY_VERIFY(!made.isActive());
			// From here only what the program has posted itself, and nothing from the system. So a bar that waits for the mouse or for a new size fails.
			for (int n = 0; n < 20; ++n) QCoreApplication::sendPostedEvents();		// each time only what is there already, and a layout posts the next one
		}
		void	Click(QWidget * widget, int x = -1) const
		{
			QTest::mouseClick(im->windowHandle(), Qt::LeftButton, Qt::NoModifier, widget->mapTo(im, x < 0 ? widget->rect().center() : QPoint(x, widget->height() / 2)));
		}
		bool	HasMapFocus(void) const			{ return im->focusWidget() == im->content; }
	};
	struct KeepLook {							// what a test does to all of the program
		QFont	font = QApplication::font();
		QMap<QByteArray, QFont>	fonts;			// of the classes that have one of their own from the system. setFont forgets them all.
		KeepLook()
		{
			for (const char * name : { "QMenu", "QMenuBar", "QMenuItem", "QMessageBox", "QLabel", "QTipLabel", "QTitleBar", "QStatusBar", "QMdiSubWindowTitleBar", "QDockWidgetTitle",
				"QPushButton", "QCheckBox", "QRadioButton", "QToolButton", "QAbstractItemView", "QListView", "QHeaderView", "QListBox", "QComboMenuItem",
				"QComboLineEdit", "QSmallFont", "QMiniFont" })
				if (QApplication::font(name) != font) fonts[name] = QApplication::font(name);
		}
		~KeepLook()
		{
			QApplication::setFont(font);
			for (auto f = fonts.cbegin(); f != fonts.cend(); ++f) QApplication::setFont(f.value(), f.key().constData());
			QApplication::setPalette(QPalette());
		}
		void	Larger(double times)			{ QFont f(font); f.setPointSizeF(f.pointSizeF() * times); QApplication::setFont(f); }
	};
	static double	Contrast(const QColor& a, const QColor& b);		// 1 to 21, as in WCAG. Pictures and signs should have 3.

private Q_SLOTS:
	#define FRAME(f)																										\
		QVERIFY(f.Bar() && f.Button("Ten"));																				\
		QTRY_VERIFY2((HasFocus(f.im) && QApplication::activeWindow() == f.im) || AskForFocus(f.im), qPrintable(WhoHasFocus()))
	void toolGrid();
	void chosenToolIsSeen();
	void toolIcons();
	void currentToolStandsOut_data(); void currentToolStandsOut();
	void narrowOptions_data(); void narrowOptions();
	void moreComesByItself();
	void typeBehindMore_data(); void typeBehindMore();
	void moreClosesWithoutTheKeyboard();
	void moreClosesAfterAList();
	void optionsComeWhileMoreCloses_data(); void optionsComeWhileMoreCloses();
	void tabThroughOptions();
#if LIN
	void moreOptionsInTheDark();
#endif
	void optionsLeaveTheMapItsSize_data(); void optionsLeaveTheMapItsSize();
	void optionsRebuildLater();
	void typedOptions();
	void frameIsLost_data(); void frameIsLost();
	void tiltButtons();
	void tiltArrowsStandOut_data(); void tiltArrowsStandOut();

private:
	// The document's window with them. What each option does is tested above, with stand-ins for the tools.

	static WED_MapToolNew *	ToolOf(const Doc& doc)		{ return doc.w->GetMapPane()->GetNthTool(doc.w->GetMapPane()->GetCurrentTool()); }
	static QString			ToolName(const Doc& doc)	{ return ToolOf(doc)->GetToolName(); }
	static QToolButton *	ToolButton(const Doc& doc, const char * name)		// also those that tilt the map
	{
		for (QToolButton * b : ImplOf(doc.w)->findChildren<QToolButton *>()) if (b->text() == name) return b;
		return nullptr;
	}
	void	ClickOn(const Doc& doc, const QWidget * widget)		// not Click: that closes a popup at once
	{
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, widget->mapTo(ImplOf(doc.w), widget->rect().center()));
	}
	static string	Runway(const char * name, double lat)		// no raw strings here: moc loses its way in some, and then finds no tests
	{
		Json::Value end, all;
		all["class"] = "WED_Runway";
		all["props"]["hierarchy.name"] = name;
		all["props"]["line.width"] = 45;
		end["class"] = "WED_RunwayNode";
		end["props"]["point.latitude"] = lat;
		for (double lon : { -71.01, -70.99 }) { end["props"]["point.longitude"] = lon; all["children"].append(end); }
		return all.toStyledString();
	}
	static QStringList	Shown(const Doc& doc)				// the options of the current tool, as the bar has them
	{
		QStringList names;
		for (int n = 0; n < ToolOf(doc)->CountProperties(); ++n)
		{
			PropertyInfo_t info;
			ToolOf(doc)->GetNthPropertyInfo(n, info);
			if (WED_ToolOption::IsShown(ToolOf(doc), n) && ControlOf(doc, info.prop_name)) names << QString::fromStdString(info.prop_name);
		}
		return names;
	}

private Q_SLOTS:
	void optionEditsLikeProperties();
	void optionsFollowTheTool();
	void commitKeepsMapMode();
	void lettersAfterOptions();
	void sameToolAgain();
	void mapKeepsItsSize();
	void besideTheWorldIsGrey();
	void mapWithoutScroller_data();
	// How much of this picture of the map, without widgets, shows the world where it has to be: of points without the ice at the poles, those in colour. The ground beside the world,
	// the texts and the lines of the grid are grey or white, so a map without the world has 0. The lines take up to a third of the points if the whole world is in a small window.
	static double	World(const Doc& doc, const QImage& image)
	{
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		double v[4];
		map->GetMapVisibleBounds(v[0], v[1], v[2], v[3]);
		const double l = max(v[0], -180.0), b = max(v[1], -60.0), r = min(v[2], 180.0), t = min(v[3], 60.0), scale = image.devicePixelRatio();
		int all = 0, seen = 0;
		for (int x = 1; x < 20; ++x)
			for (int y = 1; y < 20; ++y)
			{
				const Point2 p = map->LLToPixel(Point2(l + (r - l) * x / 20, b + (t - b) * y / 20));
				const QPoint at(int(p.x() * scale), image.height() - 1 - int(p.y() * scale));
				if (!image.rect().contains(at)) continue;
				const QColor c = image.pixelColor(at);
				++all;
				seen += max({ c.red(), c.green(), c.blue() }) - min({ c.red(), c.green(), c.blue() }) > 12;
			}
		return all ? double(seen) / all : 0;
	}
	void mapWithoutScroller();
	void viewStaysTheSame_data(); void viewStaysTheSame();
	void cornerButtonsTilt();
	void cornerLeavesTheMapTheRest();
	void optionRedrawsMap();
	void agentSeesMinimizedWindow();
	void agentClicksRoundTheMap();

private:
	static void	AllAirlines(WED_Thing * in, QStringList& all);	// of the ramp starts
	static string	Taken(const Doc& doc, const char * name, const char * text);		// what the current tool makes of a text. It keeps its own

private Q_SLOTS:
	void typedOptionIsUsed_data(); void typedOptionIsUsed();
	void closeWithOpenOption_data(); void closeWithOpenOption();
	void undoLeavesOptions();

	#define TEXTURE(t)																										\
		TextureWindow t([this] { return NewDoc(); });																		\
		FILL(t.doc);																										\
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());	\
		SelectThings(t.doc, { "photo" });																					\
		t.window.show();																									\
		t.window.activateWindow();																							\
		QVERIFY(QTest::qWaitForWindowActive(&t.window));																	\
		QTRY_VERIFY(TextureWindow::IsPhoto(t.At(0.5, 0.6)));																\
		t.Tool("Vertex Tool")->click()

	static double	StoredS(const Doc& doc)			{ return StoredIn(doc.Find("photo"), "texture_node.s").asDouble(); }		// of the first corner
	void textureEditor();
	static QList<QPointF>	Corners(const Doc& doc, const string& name);
	void textureClickChangesNothing_data(); void textureClickChangesNothing();
	void textureDragMovesOneCorner();
	void textureWithoutParts_data(); void textureWithoutParts();
	void textureHandleClick();
	void textureDragIsKept_data(); void textureDragIsKept();
	void textureFillsTheEditor();
	void textureStaysWhereItWasMoved();
	void textureNamesAreGivenBack();
	void textureOfOthers_data(); void textureOfOthers();
	void textureLostInADrag();
	void textureDragIsInterrupted_data(); void textureDragIsInterrupted();
	void textureIsGoneInADrag();
	void textureDoubleClick();
	void textureUndoInADrag();
	void texturePressWithoutRelease();
	void textureDetachedByItsStep_data(); void textureDetachedByItsStep();
	void textureHover();
	void toolIsStoppedBeforeAMove();
	void toolForgetsWhatWasGivenUp_data(); void toolForgetsWhatWasGivenUp();
	void textureForgetsWhatWasGivenUp();
	void toolIsStoppedByItsStep();
	void textureDragAndMap();
	void signPalette();
	void lines();
	void longListsFit_data(); void longListsFit();
	void shortListsShowAll();
	void listEdits_data(); void listEdits();

	void	WithSets(Doc& doc)
	{
		doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Other zone", "excluzions.exclusion": ["Facades"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.02}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Other ramp", "ramp_start.traffic": ["Helicopters"], "point.latitude": 42.005, "point.longitude": -71.001}}])"), string());
	}
	#define SETS(doc)	do { WithSets(doc); if (QTest::currentTestFailed()) return; } while (0)
	void	WithLists(Doc& doc);								// needs ROADS_LIBRARY
	void arrowsOfLists();
	void keysOpenLists_data(); void keysOpenLists();
	void keysOpenOnlyLists();
	void fewChoicesLeaveNoRoom();
	void floatingPropertiesShowAllTabs();
	void severalChoices();
	void setEdits_data(); void setEdits();
	void setCellsInARow();
	void endWaitsForOtherWrite_data(); void endWaitsForOtherWrite();
	void keepsUnknownValues();
	void popupStaysOnTheScreen();
	void popupTakesEscape();
	void popupEditorAlone();
	void listIsThereAtOnce();
	void fileCells();
	void listClosesWithoutTheKeyboard();
	void tableRenameAsks_data(); void tableRenameAsks();
	void editEndsInOtherWrite_data(); void editEndsInOtherWrite();
	void treeDetachedInQuestion();
	void bigSelection();
	void hiddenPropertyInTheTable();
	void propertyTexts();
	void deletesTheRightKey();
	void renameAsks_data(); void renameAsks();
	void mcpLeavesDialogsToTheUser_data(); void mcpLeavesDialogsToTheUser();
	void mcpLeavesClosingToTheUser_data(); void mcpLeavesClosingToTheUser();
	void mcpGestureIsNotInterrupted_data(); void mcpGestureIsNotInterrupted();
	void mcpGestureWaitsForTheUser_data(); void mcpGestureWaitsForTheUser();
	void mcpKeepsTheWorldsName();
	void mcpSaysThatItWasClosed_data(); void mcpSaysThatItWasClosed();
	void mcpAnswersWhatToolsCause();
	void closeWithTree_data(); void closeWithTree();
	void treeInModeratorMode();
	void mapModes();
	void treeCommandsOfModerator_data(); void treeCommandsOfModerator();

	#define PANEL(p)																													\
		QTRY_VERIFY2((HasFocus(ImplOf((p).window)) && QApplication::activeWindow() == ImplOf((p).window)) || AskForFocus(ImplOf((p).window)), qPrintable(WhoHasFocus()));	\
		QVERIFY((p).IsRight())

	// In the airport: 09/27 with its sign and its route, and a second runway
	void	WithRunways(const Doc& doc)
	{
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "04/22", "line.width": 30.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.03, "point.longitude": -70.99}}]}])"), string());
	}
	#define RUNWAYS(doc)	do { WithRunways(doc); if (QTest::currentTestFailed()) return; } while (0)
	void tabRing_data(); void tabRing();
	void escapeGoesToTheMap_data(); void escapeGoesToTheMap();
	void heldReturnGoesToTheMap_data(); void heldReturnGoesToTheMap();
	void propertyPanelRefills();
	void propertyPanelKeepsWhatIsTyped_data(); void propertyPanelKeepsWhatIsTyped();
	void propertyPanelEndEdit();
	void propertyPanelStaysInPlace();
	void propertyPanelModes();
	void propertyPanelHidesTexture();
	void propertyPanelStartsInAMode_data(); void propertyPanelStartsInAMode();
	void propertyPanelTexture_data(); void propertyPanelTexture();
	void propertyPanelNarrow_data(); void propertyPanelNarrow();
	void propertyPanelGoesInItsCommand_data(); void propertyPanelGoesInItsCommand();
	static QStringList	MenuOn(const PropertyPanel& p, const QModelIndex& cell, const QString& choose = QString());
	void copyToAll();
	void menuKeyInTheTable();
	void copyToAllNotPossible();
	void removeKey();
	static string	ReferenceImage(const char * name);			// JSON. In a function, as moc stumbles over it outside.
	void clickWithoutChange_data(); void clickWithoutChange();
	void propertiesFollowSelection();
	void panelEditsAreCommands_data(); void panelEditsAreCommands();
	void treeFollowsTheTable();
	void selectionChangesUnderEditor_data(); void selectionChangesUnderEditor();
	void propertiesEndAtCommands();
	void modeIsTheMaps();
	void hiddenPropertiesWait();
	void valuesFollowDrag();
	void clickOutsidePopup();
	void popupsOfAFloatingPanel();
	void panelGoesInItsQuestion();
	void closeWithTheTextureShown_data(); void closeWithTheTextureShown();
	void fileProperty();
	void refusedWriteOfOthers();
	void propertyPanelKeepsTicks();
	void writesOfOthers_data(); void writesOfOthers();
	void libraryFilter();
	void libraryKeepsItsStateOverRebuild_data(); void libraryKeepsItsStateOverRebuild();
	void librarySearchLeavesSelectedItemInView();
	void libraryShowsTips();
	void libraryShowsIcons();
	void previewClickMarksRow();
	void clickInLibraryEndsEdit_data(); void clickInLibraryEndsEdit();
	void mousePanel();
	void mousePanelRefusesMenuButtons();
	void syntheticClickOpensNoPopup();
	void keyPanel();
	void keyPanelBehindAnother();
	void mousePanelDrags();
	void mousePanelEndsEachEdit();
	void stripLeavesKeysToMap_data(); void stripLeavesKeysToMap();
	void libraryKeepsKeysFromScenery();
	void libraryKeepsUnusedKeys_data(); void libraryKeepsUnusedKeys();
	void closeWithPanelFocused_data(); void closeWithPanelFocused();
	void libraryFollowsPackages_data(); void libraryFollowsPackages();
	void libraryLayoutIsPerUser();
	void documentAppearsAtItsSize();
	void libraryLayoutOfLargerWindow();
	void oldWindowPrefsStay_data(); void oldWindowPrefsStay();
	void uselessSplittersAreReplaced_data(); void uselessSplittersAreReplaced();
	void oldHierarchySplitterStays();
	void offscreenPositionIsReachable();
	void savedSizeStays();
	void storedPlaceStays_data(); void storedPlaceStays();
	void maximizedOnTheSecondScreen();
	void maximizedAtOnceIsStored();
	void maximizedComesBack_data(); void maximizedComesBack();
	void fullScreenComesBackMaximized();
	void missingPositionIsStoredAsShown();
	void unknownPositionKeepsStoredValue();
	void commaDecimalLocale();
	void quitCancelled();
	void closeByBoxShortcutAndQuit();
};

#endif
