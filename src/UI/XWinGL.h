/*
 * Copyright (c) 2004, Laminar Research.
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
#ifndef XWINGL_H
#define XWINGL_H

#if APL
	#include <OpenGL/gl.h>
#elif !defined(QOPENGL_H)		// glew.h can't be used in a file that has Qt's OpenGL header, and this class doesn't need it
	#include "glew.h"
#endif

#include "XWin.h"

class	XWinGL : public XWin
{
public:

	XWinGL(int default_dnd, XWinGL * inShare);
	XWinGL(int default_dnd, const char * inTitle, int inAttributes, int inX, int inY, int inWidth, int inHeight, XWinGL * inShare);

	virtual					~XWinGL();

			void			SetGLContext(void);
			void			SwapBuffer(void);
			float			GetPixelScale(void) const;						// Device pixels per window unit
			void			SetPixelScaleForTest(float s);					// Draw as on a screen with this scale; 0 = the real one

	virtual	void			Resized(int, int);

	// New hooks for you:
	virtual	void			GLReshaped(int inWidth, int inHeight)=0;
	virtual	void			GLDraw(void)=0;

	// Handled for you

	virtual	void			Update(XContext ctx);
	virtual	int				HandleMenuCmd(xmenu inMenu, int inCommand) { return 0; }
	virtual void			Activate(int active) { }

private:

};

#endif
