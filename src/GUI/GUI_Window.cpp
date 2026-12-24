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

#include "GUI_Window.h"
#include "PlatformUtils.h"
#include "GUI_Application.h"
#include "AssertUtils.h"
#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Menus.h"
#include "GUI_PixelScale.h"


static set<GUI_Window *>	sWindows;

#define mWindow this
inline int Client2OGL_X(int x, GUI_Window * w) { return x; }
inline int Client2OGL_Y(int y, GUI_Window * w) { int h; w->XWinGL::GetBounds(NULL, &h); return h-y; }
inline int OGL2Client_X(int x, GUI_Window * w) { return x; }
inline int OGL2Client_Y(int y, GUI_Window * w) { int h; w->XWinGL::GetBounds(NULL, &h); return h-y; }

//---------------------------------------------------------------------------------------------------------------------------------------
// WINDOWS DND
//---------------------------------------------------------------------------------------------------------------------------------------

//---------------------------------------------------------------------------------------------------------------------------------------
// MAC DND
//---------------------------------------------------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------------------------------------------------
// QT DND
//---------------------------------------------------------------------------------------------------------------------------------------

// If the sender allows both, the user can ask for a copy with the key that is usual on the system.
static GUI_DragOperation	RecommendedDragOp(int allowed)
{
	if (allowed == (gui_Drag_Move | gui_Drag_Copy) && (XWin::LiveModifiers() & (APL ? gui_OptionAltFlag : gui_ControlFlag)))
		return gui_Drag_Copy;
	return (GUI_DragOperation) allowed;
}

int		GUI_Window::DataDragEnter(const XDragData& d, int x, int y, int allowed)
{
	GUI_DragData_Adapter adapter(d);
	mLastDragX = Client2OGL_X(x, mWindow);
	mLastDragY = Client2OGL_Y(y, mWindow);
	mInDrag = 1;
	SetTimerInterval(0.05);			// scrolls while the mouse is still, see Timer
	return InternalDragEnter(mLastDragX, mLastDragY, &adapter, (GUI_DragOperation) allowed, RecommendedDragOp(allowed));
}

int		GUI_Window::DataDragOver(const XDragData& d, int x, int y, int allowed)
{
	GUI_DragData_Adapter adapter(d);
	mLastDragX = Client2OGL_X(x, mWindow);
	mLastDragY = Client2OGL_Y(y, mWindow);
	return InternalDragOver(mLastDragX, mLastDragY, &adapter, (GUI_DragOperation) allowed, RecommendedDragOp(allowed));
}

void	GUI_Window::DataDragLeave(void)
{
	mInDrag = 0;
	SetTimerInterval(0.0);
	InternalDragLeave();
}

int		GUI_Window::DataDrop(const XDragData& d, int x, int y, int allowed)
{
	GUI_DragData_Adapter adapter(d);
	mInDrag = 0;					// first, as the drop may show an alert
	SetTimerInterval(0.0);
	GUI_DragOperation done = InternalDrop(Client2OGL_X(x, mWindow), Client2OGL_Y(y, mWindow), &adapter,
										  (GUI_DragOperation) allowed, RecommendedDragOp(allowed));
	InternalDragLeave();
	return done;
}

//---------------------------------------------------------------------------------------------------------------------------------------
// COMMON CODE
//---------------------------------------------------------------------------------------------------------------------------------------

GUI_Window::GUI_Window(const char * inTitle, int inAttributes, const int inBounds[4], GUI_Commander * inCommander) : GUI_Commander(inCommander),
	XWinGL(0, inTitle, inAttributes, inBounds[0], inBounds[1], inBounds[2]-inBounds[0], inBounds[3]-inBounds[1], sWindows.empty() ? NULL : *sWindows.begin())
	// The Mac has one menu bar for all windows, and it must also work while a dialog is open.
	, mMenuBarVisible(APL || !(inAttributes & (xwin_style_modal | xwin_style_popup)))
{
	mInDrag = 0;
		UpdateMenuBar();
	mBounds[0] = 0;
	mBounds[1] = 0;
	XWinGL::GetBounds(mBounds+2,mBounds+3);
	sWindows.insert(this);
	memset(mMouseFocusPane,0,sizeof(mMouseFocusPane));
	mVisible = inAttributes & xwin_style_visible;
	mClearColorRGBA[0] = 1.0;
	mClearColorRGBA[1] = 1.0;
	mClearColorRGBA[2] = 1.0;
	mClearColorRGBA[3] = 1.0;
	mClearDepth = false;
	mClearColor = true;
	mDesc = inTitle;
	// BEN SEZ: this is probably a bad idea...
	FocusChain(1);
}

