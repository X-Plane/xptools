#include "WED_ToolOption.qt.h"
#include "WED_DialogUtils.qt.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_SignWidget.qt.h"
#include "XWin.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QToolButton>
#include <string.h>
#include <utility>

// The runway tool has short names, as there is little room, and they are keys in the prefs too
static const char *	LongName(const string& name)
{
	static const map<string, const char *> names = {
		{ "Rough", "Surface roughness" }, { "Center", "Centerline lights" }, { "Edge", "Edge lights" }, { "Dist", "Distance-remaining signs" },
		{ "Marks", "Markings" }, { "Appch", "Approach lights" }, { "TDZL", "Touchdown zone lights" }, { "REIL", "Runway end identifier lights" } };
	const auto found = names.find(name);
	return found == names.end() ? "" : found->second;
}

static bool	IsNumber(const PropertyInfo_t& info)	{ return info.prop_kind == prop_Int || info.prop_kind == prop_Double; }

static bool	IsLong(const string& name)			// the path of something in the library
{
	return name == "Resource" || name == "Object";
}

bool	WED_ToolOption::IsShown(IPropertyObject * tool, int index)
{
	PropertyInfo_t info;
	tool->GetNthPropertyInfo(index, info);
	return !info.prop_name.empty() && info.prop_name[0] != '.';
}

WED_ToolOption::WED_ToolOption(QWidget * parent, IPropertyObject * tool, int index) : QWidget(parent), mTool(tool), mIndex(index)
{
	WED_PropertyCell cell;
	Read(cell);
	mInfo = cell.info;
	mInfo.units = "";

	const QString name = QString::fromStdString(mInfo.prop_name);
	const bool grows = mInfo.prop_kind == prop_String && IsLong(mInfo.prop_name);
	QHBoxLayout * row = new QHBoxLayout(this);
	row->setContentsMargins(0, 0, 12, 0);
	row->setSpacing(4);
	row->setSizeConstraint(QLayout::SetMaximumSize);		// else the label and a field that can't grow any more go apart in a wide window
	setSizePolicy(grows ? QSizePolicy::Expanding : QSizePolicy::Maximum, QSizePolicy::Preferred);
	setToolTip(LongName(mInfo.prop_name));

	if (mInfo.prop_kind == prop_Bool)
	{
		mControl = mCheck = new QCheckBox(name, this);
		mCheck->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
		mCheck->setAttribute(Qt::WA_LayoutUsesWidgetRect);	// else the Mac's style lets it stick out of its place
		connect(mCheck, &QCheckBox::clicked, this, [this]
		{
			const bool leaves = std::exchange(mByMouse, false);
			QPointer<WED_ToolOption> alive(this);
			Save();
			if (alive && leaves) Leave();
		});
	}
	else
	{
		mLabel = new QLabel(name, this);
		mLabel->setTextFormat(Qt::PlainText);
		mLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
		row->addWidget(mLabel);
		const bool popup = WED_IsReadableSign(cell) || (mInfo.prop_kind == prop_EnumSet && !mInfo.exclusive);
		if (!popup) mControl = WED_PropertyDelegate::MakeEditor(this, tool, cell, [this](bool picked) { if (picked) LeaveLater(); });		// not after a click outside of the list: that can be on another field
		mList = qobject_cast<QComboBox *>(mControl);
		mField = qobject_cast<QLineEdit *>(mControl);
		if (!mControl)
		{
			mControl = mButton = new QToolButton(this);
			connect(mButton, &QToolButton::clicked, this, &WED_ToolOption::OpenPopup);
		}
		mLabel->setBuddy(mControl);
	}
	row->addWidget(mControl);
	mControl->installEventFilter(this);
	if (mList)
	{
		mList->view()->installEventFilter(this);			// has the keys while the list is open
		mList->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		// Not activated: that comes only from the mouse and keys, not from a screen reader. This one comes just before it.
		connect(mList, &QComboBox::currentIndexChanged, this, &WED_ToolOption::Save);
	}
	if (mField) connect(mField, &QLineEdit::editingFinished, this, [this] { EndTyping(true); });
	else		mControl->setFocusPolicy(Qt::TabFocus);		// a click leaves the keyboard to the map
	Show(cell);
	SetSizes();
}

