#ifndef WED_PropertyDelegate_H
#define WED_PropertyDelegate_H

#include "WED_PropertyEdit.h"
#include "XWin.qt.h"
#include <QMouseEvent>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QTableView>
#include <functional>

class	WED_PropertyModel;

// The editors for properties. MakeEditor, SetEditor and GetEditor know no table, so other views can use them too.
class WED_PropertyDelegate : public QStyledItemDelegate {
public:
	explicit WED_PropertyDelegate(QObject * parent);

	// Null for a kind that has no editor. done(save): the user has chosen, the edit can end. A text field never calls it, as Qt's delegate sees its keys.
	static QWidget *	MakeEditor(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done);
	static void			SetEditor(QWidget * editor, const IPropertyObject * t, const WED_PropertyCell& cell);
	static bool			GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out);	// false if it is as SetEditor left it, or no value

	// For a view of a WED_PropertyModel. With Ctrl or Alt the value goes to all columns: at Return and Tab, and at a click or Space on a check box.
	QWidget *	createEditor(QWidget * parent, const QStyleOptionViewItem& option, const QModelIndex& at) const override;
	void		setEditorData(QWidget * editor, const QModelIndex& at) const override;
	void		setModelData(QWidget * editor, QAbstractItemModel * model, const QModelIndex& at) const override;
	bool		editorEvent(QEvent * e, QAbstractItemModel * model, const QStyleOptionViewItem& option, const QModelIndex& at) override;

protected:
	bool		eventFilter(QObject * editor, QEvent * e) override;
};

QWidget *	WED_GetCellEditor(const QAbstractItemView * view);			// null if none is open
bool		WED_EndCellEdit(QAbstractItemView * view, bool save);		// at once. false if none is open, or if WED_IsWriting. Also for the hierarchy

// A view of Qt whose editors write into the document. Such a write can show an alert, and so run an event loop.
template<class View> class WED_EditView : public View {
public:
	using View::View;

	// While a value is being written, Qt uses the editor after it, so nothing may delete that then. Also Qt itself comes here from the event loop of an
	// alert: its delegate queues what Return does. Whoever has begun the write closes the editor after it, as all callers of commitData do.
	void	closeEditor(QWidget * editor, QAbstractItemDelegate::EndEditHint hint) override		{ if (!WED_IsWriting()) View::closeEditor(editor, hint); }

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

protected:
	void	changeEvent(QEvent * e) override;
	void	currentChanged(const QModelIndex& now, const QModelIndex& before) override;
	void	mouseDoubleClickEvent(QMouseEvent * e) override;
	QItemSelectionModel::SelectionFlags	selectionCommand(const QModelIndex& at, const QEvent * e) const override;

private:
	void	SetSizes(void);										// of rows and columns, from the font
};

#endif /* WED_PropertyDelegate_H */
