#ifndef WED_Download_H
#define WED_Download_H

#include "WED_FileCache.h"

#include <QTimer>
#include <QWidget>
#include <functional>

class QLabel;
class QProgressBar;

// Shows the progress of one file from WED's file cache, and gets it. After a failure it says why, counts down and tries again by itself.
// It stops when it is hidden: with its dialog, or as a page of a stack. So nothing starts after Cancel.
class WED_Download : public QWidget {
public:

	explicit		WED_Download(QWidget * parent = nullptr);

	// `done` gets the path of the file. It is called once, from the event loop, never from inside Start. It may call Start again, or
	// delete this widget. `failed` may do the same. A second Start replaces the first.
	void			Start(const WED_file_cache_request& request, const QString& what, std::function<void(const string& path)> done);
	void			Stop(void);							// no callback after this
	void			ShowText(const QString& text);		// stops, and shows only this

	std::function<void(void)>	failed;			// at the first failure after a Start, to change buttons; `done` can still come. Can be empty.

	static std::function<WED_file_cache_response(const WED_file_cache_request&)>	sAsk;		// for tests; empty: gFileCache

protected:

	void			hideEvent(QHideEvent * e) override;

private:

	void			Ask(void);							// the cache, which only advances then
	void			ShowProgress(float progress);		// as the cache gives it
	void			SetText(QString text);
	void			TellFailed(void);					// may delete this

	QLabel *		mText;
	QProgressBar *	mBar;
	QTimer			mTimer;
	WED_file_cache_request	mRequest;
	QString			mWhat;
	QString			mError;								// why the last try failed
	bool			mFailed = false;					// has been told
	std::function<void(const string& path)>	mDone;
};

#endif /* WED_Download_H */
