// File pickers and alerts on Qt. The paths of the system stay in PlatformUtils.mac.mm, .win.cpp and .lin.cpp.

#include "PlatformUtils.h"
#include "XQtApp.qt.h"
#include "XQtKeys.qt.h"
#include "XWin.qt.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QOpenGLWidget>
#include <QPushButton>
#include <QThread>
#include <QWindow>
#include <optional>
#include <stdlib.h>
#if APL
#include <CoreFoundation/CoreFoundation.h>

void	SetOpenPanelMessage(const char * inPrompt);		// PlatformUtils.mac.mm

decltype(&CFUserNotificationDisplayAlert)	gDisplayAlert = CFUserNotificationDisplayAlert;		// tests replace it
#endif

#if LIN
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QEventLoop>
#endif

static int	sOpen = 0;				// number of dialogs

// No dialog is possible before XQt_Init, after XQt_Shutdown, or on another thread, where an assert may fail.
static bool	CanShow(void)
{
	return qApp && QThread::currentThread() == qApp->thread();
}

static void	AfterDialog(void)
{
	if (sOpen == 0) XWinQtImpl::LoseAnyGrab();		// can end in an XWinQtBusy too
	XQtKeyTracker::Get().Clear();		// a native panel keeps the releases. Auto-repeat brings back a key that is still held.
	// Windows may have been drawn meanwhile. If GLDraw showed the dialog, the rest of its frame needs its own context.
	if (XWinQtBusy::drawing)	XWinQtBusy::drawing->makeCurrent();
	else						XQt_MakeSharedCurrent();
}

#if LIN
// The desktop's own dialog, or Qt's if there is no portal. In exec() Qt waits for the portal's answer for ever, even if the portal is gone,
// and reject() doesn't end that.
static int	ExecFileDialog(QDialog& dialog)
{
	QEventLoop loop;
	QObject::connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
	QDBusServiceWatcher portal("org.freedesktop.portal.Desktop", QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForUnregistration);
	QObject::connect(&portal, &QDBusServiceWatcher::serviceUnregistered, &dialog, [&dialog]
	{
		if (!dialog.testAttribute(Qt::WA_DontShowOnScreen)) return;		// Qt's own
		LOG_MSG("W/The desktop portal has ended, and its file dialog counts as cancelled\n");
		dialog.reject();
	});
	dialog.setModal(true);
	dialog.show();
	if (dialog.isVisible()) loop.exec(QEventLoop::DialogExec);
	return dialog.result();
}
#endif

static int	RunDialog(QDialog& dialog)
{
	const char * no_dialog = XQt_IsQuitting() ? "quitting" : nullptr;
#if APL
	// If AppKit asked for the frame, its modal loops return at once. A native dialog is then lost, and Qt's own never ends.
	if (!no_dialog && XWinQtBusy::drawing) no_dialog = "drawing";
#endif
	if (no_dialog)
	{
		QMessageBox * box = qobject_cast<QMessageBox *>(&dialog);
		QString text = box ? (box->text() + ' ' + box->informativeText()).trimmed() : dialog.windowTitle();
		LOG_MSG("W/Dialog can't be shown while %s, and counts as cancelled: %s\n", no_dialog, qUtf8Printable(text));
		return QDialog::Rejected;
	}

	// Not a parent: that would delete the dialog, which is on the stack
	if (QWidget * parent = XWinQtImpl::DialogParent())
	{
		dialog.winId();					// makes the QWindow
		dialog.windowHandle()->setTransientParent(parent->windowHandle());
	}

	int result = 0;
	{
		// Only for the outermost: a timer can show an alert while a native dialog is open, and on the Mac the end of an
		// XWinQtBusy inside another one closes that dialog.
		std::optional<XWinQtLoop> busy;
		if (sOpen == 0) busy.emplace();
		struct StOpen {						// a failed assert may throw
			StOpen()	{ ++sOpen; }
			~StOpen()	{ --sOpen; }
		} open;
#if LIN
		if (qobject_cast<QFileDialog *>(&dialog))	result = ExecFileDialog(dialog);
		else
#endif
		result = dialog.exec();
	}
	AfterDialog();
	return result;
}

#if APL
// For GLDraw, where RunDialog can show nothing. The window belongs to another process, so this needs no event loop of ours. It must
// block, as a failed assert ends WED after its alert.
static void	ShowSystemAlert(const char * inMsg)
{
	CFStringRef text = QString::fromUtf8(inMsg).toCFString();
	CFOptionFlags response = 0;
	SInt32 error = gDisplayAlert(0, kCFUserNotificationCautionAlertLevel, nullptr, nullptr, nullptr, CFSTR("Alert"), text, CFSTR("OK"),
		nullptr, nullptr, &response);
	CFRelease(text);
	if (error) LOG_MSG("W/The alert can't be shown: error %d\n", (int) error);
	AfterDialog();
}
#endif

static void	SetUpBox(QMessageBox& box, QMessageBox::Icon icon, const char * title, const char * text)
{
	box.setIcon(icon);
	box.setWindowTitle(QString::fromUtf8(title));
	box.setTextFormat(Qt::PlainText);
	box.setText(QString::fromUtf8(text));
#if IBM
	box.setWindowFlag(Qt::WindowStaysOnTopHint);		// as natively, or it can end up behind another WED window
#endif
}

