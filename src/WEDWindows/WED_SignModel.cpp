#include "WED_SignModel.h"
#include "AssertUtils.h"

#include <algorithm>
#include <iterator>

static const glyph_tex_info k_tex_syms[] = {
	glyph_0,	sign_color_black,	0,	0,	1,
	glyph_1,	sign_color_black,	1,	0,	1,
	glyph_2,	sign_color_black,	2,	0,	1,
	glyph_3,	sign_color_black,	3,	0,	1,
	glyph_4,	sign_color_black,	4,	0,	1,
	glyph_5,	sign_color_black,	5,	0,	1,
	glyph_6,	sign_color_black,	6,	0,	1,
	glyph_7,	sign_color_black,	7,	0,	1,
	glyph_8,	sign_color_black,	8,	0,	1,
	glyph_9,	sign_color_black,	9,	0,	1,
	glyph_hazard,sign_color_independent,10,0,2,
	glyph_safety,sign_color_independent,12,0,2,
	glyph_critical,sign_color_independent,14,0,2,
	
	glyph_0,	sign_color_location,	0,	1,	1,
	glyph_1,	sign_color_location,	1,	1,	1,
	glyph_2,	sign_color_location,	2,	1,	1,
	glyph_3,	sign_color_location,	3,	1,	1,
	glyph_4,	sign_color_location,	4,	1,	1,
	glyph_5,	sign_color_location,	5,	1,	1,
	glyph_6,	sign_color_location,	6,	1,	1,
	glyph_7,	sign_color_location,	7,	1,	1,
	glyph_8,	sign_color_location,	8,	1,	1,
	glyph_9,	sign_color_location,	9,	1,	1,
	glyph_A,	sign_color_location,	10,	1,	1,
	glyph_B,	sign_color_location,	11,	1,	1,
	glyph_C,	sign_color_location,	12,	1,	1,
	glyph_D,	sign_color_location,	13,	1,	1,
	glyph_E,	sign_color_location,	14,	1,	1,
	glyph_F,	sign_color_location,	15,	1,	1,

	glyph_G,	sign_color_location,	0,	2,	1,
	glyph_H,	sign_color_location,	1,	2,	1,
	glyph_I,	sign_color_location,	2,	2,	1,
	glyph_J,	sign_color_location,	3,	2,	1,
	glyph_K,	sign_color_location,	4,	2,	1,
	glyph_L,	sign_color_location,	5,	2,	1,
	glyph_M,	sign_color_location,	6,	2,	1,
	glyph_N,	sign_color_location,	7,	2,	1,
	glyph_O,	sign_color_location,	8,	2,	1,
	glyph_P,	sign_color_location,	9,	2,	1,
	glyph_Q,	sign_color_location,	10,	2,	1,
	glyph_R,	sign_color_location,	11,	2,	1,
	glyph_S,	sign_color_location,	12,	2,	1,
	glyph_T,	sign_color_location,	13,	2,	1,
	glyph_U,	sign_color_location,	14,	2,	1,
	glyph_V,	sign_color_location,	15,	2,	1,

	glyph_W,	sign_color_location,	0,	3,	1,
	glyph_X,	sign_color_location,	1,	3,	1,
	glyph_Y,	sign_color_location,	2,	3,	1,
	glyph_Z,	sign_color_location,	3,	3,	1,
	glyph_0,	sign_color_yellow,		4,	3,	1,
	glyph_1,	sign_color_yellow,		5,	3,	1,
	glyph_2,	sign_color_yellow,		6,	3,	1,
	glyph_3,	sign_color_yellow,		7,	3,	1,
	glyph_4,	sign_color_yellow,		8,	3,	1,
	glyph_5,	sign_color_yellow,		9,	3,	1,
	glyph_6,	sign_color_yellow,		10,	3,	1,
	glyph_7,	sign_color_yellow,		11,	3,	1,
	glyph_8,	sign_color_yellow,		12,	3,	1,
	glyph_9,	sign_color_yellow,		13,	3,	1,
	glyph_A,	sign_color_yellow,		14,	3,	1,
	glyph_B,	sign_color_yellow,		15,	3,	1,

	glyph_C,	sign_color_yellow,		0,	4,	1,
	glyph_D,	sign_color_yellow,		1,	4,	1,
	glyph_E,	sign_color_yellow,		2,	4,	1,
	glyph_F,	sign_color_yellow,		3,	4,	1,
	glyph_G,	sign_color_yellow,		4,	4,	1,
	glyph_H,	sign_color_yellow,		5,	4,	1,
	glyph_I,	sign_color_yellow,		6,	4,	1,
	glyph_J,	sign_color_yellow,		7,	4,	1,
	glyph_K,	sign_color_yellow,		8,	4,	1,
	glyph_L,	sign_color_yellow,		9,	4,	1,
	glyph_M,	sign_color_yellow,		10,	4,	1,
	glyph_N,	sign_color_yellow,		11,	4,	1,
	glyph_O,	sign_color_yellow,		12,	4,	1,
	glyph_P,	sign_color_yellow,		13,	4,	1,
	glyph_Q,	sign_color_yellow,		14,	4,	1,
	glyph_R,	sign_color_yellow,		15,	4,	1,

	glyph_S,	sign_color_yellow,		0,	5,	1,
	glyph_T,	sign_color_yellow,		1,	5,	1,
	glyph_U,	sign_color_yellow,		2,	5,	1,
	glyph_V,	sign_color_yellow,		3,	5,	1,
	glyph_W,	sign_color_yellow,		4,	5,	1,
	glyph_X,	sign_color_yellow,		5,	5,	1,
	glyph_Y,	sign_color_yellow,		6,	5,	1,
	glyph_Z,	sign_color_yellow,		7,	5,	1,
	glyph_dash,	sign_color_yellow,		8,	5,	1,
	glyph_dot,	sign_color_yellow,		9,	5,	1,
	glyph_left,	sign_color_yellow,		10,	5,	1,
	glyph_right,sign_color_yellow,		11,	5,	1,
	glyph_up,	sign_color_yellow,		12,	5,	1,
	glyph_down,	sign_color_yellow,		13,	5,	1,
	glyph_leftdown,	sign_color_yellow,		14,	5,	1,
	glyph_rightdown,sign_color_yellow,		15,	5,	1,

	glyph_leftup,	sign_color_yellow,		0,	6,	1,
	glyph_rightup,	sign_color_yellow,		1,	6,	1,
	glyph_period,	sign_color_yellow,		2,	6,	1,
	glyph_comma,	sign_color_yellow,		3,	6,	1,
	glyph_slash,	sign_color_yellow,		4,	6,	1,
	glyph_r1,	sign_color_yellow,		5,	6,	1,
	glyph_r2,	sign_color_yellow,		6,	6,	1,
	glyph_r3,	sign_color_yellow,		7,	6,	1,
	glyph_no_entry,	sign_color_independent,		8,	6,	1,
	glyph_0,	sign_color_red,		9,	6,	1,
	glyph_1,	sign_color_red,		10,	6,	1,
	glyph_2,	sign_color_red,		11,	6,	1,
	glyph_3,	sign_color_red,		12,	6,	1,
	glyph_4,	sign_color_red,		13,	6,	1,
	glyph_5,	sign_color_red,		14,	6,	1,
	glyph_6,	sign_color_red,		15,	6,	1,

	glyph_7,	sign_color_red,		0,	7,	1,
	glyph_8,	sign_color_red,		1,	7,	1,
	glyph_9,	sign_color_red,		2,	7,	1,
	glyph_A,	sign_color_red,		3,	7,	1,
	glyph_B,	sign_color_red,		4,	7,	1,
	glyph_C,	sign_color_red,		5,	7,	1,
	glyph_D,	sign_color_red,		6,	7,	1,
	glyph_E,	sign_color_red,		7,	7,	1,
	glyph_F,	sign_color_red,		8,	7,	1,
	glyph_G,	sign_color_red,		9,	7,	1,
	glyph_H,	sign_color_red,		10,	7,	1,
	glyph_I,	sign_color_red,		11,	7,	1,
	glyph_J,	sign_color_red,		12,	7,	1,
	glyph_K,	sign_color_red,		13,	7,	1,
	glyph_L,	sign_color_red,		14,	7,	1,
	glyph_M,	sign_color_red,		15,	7,	1,

	glyph_N,	sign_color_red,		0,	8,	1,
	glyph_O,	sign_color_red,		1,	8,	1,
	glyph_P,	sign_color_red,		2,	8,	1,
	glyph_Q,	sign_color_red,		3,	8,	1,
	glyph_R,	sign_color_red,		4,	8,	1,
	glyph_S,	sign_color_red,		5,	8,	1,
	glyph_T,	sign_color_red,		6,	8,	1,
	glyph_U,	sign_color_red,		7,	8,	1,
	glyph_V,	sign_color_red,		8,	8,	1,
	glyph_W,	sign_color_red,		9,	8,	1,
	glyph_X,	sign_color_red,		10,	8,	1,
	glyph_Y,	sign_color_red,		11,	8,	1,
	glyph_Z,	sign_color_red,		12,	8,	1,
	glyph_dash,	sign_color_red,		13,	8,	1,
	glyph_dot,	sign_color_red,		14,	8,	1,
	glyph_left,	sign_color_red,		15,	8,	1,

	glyph_right,	sign_color_red,		0,	9,	1,
	glyph_up,		sign_color_red,		1,	9,	1,
	glyph_down,		sign_color_red,		2,	9,	1,
	glyph_leftdown,	sign_color_red,		3,	9,	1,
	glyph_rightdown,sign_color_red,		4,	9,	1,
	glyph_leftup,	sign_color_red,		5,	9,	1,
	glyph_rightup,	sign_color_red,		6,	9,	1,
	glyph_period,	sign_color_red,		7,	9,	1,
	glyph_comma,	sign_color_red,		8,	9,	1,
	glyph_slash,	sign_color_red,		9,	9,	1,
	glyph_r1,		sign_color_red,		10,	9,	1,
	glyph_r2,		sign_color_red,		11,	9,	1,
	glyph_r3,		sign_color_red,		12,	9,	1,
	glyph_space,	sign_color_yellow,	13,	9,	1,
	glyph_space,	sign_color_red,		14,	9,	1,
	glyph_separator,sign_color_location,15,	9,	1,
	
	glyph_separator,sign_color_yellow,	0,	10,	1,
	glyph_separator,sign_color_red,		1,	10,	1	
};

