//
//  WED_SignEditor.cpp
//  SceneryTools_xcode6
//
//  Created by Ben Supnik on 12/31/15.
//
//

#include "WED_Sign_Editor.h"
#include "GUI_GraphState.h"
#include "GUI_Resources.h"
#include "GUI_Fonts.h"
#include "GUI_PixelScale.h"

/*
	todo:
	
		BUG: 
			you can have consecutive separators
				nothing stops double separator
				you can also delete the stuff between them
		FACTOR:
			sign metric hard coding:
				inset between measure and plotter UV map calc (both hard coded to inset = 4
				scale for mini palette of half size
		
		TEST:
			arrow keys?
		
		FEATURES:
			
			how to enter arrows?
			
		6. color preview on map with mouse-over
*/

#if APL
	#include <OpenGL/gl.h>
#else
	#include <GL/gl.h>
#endif


void plot_from_sign(int x, int y, float sign_x, float sign_y, float sign_dx, float sign_dy)
{
	int x1 = x;
	int y1 = y;
	int x2 = x + sign_dx * 32.0f;
	int y2 = y + sign_dy * 32.0f;
	
	float s1 = sign_x * 32.0f;
	float s2 = s1 + sign_dx * 32.0f;
	float t1 = sign_y * 32.0f;
	float t2 = t1 + sign_dy * 32.0f;
	
		s1 /= 512.0;
		s2 /= 512.0;
		t1 /= 512.0;
		t2 /= 512.0;
		
		glBegin(GL_QUADS);
		glTexCoord2f(s1,t1);	glVertex2i(x1,y1);
		glTexCoord2f(s1,t2);	glVertex2i(x1,y2);
		glTexCoord2f(s2,t2);	glVertex2i(x2,y2);
		glTexCoord2f(s2,t1);	glVertex2i(x2,y1);
		glEnd();
}

int plot_token(const sign_token& sign, int x, int y, float scale, GUI_GraphState * g)
{
	int x1 = x;
	int x2 = x + (float) sign.calc_width() * scale;
	int y1 = y;
	int y2 = y + 32.0f * scale;
	
	const glyph_tex_info * info = lookup_glyph(sign.glyph, sign.color);
	if(info)
	{
		g->SetState(0,1,0,  0,0, 0,0);
		
		int tex = GUI_GetTextureResource("taxi_sign.png",0, NULL);
		if(tex)
			g->BindTex(tex,0);

		float s1 = info->x * 32;
		float s2 = s1 + 32 * info->width;
		float t2 = 512 - info->y * 32;
		float t1 = t2 - 32;
		
		if(!sign.has_left_border && sign.color != sign_color_independent)
			s1 += 4;
		if(!sign.has_right_border && sign.color != sign_color_independent)
			s2 -= 4;
		
		s1 /= 512.0;
		s2 /= 512.0;
		t1 /= 512.0;
		t2 /= 512.0;
		
		glBegin(GL_QUADS);
		glTexCoord2f(s1,t1);	glVertex2i(x1,y1);
		glTexCoord2f(s1,t2);	glVertex2i(x1,y2);
		glTexCoord2f(s2,t2);	glVertex2i(x2,y2);
		glTexCoord2f(s2,t1);	glVertex2i(x2,y1);
		glEnd();
	}
	return x2 - x1;
}

#pragma mark -

WED_Sign_Editor::WED_Sign_Editor(GUI_Commander * parent) : GUI_EditorInsert(parent),
	mCaret(1)
{
	mEdit.data.from_code("{@L}B{@Y}TEST{@@,@R}18-22{@B}1");
}