void	GUI_Window::UpdateMenuBar(void)
{
	if (gApplication && !gApplication->GetMenus().empty())
		SetMenuBarModel(gApplication->GetMenus(), mMenuBarVisible);
}

void	GUI_Window::UpdateMenuBars(void)
{
	for (GUI_Window * w : sWindows)
		w->UpdateMenuBar();
}

// On the Mac all windows share the items for these, so they can come from a window that is hidden or that isn't active.
static bool	IsAppCommand(int cmd)
{
	return cmd == gui_About || cmd == gui_Prefs || cmd == gui_Quit;
}

bool	GUI_Window::MenuQuery(int cmd, string& ioName, int& ioCheck)
{
	if (cmd == gui_Quit && XWin::IsBusy()) return false;		// what is on the stack may need the documents
	if (IsAppCommand(cmd)) return gApplication->DispatchCanHandleCommand(cmd, ioName, ioCheck);
	return DispatchCanHandleCommand(cmd, ioName, ioCheck);
}

void	GUI_Window::MenuPicked(int cmd)
{
	if (IsAppCommand(cmd))	gApplication->DispatchHandleCommand(cmd);
	else					DispatchHandleCommand(cmd);
}

void	GUI_Window::SetClearSpecs(bool inDoClearColor, bool inDoClearDepth, float inClearColor[4])
{
	mClearColorRGBA[0] = inClearColor[0];
	mClearColorRGBA[1] = inClearColor[1];
	mClearColorRGBA[2] = inClearColor[2];
	mClearColorRGBA[3] = inClearColor[3];
	mClearDepth = inDoClearDepth;
	mClearColor = inDoClearColor;
}



GUI_Window::~GUI_Window()
{
	sWindows.erase(this);
}

void			GUI_Window::SetBoundsSafe(int x1, int y1, int x2, int y2)
{
	// This is a safety-hack.  The user's prefs may specify the window at a location that
	// is off screen, either because the prefs are borked or because the doc came from
	// a machine with a much larger desktop. So...
	//
	// If our current location does not allow for at least one 100x100 pixel corner to be
	// inside the current Desktop (which is the bounding box around ALL monitors) - then
	// ignore the values passed in and keep the window at its current position.

	int place[4] = { x1, y1, x2 - x1, y2 - y1 };
	std::copy(place, place + 4, mStored);
	LimitToScreen(place[0], place[1], place[2], place[3]);
	std::copy(place, place + 4, mPlaced);
	std::copy(place + 2, place + 4, mLimit);
	SetBounds(place[0], place[1], place[0] + place[2], place[1] + place[3]);
}

bool			GUI_Window::GetBoundsToStore(int xy[2], int zw[2])
{
	XWin::GetWindowLoc(xy, xy + 1);
	XWin::GetBounds(zw, zw + 1);
	if (mPlaced[2] <= 0) return false;			// never placed
	auto same = [](const int * a, const int * b) { return abs(a[0] - b[0]) <= 1 && abs(a[1] - b[1]) <= 1; };	// 1 for rounding
	if (same(xy, mPlaced))		std::copy(mStored, mStored + 2, xy);
	if (!same(zw, mPlaced + 2)) return false;
	std::copy(mStored + 2, mStored + 4, zw);
	return true;
}

void			GUI_Window::ClickDown(int inX, int inY, int inButton)
{
	DebugAssert(inButton >= 0 && inButton < BUTTON_DIM);
	DebugAssert(mMouseFocusPane[inButton] == NULL);
	this->GetRootForCommander()->BeginDefer();
	mMouseFocusPane[inButton] = InternalMouseDown(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow), inButton);

//		Ben says - we should not need to poll on mouse clickig...turn off for now
//					until we find out what the hell needed this!
//		(This was probably to do auto-scroll on tracking handlers without having to wiggle the mouse.  Do we
//		have ANY cases in WED where we can see this?!
//	if (mMouseFocusPane)
//		SetTimerInterval(0.1);
}

