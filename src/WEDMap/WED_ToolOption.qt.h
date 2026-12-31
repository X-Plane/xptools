#ifndef WED_ToolOption_H
#define WED_ToolOption_H

#include "WED_PropertyEdit.h"
#include <QString>
#include <QWidget>
#include <functional>

class	QCheckBox;
class	QComboBox;
class	QLabel;
class	QLineEdit;
class	QToolButton;
class	WED_PopupEditor;

// A label and a control for one property of a map tool. The control is always there; a table's cell editor isn't.
// - The tool must outlive it. If the tool goes first, disable the option for good before that: then it doesn't call the tool by itself, nor in Sync, EndEdit and HasTypedValue. Matches still does.
// - An agent's click (XWin::IsSynthetic) opens no popup.
// - Delete it neither in on_change nor in on_leave, nor in what the tool does with a new value: Qt still uses the control after that.
class WED_ToolOption : public QWidget {
public:
			WED_ToolOption(QWidget * parent, IPropertyObject * tool, int index);
	std::function<void(void)>	on_change;		// the user has set a value. The tool has it already. Other options may have changed with it
	std::function<void(void)>	on_leave;		// Return, Escape, a choice from a list or a click on a check box: the keyboard belongs to the map again. Without it, Escape with nothing typed goes on to the parent
	static bool	IsShown(IPropertyObject * tool, int index);		// false for names that begin with "." and for empty ones
	bool	Matches(void) const;				// the tool still has this property here, of the same kind. Else make a new option. Also if a sign's code can be read now, or can't any more: then it is a text
	void	Sync(void);							// shows the tool's value and list. Leaves alone what is being typed
	void	EndEdit(bool save);
	bool	HasTypedValue(void) const;

protected:
	void	changeEvent(QEvent * e) override;
	bool	eventFilter(QObject * control, QEvent * e) override;
	void	hideEvent(QHideEvent * e) override;
	void	keyPressEvent(QKeyEvent * e) override;		// what the control has no use for

private:
	void	Read(WED_PropertyCell& cell) const;
	bool	IsSame(void) const;					// the property. Its option can still be another one, see Matches
	bool	CanRead(void) const					{ return isEnabled() && IsSame(); }
	bool	GetNew(const WED_PropertyCell& cell, PropertyVal_t& val) const;		// false if the control has no value, or the one of the tool
	bool	IsTyped(void) const;				// also if it is no value yet, and while a popup is open
	void	Show(const WED_PropertyCell& cell);	// also over what is typed
	void	Save(void);
	void	EndTyping(bool save);
	void	CloseList(void);
	void	OpenPopup(void);
	void	ClosePopup(void);					// and forgets what is in it
	void	SetSizes(void);
	void	Leave(void);
	void	LeaveLater(void);

	IPropertyObject *	mTool;
	int					mIndex;
	PropertyInfo_t		mInfo;					// as it was at first. Without the unit, which can point into the tool

	QLabel *			mLabel = nullptr;		// a check box has none
	QWidget *			mControl = nullptr;		// one of these:
	QCheckBox *			mCheck = nullptr;
	QComboBox *			mList = nullptr;
	QLineEdit *			mField = nullptr;
	QToolButton *		mButton = nullptr;		// opens a popup: for several of a set, and for signs
	WED_PopupEditor *	mPopup = nullptr;		// over the button, while it is open

	PropertyDict_t		mChoices;				// in the list
	QString				mShown;					// in the field, before anything was typed
	bool				mBusy = false;			// a value is on its way, to the tool or from it
	bool				mByMouse = false;		// the click on the check box
	bool				mLeaving = false;		// on_leave is in the queue
};

#endif /* WED_ToolOption_H */
