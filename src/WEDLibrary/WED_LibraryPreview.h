/*
 * Copyright (c) 2012, Laminar Research.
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

#ifndef WED_LibraryPreview_H
#define WED_LibraryPreview_H

class	WED_ResourceMgr;
class	ITexMgr;
class	GUI_GraphState;

// Draws what is selected in the library, and changes the view of it with the mouse. No Qt in here, and no window: sizes and places are in
// logical pixels, y from the bottom. It owns nothing in OpenGL.
class WED_LibraryPreview {
public:
					WED_LibraryPreview(WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr);

	// "", res_None: nothing. For the same path again, when the library has changed, it keeps the variant and the sizes.
	void			SetResource(const string& path, int res_type, int variants);
	const string&	GetResource(void) const			{ return mRes; }
	string			GetVariant(void) const;				// "1/2", or "2D" and "3D" for a forest; empty if there is only one
	void			NextVariant(void);
	string			GetInfo(void) const;				// up to two lines

	void			Draw(int w, int h, float scale);	// all of the current framebuffer
	void			Press(int x, int y, int w, int h);	// before Drag. In a .pol it chooses the part of the texture
	void			Drag(int dx, int dy, bool sizes);	// since Press. Turns the object, or changes its size
	void			Zoom(double notches);
	string			GetItemAt(int x, int y, int w, int h) const;	// in the picture of a folder, else empty

private:
	void			GetTile(int n, int w, int h, int b[4]) const;	// the place of mRess[n]
	void			DrawOneItem(int type, const string& res, int b[4], GUI_GraphState * g, const char * label = nullptr);
	void 			begin3d(const int *b, double radius_m);
	void			end3d(void);

	WED_ResourceMgr *	mResMgr;
	ITexMgr *			mTexMgr;
	string				mRes;
	int					mType;
	int					mNumVariants = 1;	// number of variants provided by object
	int					mVariant = 0;		// variant we want to show
	float				mPsi = 10, mThe = 10;
	int					mHgt = 10;
	float				mWid = 20;
	float				mPsiOrig = 0, mTheOrig = 0;			// at Press
	int					mHgtOrig = 0;
	float				mWidOrig = 0;
	int					mWalls = 4;			// maximum number of walls for Facade preview
	float				mZoom = 1;
	bool				mLightBackground = false;
	vector<pair<string, int> > mRess;		// what is in the folder
};

#endif
