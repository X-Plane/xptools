#ifndef WED_SignModel_H
#define WED_SignModel_H

#include "WED_Sign_Parser.h"

// Taxi signs without a user interface: what is on them, their code, and an edit of one. All sizes are in pixels of taxi_sign.png, where a sign is 32 high.

struct glyph_tex_info {			// where a glyph is in taxi_sign.png, in tiles of 32 x 32 from the top left
	parser_glyph_t	glyph;
	parser_color_t	color;
	int				x;
	int				y;
	int				width;
};

const glyph_tex_info * lookup_glyph(parser_glyph_t g, parser_color_t c);	// NULL if it isn't there. All legal ones are.

struct sign_token {
	parser_glyph_t	glyph;
	parser_color_t	color;
	int				has_left_border;
	int				has_right_border;
	
	int				calc_width() const;	// returns width in screen pixels
};

struct sign_data {
	vector<sign_token>	front;
	vector<sign_token>	back;

	bool	from_code(const string& code);
	string	to_code() const;
	void	recalc_borders();	// sets borders of each glyph as needed

	int		calc_width(int side); // width of whole sign in pixels
	int		left_offset(int side, int token);	// pixel of left side
	int		right_offset(int side, int token);	// pixel of left side
	int		find_token(int side, int offset);	// which token does a pixel fall in - tie goes to pixel on right
	int		insert_point(int side, int offset);
	
	void	insert_glyph(int side, int position, const sign_token& glyph);
	void	delete_range(int side, int start, int end);		

};

struct sign_edit {
	sign_data		data;
	int				side = 0, start = 0, end = 0;		// front or back, and the selection in it. end is where the caret is, and can be before start.
	parser_color_t	color = sign_color_yellow;

	void	Moved(void);								// call it after a change of side, start or end: puts them on the sign, and takes the color of what is before them
	void	Erase(void);								// the selection
	void	Insert(parser_glyph_t g, parser_color_t c);	// in place of the selection. Does nothing for a separator where none is allowed.
};

#endif /* WED_SignModel_H */
