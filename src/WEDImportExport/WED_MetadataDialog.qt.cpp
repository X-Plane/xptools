#include "WED_MetadataDialog.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Download.qt.h"
#include "FileUtils.h"
#include "WED_Airport.h"
#include "WED_Document.h"
#include "WED_MetaDataDefaults.h"
#include "WED_MetadataUpdate.h"

#include <QPushButton>
#include <QVBoxLayout>

#if HAS_GATEWAY

class WED_MetadataDialog : public WED_DocDialog {
public:
	WED_MetadataDialog(QWidget * parent, WED_Document * doc, int airport);

private:
	QString			Update(const string& path);		// what to tell the user

	int				mAirport;
};

WED_MetadataDialog::WED_MetadataDialog(QWidget * parent, WED_Document * doc, int airport) : WED_DocDialog(parent, doc), mAirport(airport)
{
	setWindowTitle("Update Airport Metadata");
	setModal(true);

	WED_Download * download = new WED_Download;
	// Room for what the server and the cache say, so that the window keeps its size. On Wayland a new size can get lost while it opens.
	download->setFixedWidth(60 * fontMetrics().averageCharWidth());
	download->setMinimumHeight(5 * fontMetrics().lineSpacing());
	QWidget * row = WED_CloseButton(this);
	QPushButton * button = row->findChild<QPushButton *>();
	button->setText("Cancel");

	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(download);
	all->addWidget(row);
	all->setSizeConstraint(QLayout::SetFixedSize);

	download->failed = [button] { button->setText("Close"); };
	download->Start(WED_MetadataCSVRequest(), "airport metadata", [this, download, button](const string& path)
	{
		download->ShowText(Update(path));
		button->setText("Close");
	});
}

QString	WED_MetadataDialog::Update(const string& path)
{
	WED_Airport * apt = dynamic_cast<WED_Airport *>(mDoc->GetArchive()->Fetch(mAirport));
	if (!apt) return "The airport is gone.";

	string text;
	FILE_read_file_to_string(path, text);
	const CSVParser::CSVTable table = CSVParser(',', text).ParseCSV();
	if (table.GetHeader().empty() || table.GetHeader()[0] != "airport_id")		// for example the login page of a network
	{
		LOG_MSG("E/MDU %s isn't a list of metadata\n", path.c_str());
		return "The downloaded list of metadata can't be read. WED gets a new one after a day.";
	}

	string id;
	apt->GetICAO(id);
	if (id.empty()) id = "this airport";
	const auto before = apt->GetMetaData();
	bool in_table;
	apt->StartCommand("Update " + id + "'s Metadata");
	apt->StateChanged();									// else undo doesn't get the old metadata
	fill_in_airport_metadata_defaults(*apt, table, &in_table);
	if (!in_table)
	{
		apt->AbortCommand();								// it sets the 2D/3D label all the same
		LOG_MSG("I/MDU No metadata for %s\n", id.c_str());
		return "There is no metadata for " + QString::fromStdString(id) + ". Check the Airport ID and the ICAO and FAA codes.";
	}
	if (apt->GetMetaData() == before)
	{
		apt->AbortCommand();
		LOG_MSG("I/MDU Nothing new for %s\n", id.c_str());
		return "Nothing was missing in the metadata of " + QString::fromStdString(id) + ".";
	}
	apt->CommitCommand();
	LOG_MSG("I/MDU Updated the metadata of %s\n", id.c_str());
	return "The metadata of " + QString::fromStdString(id) + " was updated. Existing values were kept.";
}

void	WED_ShowMetadataDialog(WED_Document * doc, int airport)
{
	static QPointer<QDialog> sOpen;
	delete sOpen;										// it blocks WED's windows, but the MCP server can still ask for another airport
	WED_ShowDialog(sOpen, [=](QWidget * parent) { return new WED_MetadataDialog(parent, doc, airport); });
}

#endif
