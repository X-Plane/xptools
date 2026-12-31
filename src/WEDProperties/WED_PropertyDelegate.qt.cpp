#include "WED_PropertyDelegate.qt.h"
#include "GUI_Resources.h"
#include "WED_DialogUtils.qt.h"
#include "WED_EnumSystem.h"
#include "WED_PropertyModel.qt.h"
#include "WED_SecondClick.qt.h"
#include "WED_SignWidget.qt.h"
#include "WED_Thing.h"
#include "XWin.h"

#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFrame>
#include <QHeaderView>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QPixmapCache>
#include <QPointer>
#include <QScreen>
#include <QStandardItemModel>
#include <QStyle>
#include <QValidator>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWindow>
#include <algorithm>
#include <limits>
#include <utility>

#define FIRST		"first"				// property of an editor: what SetEditor has put into it, a text, the row in the list, or a list of what is ticked
#define FOR_ALL		"for_all"			// and whether the key or click that ends the edit gives the value to all columns. One of these:
enum { all_no, all_changed, all_always };	// all_always: also if it is as it was
#define IS_ENDING	"is_ending"			// and whether the end of the edit is in Qt's queue already. A key that comes now changes nothing any more.

/************************************************************************************************************
 * PICTURES OF LINES
 ************************************************************************************************************/

// The color of pavement, in every theme: the lines are white, yellow and black, and one of them can't be seen on any background of a list
static const QColor	kPavement(112, 112, 112);

static QPixmap	OneLine(int line, int side)
{
	const QString key = QString("WED_LinePicture %1 %2").arg(line).arg(side);
	QPixmap picture;
	if (line < 0 || QPixmapCache::find(key, &picture)) return picture;
	GUI_Resource res = GUI_LoadResource((string(ENUM_Name(line)) + ".png").c_str());
	if (!res) return picture;
	QImage dots;
	dots.loadFromData(reinterpret_cast<const uchar *>(GUI_GetResourceBegin(res)), int(GUI_GetResourceEnd(res) - GUI_GetResourceBegin(res)));
	GUI_UnloadResource(res);
	if (dots.isNull()) return picture;
	// They have 19 x 19 pixels. First each one gets some whole ones, else the edges of the lines are blurred.
	const int times = (side + dots.width() - 1) / dots.width();
	dots = dots.scaled(dots.size() * times).scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	picture = QPixmap(side, side);
	picture.fill(kPavement);
	QPainter(&picture).drawImage((side - dots.width()) / 2, (side - dots.height()) / 2, dots);
	QPixmapCache::insert(key, picture);
	return picture;
}

QPixmap	WED_LinePicture(const set<int>& lines, int height, qreal scale)
{
	vector<QPixmap> each;
	const int side = qRound(height * scale), step = side + side / 6;
	for (int line : lines)
	{
		if (line == 0) continue;								// some sides have none
		each.push_back(OneLine(line, side));
		if (each.back().isNull()) return QPixmap();
	}
	if (each.empty()) return QPixmap();
	QPixmap all(step * (int(each.size()) - 1) + side, side);
	all.fill(Qt::transparent);
	QPainter painter(&all);
	for (size_t n = 0; n < each.size(); ++n) painter.drawPixmap(step * int(n), 0, each[n]);
	painter.end();
	all.setDevicePixelRatio(scale);
	return all;
}

// Not with both: that is AltGr on Windows, and the last letter may have needed it
static bool	IsForAll(Qt::KeyboardModifiers m)	{ return m.testFlag(Qt::ControlModifier) != m.testFlag(Qt::AltModifier); }
static bool	IsForAll(const QInputEvent * e)		{ return IsForAll(e->modifiers()); }
static bool	IsTab(const QKeyEvent * e)			{ return e->key() == Qt::Key_Tab || e->key() == Qt::Key_Backtab; }
static bool	IsAltDown(const QKeyEvent * e)		{ return e->key() == Qt::Key_Down && e->modifiers() & Qt::AltModifier; }		// opens and closes lists, as in a QComboBox

// Alt+Tab is for the desktop, but on X11 an open popup gets all keys, that one too. So it ends an edit as a change of program does, and is never "for all".
static bool	IsSystemTab(const QKeyEvent * e)	{ return IsTab(e) && e->modifiers().testFlag(Qt::AltModifier) && !e->modifiers().testFlag(Qt::ControlModifier); }

/************************************************************************************************************
 * EDITOR IN A POPUP
 ************************************************************************************************************/

WED_PopupEditor::WED_PopupEditor(QWidget * parent, QWidget * content) : QWidget(parent), mFrame(new QFrame(this, Qt::Popup)), mContent(content), mSecondClick(new WED_SecondClick(this, mFrame))
{
	// The frame is a child of this, so for Qt the focus stays within the editor when the popup gets it
	setFocusPolicy(Qt::StrongFocus);
	mFrame->setFrameStyle(int(QFrame::Box) | int(QFrame::Plain));
	mFrame->setForegroundRole(QPalette::PlaceholderText);		// is for the line round it. That of the style can't be seen in dark mode, over a table in the same color.
	QVBoxLayout * all = new QVBoxLayout(mFrame);
	all->setContentsMargins(0, 0, 0, 0);
	all->addWidget(content);
	content->setFocus();
	mFrame->installEventFilter(this);
	content->installEventFilter(this);
}

