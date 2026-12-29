#include "WED_GatewayImport.h"
#include "WED_DSFImport.h"

#if HAS_GATEWAY

#include "FileUtils.h"
#include "GUI_TextTable.h"
#include "PlatformUtils.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Download.qt.h"
#include "WED_GatewayExport.h"
#include "WED_Globals.h"
#include "WED_MetadataUpdate.h"
#include "WED_SearchTable.qt.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTreeView>
#include <QVBoxLayout>
#include <sstream>

#define MAX_PACKS	(GATEWAY_IMPORT_MODE ? 50000 : 300)		// at a time, as it is really slow

// Each step ends by starting the next download, or with a page on which the user chooses.
class WED_GatewayImportDialog : public WED_DocDialog {
public:
	WED_GatewayImportDialog(QWidget * parent, WED_Document * doc, std::function<void(const set<int>&)> done);

private:
	struct Wanted { string icao; int scenery_id; };

	void	GetAirports(void);
	void	ReadAirports(const string& path);
	void	GetAccepted(size_t n);								// for moderators: the n-th of mWaiting, then the others
	void	ShowAirports(void);
	void	SelectWithFile(void);
	void	Next(void);
	void	GetVersions(const string& icao);
	void	ReadVersions(const string& path);
	void	GetPacks(const vector<Wanted>& wanted);
	void	GetPack(void);										// the next one
	void	Import(void);

	void	Get(CACHE_domain domain, const string& icao, const string& address, const QString& what, std::function<void(const string& path)> done);
	void	Later(const QString& text, std::function<void(void)> work);
	void	Fail(const string& text);
	void	Offer(const QString& text, std::function<void(void)> work);		// on the download page, with the button that is "Next" on the others
	void	AddNote(const QString& text);
	void	ShowPage(QWidget * page);
	void	UpdateNext(void);

	std::function<void(const set<int>&)>	mDone;				// gets the groups that the import has made

	QStackedWidget *		mPages;
	WED_Download *			mDownload;
	WED_SearchTable *		mAirports;							// its rows are mApts
	WED_SearchTable *		mVersions;							// its rows are mVers
	QLabel *				mNote;								// what is missing, for as long as the dialog is open
	QPushButton *			mCancel;
	QPushButton *			mBack;
	QPushButton *			mWithFile;
	QPushButton *			mNext;
	QWidget *				mBackTo = nullptr;					// the page
	std::function<void(void)>	mOffer;

	CSVParser::CSVTable		mMetadata { { }, { } };				// no rows if there is none
	vector<GatewayAirport>	mApts;
	vector<int>				mWaiting;							// rows of mApts, see GetAccepted
	string					mIcao;								// whose versions these are:
	vector<GatewayVersion>	mVers;
	vector<Wanted>			mWanted;
	vector<GatewayPack>		mPacks;								// those of mWanted that have arrived
	vector<string>			mPackFiles;							// theirs in the cache
};

static QString	Str(const string& s)			{ return QString::fromStdString(s); }