void	WED_ToolOption::Read(WED_PropertyCell& cell) const
{
	mTool->GetNthPropertyInfo(mIndex, cell.info);
	mTool->GetNthProperty(mIndex, cell.val);
	cell.val.prop_kind = cell.info.prop_kind;
	cell.index = mIndex;
	cell.can_edit = cell.info.can_edit;
}

bool	WED_ToolOption::IsSame(void) const
{
	if (mIndex >= mTool->CountProperties()) return false;
	PropertyInfo_t now;
	mTool->GetNthPropertyInfo(mIndex, now);
	return now.prop_name == mInfo.prop_name && now.prop_kind == mInfo.prop_kind && now.domain == mInfo.domain && !now.exclusive == !mInfo.exclusive;
}

bool	WED_ToolOption::Matches(void) const
{
	if (!IsSame()) return false;
	if (mInfo.prop_kind != prop_TaxiSign) return true;
	WED_PropertyCell cell;
	Read(cell);
	return WED_IsReadableSign(cell) == (mButton != nullptr);
}

/************************************************************************************************************
 * FROM THE TOOL
 ************************************************************************************************************/

void	WED_ToolOption::Sync(void)
{
	if (mBusy || IsTyped() || !CanRead()) return;
	WED_PropertyCell cell;
	Read(cell);
	Show(cell);
}

void	WED_ToolOption::Show(const WED_PropertyCell& cell)
{
	const bool was_busy = std::exchange(mBusy, true);
	const QString text = QString::fromStdString(WED_PropertyText(mTool, cell, false));
	if (mLabel)
	{
		const string unit(cell.info.units, strnlen(cell.info.units, 6));
		mLabel->setText(QString::fromStdString(unit.empty() ? mInfo.prop_name : mInfo.prop_name + " (" + unit + ")"));
		mLabel->setEnabled(cell.can_edit);
	}
	mControl->setEnabled(cell.can_edit);
	if (mCheck) mCheck->setChecked(cell.val.int_val);
	if (mList)
	{
		PropertyDict_t choices;
		WED_PropertyChoices(mTool, cell, choices);
		if (choices != mChoices)
		{
			CloseList();									// its rows are other ones now
			WED_PropertyDelegate::SetChoices(mList, mTool, cell);
			mChoices = choices;
			SetSizes();
		}
		WED_PropertyDelegate::SetEditor(mList, mTool, cell);
	}
	if (mField && (IsTyped() || mField->text() != text))	// else the caret and what is selected stay
	{
		WED_PropertyDelegate::SetEditor(mField, mTool, cell);
		mShown = mField->text();
	}
	if (mField && !IsNumber(mInfo)) mField->setToolTip(WED_TextTip(text).toString());
	if (mButton)
	{
		const QPixmap sign = mInfo.prop_kind == prop_TaxiSign ? WED_SignPicture(cell.val.string_val, mButton->fontMetrics().height(), mButton->devicePixelRatioF()) : QPixmap();
		mButton->setIcon(sign);
		if (!sign.isNull()) mButton->setIconSize(sign.deviceIndependentSize().toSize());
		mButton->setText(text.isEmpty() ? QString("None") : QString(text).replace('&', "&&"));		// Qt shows it if there is no icon
		mButton->setToolTip(WED_TextTip(text).toString());
	}
	mBusy = was_busy;
}

/************************************************************************************************************
 * TO THE TOOL
 ************************************************************************************************************/

bool	WED_ToolOption::GetNew(const WED_PropertyCell& cell, PropertyVal_t& val) const
{
	if (mCheck)
	{
		val.prop_kind = prop_Bool;
		val.int_val = mCheck->isChecked();
		return !val.int_val != !cell.val.int_val;
	}
	const QWidget * editor = mButton ? mPopup : mControl;
	if (!editor || !WED_PropertyDelegate::GetEditor(editor, cell, val)) return false;
	if (mList) val.set_val.erase(0);						// "None" of an exclusive set
	return !WED_SameValue(val, cell.val);
}

bool	WED_ToolOption::IsTyped(void) const
{
	return mPopup || (mField && mField->text() != mShown);
}