static vector<string>	PickFiles(int inType, bool inMulti, const char * inPrompt, const char * inAction, const char * initialPath)
{
	vector<string> files;
	if (!CanShow()) return files;

	QFileDialog dialog;
	dialog.setWindowTitle(QString::fromUtf8(inPrompt));
	switch(inType) {
	case getFile_Open:
		dialog.setFileMode(inMulti ? QFileDialog::ExistingFiles : QFileDialog::ExistingFile);
		dialog.setOption(QFileDialog::ReadOnly);		// no "new folder"
		break;
	case getFile_Save:
		dialog.setAcceptMode(QFileDialog::AcceptSave);
		break;
	case getFile_PickFolder:
		dialog.setFileMode(QFileDialog::Directory);
		dialog.setOption(QFileDialog::ShowDirsOnly);
		break;
	default:
		return files;
	}
	dialog.setLabelText(QFileDialog::Accept, QString::fromUtf8(inAction));
	if (initialPath && QFileInfo(QString::fromUtf8(initialPath)).isDir())
		dialog.setDirectory(QString::fromUtf8(initialPath));

#if APL
	// Runs when Qt has made the panel, just before it opens
	QMetaObject::invokeMethod(&dialog, [inPrompt] { SetOpenPanelMessage(inPrompt); }, Qt::QueuedConnection);
#endif

	if (RunDialog(dialog) == QDialog::Accepted)
		for (const QString& f : dialog.selectedFiles())
			if (!f.isEmpty())
				files.push_back(QDir::toNativeSeparators(QDir::cleanPath(f)).toStdString());
	return files;
}

int		GetFilePathFromUser(
					int					inType,
					const char * 		inPrompt,
					const char *		inAction,
					int					inID,
					char *				outFileName,
					int					inBufSize,
					const char *		initialPath)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->get_file_path(inType, inPrompt, inAction, outFileName, inBufSize, initialPath);
	vector<string> files = PickFiles(inType, false, inPrompt, inAction, initialPath);
	outFileName[0] = 0;					// not every caller looks at the result
	if (files.size() != 1)
		return 0;
	if (files[0].size() >= inBufSize)
	{
		DoUserAlert(("The path of this file or folder is too long:\n\n" + files[0]).c_str());
		return 0;
	}
	strcpy(outFileName, files[0].c_str());
	return 1;
}

char *	GetMultiFilePathFromUser(
					const char * 		inPrompt,
					const char *		inAction,
					int					inID,
					const char *		initialPath)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->get_multi_file_path(inPrompt, inAction, initialPath);
	string list;
	for (const string& f : PickFiles(getFile_Open, true, inPrompt, inAction, initialPath))
		list.append(f.c_str(), f.size() + 1);
	if (list.empty())
		return nullptr;

	char * ret = (char *) malloc(list.size() + 1);
	memcpy(ret, list.c_str(), list.size() + 1);
	return ret;
}

void	DoUserAlert(const char * inMsg)
{
	LOG_MSG("I/Alert %s\n",inMsg);
	if (gPlatformModalHooks) { gPlatformModalHooks->user_alert(inMsg); return; }
	if (!CanShow())
	{
		fprintf(stderr, "%s\n", inMsg);
		return;
	}
#if APL
	if (XWinQtBusy::drawing && !XQt_IsQuitting())
	{
		ShowSystemAlert(inMsg);
		return;
	}
#endif
	QMessageBox box;
	SetUpBox(box, QMessageBox::Warning, "Alert", inMsg);
	box.addButton(QMessageBox::Ok);
	RunDialog(box);
}

int		ConfirmMessage(const char * inMsg, const char * proceedBtn, const char * cancelBtn, const char * optionBtn, bool cancelIsDefault)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->confirm_message(inMsg, proceedBtn, cancelBtn, optionBtn);
	if (!CanShow()) return 0;
	QMessageBox box;
	SetUpBox(box, QMessageBox::Question, "WED", inMsg);
	QPushButton * proceed = box.addButton(QString::fromUtf8(proceedBtn), QMessageBox::AcceptRole);
	QPushButton * option = optionBtn ? box.addButton(QString::fromUtf8(optionBtn), QMessageBox::ActionRole) : nullptr;
	QPushButton * cancel = box.addButton(QString::fromUtf8(cancelBtn), QMessageBox::RejectRole);
	box.setDefaultButton(cancelIsDefault ? cancel : proceed);
	box.setEscapeButton(cancel);
	RunDialog(box);

	if (box.clickedButton() == proceed)
		return 1;
	if (option && box.clickedButton() == option)
		return 2;
	return 0;
}

int DoSaveDiscardDialog(const char * inMessage1, const char * inMessage2)
{
	if (gPlatformModalHooks) return gPlatformModalHooks->save_discard(inMessage1, inMessage2);
	if (!CanShow()) return close_Cancel;
	QMessageBox box;
#if APL
	SetUpBox(box, QMessageBox::Warning, "", inMessage1);
	box.setInformativeText(QString::fromUtf8(inMessage2));
#else
	SetUpBox(box, QMessageBox::Warning, inMessage1, inMessage2);
#endif
	// Not Qt's standard buttons: on the Mac their "Discard" reads "Don't Save"
	QPushButton * save = box.addButton("Save", QMessageBox::AcceptRole);
	QPushButton * discard = box.addButton("Discard", QMessageBox::DestructiveRole);
	QPushButton * cancel = box.addButton("Cancel", QMessageBox::RejectRole);
	box.setDefaultButton(save);
	box.setEscapeButton(cancel);
	RunDialog(box);

	if (box.clickedButton() == save)
		return close_Save;
	if (box.clickedButton() == discard)
		return close_Discard;
	return close_Cancel;
}
