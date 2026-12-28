#ifndef WED_PropertyEdit_H
#define WED_PropertyEdit_H

#include "IPropertyObject.h"
#include <functional>

class	WED_Thing;

// Reading and writing the properties of things, by name. No UI in here, so the map's tool options and an inspector can use it too.

// One property of one object, as a user sees and edits it. For the length of one call: info.units can point into the object.
struct WED_PropertyCell {
	int				index = -1;			// in the object, now. Changes with its properties.
	PropertyInfo_t	info;
	PropertyVal_t	val;
	bool			can_edit = false;
	bool			inherited = false;	// Locked or Hidden: not set, but a parent is. Always so for rings of polygons.
};

bool	WED_ReadProperty(WED_Thing * t, const string& name, WED_PropertyCell& out);	// false if it has none, or hides it now
// "45.12 m", without spaces at the ends. Sets: joined with ", ", or "None". Texts are as they are stored. Nothing for yes/no.
string	WED_PropertyText(const IPropertyObject * t, const WED_PropertyCell& cell, bool with_unit);
void	WED_PropertyChoices(const IPropertyObject * t, const WED_PropertyCell& cell, PropertyDict_t& out);	// 0 is "None" for exclusive sets
bool	WED_SameValue(const PropertyVal_t& a, const PropertyVal_t& b);				// exactly, also for numbers
vector<string>	WED_PropertyNames(const vector<WED_Thing *>& things);				// "Name" first, then as they come. Without hidden and nameless ones.

// Both make a command of their own, so none may be open.
// One command "Change <name>", for those that have the property with this kind, may be edited, and have another value. False, and no undo
// step, if in the end nothing has another value.
// In a set, 0 stands for none, as in WED_PropertyChoices, and is left out: {0, a} is written as {a}. But what reads {0, a} already has that value and
// stays as it is; {a} gives all sides of such a taxiway the line. Then an exclusive property takes no set
// with more than one element, as there is no telling which one is meant. Nothing takes a set with a negative one, as a line of an unknown kind has.
// The name of a runway can ask, tell, and add a second step "Smart Runway Rename". The event loop of that runs with a command open, so a write that
// comes from in there does nothing and returns false. So false can also mean refused: ask WED_IsWriting() first, and never take false for saved.
// Use none of `things` afterwards without a new Fetch.
bool	WED_WriteProperty(const vector<WED_Thing *>& things, const string& name, const PropertyVal_t& val);
void	WED_DeleteProperty(WED_Thing * t, const string& name);						// a metadata key. Nothing while WED_IsWriting().

// true while WED_WriteProperty is on the stack. It can show a dialog, and for a runway's name it can be two commands. End no edit, close no
// editor and reset no model then: Qt still uses the editor after it.
bool	WED_IsWriting(void);
// Runs `then` once, when no write is on the stack any more: at once if there is none. For a view that got a message in the middle of one,
// also of one that another view has begun. A write need not end with a message, so don't wait for that. If the write ends with an exception, `then`
// never runs: keep what you have missed for your next message.
// first: before those that are waiting already. For what a user has typed, as others fill views again, and that closes their editors.
// Of two with it the later one runs first. That doesn't happen now: only the editor that had the focus asks for it, and there is one.
void	WED_AfterWriting(std::function<void(void)> then, bool first = false);

#endif