void	WED_PopupEditor::Open(void)
{
	if (mOpen || mEnding) return;
	const QRect cell(mapToGlobal(QPoint()), size());
	const QScreen * on = QGuiApplication::screenAt(cell.center());		// of the cell: the window can be on two
	const QRect all = (on ? on : screen())->availableGeometry();
	const int below = all.bottom() - cell.bottom(), above = cell.top() - all.top();
	mFrame->ensurePolished();
	const QSize room(all.width(), max(below, above));
	const QSize size = mFrame->sizeHint().boundedTo(room).expandedTo(mFrame->minimumSizeHint());		// what can't be so small covers the cell
	const int x = max(all.left(), min(cell.left(), all.right() + 1 - size.width()));
	const int y = max(all.top(), min(size.height() <= below ? cell.bottom() + 1 : cell.top() - size.height(), all.bottom() + 1 - size.height()));
	mFrame->setGeometry(QRect(QPoint(x, y), size));
	// On Wayland nobody knows where the window is, and the compositor finds the place: below this, else above it. Other systems don't look at these.
	mFrame->winId();
	mFrame->windowHandle()->setProperty("_q_waylandPopupAnchorRect", QRect(mapTo(window(), QPoint()), this->size()));
	mFrame->windowHandle()->setProperty("_q_waylandPopupAnchor", QVariant::fromValue(Qt::Edges(Qt::BottomEdge | Qt::LeftEdge)));
	mFrame->windowHandle()->setProperty("_q_waylandPopupConstraintAdjustment", 1u | 2u | 8u);		// slide_x, slide_y, flip_y of xdg_positioner
	mOpen = true;
	mPressed = false;
	mFrame->show();
}

void	WED_PopupEditor::Close(void)
{
	mOpen = mEnding = false;
	mFrame->hide();
}

void	WED_PopupEditor::End(bool save)
{
	if (mEnding) return;
	Close();
	mEnding = true;
	QMetaObject::invokeMethod(this, [this, save] { if (std::exchange(mEnding, false) && on_end) on_end(save); }, Qt::QueuedConnection);
}

void	WED_PopupEditor::Clicked(const QPointF& at, quint64 time)
{
	mSecondClick->Clicked(at, time);
}

bool	WED_PopupEditor::eventFilter(QObject * from, QEvent * e)
{
	switch (e->type()) {
	case QEvent::Hide:
		if (from == mFrame && mOpen) End(true);					// a click outside, or another program
		break;
	case QEvent::ShortcutOverride:
		if (!static_cast<QKeyEvent *>(e)->matches(QKeySequence::Cancel)) break;
		e->accept();
		return true;
	case QEvent::KeyPress:
		{
			QKeyEvent * press = static_cast<QKeyEvent *>(e);
			const int key = press->key();
			const bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
			// F4 and Alt+Down close a list of Qt too. On a sign the latter is an arrow.
			const bool closes = key == Qt::Key_F4 || (IsAltDown(press) && qobject_cast<QAbstractItemView *>(mContent));
			// That one has opened the popup, or has ticked already. A held Ctrl+Tab goes on by one cell only, see the delegate.
			if (press->isAutoRepeat() && (enter || closes || key == Qt::Key_Space || (IsTab(press) && IsForAll(press)))) return true;
			if (IsSystemTab(press) || closes)
			{
				End(true);
				return true;
			}
			if (!enter && !IsTab(press) && !press->matches(QKeySequence::Cancel)) break;
			Close();
			QCoreApplication::sendEvent(this, e);				// can end the edit, and open the next one
			e->accept();
			return true;
		}
	case QEvent::MouseButtonPress:
	case QEvent::MouseButtonDblClick:
	case QEvent::MouseButtonRelease:
		{
			// A click on the cell closes the popup only with its release, as the table would take that for a click and open it again
			if (from != mFrame) break;
			if (e->type() == QEvent::MouseButtonRelease)
			{
				if (std::exchange(mPressed, false)) End(true);
				break;
			}
			if (!rect().contains(mapFromGlobal(static_cast<QMouseEvent *>(e)->globalPosition()).toPoint())) break;
			mPressed = true;
			return true;
		}
	default:
		break;
	}
	return QWidget::eventFilter(from, e);
}

bool	WED_PopupEditor::event(QEvent * e)
{
	if (e->type() == QEvent::InputMethod) return QCoreApplication::sendEvent(mContent, e);		// a letter that has begun the edit, see WED_PropertyView::edit
	if (e->type() != QEvent::KeyPress) return QWidget::event(e);
	QKeyEvent * press = static_cast<QKeyEvent *>(e);			// no delegate has taken it
	const int key = press->key();
	if (IsTab(press)) End(true);		// and Qt moves the focus
	else if (key == Qt::Key_Return || key == Qt::Key_Enter || press->matches(QKeySequence::Cancel))
	{
		End(!press->matches(QKeySequence::Cancel));
		return true;
	}
	else if (!mEnding) return QCoreApplication::sendEvent(mContent, e);		// a letter that has begun the edit
	return QWidget::event(e);
}