bool	WED_ToolOption::HasTypedValue(void) const
{
	if (!IsTyped() || !CanRead()) return false;
	WED_PropertyCell cell;
	PropertyVal_t val;
	Read(cell);
	return GetNew(cell, val);
}

void	WED_ToolOption::Save(void)
{
	if (mBusy || !CanRead()) return;
	WED_PropertyCell cell;
	PropertyVal_t val;
	Read(cell);
	if (!GetNew(cell, val)) return;
	ClosePopup();											// val has it all
	QPointer<WED_ToolOption> alive(this);					// in case the tool runs an event loop, which it may not
	mBusy = true;
	mTool->SetNthProperty(mIndex, val);
	if (!alive) return;
	mBusy = false;
	if (CanRead())											// it needn't have taken the value as it is
	{
		WED_PropertyCell now;
		Read(now);
		Show(now);
	}
	const std::function<void(void)> changed = on_change;	// a copy, as it can delete us
	if (changed) changed();
}

void	WED_ToolOption::EndTyping(bool save)
{
	if (mBusy || !IsTyped()) return;
	QPointer<WED_ToolOption> alive(this);
	if (save) Save();
	if (!alive || !IsTyped()) return;
	ClosePopup();
	if (!CanRead()) return;
	WED_PropertyCell cell;									// no value, the same in other words, or not wanted
	Read(cell);
	Show(cell);
}

void	WED_ToolOption::EndEdit(bool save)
{
	CloseList();
	EndTyping(save);
}

void	WED_ToolOption::CloseList(void)
{
	if (mList) mList->view()->window()->hide();				// as in WED_EndCellEdit
}

void	WED_ToolOption::OpenPopup(void)
{
	if (mPopup || mBusy || XWin::IsSynthetic() || !CanRead()) return;
	WED_PropertyCell cell;
	Read(cell);
	QWidget * editor = WED_PropertyDelegate::MakeEditor(mButton, mTool, cell, [this](bool save) { EndTyping(save); });		// a click elsewhere, for example. That can be on another field, so it doesn't leave.
	mPopup = dynamic_cast<WED_PopupEditor *>(editor);
	if (!mPopup)											// a sign that can't be read any more, see Matches
	{
		delete editor;
		return;
	}
	WED_PropertyDelegate::SetEditor(mPopup, mTool, cell);
	mPopup->installEventFilter(this);
	mPopup->setGeometry(mButton->rect());
	mPopup->show();
	mPopup->Open();
}

void	WED_ToolOption::ClosePopup(void)
{
	WED_PopupEditor * popup = std::exchange(mPopup, nullptr);
	if (!popup) return;
	popup->hide();											// closes it too
	popup->deleteLater();									// this can be its own event
}

void	WED_ToolOption::hideEvent(QHideEvent * e)
{
	QWidget::hideEvent(e);
	// The popup has closed too, without a word. What was ticked counts, as Qt saves a field that is hidden. Later, as the window may be on its way out.
	if (mPopup && !e->spontaneous()) QMetaObject::invokeMethod(this, [this] { EndTyping(true); }, Qt::QueuedConnection);
}

/************************************************************************************************************
 * KEYBOARD AND SIZES
 ************************************************************************************************************/

void	WED_ToolOption::Leave(void)
{
	mLeaving = false;
	const std::function<void(void)> leave = on_leave;
	if (leave) leave();
}

void	WED_ToolOption::LeaveLater(void)						// at Return Qt closes a list before the key press. If the box has the focus, that is not to reach the map, where it ends a shape
{
	if (std::exchange(mLeaving, true)) return;
	QMetaObject::invokeMethod(this, [this] { if (mLeaving) Leave(); }, Qt::QueuedConnection);
}

static bool	IsReturn(const QKeyEvent * e)	{ return e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter; }

void	WED_ToolOption::keyPressEvent(QKeyEvent * e)
{
	const bool escape = e->matches(QKeySequence::Cancel);
	if ((!escape && !IsReturn(e)) || (escape && !on_leave && !IsTyped()))		// without on_leave Escape is for the panel that we are in
	{
		QWidget::keyPressEvent(e);
		return;
	}
	e->accept();
	if (e->isAutoRepeat() || mLeaving) return;
	if (escape)				EndTyping(false);
	else if (IsTyped())		return;							// no value yet, else the field has saved it
	Leave();
}

