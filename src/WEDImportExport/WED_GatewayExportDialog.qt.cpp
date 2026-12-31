#include "WED_GatewayExport.h"

#if HAS_GATEWAY

#include "GUI_Help.h"
#include "PlatformUtils.h"
#include "WED_Airport.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Document.h"
#include "WED_Download.qt.h"
#include "WED_Messages.h"
#include "WED_MetadataUpdate.h"
#include "WED_ToolUtils.h"
#include "WED_Url.h"
#include "curl_http.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <map>
#include <memory>
#include <set>
#include <utility>

static QString	sUser, sPassword, sComment;						// of the last upload, until WED ends
static set<pair<string, int> >	sUncertain;						// airports that may have arrived although WED never got an ID: document and object ID. Until WED ends or an upload succeeds.
static map<pair<string, int>, QString>	sUntold;				// what became of uploads whose document closed, until the user knows

// Two pages: the form, and what became of the upload. One press of the button sends the airport once at most, and nothing else does.
class WED_GatewayExportDialog : public WED_DocDialog {
public:
	WED_GatewayExportDialog(QWidget * parent, WED_Document * doc, WED_Airport * apt);
	~WED_GatewayExportDialog();

	void	reject(void) override;
	void	ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam) override;

protected:
	void	keyPressEvent(QKeyEvent * e) override;
	bool	eventFilter(QObject * object, QEvent * e) override;	// of the whole program

private:
	void	ShowForm(void);
	void	ShowWork(const QString& text);
	void	ShowResult(const QString& text, bool failed);
	void	UpdateForm(void);

	void	Upload(void);
	void	Send(void);
	void	Poll(void);
	int		ReadAnswer(string& error, bool& uncertain);			// the new scenery ID, or -1. Ends mCurl, which must be done.
	void	SelectProblems(void);
	WED_Airport *	Airport(void);								// null if it is gone

	const pair<string, int>	mAirport;							// as in sUncertain
	QString				mName;
	CSVParser::CSVTable	mMetadata { { }, { } };					// no rows until it is there
	set<int>			mProblems;
	bool				mBusy = false;							// from the press of the button until the result is known
	bool				mTyped = false;							// something, since the form was shown

	QStackedWidget *	mPages;
	QWidget *			mForm;
	QLineEdit *			mUser;
	QLineEdit *			mPassword;
	QPlainTextEdit *	mComment;
	WED_Download *		mDownload;
	QWidget *			mResult;
	QPlainTextEdit *	mText;
	QProgressBar *		mBar;
	QPushButton *		mMore;
	QPushButton *		mBack;
	QPushButton *		mUpload;
	QPushButton *		mCancel;

	QTimer				mTimer;
	vector<char>		mAnswer;								// before mCurl, whose thread writes to it
	std::unique_ptr<curl_http_get_file>	mCurl;
};