void	WED_Sign_Editor::Draw(GUI_GraphState * state)
{
	int bounds[4];
	GetBounds(bounds);
	state->SetState(0, 0, 0, 0, 0, 0, 0);
	glColor3f(0.2, 0.2, 0.2);
	glBegin(GL_QUADS);
	glVertex2i(bounds[0],bounds[1]);
	glVertex2i(bounds[0],bounds[3]);
	glVertex2i(bounds[2],bounds[3]);
	glVertex2i(bounds[2],bounds[1]);
	glEnd();
	
	int sel_x1 = 16 + mEdit.data.left_offset(mEdit.side, mEdit.start) + bounds[0];
	int sel_x2 = 16 + mEdit.data.left_offset(mEdit.side, mEdit.end) + bounds[0];
	if(sel_x1 > sel_x2)
		swap(sel_x1, sel_x2);
	
	glColor3f(1,1,1);

	state->SetState(0, 1, 0, 0, 1, 0, 0);
	int tex = GUI_GetTextureResource("taxi_sign.png",0, NULL);
	if(tex)
		state->BindTex(tex,0);

	plot_from_sign(bounds[0], bounds[3] - 42     , 2.0f, 5, 0.5, 1);
	plot_from_sign(bounds[0], bounds[3] - 42 - 42, 2.5f, 5, 0.5, 1);

	plot_from_sign(bounds[0] + 16, bounds[3] - 42 - 42 - 16 - 8, 3.0f, 5.0f, 2.0f, 0.5f);

	for(int x = bounds[0] + 16; x < (bounds[2] - 16); x += 32)
	{
		plot_from_sign(x, bounds[3] - 42, 5, 5, 1, 1);
		plot_from_sign(x, bounds[3] - 42 - 42, 5, 5, 1, 1);
	}
	
	for(int s = 0; s < 2; ++s)
	{
		int x = bounds[0] + 16;
		int y = bounds[3] - 42 * (s+1);
		
		vector<sign_token>& sign(s ? mEdit.data.back : mEdit.data.front);
		
		for(int t = 0; t < sign.size(); ++t)
		{	
			x += plot_token(sign[t], x, y, 1.0, state);
		}
	}
	
	state->SetState(0, 0, 0, 0, 1, 0, 0);
	
	int is_focused = IsFocused();
	glColor4f(0.2,0.65,1.0,0.5f);
	if(sel_x1 == sel_x2)
	{
		if(mEdit.color == sign_color_red)
			glColor3f(1,0,0);
		if(mEdit.color == sign_color_yellow)
			glColor3f(1,1,0);
		if(mEdit.color == sign_color_black)
			glColor3f(1,1,1);
		if(mEdit.color == sign_color_location)
			glColor3f(0.2,0.65,1.0);
	}
	int y2 = bounds[3] - 5 - 42* mEdit.side;
	int y1 = y2 - 42;
	
	if(sel_x1 == sel_x2)
	{
		if(mCaret)
		{
			glBegin(GL_LINES);
			glVertex2i(sel_x1,y1);
			glVertex2i(sel_x1,y2);
			glEnd();
			GUI_LineWidth(1);
		}
	}
	else
	{
		glBegin(is_focused ? GL_QUADS : GL_LINE_LOOP);
		glVertex2i(sel_x1,y1);
		glVertex2i(sel_x1,y2);
		glVertex2i(sel_x2,y2);
		glVertex2i(sel_x2,y1);
		glEnd();
	}
	
	parser_color_t colors[8] = { sign_color_yellow, sign_color_yellow, sign_color_location, sign_color_location, sign_color_red, sign_color_red, sign_color_black, sign_color_independent };

	glColor3f(1,1,1);

	int y = bounds[3] - 64 - 30 - 32;

	for(int r = 0; r < 8; ++r)
	{
		int x = bounds[0] + 16;
		
		int start = glyph_0;
		int end = glyph_r3;
		if(r == 1 || r == 3 || r == 5)
			start = glyph_A, end = glyph_Z;
		for(int g = start; g <= end; ++g)
		{
			sign_token gl;
			gl.has_left_border = 0;
			gl.has_right_border = 0;
			gl.glyph = (parser_glyph_t) g;
			gl.color = colors[r];
			
			if(parser_is_color_legal(gl.glyph, gl.color))
				x += plot_token(gl, x, y, 0.5, state) + 3;
		}
		y -= 21;
	}
	
	
}

int		WED_Sign_Editor::MouseMove(int x, int y			  )
{
	return 0;
}