void			GUI_Window::ClickUp(int inX, int inY, int inButton)
{
	DebugAssert(inButton >= 0 && inButton < BUTTON_DIM);
	// Ben says: note that if we don't have a mouse focus paine we just "eat" the up-click.
	// This deals with a Win32 design problem: Windows D&D _eats_ the up-click events.  So we
	// post synthetic ones later.
	// But this is NOT 100% correct - on windows we can quit a D&D event with the escape key - in
	// this case the mouse up hasn't happened, so it isn't eaten.  When we hit escape we post a
	// synthetic mouse up (which is probably good) and then the real one later hits.  But it no-ops
	// because there is no focus pain.
	if (mMouseFocusPane[inButton])
	{
		mMouseFocusPane[inButton]->MouseUp(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow), inButton);
		SetTimerInterval(0.0);
	}
	mMouseFocusPane[inButton] = NULL;
	this->GetRootForCommander()->EndDefer();

}

void			GUI_Window::ClickDrag(int inX, int inY, int inButton)
{
	DebugAssert(inButton >= 0 && inButton < BUTTON_DIM);
	if (mMouseFocusPane[inButton])
		mMouseFocusPane[inButton]->MouseDrag(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow), inButton);
}

void		GUI_Window::ClickMove(int inX, int inY)
{
	this->InternalMouseMove(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow));
		SetCursorShape(this->InternalGetCursor(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow)));
}

void			GUI_Window::MouseWheel(int inX, int inY, int inDelta, int inAxis)
{
	InternalMouseWheel(Client2OGL_X(inX, mWindow), Client2OGL_Y(inY, mWindow), inDelta, inAxis);
}

void			GUI_Window::GLReshaped(int inWidth, int inHeight)
{
	// While a window opens, its size can still change without the user: X11 may report an older one first, and Wayland may
	// make the window smaller, to leave room for a panel.
	bool placed = false;
	if (mPlaced[2] > 0 && (mDrawnAt == std::chrono::steady_clock::time_point() || std::chrono::steady_clock::now() - mDrawnAt < std::chrono::seconds(1)))
	{
		if (!HasKnownPosition() && inWidth <= mLimit[0] && inHeight <= mLimit[1])
		{
			mPlaced[2] = inWidth;
			mPlaced[3] = inHeight;
		}
		placed = abs(inWidth - mPlaced[2]) <= 1 && abs(inHeight - mPlaced[3]) <= 1;
	}

	int oldBounds[4] = { mBounds[0], mBounds[1], mBounds[2], mBounds[3] };

	mBounds[0] = 0;
	mBounds[1] = 0;
	mBounds[2] = inWidth;
	mBounds[3] = inHeight;

	if (oldBounds[0] != mBounds[0] ||
		oldBounds[1] != mBounds[1] ||
		oldBounds[2] != mBounds[2] ||
		oldBounds[3] != mBounds[3])
	{
		for (vector<GUI_Pane *>::iterator c = mChildren.begin(); c != mChildren.end(); ++c)
			(*c)->ParentResized(oldBounds, mBounds);
#if 1 // !LIN
			Refresh();
#endif
	}
	if (placed) SizePlaced();
}