static const int k_tex_syms_size = sizeof(k_tex_syms) / sizeof(k_tex_syms[0]);

const glyph_tex_info * lookup_glyph(parser_glyph_t g, parser_color_t c)
{
	for(int i = 0; i < k_tex_syms_size; ++i)
	if(k_tex_syms[i].glyph == g &&
		k_tex_syms[i].color == c)
		return k_tex_syms+i;
	return NULL;
}

int sign_token::calc_width() const
{
	if(glyph == glyph_critical ||
		glyph == glyph_safety ||
		glyph == glyph_hazard)
	return 64;

	if(glyph == glyph_no_entry)
		return 32;
	
	return 24 + (has_left_border ? 4 :0) + (has_right_border ? 4 : 0);
}

static sign_token make_from_parser(const parser_glyph_info& g)
{
	sign_token t;
	t.color = g.glyph_color;
	t.glyph = g.glyph_name;
	return t;
}

bool	sign_data::from_code(const string& code)
{
	parser_in_info input(code);
	parser_out_info output;	
	
	ParserTaxiSign(input, output);

	if(!output.errors.empty())
		return false;
		
	front.clear();
	back.clear();
	
	::transform(
		output.out_sign.front.begin(),
		output.out_sign.front.end(),
		back_inserter(front),
		make_from_parser);

	::transform(
		output.out_sign.back.begin(),
		output.out_sign.back.end(),
		back_inserter(back),
		make_from_parser);
	
	recalc_borders();
	
	return true;
}