void	WED_PopupEditor::hideEvent(QHideEvent * e)
{
	QWidget::hideEvent(e);
	if (!e->spontaneous()) Close();								// Qt hides an editor when it is done with it, but not the windows that it has
}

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

// Qt mixes the color of the selection into the picture of a marked row, and a yellow line gets green
static void	KeepColors(QIcon& icon, const QPixmap& picture)
{
	icon.addPixmap(picture);
	icon.addPixmap(picture, QIcon::Selected);
}

// done(true): one was picked from the open list. done(false): the list was closed without that, and the box is as it was at first. If a key has changed
// the closed box before, it stays open. So that isn't lost, and Return, Tab, Escape and the focus end it, as with a text field.
class ChoiceBox : public QComboBox {
public:
	ChoiceBox(QWidget * parent, std::function<void(bool save)> done) : QComboBox(parent), mDone(std::move(done))
	{
		view()->window()->installEventFilter(this);				// Qt has no signal for a list that is closed
		view()->installEventFilter(this);						// before Qt's own filter
		new WED_SecondClick(this, view()->window());
		connect(this, &QComboBox::activated, this, [this]
		{
			if (!std::exchange(mListed, false)) return;			// a key, with the list closed
			if (mDone) mDone(true);
		});
	}
protected:
	void	wheelEvent(QWheelEvent * e) override	{ e->ignore(); }		// is for the table. Qt would change the value.
	bool	eventFilter(QObject * list, QEvent * e) override
	{
		if (list == view()) return (e->type() == QEvent::ShortcutOverride || e->type() == QEvent::KeyPress) && IsNoChoice(static_cast<QKeyEvent *>(e));
		if (e->type() == QEvent::Show)
			mListed = true;
		if (e->type() == QEvent::Hide)							// Qt hides it before it says what was picked
			QMetaObject::invokeMethod(this, [this]
			{
				if (view()->isVisible() || !std::exchange(mListed, false)) return;
				if (mDone && property(FIRST).toInt() == currentIndex()) mDone(false);
			}, Qt::QueuedConnection);
		return QComboBox::eventFilter(list, e);
	}
private:
	// Qt picks what is marked at Return, Alt+Down and F4, already at the ShortcutOverride. But the last two, which also open the list, only close it: that Alt doesn't
	// mean "for all". So does Alt+Tab. And a Return, F4 or Alt+Down that is still held is from before the list.
	// It closes at the key press. If it were gone before, and the window has the keyboard, the press would go to the box, which opens the list again.
	bool	IsNoChoice(QKeyEvent * e)
	{
		const int key = e->key();
		const bool opens = key == Qt::Key_F4 || IsAltDown(e), closes = opens || IsSystemTab(e);
		const bool press = e->type() == QEvent::KeyPress;
		if (opens && e->isAutoRepeat())
		{
			e->accept();
			return true;
		}
		if (!closes && (press || !e->isAutoRepeat() || (key != Qt::Key_Return && key != Qt::Key_Enter))) return false;
		if (press)
		{
			view()->window()->hide();							// with hidePopup the entry would blink first on the Mac, as if it had been picked
			if (IsSystemTab(e)) QCoreApplication::sendEvent(this, e);		// ends the edit, also if a key has changed the closed box before
		}
		e->accept();
		return true;
	}

	std::function<void(bool save)>	mDone;
	bool							mListed = false;			// the list is open, and nothing was picked from it yet
};

static QWidget *	MakeChoices(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done)
{
	ChoiceBox * box = new ChoiceBox(parent, std::move(done));
	const int height = box->fontMetrics().height() + 4;
	const bool lines = cell.info.prop_kind == prop_EnumSet && cell.info.domain == LinearFeature;
	if (lines) box->setIconSize(QSize(height, height));
	PropertyDict_t choices;
	WED_PropertyChoices(t, cell, choices);
	for (auto& [value, choice] : choices)
	{
		box->addItem(QString::fromStdString(choice.first), value);
		if (lines)
		{
			QIcon icon;
			KeepColors(icon, WED_LinePicture({ value }, height, box->devicePixelRatioF()));
			box->setItemIcon(box->count() - 1, icon);
		}
		if (!choice.second) static_cast<QStandardItemModel *>(box->model())->item(box->count() - 1)->setEnabled(false);
	}
	if (cell.info.prop_kind == prop_RoadType) box->model()->sort(0);			// they come by their numbers
	// Where the list isn't a menu, so not on the Mac, it has 10 rows and is only as wide as the cell
	box->setMaxVisibleItems(20);
	WED_KeepChoiceInView(box);
	box->view()->setMinimumWidth(box->view()->sizeHintForColumn(0) + box->style()->pixelMetric(QStyle::PM_ScrollBarExtent));
	return box;
}

// Several choices. A click anywhere in a row ticks it, as in a menu, and each click of a double click does.
class TickDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;
	bool	editorEvent(QEvent * e, QAbstractItemModel * model, const QStyleOptionViewItem& option, const QModelIndex& at) override
	{
		if (e->type() != QEvent::MouseButtonRelease) return QStyledItemDelegate::editorEvent(e, model, option, at);
		if (static_cast<QMouseEvent *>(e)->button() != Qt::LeftButton || !(at.flags() & Qt::ItemIsEnabled)) return false;
		return model->setData(at, at.data(Qt::CheckStateRole).toInt() == Qt::Checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
	}
};

