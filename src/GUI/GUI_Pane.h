/*
 * Copyright (c) 2007, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#ifndef GUI_PANE_H
#define GUI_PANE_H

/*

	GUI_Pane - THEORY OF OPERATION

	MEMORY MANAGEMENT

		Each pane must be dynamically allocated - if a pane is deleted, it deletes its children, so
		whole view hierarchies can be deleted at once by deleting the root.

		"Behavior" code - that is, derivatives of abstract classes that are "plugged in" to views
		are NOT released.  This allows you to derive from several behaviors and not worry about
		multiple deletes.

	LAYOUT MANAGEMENT

		Layout management for GUI panes is done in two phase: initial setup and incremental modification.

		Initial setup is done manually by client code, whether that means clients calling SetBounds
		explicitly or specific convenience methods, such as the routine that automatically puts a
		scrollable pane into a scroller.

		A pane has four 'sticky' flags, indicating that they should move relative to their parents
		corresponding walls.

		The ideas is that the initial layout is set once and the stickiness preserves this relationship.

	SCREEN REFRESH

		The screen is always refreshed asynchronously.  Call "Refresh" to force a redraw later of this pane.
		You can never draw synchronously.

		It should be noted that basically all "wait time" in the app is expected to happen blocking for UI.
		The framework does refreshing before the block, during the block, or after a handler is called out of
		a block.  The result is that you can simply make sure your handlers are fast and call Refresh() and
		updates will happen later.

	MODIFIER KEYS AND EVENT BLOCKING

		GUI_Pane makes a function call every time the mouse is moved...in that sense it's not terribly good
		about idling the CPU, but ... today's computers are fast, and today's OSes do SOME dispatch work
		whether we want this or not.

		GUI_Pane does not send events when mod keys change.  However, it does send a FAKE move/drag event
		(a move/drag callback when the mouse hasn't really moved) if the modifiers change.  The GUI routine
		GetModifiersNow return the modifier keys based on the event we are handling (that is, they are
		event-dispatch-synchronized, which is what we want), so it is always safe to simply look at them
		when handling mouse up/down/move/drag/wheel.

		Mouse location is NOT event-synchronized.  This is probably a good thing because (1) we don't get
		mouse events if the cursor is outside the app window (or we're in the background) but (2) we may
		have to redraw anyway due to a timer.  So this keeps the mouse tracking correct for animated
		windows that track the mouse.
*/

#include "GUI_Defs.h"
#include <stdio.h>
class	GUI_GraphState;

class	GUI_Pane {
public:

						GUI_Pane();
	virtual			   ~GUI_Pane();

	/* GENERAL API - some of these are virtual; don't override.  The use of virtual
	   is meant only to implement the base window class. */

			int			CountChildren(void) const;
			GUI_Pane *	GetNthChild(int n) const;
			GUI_Pane *	GetParent(void) const;
			void		SetParent(GUI_Pane * inParent);

			void		GetBounds(int outBounds[4]);		// Our extend in OGL/win coords
			void		GetVisibleBounds(int outBounds[4]);	// the subset of our extent that is not clipped by parents!

	virtual void		SetBounds(int x1, int y1, int x2, int y2);
	virtual void		SetBounds(int inBounds[4]);
			void		GetSticky(float outSticky[4]);
			void		SetSticky(float inSticky[4]);
						//Left, Bottom, Right, Top
			void		SetSticky(float x1, float y1, float x2, float y2);

			int			GetID(void) const;
			void		SetID(int id);
			GUI_Pane *	FindByID(int id);
			void		GetDescriptor(string& outDesc) const;
	virtual	void		SetDescriptor(const string& inDesc);

			bool		IsVisible(void) const;
	virtual bool		IsVisibleNow(void) const;
	virtual void		Show(void);
	virtual void		Hide(void);

			bool		IsEnabled(void) const;
			bool		IsEnabledNow(void) const;
			void		Enable(void);
			void		Disable(void);

	virtual	bool		IsActiveNow(void) const;

	virtual void		Refresh(void);				// Schedule an async window redraw.

			GUI_KeyFlags	GetModifiersNow(void);
	// Automation (synthetic input): while active, GetModifiersNow reports these flags instead of the keyboard's.
	static	void			SetModifiersOverride(bool active, GUI_KeyFlags flags = 0);
	virtual	void			GetMouseLocNow(int * out_x, int * out_y);
	virtual bool			IsKeyPressedNow(int virtualKey);
			double			GetTimeNow(void);				// Seconds on a monotonic wall clock; only differences mean anything.

	// Only inside MouseDown, and at every press that the caller gets: does this one make a double-click, for the system, and did the
	// caller get the first one too?  Not if that closed a popup, say.  Keep io_press for the next call; begin with 0.
	virtual	bool			IsDoubleClickNow(int& io_press);

	#if DEV
	// int identLevel indicates how much to indent
	// To use paste the following into any GUI Pane and uncomment
		/*#if DEV
			PrintDebugInfo(0);
		#endif*/
	//The default value is 0 so feel free not to use it
	//Uses printf to print out pane information and all its children, may be over ridden to provide more information
	virtual void            PrintDebugInfo(int indentLevel=0);
	virtual void			FPrintDebugInfo(FILE * pFile, int indentLevel=0);
	virtual void			DrawWireFrame(int realBounds[4], bool printf=false);
	#endif
	
	/* TEMPLATE METHODS - Override these to customize a pane. */
	
	virtual	void		Draw(GUI_GraphState * state) { }

	virtual	int			MouseMove(int x, int y			  ) { return 0; }
	virtual	int			MouseDown(int x, int y, int button) { return 0; }
	virtual	void		MouseDrag(int x, int y, int button) { 			}
	virtual	void		MouseUp  (int x, int y, int button) { 			}
	virtual	int			ScrollWheel(int x, int y, int dist, int axis) { return 0; }

	virtual	int			GetCursor(int x, int y) { return gui_Cursor_None; }
	virtual	int			GetHelpTip(int x, int y, int tip_bounds[4], string& tip) { return 0; }


private:

	friend class GUI_Window;
	// Internal dispatch methods

			void		InternalDraw(GUI_GraphState * state);
			GUI_Pane *	InternalMouseDown(int x, int y, int button);
			GUI_Pane *	InternalMouseMove(int x, int y);
			int			InternalMouseWheel(int x, int y, int dist, int axis);
			int			InternalGetCursor(int x, int y);
			int			InternalGetHelpTip(int x, int y, int tip_bounds[4], string& tip);

			void		ParentResized(int inOldBounds[4], int inNewBounds[4]);

		int					mBounds[4];
		float				mSticky[4];
		
		GUI_Pane *			mParent;
		vector<GUI_Pane *>	mChildren;
		int					mID;
		int					mVisible;
		int					mEnabled;
		string				mDesc;

	GUI_Pane(const GUI_Pane&);
	GUI_Pane& operator=(const GUI_Pane&);

};


#endif