WED_GatewayExportDialog::WED_GatewayExportDialog(QWidget * parent, WED_Document * doc, WED_Airport * apt) :
	WED_DocDialog(parent, doc), mAirport(doc->GetFilePath(), apt->GetID()), mPages(new QStackedWidget), mForm(new QWidget), mUser(new QLineEdit(sUser)), mPassword(new QLineEdit(sPassword)),
	mComment(new QPlainTextEdit(sComment)), mDownload(new WED_Download), mResult(new QWidget), mText(new QPlainTextEdit), mBar(new QProgressBar)
{
	setWindowTitle("Submit to the Airport Scenery Gateway");
	setModal(true);
	mPages->setObjectName("pages");
	mForm->setObjectName("form");
	mResult->setObjectName("result");
	mUser->setObjectName("user");
	mPassword->setObjectName("password");
	mComment->setObjectName("comment");
	mText->setObjectName("answer");
	mBar->setObjectName("busy");

	string icao, name;
	apt->GetICAO(icao);
	apt->GetName(name);
	mName = QString::fromStdString(icao + "  " + name);
	QLabel * airport = new QLabel(mName);
	airport->setObjectName("airport");
	airport->setTextFormat(Qt::PlainText);
	airport->setWordWrap(true);
	mPassword->setEchoMode(QLineEdit::Password);
	mComment->setTabChangesFocus(true);
	mDownload->setMinimumHeight(5 * fontMetrics().lineSpacing());		// see WED_MetadataDialog

	QFormLayout * form = new QFormLayout(mForm);
	form->setContentsMargins(0, 0, 0, 0);
	form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);		// the Mac's style keeps them short
	form->addRow("Airport:", airport);
	form->addRow("User Name:", mUser);
	form->addRow("Password:", mPassword);
	form->addRow("Comments:", mComment);
	form->addRow(mDownload);

	// Not a QLabel: a server can send any text, and here it scrolls instead of making the dialog larger
	mText->setReadOnly(true);
	mText->setFrameShape(QFrame::NoFrame);
	mText->viewport()->setAutoFillBackground(false);
	mBar->setRange(0, 0);
	QVBoxLayout * result = new QVBoxLayout(mResult);
	result->setContentsMargins(0, 0, 0, 0);
	result->addWidget(mText);
	result->addWidget(mBar);

	// The buttons never move, as in WED_GatewayImportDialog: they are only disabled
	QDialogButtonBox * buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
	mCancel = buttons->button(QDialogButtonBox::Cancel);
	mCancel->setIcon(QIcon());
	mMore = buttons->addButton("Learn More", QDialogButtonBox::ActionRole);
	mBack = buttons->addButton("Back", QDialogButtonBox::ActionRole);
	mUpload = buttons->addButton("Upload", QDialogButtonBox::AcceptRole);
	mUpload->setObjectName("upload");
	for (const char * text : { "Close", "Cancel" })
	{
		mCancel->setText(text);
		mCancel->setMinimumWidth(max(mCancel->minimumWidth(), mCancel->sizeHint().width()));
	}

	mPages->addWidget(mForm);
	mPages->addWidget(mResult);
	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(mPages);
	all->addWidget(buttons);
	setTabOrder({ mMore, mBack, mUpload, mCancel });			// see WED_GatewayImportDialog
	mUpload->setDefault(true);									// only now, as it looks for its dialog
	resize(75 * fontMetrics().averageCharWidth(), 25 * fontMetrics().lineSpacing());

	auto typed = [this] { mTyped = true; UpdateForm(); };
	QObject::connect(mUser, &QLineEdit::textChanged, this, typed);
	QObject::connect(mPassword, &QLineEdit::textChanged, this, typed);
	QObject::connect(mComment, &QPlainTextEdit::textChanged, this, typed);
	QObject::connect(buttons, &QDialogButtonBox::accepted, this, [this] { Upload(); });
	QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	QObject::connect(mBack, &QPushButton::clicked, this, [this] { ShowForm(); });
	QObject::connect(mMore, &QPushButton::clicked, this, [] { GUI_LaunchURL(WED_URL_UPLOAD_OK); });
	QObject::connect(&mTimer, &QTimer::timeout, this, [this] { Poll(); });
	qApp->installEventFilter(this);

	ShowForm();
	mDownload->Start(WED_MetadataCSVRequest(), "airport metadata", [this](const string& path)
	{
		if (WED_ReadMetadataCSV(path, mMetadata)) UpdateForm();
		else mDownload->ShowText("The downloaded list of metadata can't be read, so nothing can be uploaded. Close this window and open it again: WED then gets a new list.");
	});
}

WED_GatewayExportDialog::~WED_GatewayExportDialog()
{
	if (!mCurl) return;											// else the document closes during the upload, and is saved already: too late for the ID
	QString text = QString("WED stopped the upload before the Gateway had answered. ") + kMayHaveArrived;
	bool uncertain = true;
	if (mCurl->is_done())
	{
		string error;
		const int id = ReadAnswer(error, uncertain);
		text = id > 0 ? QString("The airport has been uploaded. Its scenery ID is %1. The answer came too late for WED to store that ID.").arg(id) : QString::fromStdString(error);
		LOG_MSG("%s\n", qUtf8Printable((id > 0 ? "I/GWExp " : "E/GWExp ") + text));
		if (id > 0)
		{
			sUncertain.erase(mAirport);
			uncertain = false;
		}
	}
	if (uncertain) sUncertain.insert(mAirport);
	sUntold[mAirport] = mName + "\n" + text;
}