class TickList : public QListWidget {
public:
	TickList()
	{
		setItemDelegate(new TickDelegate(this));
		setFrameShape(NoFrame);
		setSizeAdjustPolicy(AdjustToContents);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	}
	QSize	minimumSizeHint(void) const override	{ return QListWidget::minimumSizeHint().boundedTo(sizeHint()); }	// Qt's is about four rows high, also for two
protected:
	void	mouseDoubleClickEvent(QMouseEvent * e) override		{ mousePressEvent(e); }
};

static QListWidget *	TicksOf(const QWidget * editor)			// null for the other editors
{
	const WED_PopupEditor * popup = dynamic_cast<const WED_PopupEditor *>(editor);
	return popup ? qobject_cast<QListWidget *>(popup->Content()) : nullptr;
}

static WED_SignWidget *	SignOf(const QWidget * editor)		// null for the other editors
{
	const WED_PopupEditor * popup = dynamic_cast<const WED_PopupEditor *>(editor);
	return popup ? dynamic_cast<WED_SignWidget *>(popup->Content()) : nullptr;
}

static QVariantList	Ticked(const QListWidget * list)
{
	QVariantList values;
	for (int n = 0; n < list->count(); ++n)
		if (list->item(n)->checkState() == Qt::Checked) values << list->item(n)->data(Qt::UserRole);
	return values;
}

static QWidget *	MakeTicks(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done)
{
	TickList * list = new TickList;
	PropertyDict_t choices;
	WED_PropertyChoices(t, cell, choices);
	for (auto& [value, choice] : choices)
	{
		QListWidgetItem * item = new QListWidgetItem(QString::fromStdString(choice.first), list);
		item->setData(Qt::UserRole, value);
		item->setCheckState(Qt::Unchecked);
		if (!choice.second) item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
	}
	list->setCurrentRow(0);
	WED_PopupEditor * editor = new WED_PopupEditor(parent, list);
	list->setMaximumHeight(max(1, list->sizeHintForRow(0)) * 20);
	if (list->count() > 20) list->setMinimumWidth(list->sizeHintForColumn(0) + list->style()->pixelMetric(QStyle::PM_ScrollBarExtent));	// Qt makes no room for it
	editor->on_end = std::move(done);
	return editor;
}

bool	WED_IsReadableSign(const WED_PropertyCell& cell)
{
	return cell.info.prop_kind == prop_TaxiSign && sign_data().from_code(cell.val.string_val);
}

WED_PropertyDelegate::WED_PropertyDelegate(QObject * parent) : QStyledItemDelegate(parent)
{
}

