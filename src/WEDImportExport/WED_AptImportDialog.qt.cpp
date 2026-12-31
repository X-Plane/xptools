#include "WED_AptImportDialog.h"
#include "ISelection.h"
#include "PlatformUtils.h"
#include "WED_Airport.h"
#include "WED_AptIE.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Document.h"
#include "WED_MapPane.h"
#include "WED_SearchTable.qt.h"
#include "WED_ToolUtils.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QTreeView>
#include <QVBoxLayout>

class WED_AptImportDialog : public WED_DocDialog {
public:
	WED_AptImportDialog(QWidget * parent, WED_Document * doc, WED_Archive * archive, WED_MapPane * map, const string& path, AptVector& apts);

private:
	void				Import(void);

	WED_Archive *		mArchive;
	WED_MapPane *		mMap;
	string				mPath;
	AptVector			mApts;
	WED_SearchTable *	mTable;			// its rows are mApts
};

WED_AptImportDialog::WED_AptImportDialog(QWidget * parent, WED_Document * doc, WED_Archive * archive, WED_MapPane * map, const string& path, AptVector& apts) :
	WED_DocDialog(parent, doc), mArchive(archive), mMap(map), mPath(path), mTable(new WED_SearchTable({ "Airport ID", "Airport Name" }, 2))
{
	swap(mApts, apts);
	setWindowTitle("Import apt.dat");
	setModal(true);

	QDialogButtonBox * buttons = new QDialogButtonBox;									// Tab comes to the button first that is added first
	QPushButton * import = buttons->addButton("Import", QDialogButtonBox::AcceptRole);
	buttons->addButton(QDialogButtonBox::Cancel)->setIcon(QIcon());		// see WED_CloseButton

	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(mTable);
	all->addWidget(buttons);
	import->setDefault(true);								// only now, as it looks for its dialog
	resize(100 * fontMetrics().averageCharWidth(), 30 * fontMetrics().lineSpacing());

	mTable->changed = [this, import](bool) { import->setEnabled(mTable->List()->selectionModel()->hasSelection()); };
	mTable->List()->sortByColumn(1, Qt::AscendingOrder);
	vector<QVariantList> rows;
	for (const AptInfo_t& apt : mApts) rows.push_back({ QString::fromStdString(apt.icao), QString::fromStdString(apt.name) });
	mTable->SetRows(rows);

	QObject::connect(buttons, &QDialogButtonBox::accepted, this, [this] { Import(); });
	QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	mTable->chosen = [this] { Import(); };
}

void	WED_AptImportDialog::Import(void)
{
	AptVector apts;
	for (int n : mTable->Selected()) apts.push_back(mApts[n]);

	WED_Thing * wrl = WED_GetWorld(mDoc);
	wrl->StartOperation("Import apt.dat");
	vector<WED_Airport *> new_apts;
	const string problem = WED_AptImport(mArchive, wrl, mPath, apts, &new_apts);
	WED_SetAnyAirport(mDoc);
	if (!new_apts.empty())
	{
		ISelection * sel = WED_GetSelect(mDoc);
		sel->Clear();
		for (WED_Airport * apt : new_apts) sel->Insert(apt);
	}
	wrl->CommitOperation();
	mMap->ZoomShowSel();
	accept();
	if (!problem.empty()) DoUserAlert(problem.c_str());
}

void	WED_ShowAptImport(WED_Document * doc, WED_Archive * archive, WED_MapPane * map, const string& path, AptVector& apts)
{
	static QPointer<QDialog> sOpen;
	delete sOpen;						// it blocks WED's windows, but the MCP server can still run the command again
	WED_ShowDialog(sOpen, [&](QWidget * parent) { return new WED_AptImportDialog(parent, doc, archive, map, path, apts); });
}
