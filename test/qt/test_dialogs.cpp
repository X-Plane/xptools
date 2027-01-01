// File pickers and alerts (src/Utils/PlatformUtils.qt.cpp). The tests use Qt's own dialogs, which they can operate from inside
// the program. With XWINQT_NATIVE_DIALOGS=1 the system's dialogs are used; tests that can't operate those are skipped.

#include "XWinQtTest.h"
#include "PlatformUtils.h"
#include "XQtApp.qt.h"
#include "XWin.qt.h"
#include "GUI_Defs.h"
#include <QtTest>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QSettings>
#include <QTemporaryDir>
#include <stdlib.h>
#if APL
#include <QAbstractEventDispatcher>
#include <objc/message.h>
#endif

#undef fopen			// XDefs.h replaces it by a function that is not in this program

static const char kNames[] = "\xC3\xBC \xC3\xA9 \xE6\xBC\xA2.txt";		// accents, a space, Chinese

static QStringList	sHookLog;

static int		HookFile(int type, const char *, const char *, char * out, int size, const char *)
{
	sHookLog << QString("file %1").arg(type);
	snprintf(out, size, "hook");
	return 1;
}
static char *	HookFiles(const char *, const char *, const char *)					{ sHookLog << "files"; return nullptr; }
static void		HookAlert(const char *)												{ sHookLog << "alert"; }
static int		HookConfirm(const char *, const char *, const char *, const char *)	{ sHookLog << "confirm"; return 2; }
static int		HookSave(const char *, const char *)								{ sHookLog << "save"; return close_Discard; }

static const PlatformModalHooks	kHooks = { HookFile, HookFiles, HookAlert, HookConfirm, HookSave };

#if APL
static id		Send(id object, const char * name)
{
	return ((id (*)(id, SEL)) objc_msgSend)(object, sel_registerName(name));
}

// Qt handles events once more before it opens a native panel, so a dialog can exist before this does
static id		ModalPanel(void)
{
	return Send(Send((id) objc_getClass("NSApplication"), "sharedApplication"), "modalWindow");
}

static QString	ModalPanelText(const char * property)
{
	id text = Send(ModalPanel(), property);
	return QString::fromUtf8((const char *) Send(text, "UTF8String"));
}

struct PanelButton { id button = nullptr; QString title, key; };

static void		FindButtons(id view, QList<PanelButton>& out)
{
	if (((bool (*)(id, SEL, Class)) objc_msgSend)(view, sel_registerName("isKindOfClass:"), objc_getClass("NSButton")))
	{
		PanelButton b;
		b.button = view;
		b.title = QString::fromUtf8((const char *) Send(Send(view, "title"), "UTF8String"));
		b.key = QString::fromUtf8((const char *) Send(Send(view, "keyEquivalent"), "UTF8String"));
		b.key.replace("\r", "Return").replace("\x1b", "Escape");
		if (!b.title.isEmpty()) out << b;
	}
	id views = Send(view, "subviews");
	const long count = ((long (*)(id, SEL)) objc_msgSend)(views, sel_registerName("count"));
	for (long n = 0; n < count; ++n)
		FindButtons(((id (*)(id, SEL, long)) objc_msgSend)(views, sel_registerName("objectAtIndex:"), n), out);
}
#endif

class DialogWin : public XWin {
public:
	DialogWin(int style = 0) : XWin(0, "DialogWin", xwin_style_visible | style, 50, 50, 200, 150) { }

	QStringList				log;
	bool					alert_in_click = false;
	std::function<void()>	on_timer;

	void	Timer(void) override						{ if (on_timer) on_timer(); }
	bool	Closed(void) override						{ log << "closed"; return false; }
	void	Resized(int, int) override					{ }
	void	Update(XContext) override					{ }
	void	Activate(void) override						{ }
	void	ClickDown(int, int, int) override			{ if (alert_in_click) { log << "down"; DoUserAlert("In a click"); log << "down end"; } }
	void	ClickUp(int, int, int) override				{ log << "up"; }
	void	ClickDrag(int, int, int) override			{ log << "drag"; }
	void	ClickMove(int, int) override				{ }
	void	MouseWheel(int, int, int, int) override		{ }
	void	DragEnter(int, int) override				{ }
	void	DragOver(int, int) override					{ }
	void	DragLeave(void) override					{ }
	void	ReceiveFiles(const vector<string>&, int, int) override	{ }
	int		KeyPressed(uint32_t, long, long, long) override			{ return 1; }
	int		HandleMenuCmd(xmenu, int) override						{ return 0; }
};

class DialogTests : public QObject {
	Q_OBJECT

