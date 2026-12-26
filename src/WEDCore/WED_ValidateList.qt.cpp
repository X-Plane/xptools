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
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QStyle>
#include <QTime>
#include <QTreeView>
#include <QVBoxLayout>

class WED_ValidateDialog : public WED_DocDialog {
public:
	WED_ValidateDialog(QWidget * parent, WED_Document * doc, WED_MapPane * map);

	void				Fill(const validation_error_vector& msgs, validation_purpose_t why);		// again too
	bool				IsFor(WED_Document * doc, WED_MapPane * map) const		{ return doc == mDoc && map == mMap; }

private:
	bool				SelectObjects(void);		// of the selected rows. False if nothing is left of them.
	void				ShowState(bool gone);		// gone: nothing is left of the selected rows
	void				ZoomTo(double scale);

	WED_MapPane *		mMap;						// can be null
	QLabel *			mSummary;
	QString				mCounts;					// what mSummary says, unless something is gone
	vector<QPushButton*>mZooms;
	WED_SearchTable *	mTable;
	vector<vector<int> >mObjects;					// for each row of mTable: their IDs, as the user can delete them, and undo makes them anew
	double				mZoom = 1.05;
};

static QString	Count(int n, const char * what)
{
	return QString("%1 %2%3").arg(n).arg(what, n == 1 ? "" : "s");
}

WED_ValidateDialog::WED_ValidateDialog(QWidget * parent, WED_Document * doc, WED_MapPane * map) :
	WED_DocDialog(parent, doc), mMap(map), mSummary(new QLabel), mTable(new WED_SearchTable({ "Kind", "Airport", "Problem" }, 3))
{
	setWindowTitle("Validation Results");
	mSummary->setObjectName("summary");
	mTable->List()->sortByColumn(-1, Qt::AscendingOrder);

	QDialogButtonBox * buttons = new QDialogButtonBox;									// Tab goes through the buttons in the order in which they are added
	QVBoxLayout * all = new QVBoxLayout(this);
	all->addWidget(mSummary);
	all->addWidget(mTable);
	all->addWidget(buttons);
	mTable->List()->setFocus();								// for the arrow keys
	resize(110 * fontMetrics().averageCharWidth(), 22 * fontMetrics().lineSpacing());

	QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	if (mMap)
	{
		mZooms = { buttons->addButton("Zoom to Issue", QDialogButtonBox::ActionRole), buttons->addButton("Zoom Out", QDialogButtonBox::ActionRole) };
		mZooms[0]->setDefault(true);
		QObject::connect(mZooms[0], &QPushButton::clicked, this, [this] { ZoomTo(1.05); });
		QObject::connect(mZooms[1], &QPushButton::clicked, this, [this] { ZoomTo(mZoom * 1.4); });
		mTable->chosen = [this] { ZoomTo(1.05); };
	}
	buttons->addButton(QDialogButtonBox::Close)->setIcon(QIcon());		// see WED_CloseButton
	mTable->changed = [this](bool)							// after a search too: else Delete could hit objects of a row that is hidden now
	{
		mZoom = 1.05;
		SelectObjects();
	};
	// The row can be selected already while the document's selection is another by now, or its objects are back after an undo.
	QObject::connect(mTable->List(), &QTreeView::clicked, this, [this] { SelectObjects(); });
}

void	WED_ValidateDialog::Fill(const validation_error_vector& msgs, validation_purpose_t why)
{
	QTreeView * list = mTable->List();
	const bool again = !mCounts.isEmpty();
	const QString search = mTable->Search()->text();
	const int scrolled = list->verticalScrollBar()->value(), widths[] = { list->columnWidth(0), list->columnWidth(1) };

	vector<QVariantList> rows;
	int errors = 0;
	mObjects.clear();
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

	QStringList counts;
	if (errors) counts << Count(errors, "error");
	if (errors < rows.size()) counts << Count(rows.size() - errors, "warning");
	mCounts = why == validate_only ? "" : errors ? "Nothing was exported: fix the errors first. " : "These are only warnings. They don't stop the export. ";
	mCounts += counts.join(", ") + (again ? ". Checked again at " : ". Checked at ") + QTime::currentTime().toString("HH:mm:ss") + ".";	// else nobody sees that an equal list is new

	mTable->SetRows(rows);									// also shows mCounts
	const QIcon error = style()->standardIcon(QStyle::SP_MessageBoxCritical), warning = style()->standardIcon(QStyle::SP_MessageBoxWarning);
	for (int row = 0; row < rows.size(); ++row) mTable->Rows()->item(row, 0)->setIcon(row < errors ? error : warning);
	list->resizeColumnToContents(0);						// again, with the icons
	list->setColumnWidth(0, list->columnWidth(0) + 2 * fontMetrics().averageCharWidth());
	list->setCurrentIndex(QModelIndex());					// else Qt takes the first row when the list gets the focus, and the first Down goes to the second

	if (!again) return;
	for (int column : { 0, 1 }) list->setColumnWidth(column, max(list->columnWidth(column), widths[column]));
	mTable->Search()->setText(search);
	list->verticalScrollBar()->setValue(scrolled);
}

void	WED_ValidateDialog::ShowState(bool gone)
{
	const vector<int> rows = mTable->Selected();
	mSummary->setText(!gone ? mCounts : QString("The objects of %1 no longer exist. Validate again.").arg(rows.size() == 1 ? "this row" : "these rows"));
	const bool enable = !gone && !rows.empty();
	for (QPushButton * b : mZooms)
	{
		if (!enable && focusWidget() == b) mTable->List()->setFocus();		// else Qt goes on to Close, and Return closes the list
		b->setEnabled(enable);
	}
}

bool	WED_ValidateDialog::SelectObjects(void)
{
	if (mTable->Selected().empty())							// the document's selection stays
	{
		ShowState(false);
		return false;
	}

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
	ShowState(objects.empty());

	ISelection * sel = WED_GetSelect(mDoc);
	sel->GetSelectionSet(selected);
	if (objects != selected)
	{
		WED_Thing * wrl = WED_GetWorld(mDoc);
		wrl->StartOperation("Select Invalid");
		sel->Clear();
		sel->Insert(objects);
		wrl->CommitOperation();
	}
	return !objects.empty();
}

void	WED_ValidateDialog::ZoomTo(double scale)
{
	if (!SelectObjects()) return;							// else it would show what the user has selected himself
	mZoom = scale;
	mMap->ZoomShowSel(mZoom);
}

static QPointer<QDialog>	sOpen;							// a WED_ValidateDialog

void	WED_ShowValidateList(WED_Document * doc, WED_MapPane * map, const validation_error_vector& msgs, validation_purpose_t why)
{
	if (sOpen && !static_cast<WED_ValidateDialog *>(sOpen.data())->IsFor(doc, map)) WED_CloseValidateList();
	WED_ShowDialog(sOpen, [&](QWidget * parent) { return new WED_ValidateDialog(parent, doc, map); });
	if (sOpen) static_cast<WED_ValidateDialog *>(sOpen.data())->Fill(msgs, why);
}

void	WED_CloseValidateList(void)
{
	delete sOpen;
}