void			GUI_Window::GLDraw(void)
{
	SetGLContext();
	mState.BindTex(0, 0);		// Init changes the filter of the texture that is bound
	mState.Init();				// Qt changes GL state between frames
	int	w, h;
	XWinGL::GetBounds(&w, &h);
	GUI_SetPixelScale(GetPixelScale());
	GUI_Viewport(0, 0, w, h);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	GUI_Ortho(w, h, -1000.0, 0.01); // cut off things below ground level

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	if (mClearColor)
		glClearColor(mClearColorRGBA[0],mClearColorRGBA[1],mClearColorRGBA[2],mClearColorRGBA[3]);
	glClear((mClearColor ? GL_COLOR_BUFFER_BIT : 0) + (mClearDepth ? GL_DEPTH_BUFFER_BIT : 0));
	mState.Reset();
	GUI_LineWidth(1);
	GUI_PointSize(1);
	glEnable(GL_SCISSOR_TEST);
	InternalDraw(&mState);
	glDisable(GL_SCISSOR_TEST);
	if (mDrawnAt == std::chrono::steady_clock::time_point()) mDrawnAt = std::chrono::steady_clock::now();

	if (mCapture)
	{
		// Read the back buffer before the platform code swaps it.
		CaptureFunc cb;
		cb.swap(mCapture);
		const int dw = GUI_ToDevice(w);
		const int dh = GUI_ToDevice(h);
		vector<unsigned char> rgba((size_t) dw * dh * 4);
		GLint fbo = 0;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
		glReadBuffer(fbo ? GL_COLOR_ATTACHMENT0 : GL_BACK);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		int rw = dw, rh = dh;
		if (fbo)
		{
			// Qt may have rounded its size to one pixel less than GUI_ToDevice.
			GLint tex = 0;
			glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &tex);
			mState.BindTex(tex, 0);
			glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &rw);
			glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &rh);
			mState.BindTex(0, 0);
			rw = max(1, min(rw, dw));
			rh = max(1, min(rh, dh));
		}
		glPixelStorei(GL_PACK_ROW_LENGTH, dw);
		glReadPixels(0, 0, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		glPixelStorei(GL_PACK_ROW_LENGTH, 0);
		for (int y = 0; y < dh; ++y)		// what is missing gets the colour of the edge
			for (int x = (y < rh ? rw : 0); x < dw; ++x)
				memcpy(&rgba[((size_t) y * dw + x) * 4], &rgba[((size_t) min(y, rh - 1) * dw + min(x, rw - 1)) * 4], 4);
		if (dw != w || dh != h)
		{
			vector<unsigned char> device;
			device.swap(rgba);
			GUI_AverageToLogical(device, w, h, rgba);
		}
		cb(w, h, rgba);
	}
}

void		GUI_Window::RequestCapture(CaptureFunc cb)
{
	mCapture = cb;
	Refresh();
}

void		GUI_Window::SynthMouse(int kind, int x, int y, int button)
{
	mSynthMouse = (kind != synth_up);
	mSynthMouseX = x;
	mSynthMouseY = y;
	int cx = OGL2Client_X(x, mWindow);
	int cy = OGL2Client_Y(y, mWindow);
	switch(kind) {
	case synth_down:
		{
			// Qt doesn't see these, so its rule for double-clicks is done here
			double now = GetTimeNow();
			bool is_double = button == mSynthDown[2] && abs(x - mSynthDown[0]) < 3 && abs(y - mSynthDown[1]) < 3 &&
							now - mSynthDownTime < GUI_DoubleClickTime();
			mSynthDown[0] = x;
			mSynthDown[1] = y;
			mSynthDown[2] = button;
			mSynthDownTime = is_double ? -9.9e9 : now;
			SendClickDown(cx, cy, button, is_double);
		}
		break;
	case synth_drag:
		if (abs(x - mSynthDown[0]) >= 3 || abs(y - mSynthDown[1]) >= 3) mSynthDownTime = -9.9e9;
		ClickDrag(cx, cy, button);
		break;
	case synth_up:		ClickUp(cx, cy, button);	break;
	case synth_move:	ClickMove(cx, cy);			break;
	}
}

void		GUI_Window::Refresh(void)
{
	ForceRefresh();
}

void	GUI_Window::Show(void)
{
	mVisible = true;
	SetVisible(true);
}

void GUI_Window::Hide(void)
{
	mVisible = false;
	SetVisible(false);
}

void	GUI_Window::SetBounds(int inBounds[4])
{
	XWinGL::Resize(inBounds[2]-inBounds[0], inBounds[3]-inBounds[1]);
	XWinGL::MoveTo(inBounds[0], inBounds[1]);
}

void		GUI_Window::SetBounds(int x1, int y1, int x2, int y2)
{
	int b[4] = { x1, y1, x2, y2 };
	SetBounds(b);
}

void		GUI_Window::SetDescriptor(const string& inDesc)
{
	mDesc = inDesc;
	XWinGL::SetTitle(inDesc.c_str());
}

bool		GUI_Window::IsActiveNow(void) const
{
	return XWin::GetActive();
}

bool		GUI_Window::IsVisibleNow(void) const
{
	return XWin::GetVisible();
}



int			GUI_Window::KeyPressed(uint32_t inKey, long inMsg, long inParam1, long inParam2)
{
	GUI_KeyFlags		flags = 0;
	uint32_t			charCode = 0;
	uint32_t		virtualCode = 0;

	charCode = inKey;			// all translated already
	virtualCode = inMsg;
	flags = inParam1;

	if ((flags == 0) && (charCode == 0) && (virtualCode == 0))
		return 1;
	if (this->DispatchKeyPress(charCode, virtualCode, flags)) return 1;

	return 0;
}

