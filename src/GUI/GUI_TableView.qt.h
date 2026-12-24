#ifndef GUI_TABLEVIEW_QT_H
#define GUI_TABLEVIEW_QT_H

// Shows a GUI_TableModel. Has Qt headers, so include it only in *.qt.* files.

#include <QTableView>

class GUI_TableModel;
class GUI_TextTableProvider;

// Clicks and keys do what they do in a GUI_TextTable, with the same calls to the provider. That one owns the selection, not Qt.
// - Each call that changes something can also change the rows, or take the provider, the model or the window away. So after one,
//   ask Cells() again, and find cells again by position or clamp their numbers.
// - The owner sets the widths of the columns, with horizontalHeader().
class GUI_TableView : public QTableView {
public:
	explicit GUI_TableView(QWidget * parent);

	std::function<bool(int x, int provider_y, string& tip)> on_tip;		// if not set, the tip is the text of the cell

	static int	IconsWidth(int count);								// what a column needs for them

protected:

	bool	event(QEvent * e) override;
	bool	viewportEvent(QEvent * e) override;
	void	mousePressEvent(QMouseEvent * e) override			{ Press(e, false); }
	void	mouseDoubleClickEvent(QMouseEvent * e) override		{ Press(e, true); }
	void	mouseMoveEvent(QMouseEvent * e) override;
	void	mouseReleaseEvent(QMouseEvent * e) override;
	void	keyPressEvent(QKeyEvent * e) override;

private:

	GUI_TableModel *		Model(void) const;
	GUI_TextTableProvider *	Cells(void) const;				// null if it is gone

	void	SetRowHeight(void);
	void	Press(QMouseEvent * e, bool is_double);
	void	Arrow(int key, int flags);
	void	Reveal(int x, int y, Qt::Orientations directions);

	// Cells of the provider from here on. A selection is one operation of the document, so what starts must end.
	void	StartSelecting(bool clear, bool toggle, int from_x, int from_y, int to_x, int to_y);
	void	SelectTo(int x, int y);
	void	DragTo(const QPoint& where);
	void	EndSelecting(void);

	enum { idle, selecting, on_triangle }	mGesture = idle;
	int		mFrom[2];					// where it started
	int		mAt[2];						// and where the mouse was last
	bool	mToggle;
	int		mLastPress[2] = { -1, -1 };	// for double-clicks
};

#endif