WED_GatewayImportDialog::WED_GatewayImportDialog(QWidget * parent, WED_Document * doc, std::function<void(const set<int>&)> done) :
	WED_DocDialog(parent, doc), mDone(std::move(done)), mPages(new QStackedWidget), mDownload(new WED_Download),
	mAirports(new WED_SearchTable({ "Airport ID", "Airport Name", "ICAO/FAA/Local", gModeratorMode ? "Date Accepted" : "Locked until", gModeratorMode ? "User Name" : "by Artist" }, 3)),
	mVersions(new WED_SearchTable({ "Scenery ID", "Parent ID", "User Name", "Status", "Date Uploaded", "Artist Comments", "Moderator Comments" }, 7)),
	mNote(new QLabel)
{
	setModal(true);
	mPages->setObjectName("pages");
	mDownload->setObjectName("download");
	mAirports->setObjectName("airports");
	mVersions->setObjectName("versions");
	for (QWidget * page : { (QWidget *) mDownload, (QWidget *) mAirports, (QWidget *) mVersions }) mPages->addWidget(page);
	mAirports->List()->sortByColumn(gModeratorMode ? 3 : 1, Qt::AscendingOrder);
	mVersions->List()->sortByColumn(0, Qt::DescendingOrder);

	QDialogButtonBox * buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
	mCancel = buttons->button(QDialogButtonBox::Cancel);
	mCancel->setIcon(QIcon());									// see WED_CloseButton
	mWithFile = buttons->addButton("Select with File...", QDialogButtonBox::ActionRole);
	mBack = buttons->addButton("Back", QDialogButtonBox::ActionRole);
	mNext = buttons->addButton("Next", QDialogButtonBox::AcceptRole);

	// The buttons never move: they are only disabled, and this one has room for each of its texts. Else a second click at the same place would press another one.
	for (const char * text : { "Import", "Import Recommended", "Import Accepted", "Try Again", "Skip", "Next" })
	{
		mNext->setText(text);
		mNext->setMinimumWidth(max(mNext->minimumWidth(), mNext->sizeHint().width()));
	}
	mNote->setObjectName("note");
	mNote->setTextFormat(Qt::PlainText);
	mNote->setWordWrap(true);
	mNote->hide();

	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(mPages);
	all->addWidget(mNote);
	all->addWidget(buttons);
	setTabOrder({ mWithFile, mBack, mNext, mCancel });			// the box itself makes it the order on the screen, wherever Cancel is. Only now, as the line before changes it too.
	mNext->setDefault(true);									// only now, as it looks for its dialog
	resize(120 * fontMetrics().averageCharWidth(), 35 * fontMetrics().lineSpacing());

	mAirports->changed = mVersions->changed = [this](bool) { UpdateNext(); };
	mAirports->chosen = mVersions->chosen = [this] { Next(); };
	QObject::connect(buttons, &QDialogButtonBox::accepted, this, [this] { Next(); });
	QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	QObject::connect(mBack, &QPushButton::clicked, this, [this] { ShowPage(mBackTo); });
	QObject::connect(mWithFile, &QPushButton::clicked, this, [this] { SelectWithFile(); });

	ShowPage(mDownload);
	mDownload->Start(WED_MetadataCSVRequest(), "airport metadata", [this](const string& path)
	{
		if (!WED_ReadMetadataCSV(path, mMetadata))
			AddNote("The downloaded list of metadata can't be read, so airports come in without it. Use \"Update Metadata\" later, or open this window again.");
		GetAirports();
	});
}

void	WED_GatewayImportDialog::GetAirports(void)
{
	ShowPage(mDownload);
	Get(cache_domain_airports_json, "", "airports", "the list of airports", [this](const string& path)
	{
		Later("Reading the list of airports...", [this, path] { ReadAirports(path); });
	});
}

// Reads the file that the cache has. If it is damaged it goes, as each new try would get it again.
template<class T> static bool	ReadAnswer(bool (* read)(const string& json, T& out, string& error), const string& path, T& out, string& error)
{
	string json;
	FILE_read_file_to_string(path, json);
	if (read(json, out, error)) return true;
	LOG_MSG("E/GWI %s: %s\n", path.c_str(), error.c_str());
	FILE_delete_file(path.c_str(), false);
	return false;
}

void	WED_GatewayImportDialog::ReadAirports(const string& path)
{
	string error;
	if (!ReadAnswer(WED_ReadGatewayAirports, path, mApts, error))
	{
		Fail(error);
		Offer("Try Again", [this] { GetAirports(); });
		mNext->setFocus();
		return;
	}
	if (gModeratorMode)
		for (size_t n = 0; n < mApts.size(); ++n)
			if (mApts[n].has_accepted)
			{
				mWaiting.push_back(n);
				mApts[n].date = "Unknown";
			}
	if (!mWaiting.empty())
	{
		Offer("Skip", [this] { ShowAirports(); });
		mNext->setDefault(false);								// a Return that comes now was meant for something else. ShowPage takes it back.
	}
	GetAccepted(0);
}

void	WED_GatewayImportDialog::GetAccepted(size_t n)
{
	if (n == mWaiting.size())
	{
		ShowAirports();
		return;
	}
	const string icao = mApts[mWaiting[n]].icao;
	mDownload->failed = [this, n] { GetAccepted(n + 1); };		// doesn't wait for another try
	Get(cache_domain_airport_versions_json, icao, "airport/" + icao, QString("the accepted versions, %1 of %2").arg(n + 1).arg(mWaiting.size()), [this, n](const string& path)
	{
		GatewayAirport& apt = mApts[mWaiting[n]];
		vector<GatewayVersion> versions;
		string error;
		ReadAnswer(WED_ReadGatewayVersions, path, versions, error);
		for (const GatewayVersion& v : versions)
			if (v.status == "Accepted")
			{
				if (!v.accepted.empty()) apt.date = v.accepted;
				apt.artist = v.user;
				apt.scenery_id = v.scenery_id;
				break;
			}
		GetAccepted(n + 1);
	});
}

void	WED_GatewayImportDialog::ShowAirports(void)
{
	mDownload->failed = nullptr;
	int missing = 0;
	for (int n : mWaiting) missing += mApts[n].scenery_id == 0;
	if (missing)
		AddNote(missing == 1 ? QString("The accepted version of 1 airport isn't known, so it can't be imported together with others.") :
			QString("The accepted versions of %1 airports aren't known, so these can't be imported together with others.").arg(missing));
	vector<QVariantList> rows;
	for (const GatewayAirport& apt : mApts) rows.push_back({ Str(apt.icao), Str(apt.name), Str(apt.codes), Str(apt.date), Str(apt.artist) });
	mAirports->SetRows(rows);
	ShowPage(mAirports);
}