int		WED_Sign_Editor::MouseDown(int x, int y, int button)
{
	int bounds[4];
	GetBounds(bounds);
	x -= (bounds[0]+16);
	
	int top_front = bounds[3]-10;
	int bot_front = top_front-32;
	int top_back = bot_front-10;
	int bot_back = top_back-32;
	
	bool in_front = (y >= bot_front && y < top_front);
	bool in_back = (y >= bot_back && y < top_back);
	
	if(in_front)
	{
		mEdit.side = 0;
	}
	if(in_back)
	{
		mEdit.side = 1;
	}
	
	if(in_front || in_back)
	{
		mEdit.start = mEdit.end = mEdit.data.insert_point(mEdit.side, x);
		mEdit.Moved();
		Refresh();
		if(!IsFocused())
			TakeFocus();
		mIsDrag = 1;
		return 1;
	}


	parser_color_t colors[8] = { sign_color_yellow, sign_color_yellow, sign_color_location, sign_color_location, sign_color_red, sign_color_red, sign_color_black, sign_color_independent };
	int y1 = bounds[3] - 64 - 30 - 32;
	for(int r = 0; r < 8; ++r)
	{
		if(y >= y1 && y < (y1+16))
		{
			int x1 = 0;
			int start = glyph_0;
			int end = glyph_r3;
			if(r == 1 || r == 3 || r == 5)
				start = glyph_A, end = glyph_Z;
			for(int g = start; g <= end; ++g)
			{
				sign_token gl;
				gl.has_left_border = 0;
				gl.has_right_border = 0;
				gl.glyph = (parser_glyph_t) g;
				gl.color = colors[r];
				
				if(parser_is_color_legal(gl.glyph, gl.color))
				{
					int x2 = (x1 + gl.calc_width() / 2);
					if(x >= x1 && x < x2)
					{
						if(gl.color != sign_color_independent)
							mEdit.color = gl.color;
						mEdit.Insert(gl.glyph, gl.color);
						Refresh();
						mIsDrag = 0;
						return 1;						
					}

					x1 = x2 + 3;
				}
			}
		}
		y1 -= 21;
	}

	return 1;	
}

void	WED_Sign_Editor::MouseDrag(int x, int y, int button)
{
	if(!mIsDrag)	
		return;
	int bounds[4];
	GetBounds(bounds);
	x -= (bounds[0]+16);

	int pos = mEdit.data.insert_point(mEdit.side, x);
	
	mEdit.end = pos;
	mEdit.Moved();
	Refresh();
}

void	WED_Sign_Editor::MouseUp  (int x, int y, int button)
{
}

