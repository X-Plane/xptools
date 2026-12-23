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

#include "GUI_PixelScale.h"
#include <math.h>

#if APL
	#include <OpenGL/gl.h>
#else
	#include "glew.h"
#endif

static float	sPixelScale = 1.0f;

// OpenGL gives a pixel whose centre lies on the edge between two panes to the right or upper one. If the scissor boxes give
// it to the other, nobody draws it. So both the drawing and the scissor boxes move a little, in device pixels, and no edge
// lies on a centre. Small enough for scales in whole percents, and big enough for the 1/256 pixel that GPUs work with.
static double	EdgeShift(void)
{
	return sPixelScale == floorf(sPixelScale) ? 0.0 : 0.005;
}

void	GUI_SetPixelScale(float s)
{
	sPixelScale = s;
}

float	GUI_GetPixelScale(void)
{
	return sPixelScale;
}

int		GUI_ToDevice(int logical_edge)
{
	return (int) floor((double) logical_edge * sPixelScale + EdgeShift() + 0.5);
}

void	GUI_Scissor(int l, int b, int r, int t)
{
	int dl = GUI_ToDevice(l);
	int db = GUI_ToDevice(b);
	glScissor(dl, db, GUI_ToDevice(r) - dl, GUI_ToDevice(t) - db);
}

void	GUI_Viewport(int l, int b, int r, int t)
{
	int dl = GUI_ToDevice(l);
	int db = GUI_ToDevice(b);
	glViewport(dl, db, GUI_ToDevice(r) - dl, GUI_ToDevice(t) - db);
}

void	GUI_Ortho(int w, int h, double zNear, double zFar)
{
	const double shift = EdgeShift();
	const double scale = sPixelScale;
	glOrtho(-shift / scale, (GUI_ToDevice(w) - shift) / scale, -shift / scale, (GUI_ToDevice(h) - shift) / scale, zNear, zFar);
}

void	GUI_GetViewport(double outViewport[4])
{
	glGetDoublev(GL_VIEWPORT, outViewport);
	for (int i = 0; i < 4; ++i)
		outViewport[i] /= sPixelScale;
}

void	GUI_LineWidth(float w)
{
	glLineWidth(w * sPixelScale);
}

void	GUI_PointSize(float s)
{
	glPointSize(s * sPixelScale);
}

void	GUI_LineStipple(int factor, unsigned short pattern)
{
	glLineStipple(max(1, (int) lround(factor * sPixelScale)), pattern);
}

void	GUI_AverageToLogical(const vector<unsigned char>& inDevice, int w, int h, vector<unsigned char>& outLogical)
{
	const int dw = GUI_ToDevice(w);
	const int dh = GUI_ToDevice(h);
	outLogical.resize((size_t) w * h * 4);
	unsigned char * dst = outLogical.data();
	for (int y = 0; y < h; ++y)
	{
		const int y1 = min(GUI_ToDevice(y), dh - 1);
		const int y2 = max(y1 + 1, GUI_ToDevice(y + 1));
		for (int x = 0; x < w; ++x)
		{
			const int x1 = min(GUI_ToDevice(x), dw - 1);
			const int x2 = max(x1 + 1, GUI_ToDevice(x + 1));
			const int n = (x2 - x1) * (y2 - y1);
			for (int c = 0; c < 4; ++c)
			{
				int sum = n / 2;
				for (int sy = y1; sy < y2; ++sy)
					for (int sx = x1; sx < x2; ++sx)
						sum += inDevice[((size_t) sy * dw + sx) * 4 + c];
				*dst++ = sum / n;
			}
		}
	}
}
