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

#ifndef IPROPERTYOBJECT_H
#define IPROPERTYOBJECT_H

#include "IBase.h"

/*
	IPropertyObject - THEORY OF OPERATION

	This is a simple interface that lets client UI code "edit" an object by named properties, which are self-described in a format
	adequate for UI presentation.  The idea here is to describe the datamodel - not to spec UI.  At least, that's my rationalization.

*/


enum {
	prop_Int,
	prop_Double,
	prop_String,
	prop_FilePath,		// Returns as string
	prop_TaxiSign,		// Returns as string
	prop_RoadType,		// Returns as int, assigned in WED_RoadEdge and WED_CreateEdgeTool
	prop_Bool,			// Returns as int
	prop_Enum,			// Returns as int
	prop_EnumSet
};

typedef	map<int,pair<string, bool> >	PropertyDict_t;		// Maps integer enum value to (string name and true if selectable in the UI)

struct PropertyInfo_t {			// The initial values stay where a property doesn't set a member
	bool			can_delete = false;
	int				can_edit = 0;

	int				prop_kind = -1;	//See the anonymous enum at the top
	string			prop_name;	//Having a prop_name of "." will make this make WED not use this property
	int				digits = 0;
	int				decimals = 0;		// Used only for doubles
	const char *	units = "";         // unit name to display with property value. Up to 6 characters, and with 6 there is no zero at the end.
										// Can point into the object, so don't keep it.
	int				exclusive = 0;		// The exclusive flag forces an enum set to edit exactly one item at a time (with a fake "none" value shown to the user
										// if nothing is selected.  In other words, it makes an enum set act like an enum.
	int				synthetic = 0;		// A synthetic property is one built from other properties or other derived data.  It is not necessary
										// to copy it to clone the object.  Examples: length of a runwy (specified by end points), airport node line markings
										// (a sub-filter of all attributes) and taxiway lines (the union of all child line markings).
	int				domain = -1;		// used only for prop_kind = prop_Enum and prop_EnumSet
};

struct	PropertyVal_t {
	int			prop_kind = -1;	//See the anonymous enum at the top
	int			int_val = 0;
	string		string_val;
	double		double_val = 0.0;
	set<int>	set_val;
};

class IPropertyObject : public virtual IBase {
public:

	virtual	int			FindProperty(const char * in_prop) const=0;
	virtual int			CountProperties(void) const=0;
	virtual void		GetNthPropertyInfo(int n, PropertyInfo_t& info) const=0;
	virtual	void		GetNthPropertyDict(int n, PropertyDict_t& dict) const=0;	// Ben says: dictionary ops are broken out (and one vs all lookup are split too) for performance.
	virtual	void		GetNthPropertyDictItem(int n, int e, string& item) const=0;	// It may be slow to get all enums, so give the UI code a way to say if it needs this info.

	virtual void		GetNthProperty(int n, PropertyVal_t& val) const=0;
	virtual void		SetNthProperty(int n, const PropertyVal_t& val)=0;
	virtual void		DeleteNthProperty(int n)=0;
};

#endif /* IPROPERTYOBJECT_H */
