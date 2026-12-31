#ifndef WED_PropertyDelegate_H
#define WED_PropertyDelegate_H

#include "WED_PropertyEdit.h"
#include "XWin.qt.h"
#include <QMouseEvent>
#include <QPixmap>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QTableView>
#include <functional>

class	WED_PropertyModel;
class	QComboBox;
class	QFrame;
class	WED_SecondClick;

// An editor that needs more room than a cell. It fills the cell, which shows through, and owns a popup with the content below it. Closing the popup ends
// the edit, and all but Escape save. Return, Enter, Tab and Escape close it and then go to this widget, as if it had been typed into: a delegate of Qt ends
// the edit with them as with any other editor. If nobody takes them, they end it through on_end.
class WED_PopupEditor : public QWidget {
public:
	WED_PopupEditor(QWidget * parent, QWidget * content);

	void						Open(void);			// below the cell, or above it if there is no room; inside the screen
	void						Clicked(const QPointF& at, quint64 time);	// the click that has opened it, if one did, see WED_SecondClick
	void						Close(void);		// without a call of on_end
	std::function<void(bool save)>	on_end;			// from the event loop, once. false after Escape. Not if the key that has ended it was taken
	QWidget *					Content(void) const	{ return mContent; }

protected:
	bool		eventFilter(QObject * from, QEvent * e) override;
	bool		event(QEvent * e) override;
	void		hideEvent(QHideEvent * e) override;

private:
	void		End(bool save);

	QFrame *	mFrame;
	QWidget *	mContent;
	bool		mOpen = false;
	bool		mEnding = false;						// on_end is in the queue
	bool		mPressed = false;						// a mouse button, on the cell
	WED_SecondClick *	mSecondClick;
};

// The editors for properties. MakeEditor, SetEditor and GetEditor know no table, so other views can use them too.
class WED_PropertyDelegate : public QStyledItemDelegate {
public:
	explicit WED_PropertyDelegate(QObject * parent);

	// Null for a kind that has no editor. done(save): the edit can end, as the user has chosen from a list, or closed it. It is called in the event of
	// the key or button that did it. A text field never calls it, as Qt's delegate sees its keys.
	static QWidget *	MakeEditor(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done);
	static void			SetChoices(QComboBox * box, const IPropertyObject * t, const WED_PropertyCell& cell);	// fills the list of such an editor again. SetEditor has to follow
	static void			SetEditor(QWidget * editor, const IPropertyObject * t, const WED_PropertyCell& cell);
	static bool			GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out);	// false if it is as SetEditor left it, or no value

	// For a view of a WED_PropertyModel. With Ctrl or Alt the value goes to all columns: at Return, at Tab if it was changed, at a click or Space on a check box, and at
	// a choice from a list.
	QWidget *	createEditor(QWidget * parent, const QStyleOptionViewItem& option, const QModelIndex& at) const override;
	void		setEditorData(QWidget * editor, const QModelIndex& at) const override;
	void		setModelData(QWidget * editor, QAbstractItemModel * model, const QModelIndex& at) const override;
	void		updateEditorGeometry(QWidget * editor, const QStyleOptionViewItem& option, const QModelIndex& at) const override;
	bool		editorEvent(QEvent * e, QAbstractItemModel * model, const QStyleOptionViewItem& option, const QModelIndex& at) override;
	void		paint(QPainter * painter, const QStyleOptionViewItem& option, const QModelIndex& at) const override;		// with an arrow if the cell opens a list
	QSize		sizeHint(const QStyleOptionViewItem& option, const QModelIndex& at) const override;

protected:
	bool		eventFilter(QObject * editor, QEvent * e) override;
	void		initStyleOption(QStyleOptionViewItem * option, const QModelIndex& at) const override;
};

QWidget *	WED_GetCellEditor(const QAbstractItemView * view);			// null if none is open
bool		WED_EndCellEdit(QAbstractItemView * view, bool save);		// at once. false if none is open, or if WED_IsWriting. Also for the hierarchy

bool		WED_IsReadableSign(const WED_PropertyCell& cell);			// a taxi sign that has its own editor. Others are edited as text.
// The picture of the current cell once more, after Qt has drawn the cell. In the style of Windows 10 the frame has its left side in the picture.
void		WED_PictureOverFrame(QPainter * painter, const QStyleOptionViewItem& drawn);		// with what initStyleOption has set

