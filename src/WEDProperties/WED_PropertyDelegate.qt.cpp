#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyModel.qt.h"
#include "WED_Thing.h"

#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <QValidator>
#include <utility>

#define FIRST_TEXT	"first_text"		// property of an editor: what SetEditor has put into it

/************************************************************************************************************
 * EDITORS
 ************************************************************************************************************/

// Takes the comma for the point. Qt would take it for a separator of thousands, or drop it, which makes 455 of "45,5".
class NumberValidator : public QDoubleValidator {
public:
	using QDoubleValidator::QDoubleValidator;
	State	validate(QString& text, int& cursor) const override
	{
		text.replace(',', '.');
		return QDoubleValidator::validate(text, cursor);
	}
};

WED_PropertyDelegate::WED_PropertyDelegate(QObject * parent) : QStyledItemDelegate(parent)
{
}

QWidget *	WED_PropertyDelegate::MakeEditor(QWidget * parent, const IPropertyObject *, const WED_PropertyCell& cell, std::function<void(bool save)>)
{
	QValidator * validator = nullptr;
	switch (cell.info.prop_kind) {
	case prop_String:
		break;
	case prop_Int:
		validator = new QIntValidator;
		break;
	case prop_Double:
		{
			NumberValidator * v = new NumberValidator;
			v->setNotation(QDoubleValidator::StandardNotation);
			validator = v;
			break;
		}
	default:
		return nullptr;
	}
	QLineEdit * field = new QLineEdit(parent);
	field->setFrame(false);
	field->setAutoFillBackground(true);
	if (validator)
	{
		validator->setParent(field);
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
	const QString text = static_cast<const QLineEdit *>(editor)->text();
	if (text == editor->property(FIRST_TEXT).toString()) return false;	// The value has more digits, or bytes that are no text
	bool ok = true;
	out.prop_kind = cell.info.prop_kind;
	if (cell.info.prop_kind == prop_Int)			out.int_val = WED_NumberLocale().toInt(text, &ok);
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
	}
	horizontalHeader()->setStretchLastSection(true);
	verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
	verticalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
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

QItemSelectionModel::SelectionFlags	WED_PropertyView::selectionCommand(const QModelIndex& at, const QEvent *) const
{
	return at.isValid() ? QItemSelectionModel::ClearAndSelect : QItemSelectionModel::NoUpdate;		// Qt's would deselect it at Ctrl+Space
}