void	WED_GatewayImportDialog::SelectWithFile(void)
{
	char path[2048] = "";
	if (!GetFilePathFromUser(getFile_Open, "Pick file with airport ID's to be selected", "Select", 0, path, sizeof(path))) return;
	string text, line;
	if (FILE_read_file_to_string(string(path), text) != 0)
	{
		DoUserAlert(("Can't read " + string(path)).c_str());
		return;
	}

	auto upper = [](string s) { for (char& c : s) c = toupper((unsigned char) c); return s; };
	set<string> ids;											// one in each line, and what comes after it doesn't matter
	stringstream lines(text);
	while (getline(lines, line))
	{
		line = upper(line);
		const size_t begin = line.find_first_not_of(' ');
		if (begin != string::npos) ids.insert(line.substr(begin, line.find_first_not_of("-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", begin) - begin));
	}
	ids.erase("");
	vector<int> rows;
	for (size_t n = 0; n < mApts.size(); ++n)
		if (ids.count(upper(mApts[n].icao))) rows.push_back(n);
	if (rows.empty())
	{
		DoUserAlert(("None of the airports on the Gateway has an ID that is in " + string(path) + ". It needs one ID in each line.").c_str());
		return;
	}
	mAirports->Select(rows);
	mAirports->List()->setFocus();								// Return would ask for a file again
}

void	WED_GatewayImportDialog::Next(void)
{
	if (mPages->currentWidget() == mDownload)
	{
		const std::function<void(void)> work = mOffer;		// a copy, as it can go with this
		work();
		return;
	}

	vector<Wanted> wanted;
	if (mPages->currentWidget() == mVersions)
	{
		for (int n : mVersions->Selected()) wanted.push_back({ mIcao, mVers[n].scenery_id });
		GetPacks(wanted);
		return;
	}

	const vector<int> rows = mAirports->Selected();
	if (rows.size() == 1)
	{
		GetVersions(mApts[rows[0]].icao);
		return;
	}
	for (int n : rows)
		if (mApts[n].scenery_id) wanted.push_back({ mApts[n].icao, mApts[n].scenery_id });
	if (wanted.empty())
	{
		DoUserAlert("None of these airports has scenery to import.");
		return;
	}
	if (wanted.size() > MAX_PACKS)
	{
		DoUserAlert(("Only the first " + to_string(MAX_PACKS) + " of these " + to_string(wanted.size()) + " airports will be imported. More at a time are not supported.").c_str());
		wanted.resize(MAX_PACKS);
	}
	GetPacks(wanted);
}

void	WED_GatewayImportDialog::GetVersions(const string& icao)
{
	mIcao = icao;
	ShowPage(mDownload);
	Get(cache_domain_airport_versions_json, icao, "airport/" + icao, "the versions of " + Str(icao), [this](const string& path) { ReadVersions(path); });
}

void	WED_GatewayImportDialog::ReadVersions(const string& path)
{
	string error;
	if (!ReadAnswer(WED_ReadGatewayVersions, path, mVers, error)) { Fail(error); return; }

	vector<QVariantList> rows;
	for (const GatewayVersion& v : mVers)
		rows.push_back({ v.scenery_id, v.parent_id ? QVariant(v.parent_id) : QVariant(), Str(v.user), Str(v.status), Str(v.uploaded), Str(v.artist_comments), Str(v.moderator_comments) });
	mVersions->SetRows(rows);
	mVersions->List()->setCurrentIndex(QModelIndex());			// so the first Down key goes to the first row
	ShowPage(mVersions);
}

void	WED_GatewayImportDialog::GetPacks(const vector<Wanted>& wanted)
{
	mWanted = wanted;
	mPacks.clear();
	mPackFiles.clear();
	ShowPage(mDownload);
	GetPack();
}

void	WED_GatewayImportDialog::GetPack(void)
{
	if (mPacks.size() == mWanted.size())
	{
		Later(mPacks.size() == 1 ? "Importing the airport..." : "Importing the airports...", [this] { Import(); });
		return;
	}
	const Wanted next = mWanted[mPacks.size()];
	const QString what = mWanted.size() == 1 ? QString("the pack of ") : QString("pack %1 of %2: ").arg(mPacks.size() + 1).arg(mWanted.size());
	Get(cache_domain_scenery_pack, next.icao, "scenery/" + to_string(next.scenery_id), what + Str(next.icao), [this, next](const string& path)
	{
		GatewayPack pack;
		string error;
		if (!ReadAnswer(WED_ReadGatewayPack, path, pack, error)) { Fail(error); return; }
		if (pack.scenery_id != next.scenery_id)				// its ID can be another one, from before the airport got a new one
		{
			FILE_delete_file(path.c_str(), false);
			Fail("The Gateway sent another pack than that of " + next.icao + ".");
			return;
		}
		mPacks.push_back(std::move(pack));
		mPackFiles.push_back(path);
		GetPack();
	});
}

