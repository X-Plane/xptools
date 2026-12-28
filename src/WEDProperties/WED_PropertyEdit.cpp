#include "WED_PropertyEdit.h"
#include "IGIS.h"
#include "WED_Archive.h"
#include "WED_Entity.h"
#include "WED_ToolUtils.h"

#include <stdio.h>
#include <string.h>

static bool	IsShown(const PropertyInfo_t& info)		{ return !info.prop_name.empty() && info.prop_name[0] != '.'; }

bool	WED_ReadProperty(WED_Thing * t, const string& name, WED_PropertyCell& out)
{
	out = WED_PropertyCell();
	const int n = t->FindProperty(name.c_str());
	if (n == -1) return false;
	t->GetNthPropertyInfo(n, out.info);
	if (!IsShown(out.info)) return false;
	t->GetNthProperty(n, out.val);
	out.val.prop_kind = out.info.prop_kind;					// a metadata key doesn't set it
	out.index = n;
	out.can_edit = out.info.can_edit && t != WED_GetWorld(t->GetArchive()->GetResolver());

	const bool locked = name == "Locked";
	if (locked || name == "Hidden")
	{
		const bool ring = dynamic_cast<IGISPolygon *>(t->GetParent());
		if (ring) out.can_edit = false;						// the rings of a polygon must never be locked or hidden
		out.inherited = ring;
		if (!out.val.int_val)
			for (WED_Entity * e = dynamic_cast<WED_Entity *>(t->GetParent()); e && !out.inherited; e = dynamic_cast<WED_Entity *>(e->GetParent()))
				out.inherited = locked ? e->GetLocked() : e->GetHidden();
	}
	return true;
}

static string	Label(const IPropertyObject * t, const WED_PropertyCell& cell, int value)
{
	string label;
	if (value >= 0 || cell.info.prop_kind == prop_RoadType)	// else unknown, and most properties can't take that
		t->GetNthPropertyDictItem(cell.index, value, label);
	return label;
}

string	WED_PropertyText(const IPropertyObject * t, const WED_PropertyCell& cell, bool with_unit)
{
	switch (cell.info.prop_kind) {
	case prop_Int:
		return to_string(cell.val.int_val);
	case prop_Double:
		{
			char number[400];								// the largest one has 309 digits before the point
			snprintf(number, sizeof(number), "%.*f", cell.info.decimals, cell.val.double_val);
			const string unit(cell.info.units, strnlen(cell.info.units, 6));
			return with_unit && !unit.empty() ? string(number) + " " + unit : string(number);
		}
	case prop_String:
	case prop_TaxiSign:
	case prop_FilePath:
		return cell.val.string_val;
	case prop_Enum:
	case prop_RoadType:
		return Label(t, cell, cell.val.int_val);
	case prop_EnumSet:
		{
			string all;
			bool none = true;
			for (int value : cell.val.set_val)
			{
				if (value == 0) continue;					// some of the lines in it have none
				if (!none) all += ", ";
				all += Label(t, cell, value);
				none = false;
			}
			return none ? "None" : all;
		}
	}
	return string();
}

void	WED_PropertyChoices(const IPropertyObject * t, const WED_PropertyCell& cell, PropertyDict_t& out)
{
	out.clear();
	if (cell.info.prop_kind != prop_Enum && cell.info.prop_kind != prop_EnumSet && cell.info.prop_kind != prop_RoadType) return;
	t->GetNthPropertyDict(cell.index, out);
	if (cell.info.prop_kind == prop_EnumSet && cell.info.exclusive) out.insert(make_pair(0, make_pair(string("None"), true)));
}

bool	WED_SameValue(const PropertyVal_t& a, const PropertyVal_t& b)
{
	if (a.prop_kind != b.prop_kind) return false;
	switch (a.prop_kind) {
	case prop_Double:		return a.double_val == b.double_val;
	case prop_String:
	case prop_TaxiSign:
	case prop_FilePath:		return a.string_val == b.string_val;
	case prop_EnumSet:		return a.set_val == b.set_val;
	default:				return a.int_val == b.int_val;
	}
}

vector<string>	WED_PropertyNames(const vector<WED_Thing *>& things)
{
	vector<string> names;
	if (things.empty()) return names;
	set<string> known = { "Name" };
	names.push_back("Name");
	for (WED_Thing * t : things)
	{
		const int count = t->CountProperties();
		for (int n = 0; n < count; ++n)
		{
			PropertyInfo_t info;
			t->GetNthPropertyInfo(n, info);
			if (IsShown(info) && known.insert(info.prop_name).second) names.push_back(info.prop_name);
		}
	}
	return names;
}

// What to store of a set in this property. False if that can't be said.
static bool	CleanSet(const PropertyInfo_t& info, set<int>& values)
{
	if (!values.empty() && *values.begin() < 0) return false;
	values.erase(0);										// first: a taxiway with one line on some of its sides has this too
	return !info.exclusive || values.size() < 2;
}

bool	WED_WriteProperty(const vector<WED_Thing *>& things, const string& name, const PropertyVal_t& val)
{
	WED_Thing * started = nullptr;
	bool changed = false;
	for (WED_Thing * t : things)
	{
		WED_PropertyCell before, after;
		if (!WED_ReadProperty(t, name, before) || !before.can_edit || before.info.prop_kind != val.prop_kind) continue;
		PropertyVal_t wanted(val);
		if (val.prop_kind == prop_EnumSet && !CleanSet(before.info, wanted.set_val)) continue;
		if (WED_SameValue(before.val, val) || WED_SameValue(before.val, wanted)) continue;
		if (!started) (started = t)->StartCommand("Change " + name);
		t->SetNthProperty(before.index, wanted);
		// Not every value is taken as it is: a frequency is rounded, a surface that the library hasn't is refused
		if (!WED_ReadProperty(t, name, after) || !WED_SameValue(before.val, after.val)) changed = true;
	}
	if (!started) return false;
	if (changed)	started->CommitCommand();
	else			started->AbortCommand();				// an empty commit would count as a change of the document
	return changed;
}

void	WED_DeleteProperty(WED_Thing * t, const string& name)
{
	WED_PropertyCell cell;
	if (!WED_ReadProperty(t, name, cell) || !cell.info.can_delete) return;
	t->StartCommand("Delete Meta Data Key");
	t->DeleteNthProperty(cell.index);
	t->CommitCommand();
}