	const bool			mNative = qEnvironmentVariableIntValue("XWINQT_NATIVE_DIALOGS") != 0;
	bool				mHadAttribute = false;
	QVariantMap			mQtSettings;			// QFileDialog writes to a file that all Qt programs share
	QTimer				mWatchdog;
	bool				mTimedOut = false;
	std::unique_ptr<QObject>	mTimers;
	int					mShown = 0;
	bool				mSettingsChanged = false;

	void	RestoreQtSettings(void)
	{
		QSettings s(QSettings::UserScope, "QtProject");
		s.remove("FileDialog");
		s.beginGroup("FileDialog");
		for (auto i = mQtSettings.cbegin(); i != mQtSettings.cend(); ++i) s.setValue(i.key(), i.value());
	}

	static QDialog *	Dialog(void)
	{
		if (QDialog * d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) return d;
		for (QWidget * w : QApplication::topLevelWidgets())			// a native one is not visible to Qt
			if (QDialog * d = qobject_cast<QDialog *>(w)) return d;
		return nullptr;
	}

	// Calls f once the dialog runs. Don't use QTest's mouse and key functions in f: they can take away the wake-up that ends
	// the dialog's event loop.
	template <class D>
	void	OnDialog(std::function<void(D *)> f)
	{
		QTimer * t = new QTimer(mTimers.get());
		connect(t, &QTimer::timeout, this, [this, t, f]
		{
			D * d = qobject_cast<D *>(Dialog());
			if (!d || !XWin::IsBusy()) return;
#if APL
			if (d->testAttribute(Qt::WA_DontShowOnScreen) && !ModalPanel()) return;		// a native picker
#endif
			t->stop();
			++mShown;
			mSettingsChanged |= std::is_same_v<D, QFileDialog>;
			f(d);
		});
		t->start(50);
	}

	static void		Key(QWidget * w, int key, Qt::KeyboardModifiers m = Qt::NoModifier)
	{
		QKeyEvent e(QEvent::KeyPress, key, m);
		QApplication::sendEvent(w, &e);
	}

	static void		Click(QMessageBox * box, const QString& text)
	{
		for (QAbstractButton * b : box->buttons())
			if (b->text() == text) { b->click(); return; }
		qWarning("no button %s", qPrintable(text));
	}

	static void		Type(QFileDialog * d, const QString& text)
	{
		d->findChild<QLineEdit *>("fileNameEdit")->setText(text);
		static_cast<QDialog *>(d)->accept();
	}

#if APL
	static void		CancelNative(QDialog * d)
	{
		d->reject();
		QAbstractEventDispatcher::instance()->interrupt();		// a real click would wake up the panel's loop
	}
#endif

	static QString	Texts(QMessageBox * box)
	{
		QStringList r;
		for (QAbstractButton * b : box->buttons()) r << b->text();
		r.sort();
		return r.join(",");
	}

	static QString	Make(const QTemporaryDir& dir, const char * name)
	{
		QFile f(dir.filePath(QString::fromUtf8(name)));
		if (!f.open(QIODevice::WriteOnly)) qFatal("can't write to the temporary folder");
		return QFileInfo(f).absoluteFilePath();
	}

	static string	Native(const QString& path)	{ return QDir::toNativeSeparators(path).toStdString(); }

private Q_SLOTS:

	void initTestCase()
	{
		mHadAttribute = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
		QSettings s(QSettings::UserScope, "QtProject");
		s.beginGroup("FileDialog");
		for (const QString& key : s.allKeys()) mQtSettings[key] = s.value(key);

		mWatchdog.setInterval(20000);
		connect(&mWatchdog, &QTimer::timeout, this, [this]
		{
			mTimedOut = true;
			QDialog * d = Dialog();
			if (!d) return;
			d->reject();
#if APL
			if (ModalPanel()) CancelNative(d);
#endif
		});
	}