string	sign_data::to_code() const
{
	parser_color_t lc = sign_color_invalid;
	bool in_braces = false;
	int side_count = back.empty() ? 1 : 2;
	
	string out_text;
	
	for(int side = 0; side < side_count; ++side)
	{
		const vector<sign_token>& s(side ? back : front);
		
		for(vector<sign_token>::const_iterator t = s.begin(); t != s.end(); ++t)
		{
			if(lc != t->color && t->color != sign_color_independent)
			{
				if(in_braces)
					out_text += ",@";
				else
				{
					out_text += "{@";
					in_braces = true;
				}
				out_text += (char) t->color;
				lc = t->color;
			}
			
			string sn = short_name_for_glyph(t->glyph);
			string ln = parser_name_for_glyph(t->glyph);
			
			if(in_braces && t->glyph == glyph_comma)
				sn.clear();
			
			if(sn.empty())
			{
				if(in_braces)
					out_text += ",";
				else
				{
					out_text += "{";
					in_braces = true;
				}
				out_text += ln;
			}
			else
			{
				if(in_braces)
				{
					out_text += "}";
					in_braces = false;
				}
				out_text += sn;
					
			}
			
		}
		
		if(side_count == 2 && side == 0)
		{
			if(in_braces)
				out_text += ",@@";
			else
			{
				out_text += "{@@";
				in_braces = true;
			}
		}		
	}
	if(in_braces)
		out_text += "}";
	return out_text;
}

