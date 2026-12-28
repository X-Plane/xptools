#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyModel.qt.h"
#include "WED_Thing.h"

#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <QValidator>
#include <limits>
#include <utility>

#define FIRST_TEXT	"first_text"		// property of an editor: what SetEditor has put into it

/************************************************************************************************************
 * EDITORS
 ************************************************************************************************************/

// Takes the comma for the point, and no spaces round the number. Qt would take the comma for a separator of thousands, or drop it, which makes 455 of "45,5".
// Also for whole numbers: a QIntValidator would drop the point, and make 125 of "12.5".
class NumberValidator : public QDoubleValidator {
public:
	using QDoubleValidator::QDoubleValidator;
	State	validate(QString& text, int& cursor) const override
	{
		cursor = text.left(cursor).trimmed().size();
		text = text.trimmed().replace(',', '.');
		return QDoubleValidator::validate(text, cursor);
	}
};

WED_PropertyDelegate::WED_PropertyDelegate(QObject * parent) : QStyledItemDelegate(parent)
{
}

QWidget *	WED_PropertyDelegate::MakeEditor(QWidget * parent, const IPropertyObject *, const WED_PropertyCell& cell, std::function<void(bool save)>)
{
	NumberValidator * validator = nullptr;
	switch (cell.info.prop_kind) {
	case prop_String:
		break;
	case prop_Int:
		validator = new NumberValidator;
		validator->setBottom(std::numeric_limits<int>::lowest());
		validator->setTop((std::numeric_limits<int>::max)());
		break;
	case prop_Double:
		validator = new NumberValidator;
		break;
	default:
		return nullptr;
	}
	QLineEdit * field = new QLineEdit(parent);					// with its frame, else one hardly sees it once something is typed
	field->setAutoFillBackground(true);
	if (validator)
	{
		validator->setParent(field);
		validator->setNotation(QDoubleValidator::StandardNotation);
		validator->setLocale(WED_NumberLocale());
		field->setValidator(validator);
	}
	return field;
}

void	WED_PropertyDelegate::SetEditor(QWidget * editor, const IPropertyObject * t, const WED_PropertyCell& cell)
{
	QLineEdit * field = static_cast<QLineEdit *>(editor);
	field->setText(QString::fromStdString(WED_PropertyText(t, cell, false)));
	field->setProperty(FIRST_TEXT, field->text());				// as the field has it: it can have cut off some
}

bool	WED_PropertyDelegate::GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out)
{
	const QLineEdit * field = static_cast<const QLineEdit *>(editor);
	const QString text = field->text();
	if (text == editor->property(FIRST_TEXT).toString()) return false;	// The value has more digits, or bytes that are no text
	if (!field->hasAcceptableInput()) return false;						// also what no int can hold
	bool ok = true;
	out.prop_kind = cell.info.prop_kind;
	if (cell.info.prop_kind == prop_Int)			out.int_val = static_cast<int>(WED_NumberLocale().toDouble(text, &ok));	// without what is after the point
	else if (cell.info.prop_kind == prop_Double)	out.double_val = WED_NumberLocale().toDouble(text, &ok);
	else											out.string_val = text.toStdString();
	return ok;
}

/************************************************************************************************************
 * DELEGATE
 ************************************************************************************************************/

static const WED_PropertyModel *	ModelOf(const QModelIndex& at)		{ return static_cast<const WED_PropertyModel *>(at.model()); }

static QVariant	ForModel(const PropertyVal_t& val)
{
	switch (val.prop_kind) {
	case prop_Int:		return QString::number(val.int_val);
	case prop_Double:	return QString::number(val.double_val, 'g', QLocale::FloatingPointShortest);	// exactly this one
	default:			return QString::fromStdString(val.string_val);
	}
}

QWidget *	WED_PropertyDelegate::createEditor(QWidget * parent, const QStyleOptionViewItem&, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	return ModelOf(at)->GetCell(at, cell) ? MakeEditor(parent, ModelOf(at)->GetThing(at), cell, nullptr) : nullptr;
}

void	WED_PropertyDelegate::setEditorData(QWidget * editor, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	if (editor->property(FIRST_TEXT).isValid()) return;			// Qt also comes here when the value changes, and what is typed would be gone
	if (ModelOf(at)->GetCell(at, cell)) SetEditor(editor, ModelOf(at)->GetThing(at), cell);
}

void	WED_PropertyDelegate::setModelData(QWidget * editor, QAbstractItemModel * model, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	PropertyVal_t val;
	if (ModelOf(at)->GetCell(at, cell) && GetEditor(editor, cell, val)) model->setData(at, ForModel(val));
}

bool	WED_PropertyDelegate::editorEvent(QEvent * e, QAbstractItemModel * model, const QStyleOptionViewItem& option, const QModelIndex& at)
{
	// Space that is held would change a check box again and again
	if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->isAutoRepeat() && at.data(Qt::CheckStateRole).isValid()) return true;
	return QStyledItemDelegate::editorEvent(e, model, option, at);
}

/************************************************************************************************************
 * VIEW
 ************************************************************************************************************/

WED_PropertyView::WED_PropertyView(WED_PropertyModel * model)
{
	setModel(model);
	setItemDelegate(new WED_PropertyDelegate(this));
	// The selected cell is always the current one: this is how each style shows it. With NoSelection the arrow keys do nothing in the Mac's style.
	setSelectionMode(SingleSelection);
	setEditTriggers(EditKeyPressed | AnyKeyPressed);			// and a click, see below
	setAlternatingRowColors(true);
	setShowGrid(false);
	setWordWrap(false);
	setCornerButtonEnabled(false);
	setHorizontalScrollMode(ScrollPerPixel);
	for (QHeaderView * header : { horizontalHeader(), verticalHeader() })
	{
		header->setHighlightSections(false);
		header->setSectionsClickable(false);
		header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	}
	horizontalHeader()->setStretchLastSection(true);
	verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
	SetSizes();
	connect(this, &QTableView::clicked, this, [this](const QModelIndex& at)
	{
		if (at.isValid()) setCurrentIndex(at);					// a click on a check box is over for Qt before it does that, and Space would change another one
		if (at.flags() & Qt::ItemIsEditable) edit(at);
	});
}

void	WED_PropertyView::SetSizes(void)
{
	verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 8);
	horizontalHeader()->setDefaultSectionSize(fontMetrics().averageCharWidth() * 20);
}

void	WED_PropertyView::changeEvent(QEvent * e)
{
	WED_EditView::changeEvent(e);
	if (e->type() == QEvent::FontChange) SetSizes();
}

void	WED_PropertyView::currentChanged(const QModelIndex& now, const QModelIndex& before)
{
	WED_EditView::currentChanged(now, before);
	if (now.isValid() && !selectionModel()->isSelected(now)) selectionModel()->select(now, QItemSelectionModel::ClearAndSelect);	// Tab into the table
}

void	WED_PropertyView::mouseDoubleClickEvent(QMouseEvent * e)
{
	// Qt changes a check box only at the first of the two clicks
	if (indexAt(e->position().toPoint()).data(Qt::CheckStateRole).isValid())	mousePressEvent(e);
	else																		WED_EditView::mouseDoubleClickEvent(e);
}

QItemSelectionModel::SelectionFlags	WED_PropertyView::selectionCommand(const QModelIndex& at, const QEvent *) const
{
	return at.isValid() ? QItemSelectionModel::ClearAndSelect : QItemSelectionModel::NoUpdate;		// Qt's would deselect it at Ctrl+Space
}