QWidget *	WED_PropertyDelegate::MakeEditor(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done)
{
	NumberValidator * validator = nullptr;
	switch (cell.info.prop_kind) {
	case prop_String:
		break;
	case prop_TaxiSign:
		if (WED_IsReadableSign(cell))
		{
			WED_PopupEditor * popup = new WED_PopupEditor(parent, new WED_SignWidget(parent));
			popup->on_end = std::move(done);
			return popup;
		}
		break;
	case prop_Int:
		validator = new NumberValidator;
		validator->setBottom(std::numeric_limits<int>::lowest());
		validator->setTop((std::numeric_limits<int>::max)());
		break;
	case prop_Double:
		validator = new NumberValidator;
		break;
	case prop_EnumSet:
		if (!cell.info.exclusive) return MakeTicks(parent, t, cell, std::move(done));
		return MakeChoices(parent, t, cell, std::move(done));
	case prop_Enum:
	case prop_RoadType:
		return MakeChoices(parent, t, cell, std::move(done));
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
	if (QListWidget * list = TicksOf(editor))
	{
		for (int n = 0; n < list->count(); ++n) list->item(n)->setCheckState(cell.val.set_val.count(list->item(n)->data(Qt::UserRole).toInt()) ? Qt::Checked : Qt::Unchecked);
		editor->setProperty(FIRST, Ticked(list));
		return;
	}
	if (WED_SignWidget * sign = SignOf(editor))
	{
		// False if the code can't be read, and then the sign stays as it was. Not here, as MakeEditor gives this editor only for a code that can be. For part 10:
		// don't set an editor to another value than the one it was made for.
		sign->SetCode(cell.val.string_val);
		editor->setProperty(FIRST, true);						// it knows itself what it was
		return;
	}
	const QString text = QString::fromStdString(WED_PropertyText(t, cell, false));
	if (QComboBox * box = qobject_cast<QComboBox *>(editor))
	{
		int value = cell.val.int_val;
		// Several lines, or one on only some sides ({0, a}): none is the chosen one, so each can be picked for all sides
		if (const set<int>& all = cell.val.set_val; cell.info.prop_kind == prop_EnumSet) value = all.empty() ? 0 : all.size() == 1 ? *all.begin() : -1;
		box->setCurrentIndex(box->findData(value));
		box->setPlaceholderText(text);							// is shown for what isn't in the list
		box->setProperty(FIRST, box->currentIndex());
		return;
	}
	QLineEdit * field = static_cast<QLineEdit *>(editor);
	field->setText(text);
	field->setProperty(FIRST, field->text());					// as the field has it: it can have cut off some
}

static bool	IsUntouched(const QWidget * editor)
{
	if (const WED_SignWidget * sign = SignOf(editor)) return !sign->IsChanged();
	if (const QListWidget * list = TicksOf(editor)) return Ticked(list) == editor->property(FIRST).toList();
	if (const QComboBox * box = qobject_cast<const QComboBox *>(editor)) return box->currentIndex() == editor->property(FIRST).toInt();
	return static_cast<const QLineEdit *>(editor)->text() == editor->property(FIRST).toString();
}

bool	WED_PropertyDelegate::GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out)
{
	if (IsUntouched(editor)) return false;						// The value has more digits than the text, or bytes that are no text
	if (const QComboBox * box = qobject_cast<const QComboBox *>(editor))
	{
		if (box->currentIndex() == -1) return false;
		out.prop_kind = cell.info.prop_kind;
		out.int_val = box->currentData().toInt();
		if (out.prop_kind == prop_EnumSet) out.set_val = { out.int_val };
		return true;
	}
	if (const QListWidget * list = TicksOf(editor))
	{
		out.prop_kind = cell.info.prop_kind;
		out.set_val = cell.val.set_val;							// what isn't in the list stays
		for (int n = 0; n < list->count(); ++n)
		{
			const int value = list->item(n)->data(Qt::UserRole).toInt();
			if (list->item(n)->checkState() == Qt::Checked)	out.set_val.insert(value);
			else											out.set_val.erase(value);
		}
		return true;
	}
	if (const WED_SignWidget * sign = SignOf(editor))
	{
		out.prop_kind = cell.info.prop_kind;
		out.string_val = sign->GetCode();
		return true;
	}
	const QLineEdit * field = static_cast<const QLineEdit *>(editor);
	const QString text = field->text();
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
	case prop_Enum:
	case prop_RoadType:	return val.int_val;
	case prop_EnumSet:	return QVariantList(val.set_val.begin(), val.set_val.end());
	default:			return QString::fromStdString(val.string_val);
	}
}

// A key or a click opens a list for this cell
static bool	HasList(const QModelIndex& at)
{
	WED_PropertyCell cell;
	if (!ModelOf(at)->GetCell(at, cell) || !cell.can_edit) return false;
	return cell.info.prop_kind == prop_Enum || cell.info.prop_kind == prop_EnumSet || cell.info.prop_kind == prop_RoadType;
}

static const QStyle *	StyleOf(const QStyleOptionViewItem& option)		{ return option.widget ? option.widget->style() : QApplication::style(); }
static int	MarginOf(const QStyleOptionViewItem& option)					// that of the text, as in QCommonStyle
{
	return StyleOf(option)->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, option.widget) + 1;
}
static int	ArrowSide(const QStyleOptionViewItem& option)
{
	return StyleOf(option)->pixelMetric(QStyle::PM_MenuButtonIndicator, &option, option.widget);
}

QWidget *	WED_PropertyDelegate::createEditor(QWidget * parent, const QStyleOptionViewItem&, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	if (!ModelOf(at)->GetCell(at, cell)) return nullptr;
	QAbstractItemView * view = qobject_cast<QAbstractItemView *>(parent->parentWidget());		// we get its viewport
	return MakeEditor(parent, ModelOf(at)->GetThing(at), cell, [view](bool save)
	{
		QPointer<QWidget> editor(WED_GetCellEditor(view));
		if (!editor) return;
		// Now: those of the event that has chosen from a list. A popup ends without one, by a click elsewhere or because the keyboard goes: Alt+Tab isn't "for all".
		const bool all = save && qobject_cast<QComboBox *>(editor) && IsForAll(QGuiApplication::keyboardModifiers());
		editor->setProperty(FOR_ALL, int(all ? all_always : all_no));
		editor->setProperty(IS_ENDING, true);
		// Later, as the same Return still comes to the editor. It would open the list again in the table. And not while something else is being written.
		QMetaObject::invokeMethod(view, [view, editor, save]
		{
			WED_AfterWriting([view, editor, save] { if (editor && !editor->isHidden()) WED_EndCellEdit(view, save); }, true);
		}, Qt::QueuedConnection);
	});
}

void	WED_PropertyDelegate::updateEditorGeometry(QWidget * editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
	// The whole cell. Qt would leave the picture of a line beside the editor, and in the style of Windows 11 a gap on the left.
	editor->setGeometry(option.rect);
}