	void cleanupTestCase()
	{
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, mHadAttribute);
	}

	void init()
	{
		mSettingsChanged = false;
		mTimers.reset(new QObject);
		mShown = 0;
		mTimedOut = false;
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, !mNative);
		mWatchdog.start();
	}

	void cleanup()
	{
		mWatchdog.stop();
		mTimers.reset();
		gPlatformModalHooks = nullptr;
		if (mSettingsChanged) RestoreQtSettings();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QVERIFY2(!mTimedOut, "a dialog had to be closed by the watchdog");
		QVERIFY(!XWin::IsBusy());
	}

	void hooksAnswerFirst()
	{
		const auto before = QApplication::topLevelWidgets().size();
		gPlatformModalHooks = &kHooks;
		sHookLog.clear();
		char path[100] = "";
		QCOMPARE(GetFilePathFromUser(getFile_Save, "p", "a", 0, path, sizeof(path)), 1);
		QCOMPARE(path, "hook");
		QVERIFY(!GetMultiFilePathFromUser("p", "a", 0));
		DoUserAlert("m");
		QCOMPARE(ConfirmMessage("m", "p", "c", "o"), 2);
		QCOMPARE(DoSaveDiscardDialog("1", "2"), int(close_Discard));
		QCOMPARE(sHookLog.join(","), "file 1,files,alert,confirm,save");
		QCOMPARE(QApplication::topLevelWidgets().size(), before);
	}

	void alertShowsTextAsIs()
	{
		const char * text = "<b>/a/100%s \xC3\xBC</b>\nline 2";
		OnDialog<QMessageBox>([&](QMessageBox * box)
		{
			QCOMPARE(box->text(), QString::fromUtf8(text));
			QCOMPARE(box->textFormat(), Qt::PlainText);
			QCOMPARE(box->buttons().size(), 1);
			box->buttons().first()->click();
		});
		DoUserAlert(text);
		QCOMPARE(mShown, 1);
	}

	void confirmReturnValues_data()
	{
		QTest::addColumn<QString>("click");
		QTest::addColumn<bool>("option");
		QTest::addColumn<int>("result");
		QTest::newRow("proceed of 2")	<< "West" << false << 1;
		QTest::newRow("cancel of 2")	<< "East" << false << 0;
		QTest::newRow("proceed of 3")	<< "West" << true  << 1;
		QTest::newRow("option")			<< "All"  << true  << 2;
		QTest::newRow("cancel of 3")	<< "East" << true  << 0;
	}

	void confirmReturnValues()
	{
		QFETCH(QString, click);
		QFETCH(bool, option);
		OnDialog<QMessageBox>([&](QMessageBox * box)
		{
			QCOMPARE(Texts(box), option ? "All,East,West" : "East,West");
			Click(box, click);
		});
		QTEST(ConfirmMessage("Which?", "West", "East", option ? "All" : nullptr), "result");
		QCOMPARE(mShown, 1);
	}

	void saveDiscardReturnValues()
	{
		const std::pair<const char *, int> all[] = { { "Save", close_Save }, { "Discard", close_Discard }, { "Cancel", close_Cancel } };
		for (auto& a : all)
		{
			OnDialog<QMessageBox>([&](QMessageBox * box)
			{
				QCOMPARE(Texts(box), "Cancel,Discard,Save");
				QVERIFY((box->text() + box->informativeText()).contains("package <x>?"));
				Click(box, a.first);
			});
			QCOMPARE(DoSaveDiscardDialog("Save changes...", "Save package <x>?"), a.second);
		}
		QCOMPARE(mShown, 3);
	}

	void escapeMeansCancel_data()
	{
		QTest::addColumn<bool>("close_box");
		QTest::newRow("Escape")		<< false;
		QTest::newRow("close box")	<< true;
	}

	void escapeMeansCancel()
	{
		if (mNative) QSKIP("needs real keys");
		QFETCH(bool, close_box);
		auto dismiss = [&](QMessageBox * box) { if (close_box) box->close(); else Key(box, Qt::Key_Escape); };
		OnDialog<QMessageBox>(dismiss);
		QCOMPARE(ConfirmMessage("m", "Rename", "Keep old"), 0);
		OnDialog<QMessageBox>(dismiss);
		QCOMPARE(ConfirmMessage("m", "West", "East", "All"), 0);
		OnDialog<QMessageBox>(dismiss);
		QCOMPARE(DoSaveDiscardDialog("1", "2"), int(close_Cancel));
		OnDialog<QMessageBox>(dismiss);
		DoUserAlert("m");
		QCOMPARE(mShown, 4);
	}

	void returnIsProceed()
	{
		if (mNative) QSKIP("needs real keys");
		auto enter = [](QMessageBox * box) { Key(box, Qt::Key_Return); };
		OnDialog<QMessageBox>(enter);
		QCOMPARE(ConfirmMessage("m", "Rename", "Keep old"), 1);
		OnDialog<QMessageBox>(enter);
		QCOMPARE(ConfirmMessage("m", "West", "East", "All"), 1);
		OnDialog<QMessageBox>(enter);
		QCOMPARE(ConfirmMessage("m", "Write over it", "Cancel", nullptr, true), 0);		// where it must not go by mistake
		OnDialog<QMessageBox>([](QMessageBox * box) { Click(box, "Write over it"); });
		QCOMPARE(ConfirmMessage("m", "Write over it", "Cancel", nullptr, true), 1);
		OnDialog<QMessageBox>(enter);
		QCOMPARE(DoSaveDiscardDialog("1", "2"), int(close_Save));
		QCOMPARE(mShown, 5);
	}

	void harmlessDefaultTakesEscape_data()
	{
		QTest::addColumn<QKeyCombination>("key");
		QTest::newRow("Return") << QKeyCombination(Qt::Key_Return);
		QTest::newRow("Escape") << QKeyCombination(Qt::Key_Escape);
#if APL
		QTest::newRow("Cmd+.")	<< QKeyCombination(Qt::CTRL, Qt::Key_Period);
#endif
		QTest::newRow("Space")	<< QKeyCombination(Qt::Key_Space);
		QTest::newRow("close box") << QKeyCombination(Qt::Key_unknown);
	}

	void harmlessDefaultTakesEscape()							// in the dialog that users get, whatever the other tests use
	{
		QFETCH(QKeyCombination, key);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		bool native = false;
		OnDialog<QMessageBox>([&](QMessageBox * box)
		{
			native = box->testAttribute(Qt::WA_DontShowOnScreen);
#if APL
			if (native) return CancelNative(box);
#endif
			if (key.key() == Qt::Key_unknown) return void(box->close());
			QPointer<QWidget> to = box->focusWidget() ? box->focusWidget() : box;
			Key(to, key.key(), key.keyboardModifiers());
			if (key.key() != Qt::Key_Space) return;
			QKeyEvent release(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier);
			if (to) QApplication::sendEvent(to, &release);
		});
		QCOMPARE(ConfirmMessage("m", "Write over it", "Cancel", nullptr, true), 0);
		QCOMPARE(mShown, 1);
		QVERIFY2(!native, "a button of the Mac's own dialog can't have both keys");
	}

	void otherThreadGetsNoDialog()
	{
		int confirm = -1, save = -1, file = -1;
		std::unique_ptr<QThread> t(QThread::create([&]
		{
			char path[10] = "x";
			DoUserAlert("from another thread");
			confirm = ConfirmMessage("m", "p", "c");
			save = DoSaveDiscardDialog("1", "2");
			file = GetFilePathFromUser(getFile_Open, "p", "a", 0, path, sizeof(path));
		}));
		t->start();
		QVERIFY(t->wait(5000));
		QCOMPARE(confirm, 0);
		QCOMPARE(save, int(close_Cancel));
		QCOMPARE(file, 0);
	}

	// The release goes to the dialog, and may never arrive
	void alertInClickEndsGesture()
	{
		DialogWin w;
		w.alert_in_click = true;
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle()));
		QTRY_VERIFY(w.mImpl->ready);
		OnDialog<QMessageBox>([](QMessageBox * box) { box->buttons().first()->click(); });
		QMouseEvent press(QEvent::MouseButtonPress, QPointF(20, 20), w.mImpl->content->mapToGlobal(QPointF(20, 20)),
							Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
		QApplication::sendEvent(w.mImpl->content, &press);
		QCOMPARE(w.log.join(","), "down,down end,up");
		QCOMPARE(mShown, 1);
	}

	void closeWaitsForDialog()
	{
		DialogWin w;
		QTRY_VERIFY(w.mImpl->ready);
		OnDialog<QMessageBox>([&](QMessageBox * box)
		{
			w.mImpl->RequestClose();
			QVERIFY(w.log.isEmpty());
			box->buttons().first()->click();
		});
		DoUserAlert("m");
		QVERIFY(w.log.isEmpty());
		QTRY_COMPARE(w.log.join(","), "closed");
	}

	void dialogsInARowKeepParent_data()
	{
		QTest::addColumn<QString>("change");
		QTest::newRow("nothing")	<< "";
		QTest::newRow("deleted")	<< "deleted";
		QTest::newRow("hidden")		<< "hidden";
	}

	// Just after a dialog no window is active. One without a parent can end up behind the window that it blocks.
	void dialogsInARowKeepParent()
	{
		if (mNative) QSKIP("Qt can't see the parent of a native one");
		QFETCH(QString, change);
		DialogWin first;
		QVERIFY(QTest::qWaitForWindowActive(first.mImpl->windowHandle()));
		std::unique_ptr<DialogWin> last(new DialogWin);
		QVERIFY(QTest::qWaitForWindowActive(last->mImpl->windowHandle()));

		QWindow * parent = nullptr;
		auto ask = [&]
		{
			OnDialog<QMessageBox>([&](QMessageBox * box)
			{
				parent = box->windowHandle()->transientParent();
				(void) QTest::qWaitFor([&] { return box->isActiveWindow(); }, 1000);		// so that the window isn't any more
				Click(box, "Discard");
			});
			return DoSaveDiscardDialog("1", "2");
		};
		QCOMPARE(ask(), int(close_Discard));
		QCOMPARE(parent, last->mImpl->windowHandle());

		if (change == "deleted")	last.reset();
		if (change == "hidden")		last->SetVisible(false);
		QWindow * want = (change.isEmpty() ? last.get() : &first)->mImpl->windowHandle();
		QCOMPARE(ask(), int(close_Discard));
		QCOMPARE(parent, want);

		DialogWin modal(xwin_style_modal);
		QCOMPARE(modal.mImpl->windowHandle()->transientParent(), want);
		modal.SetVisible(false);

		last.reset();
		first.SetVisible(false);
		QCOMPARE(ask(), int(close_Discard));
		QVERIFY(parent != first.mImpl->windowHandle());
	}

	// A native panel keeps the release to itself
	void keyIsUpAfterDialog()
	{
		DialogWin w;
		QTRY_VERIFY(w.mImpl->ready);
		auto key = [&](QEvent::Type type, bool repeat)
		{
			QKeyEvent e(type, Qt::Key_A, Qt::NoModifier, "a", repeat);
			QApplication::sendEvent(w.mImpl->content, &e);
		};
		key(QEvent::KeyPress, false);
		QVERIFY(XWin::IsKeyDown(GUI_VK_A));
		OnDialog<QMessageBox>([](QMessageBox * box) { box->buttons().first()->click(); });
		DoUserAlert("m");
		QVERIFY(!XWin::IsKeyDown(GUI_VK_A));
		key(QEvent::KeyPress, true);				// still held
		QVERIFY(XWin::IsKeyDown(GUI_VK_A));
		key(QEvent::KeyRelease, false);
		QVERIFY(!XWin::IsKeyDown(GUI_VK_A));
	}

	void dialogWhileQuittingIsLogged()
	{
		FILE * old_log = gLogFile;
		QTemporaryDir dir;
		FILE * log = fopen(dir.filePath("log").toLocal8Bit().constData(), "w+");
		QVERIFY(log);
		int result = -1;
		QTimer::singleShot(0, mTimers.get(), [&]
		{
			XQt_Quit();
			gLogFile = log;
			result = DoSaveDiscardDialog("Save changes...", "Save package <x>?");
			gLogFile = old_log;
		});
		XQt_Run();
		char text[1000] = "";
		rewind(log);
		fread(text, 1, sizeof(text) - 1, log);
		fclose(log);
		QCOMPARE(result, int(close_Cancel));
		QVERIFY2(strstr(text, "Save package <x>?"), text);
	}

	// exec() shows a dialog before its loop ends at once, and a native panel has a loop of its own
	void dialogWhileQuittingIsNotShown()
	{
		struct Filter : public QObject {
			int		shown = 0;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() == QEvent::Show && qobject_cast<QDialog *>(o)) ++shown;
				return false;
			}
		} filter;
		int save = -1, confirm = -1, picked = -1;
		char path[100] = "old";
		QTimer::singleShot(0, mTimers.get(), [&]
		{
			XQt_Quit();
			mSettingsChanged = true;
			save = DoSaveDiscardDialog("1", "2");
			confirm = ConfirmMessage("Which?", "West", "East", "All");
			picked = GetFilePathFromUser(getFile_Open, "Pick", "Choose", 0, path, sizeof(path));
		});
		qApp->installEventFilter(&filter);
		XQt_Run();
		QCOMPARE(save, int(close_Cancel));
		QCOMPARE(confirm, 0);
		QCOMPARE(picked, 0);
		QCOMPARE(path, "");
		QCOMPARE(filter.shown, 0);
	}

	// WED's assert handler throws, and some callers catch
	void throwInDialog()
	{
#if !LIN
		QSKIP("only tried on Linux");
#endif
		struct Filter : public QObject {
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() == QEvent::Show && qobject_cast<QDialog *>(o)) throw 1;
				return false;
			}
		} filter;
		bool caught = false;
		qApp->installEventFilter(&filter);
		try { DoUserAlert("m"); } catch (int) { caught = true; }
		qApp->removeEventFilter(&filter);
		QVERIFY(caught);
		QVERIFY(!XWin::IsBusy());

		// The next dialog must hold back close and quit again
		bool shown = false, busy = false;
		QTimer::singleShot(200, mTimers.get(), [&]
		{
			QDialog * d = Dialog();
			if (!d) return;
			shown = true;
			busy = XWin::IsBusy();
			d->reject();
		});
		DoUserAlert("m");
		QVERIFY(shown);
		QVERIFY(busy);
	}

	void pickerCancelled()
	{
		if (mNative) QSKIP("can't close a native picker");
		for (int type : { getFile_Open, getFile_Save, getFile_PickFolder })
		{
			char path[100] = "old";
			OnDialog<QFileDialog>([](QFileDialog * d) { d->reject(); });
			QCOMPARE(GetFilePathFromUser(type, "Pick", "Choose", 0, path, sizeof(path)), 0);
			QCOMPARE(path, "");
		}
		OnDialog<QFileDialog>([](QFileDialog * d) { d->reject(); });
		QVERIFY(!GetMultiFilePathFromUser("Pick", "Choose", 0));
		QCOMPARE(mShown, 4);
	}

	void pickFile()
	{
		if (mNative) QSKIP("can't select in a native picker");
		QTemporaryDir dir;
		const QString file = Make(dir, kNames);
		char path[1024] = "";
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			QCOMPARE(d->windowTitle(), "Pick");
			QCOMPARE(d->labelText(QFileDialog::Accept), "Choose");
			QCOMPARE(d->fileMode(), QFileDialog::ExistingFile);
			QCOMPARE(d->acceptMode(), QFileDialog::AcceptOpen);
			QCOMPARE(d->directory().canonicalPath(), QDir(dir.path()).canonicalPath());
			Type(d, file);
		});
		QCOMPARE(GetFilePathFromUser(getFile_Open, "Pick", "Choose", 0, path, sizeof(path), dir.path().toUtf8().constData()), 1);
		QCOMPARE(string(path), Native(file));
		QVERIFY(QFile::exists(QString::fromUtf8(path)));
	}

	void pickFolder()
	{
		if (mNative) QSKIP("can't select in a native picker");
		QTemporaryDir dir;
		const QString sub = dir.filePath(QString::fromUtf8("\xC3\xBC folder"));
		QVERIFY(QDir().mkdir(sub));
		char path[1024] = "";
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			QCOMPARE(d->fileMode(), QFileDialog::Directory);
			Type(d, sub);
		});
		QCOMPARE(GetFilePathFromUser(getFile_PickFolder, "Pick", "Choose", 0, path, sizeof(path), dir.path().toUtf8().constData()), 1);
		QCOMPARE(string(path), Native(sub));
	}

	void saveFile()
	{
		if (mNative) QSKIP("can't type in a native picker");
		QTemporaryDir dir;
		const QString file = dir.filePath("new name");
		char path[1024] = "apt.dat";
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			QCOMPARE(d->acceptMode(), QFileDialog::AcceptSave);
			QVERIFY(d->selectedFiles().filter("apt.dat").isEmpty());
			Type(d, file);
		});
		QCOMPARE(GetFilePathFromUser(getFile_Save, "Save", "Export", 0, path, sizeof(path)), 1);
		QCOMPARE(string(path), Native(file));			// no extension added
		QVERIFY(!QFile::exists(file));
	}

	void saveOverExistingFileAsks()
	{
		if (mNative) QSKIP("can't type in a native picker");
		QTemporaryDir dir;
		const QString file = Make(dir, "there.dat");
		char path[1024] = "";
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			OnDialog<QMessageBox>([](QMessageBox * box) { box->button(QMessageBox::No)->click(); });
			Type(d, file);
			QVERIFY(d->isVisible());
			d->reject();
		});
		QCOMPARE(GetFilePathFromUser(getFile_Save, "Save", "Export", 0, path, sizeof(path)), 0);
		QCOMPARE(mShown, 2);
	}

	void missingInitialPath()
	{
		if (mNative) QSKIP("can't close a native picker");
		for (const char * initial : { "", "/no/such/folder" })
		{
			OnDialog<QFileDialog>([](QFileDialog * d) { QVERIFY(d->directory().exists()); d->reject(); });
			QVERIFY(!GetMultiFilePathFromUser("Pick", "Choose", 0, initial));
		}
		QCOMPARE(mShown, 2);
	}

	void multiFileFormat()
	{
		if (mNative) QSKIP("can't select in a native picker");
		QTemporaryDir dir;
		const QString files[2] = { Make(dir, "a b"), Make(dir, "\xC3\xBC") };
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			QCOMPARE(d->fileMode(), QFileDialog::ExistingFiles);
			Type(d, QString::fromUtf8("\"a b\" \"\xC3\xBC\""));
		});
		char * list = GetMultiFilePathFromUser("Pick", "Choose", 0, dir.path().toUtf8().constData());
		QVERIFY(list);
		const char * p = list;
		for (auto& f : files)
		{
			QCOMPARE(string(p), Native(f));
			p += strlen(p) + 1;
		}
		QCOMPARE(*p, '\0');
		free(list);
	}

	void longPathDoesNotOverflow()
	{
		if (mNative) QSKIP("can't select in a native picker");
		QTemporaryDir dir;
		const QString file = Make(dir, kNames);
		const int len = Native(file).size();
		for (int size : { len + 1, len, 10 })
		{
			vector<char> buf(len + 20, '#');
			OnDialog<QFileDialog>([&](QFileDialog * d) { Type(d, file); });
			QString alert;
			mShown = 0;
			if (size <= len) OnDialog<QMessageBox>([&](QMessageBox * box) { alert = box->text(); box->buttons().first()->click(); });
			const int result = GetFilePathFromUser(getFile_Open, "Pick", "Choose", 0, buf.data(), size, dir.path().toUtf8().constData());
			QCOMPARE(result, size > len ? 1 : 0);
			QCOMPARE(mShown, size > len ? 1 : 2);
			QCOMPARE(alert.contains(QString::fromStdString(Native(file))), size <= len);
			QCOMPARE(string(buf.data()), size > len ? Native(file) : string());
			for (int n = size; n < (int) buf.size(); ++n) QCOMPARE(buf[n], '#');
		}
	}