// The ID gets into the document before that is asked whether it has changes to save. A failure is left to Poll, or to the destructor if
// the document does close: ShowResult would be on the screen for a moment only.
void	WED_GatewayExportDialog::ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam)
{
	string error;
	if (inMsg == msg_DocWillClose && mCurl && mCurl->is_done() && mCurl->is_ok() && WED_ReadUploadAnswer(mAnswer, error) > 0) Poll();
	WED_DocDialog::ReceiveMessage(inSrc, inMsg, inParam);		// last, it can delete this
}

void	WED_GatewayExportDialog::reject(void)					// also Esc and the close box
{
	if (!mBusy) WED_DocDialog::reject();						// else the new scenery ID would be lost
}

static bool	IsReturn(const QKeyEvent * e)		{ return e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter; }

// Return presses "Upload" only after the user has typed something. Else it may have been meant for the question or the page that was there before.
void	WED_GatewayExportDialog::keyPressEvent(QKeyEvent * e)
{
	if (IsReturn(e) && !mTyped) return;
	WED_DocDialog::keyPressEvent(e);
}

// A Return that is held down presses each button that gets the focus, in the end "Export" in the question about warnings
bool	WED_GatewayExportDialog::eventFilter(QObject *, QEvent * e)
{
	return e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->isAutoRepeat() && IsReturn(static_cast<QKeyEvent *>(e)) && !mComment->hasFocus();
}

WED_Airport *	WED_GatewayExportDialog::Airport(void)
{
	return dynamic_cast<WED_Airport *>(mDoc->GetArchive()->Fetch(mAirport.second));
}

void	WED_GatewayExportDialog::ShowForm(void)
{
	mBusy = false;
	mTyped = false;
	mPages->setCurrentWidget(mForm);
	mMore->setEnabled(true);
	mBack->setEnabled(false);
	mCancel->setEnabled(true);
	mCancel->setText("Cancel");
	UpdateForm();
	(mUser->text().isEmpty() ? mUser : mPassword)->setFocus();	// last, see WED_GatewayImportDialog::ShowPage
}

void	WED_GatewayExportDialog::UpdateForm(void)
{
	const bool ready = !mMetadata.GetRows().empty();
	mUpload->setEnabled(mPages->currentWidget() == mForm && ready && !mUser->text().isEmpty() && !mPassword->text().isEmpty());
	if (!ready) return;											// mDownload says why
	const bool uncertain = sUncertain.count(mAirport);
	if (uncertain) sUntold.erase(mAirport);						// the text below says it
	QString text = uncertain ? QString("An upload of this airport failed. ") + kMayHaveArrived : "Airport metadata is ready.";
	if (mUpload->isEnabled() && !mTyped)
		text += uncertain ? "\nThe Return key uploads the airport only after you have typed something here." :
							"\nClick \"Upload\" to send the airport. The Return key does that only after you have typed something here.";
	mDownload->ShowText(text);
}

void	WED_GatewayExportDialog::ShowWork(const QString& text)
{
	mBusy = true;
	mPages->setCurrentWidget(mResult);
	mText->setPlainText(text);
	mBar->show();
	for (QPushButton * b : { mMore, mBack, mUpload, mCancel }) b->setEnabled(false);
	mText->setFocus();
}

void	WED_GatewayExportDialog::ShowResult(const QString& text, bool failed)
{
	mBusy = false;
	mText->setPlainText(text);
	mBar->hide();
	mMore->setEnabled(true);
	mBack->setEnabled(failed);
	mCancel->setEnabled(true);
	mCancel->setText("Close");
	(failed ? mBack : mCancel)->setFocus();
}

void	WED_GatewayExportDialog::Upload(void)
{
	sUser = mUser->text();
	sPassword = mPassword->text();
	sComment = mComment->toPlainText();
	ShowWork("Preparing the airport...");
	QTimer::singleShot(50, this, [this] { Send(); });			// so that the text gets to the screen, see WED_GatewayImportDialog::Later
}