bool	WED_ToolOption::eventFilter(QObject * control, QEvent * e)
{
	if (mPopup && control == mPopup)						// gets the keys that have closed it
	{
		const QKeyEvent * press = e->type() == QEvent::KeyPress ? static_cast<QKeyEvent *>(e) : nullptr;
		const bool escape = press && press->matches(QKeySequence::Cancel);
		if (!escape && !(press && IsReturn(press))) return false;
		QPointer<WED_ToolOption> alive(this);
		EndTyping(!escape);
		if (alive) LeaveLater();
		return true;
	}
	if (control != mControl)								// the open list. Qt closes it at Escape.
	{
		if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->matches(QKeySequence::Cancel)) LeaveLater();
		return false;
	}
	switch (e->type()) {
	case QEvent::MouseButtonRelease:
		mByMouse = true;
		break;
	case QEvent::KeyPress:
		mByMouse = false;
		if (mLeaving && IsReturn(static_cast<QKeyEvent *>(e))) return true;		// with some desktops it would open the list again
		break;
	case QEvent::FocusOut:
		{
			// Qt says nothing if there is no value in the field. It can wait for the user to come back from a menu or another window.
			const Qt::FocusReason why = static_cast<QFocusEvent *>(e)->reason();
			if (mField && !mField->hasAcceptableInput() && why != Qt::PopupFocusReason && why != Qt::ActiveWindowFocusReason) EndTyping(false);
			break;
		}
	case QEvent::DevicePixelRatioChange:					// for the pictures of lines
	case QEvent::FontChange:
	case QEvent::StyleChange:
		QMetaObject::invokeMethod(this, [this]				// when the control has seen it too
		{
			mChoices.clear();
			Sync();
			SetSizes();
		}, Qt::QueuedConnection);
		break;
	default:
		break;
	}
	return QWidget::eventFilter(control, e);
}

void	WED_ToolOption::changeEvent(QEvent * e)
{
	QWidget::changeEvent(e);
	if (e->type() != QEvent::EnabledChange) return;
	if (!isEnabled()) ClosePopup();
	Sync();
}

void	WED_ToolOption::SetSizes(void)
{
	const QFontMetrics fm = mControl->fontMetrics();
	if (mField)
	{
		const int frame = mField->sizeHint().width() - 17 * fm.horizontalAdvance('x');		// QLineEdit::sizeHint
		if (IsNumber(mInfo)) mField->setFixedWidth(frame + 7 * fm.horizontalAdvance('0'));
		else
		{
			mField->setMinimumWidth(frame + 20 * fm.averageCharWidth());
			mField->setMaximumWidth(frame + (IsLong(mInfo.prop_name) ? 60 : 20) * fm.averageCharWidth());
		}
	}
	if (mButton && mInfo.prop_kind != prop_TaxiSign) mButton->setMaximumWidth(24 * fm.averageCharWidth());		// Qt cuts a longer text in the middle
	if (mList)
	{
		mList->setIconSize(QSize(fm.height(), fm.height()));		// pictures of lines are higher in a table, and here the bar would be so with them
		int widest = 0;
		for (int n = 0; n < mList->count(); ++n) widest = max(widest, fm.horizontalAdvance(mList->itemText(n)));
		const int letter = max(1, fm.horizontalAdvance('X')), letters = max(1, min(12, (widest + letter - 1) / letter));		// Qt counts in this one
		const QString text = mList->placeholderText();
		mList->setPlaceholderText(" ");						// else Qt makes room for all of it. With none it would choose the first row
		auto width = [&](int length)
		{
			mList->setMinimumContentsLength(0);				// so that the box forgets its size, also if the length is the same
			mList->setMinimumContentsLength(length);
			return mList->sizeHint().width();
		};
		const int least = width(min(5, letters));
		mList->setMinimumWidth(least);
		mList->setMaximumWidth(max(least, width(letters)));
		mList->setPlaceholderText(text);
	}
}
