//
//  WED_SignEditor.hpp
//  SceneryTools_xcode6
//
//  Created by Ben Supnik on 12/31/15.
//
//

#ifndef WED_Sign_Editor_h
#define WED_Sign_Editor_h

#include "WED_SignModel.h"
#include "GUI_Pane.h"
#include "GUI_Commander.h"
#include "GUI_Timer.h"
#include "GUI_TextTable.h"

class GUI_GraphState;

int plot_token(const sign_token& sign, int x, int y, float scale, GUI_GraphState * g);

void RenderSign(GUI_GraphState * state, int x, int y, const string& sign_text, float scale, int font_id, const float color[4]);
	
class WED_Sign_Editor : public GUI_Timer, public GUI_EditorInsert {
public:

						WED_Sign_Editor(GUI_Commander * parent);

	virtual	void		Draw(GUI_GraphState * state);
	virtual	int			MouseMove(int x, int y			  );
	virtual	int			MouseDown(int x, int y, int button);
	virtual	void		MouseDrag(int x, int y, int button);
	virtual	void		MouseUp  (int x, int y, int button);
	
	virtual	int			GetCursor(int x, int y) { 
							return 	gui_Cursor_Arrow;  // prevents cursor being affected by elements in underlyig windows
							}

	virtual	void		TimerFired(void);
	virtual bool	 	SetData(const GUI_CellContent& c);
	virtual void		GetData(GUI_CellContent& c);
	virtual	void		GetSizeHint(int * w, int * h);  // returns window desired size

protected:

	virtual	int				AcceptTakeFocus();
	virtual	int				AcceptLoseFocus(int force);
	virtual	int			HandleKeyPress(uint32_t inKey, int inVK, GUI_KeyFlags inFlags);

private:

	int				mIsDrag;
	int				mCaret;
	sign_edit		mEdit;
	
	
};







#endif /* WED_Sign_Editor_h */
