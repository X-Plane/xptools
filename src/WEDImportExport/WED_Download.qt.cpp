#include "WED_Download.qt.h"

#include <QHideEvent>
#include <QLabel>
#include <QProgressBar>
#include <QRegularExpression>
#include <QUrl>
#include <QVBoxLayout>
#include <utility>

std::function<WED_file_cache_response(const WED_file_cache_request&)>	WED_Download::sAsk;

WED_Download::WED_Download(QWidget * parent) : QWidget(parent), mText(new QLabel), mBar(new QProgressBar)
{
	mText->setObjectName("text");
	mText->setTextFormat(Qt::PlainText);				// it can come from a server
	mText->setWordWrap(true);
	mBar->setObjectName("bar");

	QVBoxLayout * column = new QVBoxLayout(this);
	column->setContentsMargins(0, 0, 0, 0);
	column->addWidget(mText);
	column->addWidget(mBar);
	column->addStretch();
	mBar->hide();

	QObject::connect(&mTimer, &QTimer::timeout, this, [this] { Ask(); });
}

void	WED_Download::Start(const WED_file_cache_request& request, const QString& what, std::function<void(const string& path)> done)
{
	mRequest = request;
	mWhat = what;
	mError.clear();
	mFailed = false;
	mDone = std::move(done);
	ShowProgress(0);
	mTimer.start(0);
}

void	WED_Download::Stop(void)
{
	mTimer.stop();
	mDone = nullptr;
}

void	WED_Download::ShowText(const QString& text)
{
	Stop();
	mBar->hide();
	SetText(text);
}

void	WED_Download::SetText(QString text)
{
	static const QRegularExpression kLong("(?<=\\S{40})(?=\\S)");		// a label can't break such words, and would cut them
	mText->setText(text.replace(kLong, QChar(0x200B)));
}

void	WED_Download::hideEvent(QHideEvent * e)
{
	QWidget::hideEvent(e);
	if (!e->spontaneous()) Stop();						// it is when the user minimizes the window
}

void	WED_Download::Ask(void)
{
	mTimer.start(100);
	const WED_file_cache_response res = sAsk ? sAsk(mRequest) : gFileCache.request_file(mRequest);

	QString message = QString::fromStdString(res.out_error_human);
	if (res.out_status == cache_status_error && message.size() > 200) message = message.left(200) + "...";		// a server can send a whole page
	auto log = [&]
	{
		const QString url = QUrl(QString::fromStdString(mRequest.in_url)).toString(QUrl::RemoveUserInfo | QUrl::RemoveQuery);
		LOG_MSG("E/DL %s: %s\n", qPrintable(url), qPrintable(message));
	};

	switch (res.out_status)
	{
	case cache_status_downloading:
		ShowProgress(res.out_download_progress);
		break;
	case cache_status_available:
		if (message.isEmpty())
		{
			const std::function<void(const string&)> done = std::exchange(mDone, nullptr);
			Stop();
			done(res.out_path);							// may delete this
		}
		else											// It could not be saved. The next answer would give the broken file as good.
		{
			log();
			ShowText(message);
			TellFailed();
		}
		break;
	case cache_status_error:
		log();
		mError = message;
		mBar->hide();
		SetText(mError);
		TellFailed();
		break;
	case cache_status_cooling:							// The cache counts down, then starts the next try. It can be from an earlier failure.
		mBar->hide();
		SetText(mError.isEmpty() ? message : mError + "\n\n" + message);
		TellFailed();
		break;
	}
}

void	WED_Download::ShowProgress(float progress)
{
	const bool is_size_known = progress >= 0;			// else these are the kB so far, and -1 also means that nothing has arrived yet
	SetText("Downloading " + mWhat + (progress >= -1 ? QString("...") : QString("... %1 kB").arg(int(-progress))));
	mBar->setRange(0, is_size_known ? 100 : 0);
	if (is_size_known) mBar->setValue(int(progress));
	mBar->show();
}

void	WED_Download::TellFailed(void)
{
	if (std::exchange(mFailed, true) || !failed) return;
	const std::function<void(void)> tell = failed;		// a copy, as it can go with this
	tell();
}