// A view of Qt whose editors write into the document. Such a write can show an alert, and so run an event loop.
template<class View> class WED_EditView : public View {
public:
	using View::View;

	// While a value is being written, Qt uses the editor after it, so nothing may delete that then. Also Qt itself comes here from the event loop of an
	// alert: its delegate queues what Return does. Whoever has begun the write closes the editor after it, as all callers of commitData do.
	void	closeEditor(QWidget * editor, QAbstractItemDelegate::EndEditHint hint) override
	{
		if (WED_IsWriting()) return;
		// Qt gives the focus to the view only if the editor has it. A box hasn't if its list was closed while the window was without the keyboard, which on
		// Wayland goes to each list and comes back, both some time later. The next widget would get it then.
		const QWidget * focus = this->window()->focusWidget();
		if (editor && focus && !focus->hasFocus() && (focus == editor || editor->isAncestorOf(focus))) this->setFocus();
		View::closeEditor(editor, hint);
	}

	// If that write is of something else, nothing can be written now, and the editor stays open. It is saved and closed as soon as that is done. If it
	// is its own, Qt ignores a second commitData.
	void	commitData(QWidget * editor) override
	{
		if (!WED_IsWriting())
		{
			View::commitData(editor);
			return;
		}
		WED_AfterWriting([view = QPointer<WED_EditView>(this), late = QPointer<QWidget>(editor)]
		{
			if (!view || !late || late->isHidden()) return;		// closed meanwhile
			view->commitData(late);
			if (view && late) view->closeEditor(late, QAbstractItemDelegate::NoHint);
		}, true);
	}

	using View::edit;
	bool	edit(const QModelIndex& at, QAbstractItemView::EditTrigger trigger, QEvent * e) override
	{
		// In a tree this also opens the folders that it is in. Qt would show an editor out of view, and one types unseen.
		const bool key = trigger == QAbstractItemView::EditKeyPressed || trigger == QAbstractItemView::AnyKeyPressed;
		if (key && this->editTriggers() & trigger) this->scrollTo(at);
		return View::edit(at, trigger, e);
	}

protected:

	static bool	IsSecondButton(const QMouseEvent * e)			// while the left one is down. Qt would begin or end the gesture with it.
	{
		return e->button() != Qt::LeftButton && e->buttons() & Qt::LeftButton;
	}
	void	mousePressEvent(QMouseEvent * e) override
	{
		if (IsSecondButton(e)) return;
		View::mousePressEvent(e);
		if (!XQt_IsReleaseLost(this, e)) return;
		QMouseEvent up(QEvent::MouseButtonRelease, e->position(), e->scenePosition(), e->globalPosition(), e->button(), Qt::NoButton, e->modifiers());
		this->mouseReleaseEvent(&up);							// this press has ended an edit, and that showed an alert
	}
	void	mouseDoubleClickEvent(QMouseEvent * e) override		{ if (!IsSecondButton(e)) View::mouseDoubleClickEvent(e); }
	void	mouseReleaseEvent(QMouseEvent * e) override			{ if (!IsSecondButton(e)) View::mouseReleaseEvent(e); }
};

// The table of properties: one for each row, and the selected objects as columns. The model doesn't tell it of new values: redraw it when the document says so.
class WED_PropertyView : public WED_EditView<QTableView> {
public:
	explicit WED_PropertyView(WED_PropertyModel * model);

	std::function<void(const QModelIndex& at, bool all)>	on_file;	// a file is wanted for it. From the event loop

	std::function<void(const QModelIndex& at, const QPoint& where)>	on_menu;	// its context menu is wanted, there on the screen

	// Also opens the list of a choice, if a key or a click has begun the edit. Tab only goes to the box. A popup opens always. A file has no editor, see on_file.
	using WED_EditView<QTableView>::edit;
	bool	edit(const QModelIndex& at, EditTrigger trigger, QEvent * e) override;
	QSize	sizeHint(void) const override;						// room for the names and two objects

protected:
	void	changeEvent(QEvent * e) override;
	void	contextMenuEvent(QContextMenuEvent * e) override;
	void	currentChanged(const QModelIndex& now, const QModelIndex& before) override;
	void	keyPressEvent(QKeyEvent * e) override;
	void	mouseDoubleClickEvent(QMouseEvent * e) override;
	void	mouseReleaseEvent(QMouseEvent * e) override;
	QItemSelectionModel::SelectionFlags	selectionCommand(const QModelIndex& at, const QEvent * e) const override;

private:
	void	SetSizes(void);										// of rows and columns, from the font
	void	Clicked(const QModelIndex& at);
	void	AskForFile(const QModelIndex& at, bool all);

	QPointF	mReleasedAt;										// on the screen, the last time
	quint64	mReleasedTime = 0;
	bool	mReleasedForAll = false;
};

#endif /* WED_PropertyDelegate_H */