void		GUI_Window::Activate(int active)
{
	string d;
	GetDescriptor(d);
	if (active && !this->IsFocusedChain())
	{
		FocusChain(1);
	}
}

void		GUI_Window::Timer(void)
{
		int	x, y;

	for(int btn=0;btn<BUTTON_DIM;++btn)
	if (mMouseFocusPane[btn])
	{
		XWinGL::GetMouseLoc(&x,&y);
		mMouseFocusPane[btn]->MouseDrag(Client2OGL_X(x, mWindow), Client2OGL_Y(y, mWindow), btn);
	}

	// BEN SAYS: Mac D&D mgr does not call us back during drag if the mouse is still.  So use a timer to tell us
	// that time has passed.  Why here?  Well, we need to force a redraw since update events are blocked.
	// So do this down in the window where we can know these things.  Prevent knowledge of blocked window redraws
	// from getting out into the rest of GUI or worse the whole app.
	if (mInDrag)
	{
		InternalDragScroll(mLastDragX, mLastDragY);
	}
}

void		GUI_Window::GetMouseLocNow(int * out_x, int * out_y)
{
	if (mSynthMouse)
	{
		if (out_x) *out_x = mSynthMouseX;
		if (out_y) *out_y = mSynthMouseY;
		return;
	}
	int x, y;
	XWinGL::GetMouseLoc(&x, &y);
	if (out_x) *out_x = Client2OGL_X(x, mWindow);
	if (out_y) *out_y = Client2OGL_Y(y, mWindow);;
}

bool		GUI_Window::IsKeyPressedNow(int virtualKey)
{
	return XWin::IsKeyDown(virtualKey);
}

void		GUI_Window::PopupMenu(GUI_Menu menu, int x, int y, int button)
{
	TrackPopupCommands((xmenu) menu,OGL2Client_X(x, mWindow),OGL2Client_Y(y,mWindow),button, -1);
}

int		GUI_Window::PopupMenuDynamic(const GUI_MenuItem_t items[], int x, int y, int button, int current)
{
	static GUI_Menu popup_temp = NULL;

	DebugAssert(gApplication);

	if  (popup_temp)  gApplication->RebuildMenu(popup_temp, items);
	else popup_temp = gApplication->CreateMenu("popup temp", items, gApplication->GetPopupContainer(),0);

	int ret = TrackPopupCommands((xmenu) popup_temp,OGL2Client_X(x,mWindow), OGL2Client_Y(y,mWindow), button, current);
	return ret;
}


bool				GUI_Window::IsDragClick(int x, int y, int button)
{

		return TrackDragClick(OGL2Client_X(x, mWindow), OGL2Client_Y(y, mWindow), button);

}

GUI_DragOperation	GUI_Window::DoDragAndDrop(
							int						x,
							int						y,
							int						button,
							int						where[4],
							GUI_DragOperation		operations,
							int						type_count,
							GUI_ClipType			inTypes[],
							int						sizes[],
							const void *			ptrs[],
							GUI_GetData_f			fetch_func,
							void *					ref)
{
	DebugAssert(fetch_func == NULL);

		vector<XDragItem> items;
		for (int n = 0; n < type_count; ++n)
		{
			const char * data = (const char *) ptrs[n];
			items.push_back({ GUI_GetClipTypeMime(inTypes[n]), vector<char>(data, data + sizes[n]) });
		}
		return (GUI_DragOperation) StartDrag(items, operations);

}

int			GUI_Window::CalcHelpTip(int x, int y, int bounds[4], string& msg)
{
	x = Client2OGL_X(x, mWindow);
	y = Client2OGL_Y(y, mWindow);
	if (this->InternalGetHelpTip(x, y, bounds, msg))
	{
		bounds[0] = OGL2Client_X(bounds[0], mWindow);
		bounds[1] = OGL2Client_Y(bounds[1], mWindow);
		bounds[2] = OGL2Client_X(bounds[2], mWindow);
		bounds[3] = OGL2Client_Y(bounds[3], mWindow);
		swap(bounds[3], bounds[1]);
		return 1;
	}
	else
		return 0;
}