#if APL
	void openPanelShowsPrompt_data()
	{
		QTest::addColumn<int>("type");
		QTest::addColumn<QString>("message");
		QTest::newRow("open")		<< int(getFile_Open)		<< "Pick \xC3\xBC";
		QTest::newRow("multi")		<< -1						<< "Pick \xC3\xBC";
		QTest::newRow("folder")		<< int(getFile_PickFolder)	<< "Pick \xC3\xBC";
		QTest::newRow("save")		<< int(getFile_Save)		<< "";			// shows its title
	}

	// macOS doesn't show the title of an open panel
	void openPanelShowsPrompt()
	{
		QFETCH(int, type);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		QString title, message;
		OnDialog<QFileDialog>([&](QFileDialog * d)
		{
			title = ModalPanelText("title");
			message = ModalPanelText("message");
			CancelNative(d);
		});
		char path[100] = "";
		if (type < 0)	QVERIFY(!GetMultiFilePathFromUser("Pick \xC3\xBC", "Choose", 0));
		else			QCOMPARE(GetFilePathFromUser(type, "Pick \xC3\xBC", "Choose", 0, path, sizeof(path)), 0);
		QCOMPARE(title, "Pick \xC3\xBC");
		QTEST(message, "message");
	}

	void nativeFolderHasNoTrailingSlash()
	{
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		QTemporaryDir dir;
		const QString folder = QFileInfo(dir.path()).canonicalFilePath() + "/\xC3\xBC";
		QVERIFY(QDir().mkdir(folder));
		// OK as soon as the panel was there once gave the folder above this one. Probably it knows its folder only a moment later, as AppKit shows it from
		// another process. So wait until it says the right one.
		QString chosen;
		int looked = 0;
		OnDialog<QFileDialog>([&](QFileDialog *)
		{
			QTimer * wait = new QTimer(mTimers.get());
			connect(wait, &QTimer::timeout, this, [&, wait]
			{
				id url = ModalPanel() ? Send(ModalPanel(), "URL") : nullptr;
				chosen = url ? QString::fromUtf8((const char *) Send(Send(url, "path"), "UTF8String")) : "nothing";
				if (QFileInfo(chosen).canonicalFilePath() != folder && ++looked < 100) return;
				wait->stop();
				id app = Send((id) objc_getClass("NSApplication"), "sharedApplication");
				((void (*)(id, SEL, long)) objc_msgSend)(app, sel_registerName("stopModalWithCode:"), 1);		// NSModalResponseOK
				QAbstractEventDispatcher::instance()->wakeUp();
			});
			wait->start(50);
		});
		char path[1024] = "";
		QCOMPARE(GetFilePathFromUser(getFile_PickFolder, "Pick", "Choose", 0, path, sizeof(path), folder.toUtf8().constData()), 1);
		QVERIFY2(QFileInfo(QString::fromUtf8(path)).canonicalFilePath() == folder,
				 qPrintable(QString("%1 instead of %2; the panel had %3 after %4 looks").arg(QString::fromUtf8(path), folder, chosen).arg(looked)));
		QVERIFY2(!QString::fromUtf8(path).endsWith('/'), path);
	}

	void nativeAlertKeys_data()
	{
		QTest::addColumn<QStringList>("texts");			// proceed, cancel, option; none: DoSaveDiscardDialog
		QTest::addColumn<QString>("keys");
		QTest::addColumn<int>("on_return");
		QTest::addColumn<int>("on_escape");
		QTest::newRow("save")				<< QStringList()							<< "Cancel=Escape,Discard=,Save=Return"
											<< int(close_Save) << int(close_Cancel);
		QTest::newRow("confirm")			<< QStringList{ "Rename", "Cancel" }		<< "Cancel=Escape,Rename=Return"	<< 1 << 0;
		QTest::newRow("confirm, no Cancel")	<< QStringList{ "Rename", "Keep old" }		<< "Keep old=Escape,Rename=Return"	<< 1 << 0;
		QTest::newRow("confirm of 3")		<< QStringList{ "West", "Cancel", "All" }	<< "All=,Cancel=Escape,West=Return"	<< 1 << 0;
	}

	// AppKit fills in the key of the default button only while the alert has the focus
	void nativeAlertKeys()
	{
		QFETCH(QStringList, texts);
		DialogWin w;
		QTRY_VERIFY(w.GetActive());
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		for (const QString key : { "Return", "Escape" })
		{
			QStringList found;
			bool focus = false, clicked = false;
			int tries = 0;
			QTimer poll;
			OnDialog<QMessageBox>([&](QMessageBox *) { poll.start(20); });
			connect(&poll, &QTimer::timeout, this, [&]
			{
				id panel = ModalPanel();
				focus = panel && ((bool (*)(id, SEL)) objc_msgSend)(panel, sel_registerName("isKeyWindow"));
				if (!focus && ++tries < 100) return;
				poll.stop();
				QList<PanelButton> buttons;
				if (panel) FindButtons(Send(panel, "contentView"), buttons);
				for (const PanelButton& b : buttons)
				{
					found << b.title + "=" + b.key;
					if (b.key != key || clicked) continue;
					clicked = true;
					((void (*)(id, SEL, id)) objc_msgSend)(b.button, sel_registerName("performClick:"), nullptr);
				}
				if (!clicked) CancelNative(Dialog());
			});
			auto text = [&](int n) { return texts.value(n).toUtf8(); };
			const int result = texts.isEmpty() ? DoSaveDiscardDialog("Save changes?", "m") :
				ConfirmMessage("m", text(0).constData(), text(1).constData(), texts.size() > 2 ? text(2).constData() : nullptr);
			QVERIFY2(focus, "the alert didn't get the focus, or wasn't a native one");
			found.sort();
			QTEST(found.join(","), "keys");
			QVERIFY(clicked);
			QTEST(result, key == "Return" ? "on_return" : "on_escape");
		}
		QCOMPARE(mShown, 2);
	}

	void timerLeavesNativeDialogOpen_data()
	{
		QTest::addColumn<bool>("picker");
		QTest::addColumn<bool>("alert");
		QTest::addColumn<bool>("held");
		QTest::newRow("alert, plain timer")				<< false << false << false;
		QTest::newRow("picker, plain timer")			<< true  << false << false;
		QTest::newRow("alert, timer shows an alert")	<< false << true << false;
		QTest::newRow("picker, timer shows an alert")	<< true  << true << false;
		QTest::newRow("alert, mouse held")				<< false << false << true;
		QTest::newRow("picker, mouse held")				<< true  << false << true;
	}

	void timerLeavesNativeDialogOpen()
	{
		QFETCH(bool, picker);
		QFETCH(bool, alert);
		QFETCH(bool, held);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
		DialogWin w;
		QTRY_VERIFY(w.mImpl->ready);
		QPointer<QDialog> outer;
		int ticks = 0;
		bool by_test = false;
		w.on_timer = [&]
		{
			if (!outer) outer = Dialog();
			if (!outer || !ModalPanel()) return;
			++ticks;
			w.ForceRefresh();
			if (ticks == 10 && alert)
			{
				QTimer::singleShot(300, mTimers.get(), [&]
				{
					for (QWidget * t : QApplication::topLevelWidgets())
						if (QMessageBox * box = qobject_cast<QMessageBox *>(t))
							if (box != outer) box->buttons().first()->click();
				});
				DoUserAlert("From a timer");
			}
			if (ticks == 30)
			{
				by_test = true;
				if (picker)	CancelNative(outer);
				else		Click(qobject_cast<QMessageBox *>(outer), "Yes");
			}
		};
		w.SetTimerInterval(0.02);
		char path[100] = "";
		mSettingsChanged = picker;
		int result = -1;
		QTimer::singleShot(0, mTimers.get(), [&]		// Qt stops native loops only below the main one
		{
			if (held)
			{
				QMouseEvent press(QEvent::MouseButtonPress, QPointF(20, 20), w.mImpl->content->mapToGlobal(QPointF(20, 20)),
									Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
				QApplication::sendEvent(w.mImpl->content, &press);
			}
			result = picker ? GetFilePathFromUser(getFile_Open, "Pick", "Choose", 0, path, sizeof(path)) : ConfirmMessage("m", "Yes", "No");
			XQt_Quit();
		});
		XQt_Run();
		w.SetTimerInterval(0);
		QVERIFY2(by_test, qPrintable(QString("closed by the timer, at tick %1").arg(ticks)));
		QCOMPARE(w.log.join(","), held ? "up" : "");
		QCOMPARE(result, picker ? 0 : 1);
	}
#endif
};

REGISTER_QT_TEST(DialogTests)
#include "test_dialogs.moc"
