#include "WED_ValidateList.h"
#include "GUI_TextTable.h"
#include "GUI_Window.h"
#include "ISelection.h"
#include "WED_Airport.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Document.h"
#include "WED_MapPane.h"
#include "WED_SearchTable.qt.h"
#include "WED_ToolUtils.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStyle>
#include <QTreeView>
#include <QVBoxLayout>

class WED_ValidateDialog : public WED_DocDialog {
public:
	WED_ValidateDialog(QWidget * parent, WED_Document * doc, WED_MapPane * map, const validation_error_vector& msgs, validation_purpose_t why);

private:
	bool				SelectObjects(void);		// of the selected rows. False if nothing is left of them.
	void				ZoomTo(void);

	WED_MapPane *		mMap;						// can be null
	WED_SearchTable *	mTable;
	vector<vector<int> >mObjects;					// for each row of mTable: their IDs, as the user can delete them, and undo makes them anew
	double				mZoom = 1.05;
};

static QString	Count(int n, const char * what)
{
	return QString("%1 %2%3").arg(n).arg(what, n == 1 ? "" : "s");
}

WED_ValidateDialog::WED_ValidateDialog(QWidget * parent, WED_Document * doc, WED_MapPane * map, const validation_error_vector& msgs, validation_purpose_t why) :
	WED_DocDialog(parent, doc), mMap(map), mTable(new WED_SearchTable({ "Kind", "Airport", "Problem" }, 3))
{
	setWindowTitle("Validation Results");

	vector<QVariantList> rows;
	int errors = 0;
	for (bool warnings : { false, true })
	{
		for (const validation_error_t& msg : msgs)
		{
			if ((msg.err_code > warnings_start_here) != warnings) continue;
			string airport = "Off Airport";
			if (msg.airport) msg.airport->GetICAO(airport);
			rows.push_back({ warnings ? "Warning" : "Error", QString::fromStdString(airport), QString::fromStdString(msg.msg) });
			mObjects.emplace_back();
			for (WED_Thing * t : msg.bad_objects)
				if (t) mObjects.back().push_back(t->GetID());
		}
		if (!warnings) errors = rows.size();
	}
	mTable->List()->sortByColumn(-1, Qt::AscendingOrder);
	mTable->SetRows(rows);
	const QIcon error = style()->standardIcon(QStyle::SP_MessageBoxCritical), warning = style()->standardIcon(QStyle::SP_MessageBoxWarning);
	for (int row = 0; row < rows.size(); ++row) mTable->Rows()->item(row, 0)->setIcon(row < errors ? error : warning);
	mTable->List()->resizeColumnToContents(0);				// again, with the icons
	mTable->List()->setColumnWidth(0, mTable->List()->columnWidth(0) + 2 * fontMetrics().averageCharWidth());

	QLabel * summary = new QLabel;
	summary->setObjectName("summary");
	QStringList counts;
	if (errors) counts << Count(errors, "error");
	if (errors < rows.size()) counts << Count(rows.size() - errors, "warning");
	if (why == validate_only)	summary->setText(counts.join(", "));
	else if (errors)			summary->setText("Nothing was exported: fix the errors first.");
	else						summary->setText("These are only warnings. They don't stop the export.");

	QDialogButtonBox * buttons = new QDialogButtonBox(QDialogButtonBox::Close);
	buttons->button(QDialogButtonBox::Close)->setIcon(QIcon());		// see WED_CloseButton
	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(summary);
	all->addWidget(mTable);
	all->addWidget(buttons);
	resize(110 * fontMetrics().averageCharWidth(), 22 * fontMetrics().lineSpacing());

	QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	vector<QPushButton *> zooms;
	if (mMap)
	{
		zooms = { buttons->addButton("Zoom to Issue", QDialogButtonBox::ActionRole), buttons->addButton("Zoom Out", QDialogButtonBox::ActionRole) };
		zooms[0]->setDefault(true);
		QObject::connect(zooms[0], &QPushButton::clicked, this, [this] { ZoomTo(); });
		QObject::connect(zooms[1], &QPushButton::clicked, this, [this] { mMap->ZoomShowSel(mZoom *= 1.4); });
		QObject::connect(mTable->List(), &QTreeView::doubleClicked, this, [this] { ZoomTo(); });		// not activated, see WED_AptImportDialog
		for (QPushButton * b : zooms) b->setEnabled(false);
	}
	mTable->changed = [this, zooms](bool by_search)
	{
		for (QPushButton * b : zooms) b->setEnabled(mTable->List()->selectionModel()->hasSelection());
		if (!by_search) SelectObjects();
	};
}

bool	WED_ValidateDialog::SelectObjects(void)
{
	// The new selection makes new rows in the table of properties, which would throw away the text that is typed there. EndOpenEdits looks
	// only at the window that has the focus of WED's own panes, and that can be another document's.
	if (mMap)
	{
		GUI_Commander * window = mMap;
		while (window && !dynamic_cast<GUI_Window *>(window)) window = window->GetCmdParent();
		if (window) window->FocusChain(1);
	}
	QPointer<QDialog> alive(this);
	GUI_TextTable::EndOpenEdits();							// it can show an alert
	if (!alive) return false;

	set<ISelectable *> objects, selected;
	for (int row : mTable->Selected())
		for (int id : mObjects[row])
			if (WED_Thing * t = dynamic_cast<WED_Thing *>(mDoc->GetArchive()->Fetch(id))) objects.insert(t);
	if (objects.empty()) return false;

	ISelection * sel = WED_GetSelect(mDoc);
	sel->GetSelectionSet(selected);
	if (objects == selected) return true;
	WED_Thing * wrl = WED_GetWorld(mDoc);
	wrl->StartOperation("Select Invalid");
	sel->Clear();
	sel->Insert(objects);
	wrl->CommitOperation();
	return true;
}

void	WED_ValidateDialog::ZoomTo(void)
{
	if (!SelectObjects()) return;							// else it would show what the user has selected himself
	mZoom = 1.05;
	mMap->ZoomShowSel(mZoom);
}

static QPointer<QDialog>	sOpen;

void	WED_ShowValidateList(WED_Document * doc, WED_MapPane * map, const validation_error_vector& msgs, validation_purpose_t why)
{
	WED_CloseValidateList();
	WED_ShowDialog(sOpen, [&](QWidget * parent) { return new WED_ValidateDialog(parent, doc, map, msgs, why); });
}

void	WED_CloseValidateList(void)
{
	delete sOpen;
}
