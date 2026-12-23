/*
 * Copyright (c) 2026, Laminar Research.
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

#ifndef GUI_PIXELSCALE_H
#define GUI_PIXELSCALE_H

/*
	Panes, mouse coordinates and layout are in logical pixels, the framebuffer is in device pixels.  Everything that hands
	pixels to OpenGL goes through these functions.  Edges are rounded, not widths, so that panes meet at any scale.
*/

void	GUI_SetPixelScale(float s);			// Device pixels per logical pixel of the window being drawn
float	GUI_GetPixelScale(void);
int		GUI_ToDevice(int logical_edge);

void	GUI_Scissor(int l, int b, int r, int t);		// Edges, unlike glScissor's and glViewport's width and height
void	GUI_Viewport(int l, int b, int r, int t);
void	GUI_Ortho(int w, int h, double zNear, double zFar);	// As glOrtho(0, w, 0, h, ...), under GUI_Viewport(0, 0, w, h)
void	GUI_GetViewport(double outViewport[4]);			// Logical left, bottom, width, height
void	GUI_LineWidth(float w);
void	GUI_PointSize(float s);
void	GUI_LineStipple(int factor, unsigned short pattern);

// Averages an RGBA image of GUI_ToDevice(w) x GUI_ToDevice(h) pixels down to w x h.
void	GUI_AverageToLogical(const vector<unsigned char>& inDevice, int w, int h, vector<unsigned char>& outLogical);

#endif /* GUI_PIXELSCALE_H */
