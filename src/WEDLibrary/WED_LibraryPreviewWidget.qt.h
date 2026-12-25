#ifndef WED_LibraryPreviewWidget_H
#define WED_LibraryPreviewWidget_H

#include <QWidget>

class	ITexMgr;
class	QLabel;
class	QPushButton;
class	WED_LibraryPreview;
class	WED_ResourceMgr;

// The panel with the preview: a column with the picture and, below it, the text. WED_LibraryPreview does the drawing.
// It changes nothing in the document, so commands may run while a mouse button is down in it, also those that close the document.
class WED_LibraryPreviewWidget : public QWidget {
public:
					WED_LibraryPreviewWidget(WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr);
					~WED_LibraryPreviewWidget() override;

	void			SetResource(const string& path, int res_type, int variants);	// as in WED_LibraryPreview
	const string&	GetResource(void) const;
	void			Redraw(void);						// the library has changed
	void			Detach(void);						// from WED. The window deletes the widget, which can be later.

	std::function<void(const string&)>	on_pick;		// a picture of a folder was clicked

private:

	class Canvas;

	void			Changed(void);

	std::unique_ptr<WED_LibraryPreview>	mPreview;		// null after Detach
	Canvas *		mCanvas;
	QPushButton *	mVariant;
	QLabel *		mHint;
	QLabel *		mInfo;
};

#endif
