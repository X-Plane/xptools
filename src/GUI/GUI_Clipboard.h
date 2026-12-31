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

#ifndef GUI_CLIPBOARD_H
#define GUI_CLIPBOARD_H

#include <vector>
#include "GUI_Defs.h"
#include "XWin.h"
using std::vector;

//---------------------------------------------------------------------------------------------------------
// TYPE MANAGEMENT
//---------------------------------------------------------------------------------------------------------
//
// Your application defines private clip types by registering them by string.  Text and any other already
// known non-private clip types don't need to be registered - functions return their enum type.


void			GUI_InitClipboard(void);
GUI_ClipType	GUI_RegisterPrivateClipType(const char * clip_type);
GUI_ClipType	GUI_GetTextClipType(void);

//---------------------------------------------------------------------------------------------------------
// DATA MANAGEMENT
//---------------------------------------------------------------------------------------------------------
//
// These routines do low-level clipboard I/O.  Warning: getting the size and data of the clipboard can be
// expensive because the providing app may be doing lazy conversions.  Getting the set of types or checking
// for types should be quick.

bool			GUI_Clipboard_HasClipType(GUI_ClipType inType);
void			GUI_Clipboard_GetTypes(vector<GUI_ClipType>& outTypes);
int				GUI_Clipboard_GetSize(GUI_ClipType inType);
bool			GUI_Clipboard_GetData(GUI_ClipType inType, int size, void * ptr);

bool			GUI_Clipboard_SetData(int type_count, GUI_ClipType inTypes[], int sizes[], const void * ptrs[]);

//---------------------------------------------------------------------------------------------------------
// CONVENIENCE ROUTINES
//---------------------------------------------------------------------------------------------------------
//
// These routines provide an easy way to move plain-old-text around.

bool			GUI_GetTextFromClipboard(string& outText);
bool			GUI_SetTextToClipboard(const string& inText);

#endif /* GUI_CLIPBOAD_H */