int		WED_Sign_Editor::HandleKeyPress(uint32_t inKey, int inVK, GUI_KeyFlags inFlags)
{
	if(inFlags & gui_DownFlag)
	switch(inKey) {
//#define GUI_KEY_RETURN      13
//#define GUI_KEY_ESCAPE      27
	case GUI_KEY_BACK:
		if(mEdit.start == mEdit.end && mEdit.start > 0)
			--mEdit.start;
		mEdit.Erase();
		Refresh();
		return 1;
	case GUI_KEY_DELETE:
		if(mEdit.start == mEdit.end && mEdit.start != (mEdit.side ? mEdit.data.back.size() : mEdit.data.front.size()))
			++mEdit.start;
		mEdit.Erase();
		Refresh();
		return 1;
	case GUI_KEY_LEFT:
	case GUI_KEY_RIGHT:
		if((inFlags & gui_OptionAltFlag) == 0)
		{
			mEdit.end += (inKey == GUI_KEY_RIGHT ? 1 : -1);
			if((inFlags & gui_ShiftFlag) == 0)
				mEdit.start = mEdit.end;
			mEdit.Moved();
			Refresh();
			return 1;
		}
		break;
//	case GUI_KEY_TAB:
//		mEdit.side = 1 - mEdit.side;
//		mEdit.Moved();
//		return 1;
	case GUI_KEY_UP:
		if((inFlags & gui_OptionAltFlag) == 0)
		{
			if(mEdit.side == 1)
			{
				mEdit.side = 0;
				mEdit.Moved();
				Refresh();
			}
			return 1;
		}
		break;
	case GUI_KEY_DOWN:
		if((inFlags & gui_OptionAltFlag) == 0)
		{
			if(mEdit.side == 0)
			{
				mEdit.side = 1;
				mEdit.Moved();
				Refresh();
			}
			return 1;
		}
		break;
	}
	
	if(inFlags & gui_DownFlag)
	{
		if(inFlags & gui_OptionAltFlag)
		{
			if(inVK == GUI_VK_R)
				mEdit.color = sign_color_red;
			if(inVK == GUI_VK_L)
				mEdit.color = sign_color_location;
			if(inVK == GUI_VK_Y)
				mEdit.color = sign_color_yellow;
			if(inVK == GUI_VK_B)
				mEdit.color = sign_color_black;
			Refresh();
		}
		
		string k;
		k += toupper(inKey);
		parser_glyph_t g = glyph_for_short_name(k);
		if(inKey == ' ')
			g = glyph_space;
		if(inKey == ',')
			g = glyph_comma;
		
		if(inFlags & gui_OptionAltFlag)
		{
			if(inKey == GUI_KEY_LEFT)
				g = glyph_left;
			if(inKey == GUI_KEY_RIGHT)
				g = glyph_right;
			if(inKey == GUI_KEY_UP)
				g = glyph_up;
			if(inKey == GUI_KEY_DOWN)
				g = glyph_down;
		}	
		
		if(inVK == GUI_VK_NUMPAD1)
			g = glyph_leftdown;
		if(inVK == GUI_VK_NUMPAD2)
			g = glyph_down;
		if(inVK == GUI_VK_NUMPAD3)
			g = glyph_rightdown;
		if(inVK == GUI_VK_NUMPAD4)
			g = glyph_left;
		if(inVK == GUI_VK_NUMPAD6)
			g = glyph_right;
		if(inVK == GUI_VK_NUMPAD7)
			g = glyph_leftup;
		if(inVK == GUI_VK_NUMPAD8)
			g = glyph_up;
		if(inVK == GUI_VK_NUMPAD9)
			g = glyph_rightup;
			
		if(g != glyph_Invalid)
		{
			if(parser_is_color_legal(g, mEdit.color))
				mEdit.Insert(g, mEdit.color);
			if(parser_is_color_legal(g, sign_color_independent))
				mEdit.Insert(g, sign_color_independent);
			Refresh();
			return 1;
		}
	}
	return 0;
}

void		WED_Sign_Editor::GetSizeHint(int * w, int * h)
{
	*w = 500;
	*h = 280;
}


void		WED_Sign_Editor::TimerFired(void)
{
	mCaret = !mCaret;
	Refresh();
}

int	WED_Sign_Editor::AcceptTakeFocus()
{
	mCaret = 1;
	Start(0.25);
	Refresh();
	return 1;
}

int	WED_Sign_Editor::AcceptLoseFocus(int force)
{
	Stop();
	mCaret = 0;
	Refresh();	
	return 1;
}

bool 	WED_Sign_Editor::SetData(const GUI_CellContent& c)
{
	if(!mEdit.data.from_code(c.text_val))
		return false;
	mEdit.Moved();
	Refresh();
	return true;	
}

void		WED_Sign_Editor::GetData(GUI_CellContent& c)
{
	c.text_val = mEdit.data.to_code();
}

void RenderSign(GUI_GraphState * state, int x, int y, const string& sign_text, float scale, int font_id, const float color[4])
{
	sign_data sign;
	if(sign.from_code(sign_text))
	{
		y -= 4.0 * scale;
		for(int s = 0; s < 2; ++s)
		{
			vector<sign_token>& side(s ? sign.back : sign.front);
			for(int t = 0; t < side.size(); ++t)
			{
				x += plot_token(side[t], x, y, scale, state);
			}
			x += 5;
		}		
	}
	else
	{
		GUI_FontDraw(state, font_id, color, x, y, sign_text.c_str());
	}
}