void	WED_GatewayExportDialog::Send(void)
{
	GatewayUpload upload = { sUser.toStdString(), sPassword.toStdString(), sComment.toStdString() };
	string error = "The airport is gone.";
	WED_Airport * apt = Airport();
	const GatewayUploadResult result = apt ? WED_MakeGatewayUpload(mDoc, apt, mMetadata, upload, error) : upload_failed;
	if (result == upload_cancelled)
	{
		ShowForm();
		return;
	}
	mAnswer.clear();
	mProblems = upload.problem_ids;
	if (result == upload_ready) mCurl.reset(WED_SendToGateway(upload.request, &mAnswer, error));
	if (!mCurl)
	{
		LOG_MSG("E/GWExp %s\n", error.c_str());
		ShowResult(QString::fromStdString(error), true);
		return;
	}
	ShowWork("Uploading the airport. This can take a few minutes.");
	mTimer.start(200);
}

int		WED_GatewayExportDialog::ReadAnswer(string& error, bool& uncertain)
{
	int id = -1;
	uncertain = true;
	if (mCurl->is_ok())	id = WED_ReadUploadAnswer(mAnswer, error);
	else				error = WED_UploadErrorText(*mCurl, uncertain);
	mCurl.reset();
	return id;
}

void	WED_GatewayExportDialog::Poll(void)
{
	if (!mCurl->is_done()) return;
	mTimer.stop();
	string error;
	bool uncertain;
	const int id = ReadAnswer(error, uncertain);				// ends mCurl first: all that is left to do can run an event loop

	if (id > 0)
	{
		sUncertain.erase(mAirport);
		QString text = QString("The airport has been uploaded. Its scenery ID is %1. All users can see it on the Gateway once a moderator approves it.").arg(id);
		if (WED_Airport * apt = Airport())
		{
			apt->StartOperation("Successful submission to gateway.");
			apt->SetSceneryID(id);
			apt->CommitOperation();
		}
		else text += "\n\nThe airport is gone from this document, so WED can't store that ID.";
		LOG_MSG("I/GWExp uploaded, scenery ID %d\n", id);
		ShowResult(text, false);
	}
	else
	{
		LOG_MSG("E/GWExp %s\n", error.c_str());
		if (uncertain) sUncertain.insert(mAirport);
		ShowResult(QString::fromStdString(error), true);
	}
	if (!mProblems.empty()) SelectProblems();
}

void	WED_GatewayExportDialog::SelectProblems(void)
{
	DoUserAlert("One or more objects could not be exported - check for self intersecting polygons and closed-ring facades crossing DSF boundaries.");
	ISelection * sel = WED_GetSelect(mDoc);
	WED_Thing * wrl = WED_GetWorld(mDoc);
	wrl->StartOperation("Select broken items.");
	sel->Clear();
	for (int id : mProblems)
		if (WED_Thing * t = dynamic_cast<WED_Thing *>(mDoc->GetArchive()->Fetch(id))) sel->Insert(t);
	wrl->CommitOperation();
}

void	WED_DoExportToGateway(WED_Document * doc)
{
	static QPointer<QDialog> sOpen;
	if (sOpen && sOpen->isVisible())							// it can have an upload that runs, and WED_ShowDialog would delete it for another document
	{
		sOpen->raise();
		sOpen->activateWindow();
		return;
	}
	WED_Airport * apt = SAFE_CAST(WED_Airport, WED_HasSingleSelectionOfType(doc, WED_Airport::sClass));
	if (!apt)
	{
		DoUserAlert("To export an airport to the X-Plane Scenery Gateway, please first select the airport in the hierarchy pane.");
		return;
	}
	WED_ShowDialog(sOpen, [=](QWidget * parent) { return new WED_GatewayExportDialog(parent, doc, apt); });
}

void	WED_TellCutUploads(void)
{
	QStringList texts;
	for (const auto& u : std::exchange(sUntold, { })) texts << u.second;
	if (!texts.isEmpty()) DoUserAlert(qUtf8Printable("The document was closed during an upload to the Gateway.\n\n" + texts.join("\n\n")));
}

#endif /* HAS_GATEWAY */
