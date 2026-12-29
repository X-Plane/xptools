#ifndef WED_TextureEditor_H
#define WED_TextureEditor_H

#include <QWidget>
#include <memory>
#include <vector>

class	IResolver;
class	QBoxLayout;
class	QButtonGroup;
class	QLabel;
class	WED_Archive;
class	WED_TCELayer;
class	WED_TCEToolNew;

// Shows the texture of the selected draped orthophoto, and moves its corners. An undo operation is open during a drag, and only then.
// The canvas ends a drag by itself when it is hidden, loses the focus or misses the release. Before anything that is no dispatched command and changes
// or saves the document, or asks if it has changed, call EndDrag: a document that closes, for example.
class WED_TextureEditor : public QWidget {
public:
					WED_TextureEditor(WED_Archive * archive, IResolver * resolver);
					~WED_TextureEditor() override;

	void			EndDrag(void);						// closes the operation: what was dragged so far is one step. Nothing if there is no drag
	void			Detach(void);						// from WED. Draws nothing from then on. Also from a message of a drag's own step
	QSize			minimumSizeHint(void) const override;

protected:

	void			resizeEvent(QResizeEvent * e) override;

private:

	class	Canvas;
	class	Editor;

	void			SetTool(int n);
	QWidget *		MakeOption(WED_TCEToolNew * tool);
	void			ArrangeBar(void);

	std::shared_ptr<Editor>							mTCE;		// null after Detach, and there are no tools then
	std::vector<std::unique_ptr<WED_TCELayer> >		mLayers;
	std::vector<std::shared_ptr<WED_TCEToolNew> >	mTools;
	WED_TCEToolNew *	mTool;								// the active one
	std::vector<QWidget *>	mOptions;						// one for each tool
	Canvas *		mCanvas;
	QLabel *		mHint;									// over the canvas while there is no texture
	QBoxLayout *	mBar;
	QButtonGroup *	mButtons;
};

#endif