void	WED_GatewayImportDialog::Import(void)
{
	bool drop = false;
	for (const GatewayPack& pack : mPacks)
		if (pack.scenery_id < 94010)							// from before X-Plane 12
		{
			drop = ConfirmMessage("Existing X-Plane 11 Exclusion Zones and Flatten properties must be removed and re-evaluated for X-Plane 12 gateway submissions", "Delete as recommended", "Keep all") == 1;
			break;
		}
	string error;
	set<int> groups;
	int bad_pack = -1;
	DSF_LeftOut left_out;
	if (WED_ImportGatewayPacks(mDoc, mPacks, drop, mMetadata, groups, error, &bad_pack, &left_out))
	{
		mDone(groups);
		accept();
		WED_TellLeftOut(left_out);
		return;
	}
	if (bad_pack >= 0) FILE_delete_file(mPackFiles[bad_pack].c_str(), false);		// see ReadAnswer
	Fail(error);
}

// The addresses and folders are part of the cache's names for its files
void	WED_GatewayImportDialog::Get(CACHE_domain domain, const string& icao, const string& address, const QString& what, std::function<void(const string& path)> done)
{
	mDownload->Start(WED_file_cache_request(domain, "scenery_packs" DIR_STR "GatewayImport" + (icao.empty() ? "" : DIR_STR + icao), WED_get_GW_api_url() + address), what, done);
}

// For work that takes a while. On Wayland the text only gets to the screen from the event loop, repaint() isn't enough.
void	WED_GatewayImportDialog::Later(const QString& text, std::function<void(void)> work)
{
	mDownload->ShowText(text);
	mBack->setEnabled(false);
	mNext->setEnabled(false);
	mDownload->setFocus();
	QTimer::singleShot(50, this, [this, work] { if (isVisible()) work(); });
}

void	WED_GatewayImportDialog::Fail(const string& text)
{
	mDownload->ShowText(Str(text));
	mBack->setEnabled(mBackTo);
	(mBackTo ? mBack : mCancel)->setFocus();
}

void	WED_GatewayImportDialog::Offer(const QString& text, std::function<void(void)> work)
{
	mOffer = work;
	mNext->setText(text);
	mNext->setEnabled(true);
}

void	WED_GatewayImportDialog::AddNote(const QString& text)
{
	mNote->setText(mNote->text().isEmpty() ? text : mNote->text() + "\n" + text);
	mNote->show();
}

void	WED_GatewayImportDialog::ShowPage(QWidget * page)
{
	QWidget * from = mPages->currentWidget();
	mBackTo = page == mVersions ? mAirports : page == mDownload && from != mDownload ? from : nullptr;
	mPages->setCurrentWidget(page);
	setWindowTitle(page == mVersions ? "Import from Gateway: " + Str(mIcao) : QString("Import from Gateway"));
	mBack->setEnabled(mBackTo);
	mWithFile->setEnabled(page == mAirports);
	mNext->setDefault(true);
	UpdateNext();

	// Last, as Qt has moved the focus on from a button that was disabled, for example to Cancel. While something is loading no button has it, else one
	// Return too many would press that.
	(page == mVersions ? mVersions->List() : page)->setFocus();
}

void	WED_GatewayImportDialog::UpdateNext(void)
{
	if (mPages->currentWidget() == mDownload)					// see Offer; the text stays
	{
		mNext->setEnabled(false);
		return;
	}
	const bool versions = mPages->currentWidget() == mVersions;
	const size_t count = (versions ? mVersions : mAirports)->Selected().size();
	mNext->setText(versions ? "Import" : count < 2 ? "Next" : gModeratorMode ? "Import Accepted" : "Import Recommended");
	mNext->setEnabled(count);
}

void	WED_DoImportFromGateway(WED_Document * doc, std::function<void(const set<int>&)> done)
{
	GUI_TextTable::EndOpenEdits();								// the import changes the selection, which throws away the text that is typed there
	static QPointer<QDialog> sOpen;
	delete sOpen;												// see WED_ShowAptImport
	WED_ShowDialog(sOpen, [=](QWidget * parent) { return new WED_GatewayImportDialog(parent, doc, done); });
}

#endif /* HAS_GATEWAY */