void	sign_data::recalc_borders()
{
	for(int side = 0; side < 2; ++side)
	{
		vector<sign_token>& s(side ? back : front);
		if(!s.empty())
		{
			s.front().has_left_border = (s.front().color == sign_color_independent ? 0 : 1);
			s.back().has_right_border = (s.back().color == sign_color_independent ? 0 : 1);
			
			for(int j = 1; j < s.size(); ++j)
			{
				sign_token& prev(s[j-1]);
				sign_token& next(s[j]);
				
				if(prev.color == next.color)
					prev.has_right_border = next.has_left_border = 0;
				else
				{
					prev.has_right_border = (prev.color == sign_color_independent ? 0 : 1);
					next.has_left_border  = (next.color == sign_color_independent ? 0 : 1);
				}
				
			}
		}
	}
}

int		sign_data::calc_width(int side)
{
	vector<sign_token>& s(side ? back : front);
	int total = 0;
	for(vector<sign_token>::iterator t = s.begin(); t != s.end(); ++t)
		total += t->calc_width();
	return total;
}

int		sign_data::left_offset(int side, int token)
{
	vector<sign_token>& s(side ? back : front);
	DebugAssert(token <= s.size());
	int p = 0;
	for(int i = 0; i < token; ++i)
		p += s[i].calc_width();
	return p;
}

int		sign_data::right_offset(int side, int token)
{
	vector<sign_token>& s(side ? back : front);
	DebugAssert(token < s.size());
	int p = 0;
	for(int i = 0; i <= token; ++i)
		p += s[i].calc_width();
	return p;
}

int		sign_data::find_token(int side, int offset)
{
	vector<sign_token>& s(side ? back : front);
	if(offset < 0) return -1;
	int idx = 0;
	while(idx < s.size())
	{
		int w = s[idx].calc_width();
		if(offset < w)
			return idx;
		offset -= w;
		++idx;
	}
	return idx;
}

int		sign_data::insert_point(int side, int offset)
{
	vector<sign_token>& s(side ? back : front);
	if(offset < 0) return 0;
	int idx = 0;
	while(idx < s.size())
	{
		int w = s[idx].calc_width();
		if(offset < w)
		{
			if (offset < (w/2))
				return idx;
			return idx + 1;
		}
		offset -= w;
		++idx;
	}
	return idx;
	
}


void	sign_data::insert_glyph(int side, int position, const sign_token& glyph)
{
	vector<sign_token>& s(side ? back : front);
	DebugAssert(position >= 0);
	DebugAssert(position <= s.size());
	s.insert(s.begin()+position,glyph);
	recalc_borders();
}

void	sign_data::delete_range(int side, int start, int end)
{
	vector<sign_token>& s(side ? back : front);
	DebugAssert(start <= end);
	DebugAssert(start >= 0);
	DebugAssert(end <= s.size());
	s.erase(s.begin()+start,s.begin()+end);
	recalc_borders();	
}

void	sign_edit::Erase(void)
{
	if(start != end)
	{
		data.delete_range(side, min(start, end),max(start, end));
		end = start = min(end, start);
	}
}

void	sign_edit::Insert(parser_glyph_t g, parser_color_t c)
{
	vector<sign_token>& s(side ? data.back : data.front);
	int low = min(start,end);
	int high = max(start,end);
	
	if(g == glyph_separator)      // check for various cases where we don't allow a separator to be placed
	{
		if(low < 1) 
			return;
		if(s[low-1].color != c)
			return;
		if(s[low-1].color != sign_color_red &&
			s[low-1].color != sign_color_yellow &&
			s[low-1].color != sign_color_location)
			return;
		if(high == s.size())
			return;
		if(high < s.size())
		{			
			if(s[low-1].color != s[high].color)
				return;
		}
	}	
	
	Erase();
	sign_token gl;
	gl.color = c;
	gl.glyph = g;
	gl.has_left_border=0;
	gl.has_right_border=0;
	data.insert_glyph(side, start, gl);
	start++;
	end++;
}

void	sign_edit::Moved(void)
{
	vector<sign_token>& s(side ? data.back : data.front);
	if(start < 0) start = 0;
	if(end < 0) end = 0;
	if(start > s.size()) start = s.size();
	if(end > s.size()) end = s.size();
	
	for(int i = max(start,end)-1; i >= 0; --i)
	{
		if(s[i].color != sign_color_independent)
		{
			color = s[i].color;
			return;
		}
	}
}