void	WED_PropertyDelegate::initStyleOption(QStyleOptionViewItem * option, const QModelIndex& at) const
{
	QStyledItemDelegate::initStyleOption(option, at);
	WED_PropertyCell cell;
	if (option->widget && ModelOf(at)->GetCell(at, cell) && !cell.can_edit) option->palette.setColor(QPalette::Text, WED_PaleText(option->widget));
	const bool has_picture = option->features & QStyleOptionViewItem::HasDecoration;
	QPixmap picture = has_picture ? at.data(Qt::DecorationRole).value<QPixmap>() : QPixmap();
	if (!option->rect.isEmpty() && HasList(at))
	{
		// Ends before the arrow
		const int margin = MarginOf(*option), room = option->rect.width() - ArrowSide(*option) - 2 * margin;
		const QRect text = StyleOf(*option)->subElementRect(QStyle::SE_ItemViewItemText, option, option->widget);
		const int before = option->rect.width() - text.width() + margin;		// what is left of the letters
		if (has_picture)
		{
			const int width = max(1, room - margin);
			if (option->decorationSize.width() > width)
			{
				picture = picture.copy(0, 0, qRound(width * picture.devicePixelRatio()), picture.height());
				option->decorationSize.setWidth(width);
				option->icon = QIcon();
			}
		}
		else option->text = option->fontMetrics.elidedText(option->text, option->textElideMode, max(0, room - before));
	}
	if (has_picture) KeepColors(option->icon, picture);
}

void	WED_PictureOverFrame(QPainter * painter, const QStyleOptionViewItem& drawn)
{
	if (!(drawn.features & QStyleOptionViewItem::HasDecoration)) return;
	drawn.icon.paint(painter, StyleOf(drawn)->subElementRect(QStyle::SE_ItemViewItemDecoration, &drawn, drawn.widget), drawn.decorationAlignment);
}

void	WED_PropertyDelegate::paint(QPainter * painter, const QStyleOptionViewItem& option, const QModelIndex& at) const
{
	QStyledItemDelegate::paint(painter, option, at);
	if (option.state & QStyle::State_HasFocus)
	{
		QStyleOptionViewItem drawn(option);
		initStyleOption(&drawn, at);
		WED_PictureOverFrame(painter, drawn);
	}
	if (!HasList(at)) return;
	const int margin = MarginOf(option), side = ArrowSide(option);
	QStyleOption arrow(option);
	arrow.rect = QStyle::alignedRect(option.direction, Qt::AlignRight | Qt::AlignVCenter, QSize(side, side), option.rect.adjusted(margin, 0, -margin, 0));
	arrow.state &= QStyle::State_Enabled | QStyle::State_Active;
	const QPalette::ColorGroup group = !(option.state & QStyle::State_Enabled) ? QPalette::Disabled : option.state & QStyle::State_Active ? QPalette::Active : QPalette::Inactive;
	const QColor color = option.palette.color(group, option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text);
	for (QPalette::ColorRole role : { QPalette::WindowText, QPalette::ButtonText, QPalette::Text }) arrow.palette.setColor(role, color);		// each style takes another one
	StyleOf(option)->drawPrimitive(QStyle::PE_IndicatorArrowDown, &arrow, painter, option.widget);
}

QSize	WED_PropertyDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& at) const
{
	if (!HasList(at)) return QStyledItemDelegate::sizeHint(option, at);
	QStyleOptionViewItem whole(option);
	whole.rect = QRect();								// Qt gives the one of the view here, and the text isn't to be cut for that
	return QStyledItemDelegate::sizeHint(whole, at) + QSize(ArrowSide(option) + 2 * MarginOf(option), 0);
}

void	WED_PropertyDelegate::setEditorData(QWidget * editor, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	if (editor->property(FIRST).isValid()) return;			// Qt also comes here when the value changes, and what is typed would be gone
	if (ModelOf(at)->GetCell(at, cell)) SetEditor(editor, ModelOf(at)->GetThing(at), cell);
}

void	WED_PropertyDelegate::setModelData(QWidget * editor, QAbstractItemModel * model, const QModelIndex& at) const
{
	WED_PropertyCell cell;
	if (!ModelOf(at)->GetCell(at, cell)) return;
	PropertyVal_t val;
	const int all = editor->property(FOR_ALL).toInt();
	if (GetEditor(editor, cell, val))							model->setData(at, ForModel(val), all ? int(WED_PropertyModel::AllRole) : int(Qt::EditRole));
	else if (all == all_always && IsUntouched(editor))			model->setData(at, QVariant(), WED_PropertyModel::AllRole);	// not if it is no value
}

bool	WED_PropertyDelegate::eventFilter(QObject * editor, QEvent * e)
{
	const QKeyEvent * press = e->type() == QEvent::KeyPress ? static_cast<QKeyEvent *>(e) : nullptr;
	const bool enter = press && (press->key() == Qt::Key_Return || press->key() == Qt::Key_Enter);
	if (!enter && !(press && IsTab(press))) return QStyledItemDelegate::eventFilter(editor, e);
	if (editor->property(IS_ENDING).toBool()) return true;
	QPointer<QWidget> alive(static_cast<QWidget *>(editor));
	if (IsSystemTab(press))										// as Qt does it when the editor loses the focus
	{
		editor->setProperty(FOR_ALL, int(all_no));
		emit commitData(alive);
		if (alive) emit closeEditor(alive, NoHint);
		return true;
	}
	const bool all = IsForAll(press);
	// Held: Return has ended the edit already, and Qt still has to save it. Ctrl+Tab has done its work too, only a plain Tab walks on.
	if (press->isAutoRepeat() && (enter || all)) return true;
	// Now, as Qt saves later at Return. With Tab one goes through many fields, so that never copies one that is only looked at.
	editor->setProperty(FOR_ALL, int(!all ? all_no : enter ? all_always : all_changed));
	const bool done = QStyledItemDelegate::eventFilter(editor, e);
	if (done && alive) editor->setProperty(FOR_ALL, int(all_no));	// Tab has saved, or this is no number yet, and the edit goes on
	if (!done && alive && enter) editor->setProperty(IS_ENDING, true);
	return done || (alive && !qobject_cast<QLineEdit *>(editor));	// with some desktops Return opens a list, and Qt has just queued the end of the edit
}

// Qt's delegate gives a check box its new value with this in place of the model
class AllColumns : public QAbstractTableModel {
public:
	explicit AllColumns(QAbstractItemModel * model) : mModel(model) { }
	int				rowCount(const QModelIndex&) const override		{ return 0; }
	int				columnCount(const QModelIndex&) const override	{ return 0; }
	QVariant		data(const QModelIndex&, int) const override	{ return QVariant(); }
	Qt::ItemFlags	flags(const QModelIndex& at) const override		{ return mModel->flags(at); }
	bool			setData(const QModelIndex& at, const QVariant& value, int) override		{ return mModel->setData(at, value, WED_PropertyModel::AllRole); }
private:
	QAbstractItemModel *	mModel;
};

bool	WED_PropertyDelegate::editorEvent(QEvent * e, QAbstractItemModel * model, const QStyleOptionViewItem& option, const QModelIndex& at)
{
	const bool key = e->type() == QEvent::KeyPress;
	// Space that is held would change a check box again and again
	if (key && static_cast<QKeyEvent *>(e)->isAutoRepeat() && at.data(Qt::CheckStateRole).isValid()) return true;
	if ((key || e->type() == QEvent::MouseButtonRelease) && IsForAll(static_cast<QInputEvent *>(e)))
	{
		AllColumns all(model);
		return QStyledItemDelegate::editorEvent(e, &all, option, at);
	}
	return QStyledItemDelegate::editorEvent(e, model, option, at);
}

/************************************************************************************************************
 * HOW AN EDIT ENDS
 ************************************************************************************************************/

QWidget *	WED_GetCellEditor(const QAbstractItemView * view)
{
	QWidget * editor = view->indexWidget(view->currentIndex());		// Qt ends the edit when another cell becomes the current one
	return editor && !editor->isHidden() ? editor : nullptr;
}

bool	WED_EndCellEdit(QAbstractItemView * view, bool save)
{
	QPointer<QWidget> editor(WED_IsWriting() ? nullptr : WED_GetCellEditor(view));
	if (!editor) return false;
	if (QComboBox * box = qobject_cast<QComboBox *>(editor.data())) box->view()->window()->hide();		// hidePopup would do it later on the Mac
	if (WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(editor.data())) popup->Close();
	// The signals of the delegate, as Qt does it: the functions of the view that they call aren't public
	QPointer<QAbstractItemDelegate> delegate(view->itemDelegateForIndex(view->currentIndex()));
	if (save) emit delegate->commitData(editor);			// can show an alert
	if (delegate && editor) emit delegate->closeEditor(editor, QAbstractItemDelegate::NoHint);
	return true;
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
	setTabKeyNavigation(false);									// Tab leaves the table. In an open editor it still goes on to the next cell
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
	connect(this, &QTableView::clicked, this, &WED_PropertyView::Clicked);
}

static bool	HasField(const WED_PropertyCell& cell)			// a line of text to edit, no popup and no dialog
{
	switch (cell.info.prop_kind) {
	case prop_String: case prop_Int: case prop_Double:	return true;
	case prop_TaxiSign:									return !WED_IsReadableSign(cell);
	default:											return false;
	}
}

static bool	IsFile(const QModelIndex& at)
{
	WED_PropertyCell cell;
	return ModelOf(at)->GetCell(at, cell) && cell.info.prop_kind == prop_FilePath;
}

static bool	IsForPeople(const QModelIndex& at)				// an agent that clicks or types gets no popup and no dialog
{
	WED_PropertyCell cell;
	return XWin::IsSynthetic() && at.flags() & Qt::ItemIsEditable && ModelOf(at)->GetCell(at, cell) && !HasField(cell);
}

void	WED_PropertyView::Clicked(const QModelIndex& at)
{
	if (at.isValid()) setCurrentIndex(at);						// a click on a check box is over for Qt before it does that, and Space would change another one
	if (!(at.flags() & Qt::ItemIsEditable) || IsForPeople(at)) return;
	if (IsFile(at))
	{
		AskForFile(at, mReleasedForAll);
		return;
	}
	edit(at);
	if (WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(indexWidget(at))) popup->Clicked(mReleasedAt, mReleasedTime);
	if (QComboBox * box = qobject_cast<QComboBox *>(WED_GetCellEditor(this)))
	{
		// As if the click had been on the box, so WED_SecondClick knows of it. With showPopup the second click of a double click would close the list, or pick from it if it covers the cell.
		QMouseEvent press(QEvent::MouseButtonPress, box->mapFromGlobal(mReleasedAt), mReleasedAt, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
		press.setTimestamp(mReleasedTime);
		QCoreApplication::sendEvent(box, &press);
	}
}

bool	WED_PropertyView::edit(const QModelIndex& at, EditTrigger trigger, QEvent * e)
{
	const bool key = (trigger == EditKeyPressed || trigger == AnyKeyPressed) && editTriggers() & trigger && at.flags() & Qt::ItemIsEditable;
	if (IsForPeople(at)) return trigger == AnyKeyPressed;		// else Qt looks for a value with that letter, and the next one would open the field of another property
	auto open_popup = [&] { if (WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(indexWidget(at))) popup->Open(); };
	if (!key)
	{
		if (!WED_EditView::edit(at, trigger, e)) return false;
		open_popup();
		return true;
	}
	// Return begins an edit too, see keyPressEvent. If it is held, it would open again what it has just ended.
	if (trigger == EditKeyPressed && e && e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->isAutoRepeat()) return true;
	WED_PropertyCell cell;
	ModelOf(at)->GetCell(at, cell);
	const bool sign = WED_IsReadableSign(cell);
	const bool text = HasField(cell);
	// It can also be from an input method. A field has to show a letter that is still being composed, the others wait for it.
	if (!text && e && e->type() == QEvent::InputMethod && static_cast<QInputMethodEvent *>(e)->commitString().isEmpty()) return false;
	if (cell.info.prop_kind == prop_FilePath)
	{
		const QKeyEvent * press = e && e->type() == QEvent::KeyPress ? static_cast<QKeyEvent *>(e) : nullptr;
		if (!press || !press->isAutoRepeat()) AskForFile(at, press && IsForAll(press));
		return true;
	}
	if (!WED_EditView::edit(at, trigger, text || sign ? e : nullptr)) return false;		// a letter would change the choice
	// A letter that was never composed: Qt passes on only those that are
	if ((text || sign) && e && e->type() == QEvent::InputMethod && static_cast<QInputMethodEvent *>(e)->preeditString().isEmpty())
		if (QWidget * editor = WED_GetCellEditor(this)) QCoreApplication::sendEvent(editor, e);
	if (QComboBox * box = qobject_cast<QComboBox *>(WED_GetCellEditor(this))) box->showPopup();
	open_popup();
	return true;
}

void	WED_PropertyView::keyPressEvent(QKeyEvent * e)
{
	// The keys that open the list of a QComboBox. Qt's views have Space and F2, and Return only on the Mac.
	const int key = e->key();
	const bool plain = !(e->modifiers() & ~Qt::KeypadModifier);		// Return with Ctrl or Alt ends an edit "for all"
	const bool opens = IsAltDown(e) || (plain && (key == Qt::Key_F4 || key == Qt::Key_Return || key == Qt::Key_Enter));
	if (!opens || WED_GetCellEditor(this) || !HasList(currentIndex()))
	{
		WED_EditView::keyPressEvent(e);
		return;
	}
	e->setAccepted(edit(currentIndex(), EditKeyPressed, e) || !XWin::IsSynthetic());		// an agent hears that nothing has opened
}

void	WED_PropertyView::AskForFile(const QModelIndex& at, bool all)
{
	QMetaObject::invokeMethod(this, [this, at = QPersistentModelIndex(at), all] { if (at.isValid() && on_file) on_file(at, all); }, Qt::QueuedConnection);
}

void	WED_PropertyView::SetSizes(void)
{
	verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 8);
	horizontalHeader()->setDefaultSectionSize(fontMetrics().averageCharWidth() * 18);
}

QSize	WED_PropertyView::sizeHint(void) const
{
	return QSize(3 * horizontalHeader()->defaultSectionSize() + verticalScrollBar()->sizeHint().width() + 2 * frameWidth(), WED_EditView::sizeHint().height());
}

void	WED_PropertyView::changeEvent(QEvent * e)
{
	WED_EditView::changeEvent(e);
	if (e->type() == QEvent::FontChange) SetSizes();
}

void	WED_PropertyView::contextMenuEvent(QContextMenuEvent * e)
{
	if (!on_menu) return;
	// The Menu key is for the current cell. Its event has a place that is off by the headers, as Qt sends it to the table and not to the viewport.
	const bool key = e->reason() == QContextMenuEvent::Keyboard;
	const QModelIndex at = key ? currentIndex() : indexAt(e->pos());
	if (key) scrollTo(at);
	on_menu(at, key ? viewport()->mapToGlobal(visualRect(at).center()) : e->globalPos());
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

void	WED_PropertyView::mouseReleaseEvent(QMouseEvent * e)
{
	mReleasedAt = e->globalPosition();
	mReleasedTime = e->timestamp();
	mReleasedForAll = IsForAll(e);
	WED_EditView::mouseReleaseEvent(e);
}

QItemSelectionModel::SelectionFlags	WED_PropertyView::selectionCommand(const QModelIndex& at, const QEvent *) const
{
	return at.isValid() ? QItemSelectionModel::ClearAndSelect : QItemSelectionModel::NoUpdate;		// Qt's would deselect it at Ctrl+Space
}
