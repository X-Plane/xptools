/*
 * Copyright (c) 2009, Laminar Research.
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

#include "WED_DSFImport.h"

#include "DSFLib.h"
#include "DSF2Text.h"
#include "PlatformUtils.h"
#include "FileUtils.h"
#include "STLUtils.h"
#include "ILibrarian.h"

#include "WED_AptIE.h"
#include "WED_EnumSystem.h"
#include "WED_GISUtils.h"
#include "WED_MetadataUpdate.h"

#include "WED_Airport.h"
#include "WED_DrapedOrthophoto.h"
#include "WED_ExclusionZone.h"
#include "WED_ExclusionPoly.h"
#include "WED_FacadePlacement.h"
#include "WED_FacadeRing.h"
#include "WED_FacadeNode.h"
#include "WED_ForestPlacement.h"
#include "WED_ForestRing.h"
#include "WED_Group.h"
#include "WED_StringPlacement.h"
#include "WED_AutogenPlacement.h"
#include "WED_AutogenNode.h"
#include "WED_LinePlacement.h"
#include "WED_ObjPlacement.h"
#include "WED_PolygonPlacement.h"
#include "WED_Ring.h"
#include "WED_TextureBezierNode.h"
#include "WED_TextureNode.h"
#include "WED_SimpleBezierBoundaryNode.h"
#include "WED_SimpleBoundaryNode.h"
#include "WED_LibraryMgr.h"
#if ROAD_EDITING
#include "WED_RoadNode.h"
#include "WED_RoadEdge.h"
#endif

#include <climits>
#include <cmath>
#include <limits>
#include <sstream>

#define NO_FOR 0
#define NO_FAC 0
#define NO_LIN 0
#define NO_STR 0
#define NO_POL 0
#define NO_OBJ 0
#define NO_NET !ROAD_EDITING
#define NO_EXC 0

static void debug_it(const vector<BezierPoint2>& pts)
{
	for(int n = 0; n < pts.size(); ++n)
		printf("%d) %lf,%lf (%lf,%lf/%lf,%lf)\n",
			n,
			pts[n].pt.x(),
			pts[n].pt.y(),
			pts[n].lo.x() - pts[n].pt.x(),
			pts[n].lo.y() - pts[n].pt.y(),
			pts[n].hi.x() - pts[n].pt.x(),
			pts[n].hi.y() - pts[n].pt.y());
}

static bool end_match(const string& str, const char suf[4])
{
	if(str.size() >= 4)
		return memcmp(str.c_str() + str.size() - 4, suf, 4) == 0;
	else
		return false;
}

enum dsf_import_category {
	dsf_cat_exclusion = 0,
	dsf_cat_objects,
	dsf_cat_facades,
	dsf_cat_forests,
	dsf_cat_lines,
	dsf_cat_strings,
	dsf_cat_autogen,
	dsf_cat_orthophoto,
	dsf_cat_draped_poly,
	dsf_cat_roads,
	dsf_cat_terrain,
	dsf_cat_terrain_fx,
	dsf_cat_pavement_fx,
	dsf_cat_DIM
};

static const char * k_dsf_cat_names[dsf_cat_DIM] = {
	"Exclusion Zones",
	"Objects",
	"Facades",
	"Forests",
	"Lines",
	"Strings",
	"Autogen",
	"Orthophotos",
	"Draped Polygons",
	"Roads",
	"Terrain",
	"Terrain FX",
	"Pavement FX"
};

//ToDo:mroe: partial DSF import implemented . By bound and category , checking the bounds for roadnets only yet
class	DSF_Importer {
public:

	DSF_Importer() : is_overlay(false), dsf_cat_filter(dsf_filter_all), filter_on(false) ,is_in_bounds(false),
		ring(NULL), poly(NULL), in_winding(false), want_uv(false), want_bezier(false), want_wall(false), autogen_rings(0), autogen_spelling(-1)
	{
		for(int n = 0; n < 7; ++n)
			req_level_obj[n] = req_level_agp[n] = req_level_fac[n] = -1;

		for(int n = 0; n < dsf_cat_DIM; ++n)
		{
			bucket_parents[n] = NULL;
			new_buckets[n] = false;
		}
	}

	int					req_level_obj[7];
	int					req_level_agp[7];
	int					req_level_fac[7];

	struct	tbl_entry {
		string				vpath;
		string				name;
		dsf_import_category	cat;

		tbl_entry(const char * c) : vpath(c)
		{
			size_t pos = vpath.find_last_of('/');
			if(pos == string::npos)
				name = vpath;
			else
				name = c + pos + 1;

			cat = dsf_cat_objects;
			if(vpath.find("/terrain_FX/") != string::npos)
				cat = dsf_cat_terrain_fx;
			else if(vpath.find("/pavement_FX/") != string::npos)
				cat = dsf_cat_pavement_fx;
		};
	};

	vector<tbl_entry>	obj_table;
	vector<tbl_entry>	pol_table;
	vector<string>		net_table;

	WED_Thing *			master_parent;
	WED_Thing *			bucket_parents[dsf_cat_DIM];
	bool				new_buckets[dsf_cat_DIM];
	WED_Archive *		archive;

	vector<BezierPoint2>pts,uvs;
	vector<int>			walls;
	WED_Thing *			ring;				// Lines and strings have no poly, they are the ring.
	WED_Thing *			poly;				// Both NULL: no polygon is open, or it is skipped.
	bool				in_winding;
	bool				want_uv;
	bool				want_bezier;
	bool				want_wall;
	int 				dsf_cat_filter;       // categories, e.g. .for, .obj
	vector<string>		dsf_AptID_filter;     // Airport ID's to import. empty string is off-airport, empty list everything
	vector<bool>		filter_table;     	  // Airport ID IDX defined in the DSF
	bool				filter_on;            // global switch to filter out by apt
	vector<Bbox2p>		cull_bounds;
	int					is_in_bounds;
	int					autogen_rings;
	int					autogen_spelling;
	bool 				is_overlay;
	bool				in_polygon = false;		// also in one that is skipped
	DSF_LeftOut			left_out;
	int					road_points = 0;		// without a road. They count only if no end of a road follows, else that road does.
	int					lost_points = 0, lost_rings = 0;	// of the open polygon. They count only if it stays.
	int					unknown_fill = 0;		// of the open polygon
	bool				unknown_wall = false;
	bool				bad_road = false, bad_polygon = false;	// The open one has a number that can't be right
	string				skipped;				// What to log about the open polygon, once its place is known
	int					line = 0;				// of the text, for the log. 0: a binary DSF
	int					road_line = 0, bad_line = 0, poly_line = 0;		// where the open one begins, and the road's first bad number
	int					stray_points = 0;		// outside of a polygon
	string				first_road_point, first_lost_point, first_stray_point;		// their places, for the log

	// Numbers that can't be right, also NaN: an item with one is left out. The limits are what a binary DSF can hold, or far from any real value.
	static bool InRange(double v, double low, double high)	{ return v >= low && v <= high; }
	static bool IsPlace(const double * c)		{ return InRange(c[0], -180, 180) && InRange(c[1], -90, 90); }
	static bool IsHandle(const double * c)		{ return InRange(c[0], -360, 360) && InRange(c[1], -180, 180); }
	static bool IsTexture(const double * c)		{ return InRange(c[0], -65535, 65535) && InRange(c[1], -65535, 65535); }
	static bool IsLevel(double level)			{ return InRange(level, -32768, 32767); }
	static bool IsRoadPoint(const double * c)	{ return IsPlace(c) && IsLevel(c[2]); }
	static bool IsRoadEnd(const double * c)		{ return IsRoadPoint(c) && InRange(c[3], 0, UINT_MAX); }

	// For the log, so that the file can be repaired. No place if that is what's wrong.
	static string Where(const double * c, int line)
	{
		char place[64] = "", number[32] = "";
		if(IsPlace(c))	snprintf(place, sizeof(place), " at %.6lf %.6lf", c[0], c[1]);
		if(line)		snprintf(number, sizeof(number), ", line %d", line);
		return string(place) + number;
	}
	static string Where(const Point2& p, int line)
	{
		const double c[] = { p.x(), p.y() };
		return Where(c, line);
	}

	static void DeleteTree(WED_Thing * t)
	{
		while(t->CountChildren())
			DeleteTree(t->GetNthChild(t->CountChildren() - 1));
		t->SetParent(NULL, 0);
		t->Delete();
	}

	// Not what the filter leaves out: a scenery is read once for each airport
	void CountLeftOut(int& count)
	{
		if(!filter_on) ++count;
	}

	bool isInBounds(const Segment2& in_seg)
	{
		for(const auto& b : cull_bounds )
		{
			if(b.contains(in_seg.p1) || b.contains(in_seg.p2)) return true;
		}
		return false;
	}

	bool isInBounds(const Point2& in_pnt)
	{
		for(const auto& b : cull_bounds )
		{
			if(b.contains(in_pnt)) return true;
		}
		return false;
	}

	bool isWanted(const Point2& in_pnt)
	{
		return cull_bounds.empty() || isInBounds(in_pnt);
	}

	WED_Thing * get_cat_parent(dsf_import_category cat)
	{
		if(bucket_parents[cat] == NULL)
		{
			if (auto g = master_parent->GetNamedChild(k_dsf_cat_names[cat]))
			{
				bucket_parents[cat] = g;
			}
			else
			{
				bucket_parents[cat] = WED_Group::CreateTyped(archive);
				new_buckets[cat] = true;
				bucket_parents[cat]->SetName(k_dsf_cat_names[cat]);

				int pos = master_parent->CountChildren();
				for (int i = cat - 1; i >= 0; i--)
				{
					if (auto g = master_parent->GetNamedChild(k_dsf_cat_names[i]))
					{
						pos = g->GetMyPosition() + 1;
						break;
					}
				}
				bucket_parents[cat]->SetParent(master_parent, pos);
			}
		}
		return bucket_parents[cat];
	}

	vector<WED_ExclusionZone *> accum_exclusions;

	vector<pair<Point2, int> >	accum_road;			// empty: no road is open
	pair<int, int>		accum_road_type;

#if !NO_NET
	typedef map<pair<int, int>, WED_RoadNode *> road_node_map_t;
	road_node_map_t road_nodes;
	unsigned int        road_start_ID;
#endif

	int GetShowForFacID(int id)
	{
		for(int l = 1; l <= 6; ++l)
		if(req_level_fac[l] != -1)
		if(req_level_fac[l] <= id)
			return l;
		return 6;
	}

	int GetShowForObjID(int id)
	{
		for(int l = 1; l <= 6; ++l)
		if(req_level_obj[l] != -1)
		if(req_level_obj[l] <= id)
			return l;
		return 6;
	}

	void handle_req_obj(const char * str)
	{
		int level, id;
		if(sscanf(str,"%d/%d",&level,&id) == 2 && level >= 0)
		for(int l = level; l <= 6; ++l)
		if(req_level_obj[l] == -1 || req_level_obj[l] > id)
			req_level_obj[l] = id;
	}

	void handle_req_agp(const char * str)
	{
		int level, id;
		if(sscanf(str,"%d/%d",&level,&id) == 2 && level >= 0)
		for(int l = level; l <= 6; ++l)
		if(req_level_agp[l] == -1 || req_level_agp[l] > id)
			req_level_agp[l] = id;
	}

	void handle_req_fac(const char * str)
	{
		int level, id;
		if(sscanf(str,"%d/%d",&level,&id) == 2 && level >= 0)
		for(int l = level; l <= 6; ++l)
		if(req_level_fac[l] == -1 || req_level_fac[l] > id)
			req_level_fac[l] = id;
	}

	void make_exclusion(const char * ex, int k)
	{
		Bbox2 b;
		Polygon2 p;
		int pos;
		const char * all = ex;

		bool good = sscanf(ex, "%lf/%lf/%lf/%lf%n", &b.p1.x_, &b.p1.y_, &b.p2.x_, &b.p2.y_, &pos) == 4;

		while (good && pos < strlen(ex) - 3)
		{
			double c[2];
			const bool more = ex[pos] == '/';		// else any text can follow
			ex += pos + 1;
			const bool point = sscanf(ex, "%lf/%lf%n", &c[0], &c[1], &pos) == 2;
			if(!point && !more) break;
			good = point && IsPlace(c);
			p.push_back({ c[0], c[1] });
		}
		const double c1[] = { b.p1.x_, b.p1.y_ }, c2[] = { b.p2.x_, b.p2.y_ };
		if(!good || !IsPlace(c1) || !IsPlace(c2) || p.size() == 1 || p.size() == 2)
		{
			LOG_MSG("E/DSFi Exclusion zone for %s that can't be right skipped%s: %s\n", ENUM_Desc(k), line ? (", line " + to_string(line)).c_str() : "", all);
			if(cull_bounds.empty())				// Import Roads only wants what is in its zones
				CountLeftOut(left_out.zones);
			return;
		}

		if(p.empty())
		{
			for(const auto& z : accum_exclusions)
			{
				Bbox2 b_new;
				z->GetMin()->GetLocation(gis_Geo, b_new.p1);
				z->GetMax()->GetLocation(gis_Geo, b_new.p2);
				if(b_new == b)
				{
					set<int> s;
					z->GetExclusions(s);
					s.insert(k);
					z->SetExclusions(s);
					return;
				}
			}

			auto z = CreateEntity<WED_ExclusionZone>(archive, get_cat_parent(dsf_cat_exclusion), 
				get_cat_parent(dsf_cat_exclusion)->CountChildren(), "Exclusion Zone");
			set<int> s;
			s.insert(k);
			z->SetExclusions(s);

			auto p1 = CreateEntity<WED_SimpleBoundaryNode>(archive, z, 0, "e1");
			auto p2 = CreateEntity<WED_SimpleBoundaryNode>(archive, z, 1, "e2");

			p1->SetLocation(gis_Geo,b.p1);
			p2->SetLocation(gis_Geo,b.p2);

			accum_exclusions.push_back(z);
		}
		else
		{
			// todo collocate identical exclusions

			auto z = CreateEntity<WED_ExclusionPoly>(archive, get_cat_parent(dsf_cat_exclusion),
				get_cat_parent(dsf_cat_exclusion)->CountChildren(), "Exclusion Poly");
			set<int> s;
			s.insert(k);
			z->SetExclusions(s);
			
			auto r = CreateEntity<WED_Ring>(archive, z, 0, "Outer Ring");

			int i = 0;
			for (const auto& pt : p)
			{
				char tmp[16];
				snprintf(tmp, 16, "Node %d", i);
				auto node = CreateEntity<WED_SimpleBoundaryNode>(archive, r, i, tmp);
				node->SetLocation(gis_Geo, p[i]);
				i++;
			}
		}
	}

	static bool NextPass(int finished_pass_index, void * inRef)
	{
		return true;
	}

	static int	AcceptTerrainDef(const char * inPartialPath, void * inRef)
	{
		return 1;
	}

	static int	AcceptObjectDef(const char * inPartialPath, void * inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		me->obj_table.push_back(inPartialPath);
		return 1;
	}

	static int	AcceptPolygonDef(const char * inPartialPath, void * inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		me->pol_table.push_back(inPartialPath);
		return 1;
	}

	static int	AcceptNetworkDef(const char * inPartialPath, void * inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		me->net_table.push_back(inPartialPath);
		return 1;
	}

	static int AcceptRasterDef(const char * inPartalPath, void * inRef)
	{
		LOG_MSG("I/DSFi Raster %s not imported, WED has no use for it\n", inPartalPath);
		return 1;
	}

	static void	AcceptProperty(const char * inProp, const char * inValue, void * inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;

		if     (strcmp(inProp, "sim/require_object") == 0)	me->handle_req_obj(inValue);
		else if(strcmp(inProp, "sim/require_agpoint") == 0)	me->handle_req_agp(inValue);
		else if(strcmp(inProp, "sim/require_facade") == 0)	me->handle_req_fac(inValue);
		else if(strcmp(inProp, "sim/filter/aptid") == 0)
		{
			me->filter_table.push_back(me->dsf_AptID_filter.size() > 0);
			for (auto& f : me->dsf_AptID_filter)
				if (f == inValue)
				{
					me->filter_table.back() = false;
					break;
				}
		}
#if !NO_EXC
		else if(strcmp(inProp, "sim/exclude_obj") == 0)	me->make_exclusion(inValue, exclude_Obj);
		else if(strcmp(inProp, "sim/exclude_fac") == 0)	me->make_exclusion(inValue, exclude_Fac);
		else if(strcmp(inProp, "sim/exclude_for") == 0)	me->make_exclusion(inValue, exclude_For);
		else if(strcmp(inProp, "sim/exclude_bch") == 0)	me->make_exclusion(inValue, exclude_Bch);
		else if(strcmp(inProp, "sim/exclude_net") == 0)	me->make_exclusion(inValue, exclude_Net);
		else if(strcmp(inProp, "sim/exclude_lin") == 0)	me->make_exclusion(inValue, exclude_Lin);
		else if(strcmp(inProp, "sim/exclude_pol") == 0)	me->make_exclusion(inValue, exclude_Pol);
		else if(strcmp(inProp, "sim/exclude_str") == 0)	me->make_exclusion(inValue, exclude_Str);
#endif
		if(strcmp(inProp, "sim/overlay") == 0 && atoi(inValue) == 1)
			me->is_overlay = true;
	}

	static void	BeginPatch(
					unsigned int	inTerrainType,
					double 			inNearLOD,
					double 			inFarLOD,
					unsigned char	inFlags,
					int				inCoordDepth,
					void *			inRef)
	{
	}

	static void	BeginPrimitive(
					int				inType,
					void *			inRef)
	{
	}

	static void	AddPatchVertex(
					double			inCoordinates[],
					void *			inRef)
	{
	}

	static void	EndPrimitive(
					void *			inRef)
	{
	}

	static void	EndPatch(
					void *			inRef)
	{
	}

	static void	AddObjectWithMode(
					unsigned int	inObjectType,
					double			inCoordinates[4],
					obj_elev_mode	inMode,
					void *			inRef)
	{
#if !NO_OBJ
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(me->dsf_cat_filter & dsf_filter_objects && !me->filter_on)
		{
			if(inObjectType >= me->obj_table.size())			// neither DSFLib nor the reader of the text checks it
			{
				LOG_MSG("E/DSFi Object of undefined type %u skipped%s\n", inObjectType, Where(inCoordinates, me->line).c_str());
				me->CountLeftOut(me->left_out.objects);
				return;
			}
			if(!IsPlace(inCoordinates) || !InRange(inCoordinates[2], -1e6, 1e6) || (inMode != obj_ModeDraped && !InRange(inCoordinates[3], -100000, 100000)))
			{
				LOG_MSG("E/DSFi Object %s with a bad number skipped%s\n", me->obj_table[inObjectType].name.c_str(), Where(inCoordinates, me->line).c_str());
				me->CountLeftOut(me->left_out.objects);
				return;
			}
			auto cat = me->obj_table[inObjectType].cat;
			auto obj = CreateEntity<WED_ObjPlacement>(me->archive, me->get_cat_parent(cat),
				me->get_cat_parent(cat)->CountChildren(), me->obj_table[inObjectType].name.c_str());
			obj->SetResource(me->obj_table[inObjectType].vpath);
			obj->SetLocation(gis_Geo,Point2(inCoordinates[0],inCoordinates[1]));
			if (inMode == obj_ModeDraped)
				obj->SetDefaultMSL();
			else
				obj->SetCustomMSL(inCoordinates[3], inMode == obj_ModeAGL);
//			static_cast<WED_GISPoint_Heading*>(obj)->WED_GISPoint_Heading::SetHeading(inCoordinates[2]); // avoid loading .obj definition to check for fixed heading flag
			double heading = inCoordinates[2];
			if(!InRange(heading, 0, 360)) heading -= 360 * floor(heading / 360);
			obj->WED_GISPoint_Heading::SetHeading(heading); // avoid loading .obj definition to check for fixed heading flag
			obj->SetShowLevel(me->GetShowForObjID(inObjectType));
		}
#endif
	}

	string RoadName(void)						// of the open one, "" if its type is undefined
	{
		return (unsigned int) accum_road_type.first < net_table.size() ? " " + net_table[accum_road_type.first] : string();
	}

	void DropOpenRoad(void)
	{
		if(accum_road.empty()) return;
		LOG_MSG("E/DSFi Road%s without an end skipped%s\n", RoadName().c_str(), Where(accum_road[0].first, road_line).c_str());
		for(const auto& pt : accum_road)
			if(isWanted(pt.first))
			{
				CountLeftOut(left_out.roads);
				break;
			}
		accum_road.clear();
	}

	void CountRoadPoints(void)
	{
		if(road_points)
			LOG_MSG("E/DSFi %d points outside of a road skipped, the first%s\n", road_points, first_road_point.c_str());
		left_out.points += road_points;
		road_points = 0;
	}

	void AddRoadPoint(const double * c)
	{
		if(!bad_road && !IsRoadPoint(c))
		{
			bad_road = true;
			bad_line = line;
		}
		// Rounded, as all whole numbers from a DSF: a level of 1 can be decoded as 0.99999999999999822
		accum_road.push_back(make_pair(Point2(c[0], c[1]), IsLevel(c[2]) ? int(lround(c[2])) : 0));
	}

	static void	BeginSegment(
					unsigned int	inNetworkType,
					unsigned int	inNetworkSubtype,
					double			inCoordinates[],
					bool			inCurved,
					void *			inRef)
	{
#if !NO_NET
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(me->dsf_cat_filter & dsf_filter_roads && !me->filter_on)
		{
			me->DropOpenRoad();
			me->CountRoadPoints();
			me->bad_road = !IsRoadEnd(inCoordinates) || inNetworkSubtype > 255;	// a DSF has 8 bits for it, and its writer asserts above that
			me->road_line = me->bad_line = me->line;
			me->road_start_ID = me->bad_road ? 0 : (unsigned int) llround(inCoordinates[3]);
			me->accum_road_type = make_pair(inNetworkType, inNetworkSubtype);
			me->AddRoadPoint(inCoordinates);
		}
#endif
	}

	static void	AddSegmentShapePoint(
					double			inCoordinates[],
					bool			inCurved,
					void *			inRef)
	{
#if !NO_NET
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(!me->accum_road.empty())
			me->AddRoadPoint(inCoordinates);
		else if(me->dsf_cat_filter & dsf_filter_roads && me->isWanted(Point2(inCoordinates[0], inCoordinates[1])))
		{
			if(!me->road_points) me->first_road_point = Where(inCoordinates, me->line);
			me->CountLeftOut(me->road_points);
		}
#endif
	}

	static void	EndSegment(
					double			inCoordinates[],
					bool			inCurved,
					void *			inRef)
	{
#if !NO_NET
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(!(me->dsf_cat_filter & dsf_filter_roads) || me->filter_on) return;
		if(me->accum_road.empty())
		{
			LOG_MSG("E/DSFi Road without its start skipped%s\n", Where(inCoordinates, me->line).c_str());
			if(me->road_points || me->isWanted(Point2(inCoordinates[0], inCoordinates[1])))
				me->CountLeftOut(me->left_out.roads);
			me->road_points = 0;
			return;
		}

		if (!me->cull_bounds.empty())
		{
			bool is_excluded = me->isInBounds(Point2(inCoordinates[0], inCoordinates[1]));
			for (const auto& pt : me->accum_road)
			{
				if(is_excluded)
					break;
				is_excluded |= me->isInBounds(pt.first);
			}
			if (!is_excluded)
			{
				me->accum_road.clear();
				return;
			}
		}
		if((unsigned int) me->accum_road_type.first >= me->net_table.size())
		{
			LOG_MSG("E/DSFi Road of undefined type %d skipped%s\n", me->accum_road_type.first, Where(me->accum_road[0].first, me->road_line).c_str());
			me->CountLeftOut(me->left_out.roads);
			me->accum_road.clear();
			return;
		}
		if(me->bad_road || !IsRoadEnd(inCoordinates))
		{
			LOG_MSG("E/DSFi Road%s with a bad number skipped%s\n", me->RoadName().c_str(), Where(me->accum_road[0].first, me->bad_road ? me->bad_line : me->line).c_str());
			me->CountLeftOut(me->left_out.roads);
			me->accum_road.clear();
			return;
		}

		unsigned int inNetworkType = me->accum_road_type.first;
		unsigned int inStartNodeID = me->road_start_ID;

		road_node_map_t::iterator sn = me->road_nodes.find(make_pair(inNetworkType, inStartNodeID));
		WED_RoadNode * road_start;
		if(sn == me->road_nodes.end())
		{
			auto start_node = CreateEntity<WED_RoadNode>(me->archive, me->get_cat_parent(dsf_cat_roads),
				me->get_cat_parent(dsf_cat_roads)->CountChildren(), to_string(inStartNodeID).c_str());
			start_node->SetLocation(gis_Geo, Point2(me->accum_road[0].first));
			me->road_nodes[make_pair(inNetworkType, inStartNodeID)] = start_node;
			road_start = start_node;
		}
		else
			road_start = sn->second;

		unsigned int inEndNodeID = llround(inCoordinates[3]);
		road_node_map_t::iterator en = me->road_nodes.find(make_pair(me->accum_road_type.first, inEndNodeID));
		WED_RoadNode * road_end;
		if(en == me->road_nodes.end())
		{
			auto end_node = CreateEntity<WED_RoadNode>(me->archive, me->get_cat_parent(dsf_cat_roads),
				me->get_cat_parent(dsf_cat_roads)->CountChildren(), to_string(inEndNodeID).c_str());
			end_node->SetLocation(gis_Geo, Point2(inCoordinates[0], inCoordinates[1]));
			me->road_nodes[make_pair(me->accum_road_type.first, inEndNodeID)] = end_node;
			road_end = end_node;
		}
		else
			road_end = en->second;

		me->accum_road.push_back(make_pair(Point2(inCoordinates[0], inCoordinates[1]), int(lround(inCoordinates[2]))));

		DebugAssert(me->accum_road.size() > 1);

		int start_level = me->accum_road[0].second;
		int end_level = lround(inCoordinates[2]);
		int curr_level = start_level;
		me->accum_road.front().second = 0;
		me->accum_road.back().second = 0;

		int last = me->accum_road.size()-1;
		int s = 0;
		int side = 0;

		auto edge = CreateEntity<WED_RoadEdge>(me->archive, me->get_cat_parent(dsf_cat_roads), 
			me->get_cat_parent(dsf_cat_roads)->CountChildren());
		edge->SetResource(me->net_table[me->accum_road_type.first]);
		edge->SetSubtype(me->accum_road_type.second);
		edge->SetStartLayer(start_level);
		edge->SetEndLayer(end_level);
		edge->AddSource(road_start, 0);
		edge->AddSource(road_end, 1);				// before the first curve: SetSideBezier looks at both ends

		while(s < last)
		{
			int n = s+1;
			while(n < me->accum_road.size() && me->accum_road[n].second == 1)
				++n;
			DebugAssert(n <= last);
			int span = n - s;
			DebugAssert(span > 0);
			DebugAssert(span < 4);
			if(n != last)
			{
				WED_SimpleBezierBoundaryNode * shape_node = WED_SimpleBezierBoundaryNode::CreateTyped(me->archive);
				shape_node->SetName("shape point");
				shape_node->SetParent(edge,edge->CountChildren());
			}

			if(span == 1)
			{
				Segment2 path(me->accum_road[s].first, me->accum_road[n].first);
				edge->SetSide(gis_Geo, path, side);
			}
			else if(span == 2)
			{
				Point2 p1 = me->accum_road[s].first;
				Point2 p2 = me->accum_road[s+2].first;
				Point2	c = me->accum_road[s+1].first;

				Point2 c1 = Point2(
								p1.x() + (c.x() - p1.x()) * 2.0 / 3.0,
								p1.y() + (c.y() - p1.y()) * 2.0 / 3.0);
				Point2 c2 = Point2(
								p2.x() + (c.x() - p2.x()) * 2.0 / 3.0,
								p2.y() + (c.y() - p2.y()) * 2.0 / 3.0);

				Bezier2 path(p1,c1,c2,p2);
				edge->SetSideBezier(gis_Geo, path, side);
			}
			else if(span == 3)
			{
				Bezier2 path(me->accum_road[s].first,
							me->accum_road[s+1].first,
							me->accum_road[s+2].first,
							me->accum_road[s+3].first);
				edge->SetSideBezier(gis_Geo, path, side);
			}

			++side;
			s = n;
		}

		me->accum_road.clear();
#endif
	}

	static void	BeginPolygon(
					unsigned int	inPolygonType,
					unsigned short	inParam,
					int				inCoordDepth,
					void *			inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		EndPolygon(inRef);						// of one without an end
		me->in_polygon = true;
		me->poly_line = me->line;
		me->want_uv = false;
		me->want_wall = false;
		me->want_bezier = false;
		me->autogen_rings = 0;
		me->autogen_spelling = -1;
		me->lost_points = me->lost_rings = me->unknown_fill = 0;
		me->unknown_wall = false;
		me->bad_polygon = false;

		if(inPolygonType >= me->pol_table.size())				// without ring and poly its points are skipped
		{
			me->skipped = "Polygon of undefined type " + to_string(inPolygonType) + " skipped";
			if(me->cull_bounds.empty())			// else it is unknown if it was wanted
				me->CountLeftOut(me->left_out.polygons);
			return;
		}
		string r  = me->pol_table[inPolygonType].vpath;
		dsf_import_category cat = dsf_cat_objects;

		me->is_in_bounds = me->cull_bounds.empty();

#if !NO_FAC
		if( me->dsf_cat_filter & dsf_filter_facades && !me->filter_on && end_match(r,".fac" ))
		{
			// Ben says: .fac must be 2-coord for v9.  But...maybe for v10 we allow curved facades?
			me->want_bezier=(inCoordDepth >= 4);
			me->want_wall = (inCoordDepth == 3 || inCoordDepth == 5);
			WED_FacadePlacement * fac = WED_FacadePlacement::CreateTyped(me->archive);
			fac->SetCustomWalls(me->want_wall);
			me->poly = fac;
			me->ring = NULL;
			fac->SetHeight(inParam);
			fac->SetResource(r);
			fac->SetShowLevel(me->GetShowForFacID(inPolygonType));
			cat = dsf_cat_facades;
		}
#endif

#if !NO_FOR
		else if(me->dsf_cat_filter & dsf_filter_forests && !me->filter_on && end_match(r,".for"))
		{
			me->want_bezier=false;
			WED_ForestPlacement * forst = WED_ForestPlacement::CreateTyped(me->archive);
			me->poly = forst;
			me->ring = NULL;
			forst->SetDensity((inParam % 256) / 255.0);
			if(ENUM_Import(ForestFill, inParam / 256) != -1)
				forst->SetFillMode(inParam / 256);
			else								// WED couldn't save it. It stays an area.
				me->unknown_fill = inParam / 256;
			forst->SetResource(r);
			cat = dsf_cat_forests;
		}
#endif

#if !NO_LIN
		else if( me->dsf_cat_filter & dsf_filter_lines && !me->filter_on && end_match(r,".lin"))
		{
			me->want_bezier=inCoordDepth == 4;
			WED_LinePlacement * lin = WED_LinePlacement::CreateTyped(me->archive);
			me->poly = NULL;
			me->ring = lin;
			lin->SetClosed(inParam);
			lin->SetResource(r);
			cat = dsf_cat_lines;
		}
#endif

#if !NO_STR
		else if(me->dsf_cat_filter & dsf_filter_strings && !me->filter_on && end_match(r,".str"))
		{
			me->want_bezier=inCoordDepth == 4;
			WED_StringPlacement * str = WED_StringPlacement::CreateTyped(me->archive);
			me->poly = NULL;
			me->ring = str;
			str->SetSpacing(inParam);
			str->SetResource(r);
			cat = dsf_cat_strings;
		}
#endif

#if !NO_AG
		else if(me->dsf_cat_filter & dsf_filter_autogen && !me->filter_on && (end_match(r, ".ags") || end_match(r, ".agb")))
		{
			me->want_bezier=false;
			WED_AutogenPlacement * ags = WED_AutogenPlacement::CreateTyped(me->archive);
			me->poly = ags;
			me->ring = NULL;
			ags->SetResource(r);
			ags->SetHeight(((inParam >> 8) & 255) * 4);
			if(ags->IsAGBlock())
			{
				me->autogen_rings = -1;
				ags->SetSpelling(inParam & 255);
			}
			else
				me->autogen_rings = inParam & 255;
			cat = dsf_cat_autogen;
		}
#endif

#if !NO_POL
		else if(me->dsf_cat_filter & dsf_filter_draped_poly && !me->filter_on && (end_match(r,".pol") || end_match(r,".agb")))
		{
			me->want_uv=inParam == 65535;
			if(me->want_uv && inCoordDepth < 4)
			{
				me->skipped = "Textured polygon without texture coordinates skipped";
				me->CountLeftOut(me->left_out.polygons);
				return;
			}
			me->want_bezier=me->want_uv ? (inCoordDepth == 8) : (inCoordDepth == 4);
			std::replace(r.begin(), r.end(), '\\', '/');  // DSF created with older windows WED used backslash for local orthophoto paths
			if(me->want_uv)
			{
				WED_DrapedOrthophoto * orth = WED_DrapedOrthophoto::CreateTyped(me->archive);
				me->poly = orth;
				orth->SetResource(r);
				cat = dsf_cat_orthophoto;
			}
			else
			{
				WED_PolygonPlacement * pol = WED_PolygonPlacement::CreateTyped(me->archive);
				me->poly = pol;

				if (WED_LibraryMgr::CheckFlattenPolygon(r))
					pol->SetHeading(inParam);
				else
					pol->SetHeading( 1.0/128.0 * (int) (inParam / 360) + inParam % 360 );

				pol->SetResource(r);
				cat = dsf_cat_draped_poly;
			}
			me->ring = NULL;
		}
#endif
		if(me->pol_table[inPolygonType].cat != dsf_cat_objects)
			cat = me->pol_table[inPolygonType].cat;

		if(me->poly)
		{
			me->poly->SetParent(me->get_cat_parent(cat),me->get_cat_parent(cat)->CountChildren());
			me->poly->SetName(me->pol_table[inPolygonType].name);
		}
		if(me->ring)
		{
			me->ring->SetParent(me->get_cat_parent(cat),me->get_cat_parent(cat)->CountChildren());
			me->ring->SetName(me->pol_table[inPolygonType].name);
		}
	}

	static void	BeginPolygonWinding(
					void *			inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(me->poly == NULL && me->ring == NULL)
			return;
		EndPolygonWinding(inRef);				// of one without an end
		me->in_winding = true;
		me->pts.clear();
		me->walls.clear();
		me->uvs.clear();
		if(me->poly != NULL)
		{
			if(me->poly->GetClass() == WED_ForestPlacement::sClass)
				me->ring = WED_ForestRing::CreateTyped(me->archive);
			else if(me->poly->GetClass() == WED_FacadePlacement::sClass)
				me->ring = WED_FacadeRing::CreateTyped(me->archive);
			else
				me->ring = WED_Ring::CreateTyped(me->archive);
			me->ring->SetParent(me->poly,me->poly->CountChildren());
			me->ring->SetName("Ring");
		}
	}

	static int	WallFromDSF(double wall)		// -1 for all that no int can hold, also for NaN
	{
		return wall > -0.5 && wall < 65535.5 ? int(lround(wall)) : -1;
	}

	void LogSkipped(const double * at)			// at: its first point, NULL if there was none
	{
		if(skipped.empty()) return;
		const double nowhere[] = { NAN, NAN };
		LOG_MSG("E/DSFi %s%s%s\n", skipped.c_str(), Where(at ? at : nowhere, poly_line).c_str(), at ? "" : ", it has no points");
		skipped.clear();
	}

	bool IsPolygonPoint(const double * c)
	{
		if(!IsPlace(c)) return false;			// a wall can be wrong, see WallFromDSF
		if(want_wall)	return !want_bezier || IsHandle(c+3);
		if(want_uv)		return want_bezier ? IsHandle(c+2) && IsTexture(c+4) && IsTexture(c+6) : IsTexture(c+2);
		return !want_bezier || IsHandle(c+2);
	}

	static void	AddPolygonPoint(
					double *		inCoordinates,
					void *			inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		me->LogSkipped(inCoordinates);
		if(!me->in_winding)
		{
			if(me->poly || me->ring)
			{
				if(!me->lost_points) me->first_lost_point = Where(inCoordinates, me->line);
				++me->lost_points;
			}
			else if(!me->in_polygon && me->cull_bounds.empty())		// else it is one of a polygon that is skipped
			{
				if(!me->stray_points) me->first_stray_point = Where(inCoordinates, me->line);
				me->CountLeftOut(me->stray_points);
			}
			return;
		}
		if(!me->IsPolygonPoint(inCoordinates))
		{
			string name;
			(me->poly ? me->poly : me->ring)->GetName(name);
			LOG_MSG("E/DSFi Polygon %s with a bad number skipped%s\n", name.c_str(), Where(inCoordinates, me->line).c_str());
			me->bad_polygon = true;
			return;
		}
		if(me->want_wall && me->want_bezier)
		{
			BezierPoint2	p;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.hi.x_ = inCoordinates[3];
			p.hi.y_ = inCoordinates[4];
			p.lo = p.pt + Vector2(p.hi, p.pt);
			me->pts.push_back(p);
			me->walls.push_back(WallFromDSF(inCoordinates[2]));
		}
		else if(me->want_wall)
		{
			BezierPoint2	p;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.lo = p.hi = p.pt;
			me->pts.push_back(p);
			me->walls.push_back(WallFromDSF(inCoordinates[2]));
		}
		else if(me->want_uv && me->want_bezier)
		{
			BezierPoint2	p, u;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.hi.x_ = inCoordinates[2];
			p.hi.y_ = inCoordinates[3];
			p.lo = p.pt + Vector2(p.hi, p.pt);

			u.pt.x_ = inCoordinates[4];
			u.pt.y_ = inCoordinates[5];
			u.hi.x_ = inCoordinates[6];
			u.hi.y_ = inCoordinates[7];
			u.lo = u.pt + Vector2(u.hi, u.pt);

			me->pts.push_back(p);
			me->uvs.push_back(u);
		}
		else if (me->want_uv)
		{
			BezierPoint2	p, u;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.lo = p.hi = p.pt;

			u.pt.x_ = inCoordinates[2];
			u.pt.y_ = inCoordinates[3];
			u.lo = u.hi = u.pt;
			me->pts.push_back(p);
			me->uvs.push_back(u);
		}
		else if (me->want_bezier)
		{
			BezierPoint2	p;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.hi.x_ = inCoordinates[2];
			p.hi.y_ = inCoordinates[3];
			p.lo = p.pt + Vector2(p.hi, p.pt);
			me->pts.push_back(p);
		}
		else
		{
			BezierPoint2	p;
			p.pt.x_ = inCoordinates[0];
			p.pt.y_ = inCoordinates[1];
			p.lo = p.hi = p.pt;
			me->pts.push_back(p);
		}

		if(!me->is_in_bounds)
		{
			Point2 p;
			p.x_ = inCoordinates[0];
			p.y_ = inCoordinates[1];
			me->is_in_bounds = me->isInBounds(p);
		}
	}

	void LogLostRing(const Point2& p)
	{
		string name;
		(poly ? poly : ring)->GetName(name);
		LOG_MSG("E/DSFi Ring with only one point skipped%s, polygon %s%s\n", Where(p, 0).c_str(), name.c_str(), poly_line ? (", line " + to_string(poly_line)).c_str() : "");
		++lost_rings;
	}

	static void	EndPolygonWinding(
					void *			inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;

		if(!me->in_winding)
			return;
		me->in_winding = false;
		if(me->bad_polygon)						// EndPolygon deletes it
			return;

		if(me->want_bezier)
		{
			vector<BezierPoint2>	pc, uc;
			vector<int>				wc;
//			debug_it(me->pts);
//			debug_it(me->uvs);

			// Points at the same place become one. Its wall and texture coordinates are found by the place too: their own values
			// can be the same for different points.
			for(size_t s = 0, e; s < me->pts.size(); s = e)
			{
				for(e = s + 1; e < me->pts.size() && me->pts[e].pt == me->pts[s].pt; ++e) { }
				BezierPointSeqFromTriple(me->pts.begin() + s, me->pts.begin() + e, back_inserter(pc));
				if(me->want_wall)
					wc.push_back(me->walls[s]);
				if(me->want_uv)
				{
					uc.push_back(me->uvs[s]);
					uc.back().hi = me->uvs[e-1].hi;
				}
			}
			me->pts.swap(pc);
			me->walls.swap(wc);
			me->uvs.swap(uc);

			if(me->pts.size() > 1 && me->pts.front().pt == me->pts.back().pt)
			{
				me->pts.front().lo = me->pts.back().lo;
				me->pts.pop_back();
				if(me->want_uv)
				{
					me->uvs.front().lo = me->uvs.back().lo;
					me->uvs.pop_back();
				}

				WED_StringPlacement * str = dynamic_cast<WED_StringPlacement*>(me->ring);
				if(str)
					str->SetClosed(1);
			}

//			debug_it(me->pts);
//			debug_it(me->uvs);

		}

		// WED_Repair would delete a ring of one point when the document is opened again. In autogen it can be a part of a ring, see EndPolygon.
		if(me->pts.empty() || (me->pts.size() == 1 && !(me->poly && me->poly->GetClass() == WED_AutogenPlacement::sClass)))
		{
			if(!me->pts.empty())				// DSFLib leaves empty ones out too when it writes
				me->LogLostRing(me->pts[0].pt);
			if(me->poly != NULL)
			{
				me->ring->SetParent(NULL, 0);
				me->ring->Delete();
				me->ring = NULL;
			}
			return;
		}

		int i = me->ring->CountChildren();

		for(int n = 0; n < me->pts.size(); ++n)
		{
			WED_Thing * node;
			if(me->want_uv && me->want_bezier)
			{
				WED_TextureBezierNode * tb = WED_TextureBezierNode::CreateTyped(me->archive);
				node=tb;
				tb->SetBezierLocation(gis_Geo,me->pts[n]);
				tb->SetBezierLocation(gis_UV,me->uvs[n]);
			}
			else if (me->want_uv)
			{
				WED_TextureNode * t = WED_TextureNode::CreateTyped(me->archive);
				node=t;
				t->SetLocation(gis_Geo,me->pts[n].pt);
				t->SetLocation(gis_UV,me->uvs[n].pt);
			}
			else if (me->ring && me->ring->GetClass() == WED_FacadeRing::sClass)
			{
				WED_FacadeNode * b = WED_FacadeNode::CreateTyped(me->archive);
				node=b;
				b->SetBezierLocation(gis_Geo,me->pts[n]);
				if(me->want_wall)
				{
					if(ENUM_Import(FacadeWall, me->walls[n]) != -1)
						b->SetWallType(me->walls[n]);
					else						// WED couldn't save it. The node keeps the first wall.
					{
						string name;
						me->poly->GetName(name);
						LOG_MSG("E/DSFi Facade %s with an unknown wall%s, gets the first one there\n", name.c_str(), Where(me->pts[n].pt, me->poly_line).c_str());
						me->unknown_wall = true;
					}
				}
			}
			else if (me->autogen_rings != 0)
			{
				WED_AutogenNode * a = WED_AutogenNode::CreateTyped(me->archive);
				node=a;
				a->SetLocation(gis_Geo, me->pts[n].pt);
				a->SetSpawning(me->autogen_rings > 0);
			}
			else if (me->want_bezier)
			{
				WED_SimpleBezierBoundaryNode * b = WED_SimpleBezierBoundaryNode::CreateTyped(me->archive);
				node=b;
				b->SetBezierLocation(gis_Geo,me->pts[n]);
			}
			else
			{
				WED_SimpleBoundaryNode * nd = WED_SimpleBoundaryNode::CreateTyped(me->archive);
				node=nd;
				nd->SetLocation(gis_Geo,me->pts[n].pt);
			}
			node->SetParent(me->ring,me->ring->CountChildren());
			char c[32];
			snprintf(c,32,"Point %d/%d", i, n);
			node->SetName(c);
		}

		if (me->autogen_rings > 0)
		{
			--me->autogen_rings;
			if(me->autogen_rings == 0)
				me->autogen_rings = -1;
		}

		if (me->poly != NULL)
			me->ring = NULL;
	}

	void CountFaults(WED_Thing * item)			// in a polygon that is imported
	{
		if(lost_points)
			LOG_MSG("E/DSFi %d points outside of a ring skipped, the first%s\n", lost_points, first_lost_point.c_str());
		left_out.points += lost_points;
		left_out.rings += lost_rings;
		if(unknown_wall) ++left_out.facades;
		if(unknown_fill)
		{
			++left_out.forests;
			string name;
			Point2 p;
			item->GetName(name);
			dynamic_cast<IGISPoint *>(item->GetNthChild(0)->GetNthChild(0))->GetLocation(gis_Geo, p);
			LOG_MSG("E/DSFi Forest %s with unknown fill mode %d%s, becomes an area\n", name.c_str(), unknown_fill, Where(p, poly_line).c_str());
		}
	}

	static void	EndPolygon(
					void *			inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		EndPolygonWinding(inRef);				// if it is without an end
		me->in_polygon = false;
		me->LogSkipped(NULL);

		if(me->bad_polygon)
		{
			if(me->is_in_bounds)
				me->CountLeftOut(me->left_out.polygons);
			DeleteTree(me->poly ? me->poly : me->ring);
			me->poly = me->ring = NULL;
			me->bad_polygon = false;
			return;
		}

		if(me->poly && me->poly->GetClass() == WED_AutogenPlacement::sClass && me->poly->CountChildren() > 0)
		{
			// make a single winding out of all connected windings
			int n_wdg = me->poly->CountChildren() - 1;
			vector<WED_Thing *> wdgs;
			for(int n = 0; n < n_wdg; ++n)
			{
				wdgs.push_back(me->poly->GetNthChild(1));
				wdgs.back()->SetParent(NULL,0);
			}

			if(auto ags = static_cast<WED_AutogenPlacement *>(me->poly))
			{
				//Bbox2 ags_bounds;
				//ags->GetBounds(gis_Geo, ags_bounds);
				//if(!areas_bounds_overlap(ags_bounds)) // this isn't strictly right ... as the points might not be inside the box, but all around it.
				if (!me->is_in_bounds)
				{
					wdgs.push_back(me->poly->GetNthChild(0));
					wdgs.back()->SetParent(NULL, 0);
					for (auto w : wdgs)
					{
						for (int n = w->CountChildren(); n > 0 ; --n)
						{
							auto c = w->GetNthChild(0);
							c->SetParent(NULL, 0);
							c->Delete();
						}
						w->Delete();
					}
					me->poly->SetParent(NULL, 0);
					me->poly->Delete();
					me->poly = NULL;
					return;
				}
			}

			me->ring = me->poly->GetNthChild(0);
			int n_pts = me->ring->CountChildren();
			Point2 first_pt, last_pt;
			dynamic_cast<IGISPoint *>(me->ring->GetNthChild(0))      ->GetLocation(gis_Geo, first_pt);
			dynamic_cast<IGISPoint *>(me->ring->GetNthChild(n_pts-1))->GetLocation(gis_Geo, last_pt);

			while(n_wdg)
			{
				for(auto w = wdgs.begin(); w != wdgs.end(); w++)
				{
					Point2 pt;
					n_pts = (*w)->CountChildren();
					dynamic_cast<IGISPoint *>((*w)->GetNthChild(0))->GetLocation(gis_Geo, pt);
					if(pt == last_pt)
					{
						// insert this contour after existing data
						int last_n = me->ring->CountChildren();
						--last_n;                                        // remove duplicated last point of existing sequence
						WED_Thing * t = me->ring->GetNthChild(last_n);
						t->SetParent(NULL,0);
						t->Delete();
						for(int n = 0; n < n_pts; ++n)
							(*w)->GetNthChild(0)->SetParent(me->ring, n + last_n);
						(*w)->Delete();
						w = wdgs.erase(w);
					    dynamic_cast<IGISPoint *>(me->ring->GetNthChild(last_n + n_pts - 1))->GetLocation(gis_Geo, last_pt);
						break;
					}
					dynamic_cast<IGISPoint *>((*w)->GetNthChild(n_pts-1))->GetLocation(gis_Geo, pt);
					if(pt == first_pt)
					{
						// insert this contour before existing data
						--n_pts;                                       // remove duplicated last point of contour to be added
						WED_Thing * t = (*w)->GetNthChild(n_pts);
						t->SetParent(NULL,0);
						t->Delete();
						for(int n = 0; n < n_pts; ++n)
							(*w)->GetNthChild(0)->SetParent(me->ring, n);
						(*w)->Delete();
						w = wdgs.erase(w);
					    dynamic_cast<IGISPoint *>(me->ring->GetNthChild(0))->GetLocation(gis_Geo, first_pt);
						break;
					}
				}
				-- n_wdg;
			}
			if(first_pt == last_pt && me->ring->CountChildren() > 1)
            {
                WED_Thing *t = me->ring->GetNthChild(me->ring->CountChildren()-1);
                t->SetParent(NULL,0);
                t->Delete();
            }
            else
            {
                LOG_MSG("E/DSFi Polygon outer ring not closed\n");
            }
			// in case some wdg is a real hole, i.e. has no point in common with the outer winding at all - thes are left now
			for(auto w : wdgs)
				w->SetParent(me->poly,1);

			for(int n = me->poly->CountChildren() - 1; n >= 0; --n)
			{
				WED_Thing * w = me->poly->GetNthChild(n);
				if(w->CountChildren() > 1) continue;
				Point2 p;
				WED_Thing * node = w->GetNthChild(0);
				dynamic_cast<IGISPoint *>(node)->GetLocation(gis_Geo, p);
				me->LogLostRing(p);
				node->SetParent(NULL, 0);
				node->Delete();
				w->SetParent(NULL, 0);
				w->Delete();
			}
		}

		WED_Thing * item = me->poly ? me->poly : me->ring;
		if(item && item->CountChildren() == 0)	// WED can't draw a polygon without a ring
		{
			string name;
			item->GetName(name);
			LOG_MSG("E/DSFi Polygon %s skipped%s, it has no ring of two points or more\n", name.c_str(), me->poly_line ? (", line " + to_string(me->poly_line)).c_str() : "");
			if(me->is_in_bounds)
				me->CountLeftOut(me->left_out.polygons);
			item->SetParent(NULL, 0);
			item->Delete();
			me->poly = NULL;
		}
		else if(item && me->is_in_bounds)		// it stays
			me->CountFaults(item);
		if(me->poly == NULL)
		{
			me->ring = NULL;
			return;
		}

		WED_DrapedOrthophoto* orth = SAFE_CAST(WED_DrapedOrthophoto, me->poly);
		if (orth)
		{
			Bbox2 textureBox;
			orth->GetBounds(gis_UV, textureBox);
			orth->SetSubTexture(textureBox);
		}

		me->poly = NULL;
		me->ring = NULL;
	}

	static void AddRasterData(
					DSFRasterHeader_t *	header,
					void *				data,
					void *				inRef)
	{
	}

	static void SetFilter(int filterId, void * inRef)
	{
		DSF_Importer * me = (DSF_Importer *) inRef;
		if(filterId >= 0 && filterId < me->filter_table.size())
			me->filter_on = me->filter_table[filterId];
		else
		{
			me->filter_on = me->dsf_AptID_filter.size() > 0;
			for (auto& f : me->dsf_AptID_filter)
				if (f.empty())
				{
					me->filter_on = false;
					break;
				}
		}
	}

	void EndFile(void)							// it can stop inside of a road or a polygon
	{
		DropOpenRoad();
		CountRoadPoints();
		EndPolygon(this);
		for(int n = 0; n < dsf_cat_DIM; ++n)
			if(new_buckets[n] && bucket_parents[n]->CountChildren() == 0)	// all that was in it has been skipped
			{
				DeleteTree(bucket_parents[n]);
				bucket_parents[n] = NULL;
				new_buckets[n] = false;
			}
		if(stray_points)
			LOG_MSG("E/DSFi %d points outside of a polygon skipped, the first%s\n", stray_points, first_stray_point.c_str());
		left_out.points += stray_points;
	}

	// Of the text. A command with missing or bad numbers does what it does with numbers that can't be right.
	static void UnusedLine(int number, const char * line, void * inRef)
	{
		const string command(line, strcspn(line, " \t"));
		double c[10];
		std::fill(c, c + 10, std::numeric_limits<double>::quiet_NaN());

		const bool object = command == "OBJECT" || command == "OBJECT_MSL" || command == "OBJECT_AGL",
			begin = command == "BEGIN_SEGMENT" || command == "BEGIN_SEGMENT_CURVED",
			shape = command == "SHAPE_POINT"   || command == "SHAPE_POINT_CURVED",
			end   = command == "END_SEGMENT"   || command == "END_SEGMENT_CURVED",
			polygon = command == "BEGIN_POLYGON", point = command == "POLYGON_POINT";
		if(!object && !begin && !shape && !end && !polygon && !point)
			return;
		LOG_MSG("E/DSFi Line %d can't be read: %.200s\n", number, line);

		DSF_Importer * me = (DSF_Importer *) inRef;
		if(object)			me->CountLeftOut(me->left_out.objects);
		else if(begin)		BeginSegment(0, 0, c, false, inRef);
		else if(shape)		AddSegmentShapePoint(c, false, inRef);
		else if(end)		EndSegment(c, false, inRef);
		else if(point)		AddPolygonPoint(c, inRef);
		else
		{
			BeginPolygon(UINT_MAX, 0, 2, inRef);			// no such type, so its points are skipped
			me->skipped.clear();							// that is logged above
		}
	}

	int do_import_dsf(const char * file_name, WED_Thing * base)
	{
		master_parent = base;
		archive = master_parent->GetArchive();

		DSFCallbacks_t cb = {	NextPass, AcceptTerrainDef, AcceptObjectDef, AcceptPolygonDef, AcceptNetworkDef, AcceptRasterDef, AcceptProperty,
								BeginPatch, BeginPrimitive, AddPatchVertex, EndPrimitive, EndPatch,
								AddObjectWithMode,
								BeginSegment, AddSegmentShapePoint, EndSegment,
								BeginPolygon, BeginPolygonWinding, AddPolygonPoint,EndPolygonWinding, EndPolygon, AddRasterData, SetFilter, nullptr };

		LOG_MSG("I/DSF Importing binary DSF from %s\n",file_name);
		int res = DSFReadFile(file_name, malloc, free, &cb, NULL, this);
		EndFile();

		return res;
	}

	int do_import_txt(const char * file_name, WED_Thing * base)
	{
		master_parent = base;
		archive = master_parent->GetArchive();

		DSFCallbacks_t cb = {	NextPass, AcceptTerrainDef, AcceptObjectDef, AcceptPolygonDef, AcceptNetworkDef, AcceptRasterDef, AcceptProperty,
								BeginPatch, BeginPrimitive, AddPatchVertex, EndPrimitive, EndPatch,
								AddObjectWithMode,
								BeginSegment, AddSegmentShapePoint, EndSegment,
								BeginPolygon, BeginPolygonWinding, AddPolygonPoint,EndPolygonWinding, EndPolygon, AddRasterData, SetFilter, nullptr };

		LOG_MSG("I/DSF Importing text DSF from %s\n",file_name);
		int ok = Text2DSFWithWriter(file_name, &cb, this, UnusedLine, &line);
		EndFile();

		return ok != 0 ? dsf_ErrOK : dsf_ErrCouldNotReadFile;
	}
};

string DSF_LeftOut::Text(void) const
{
	string items, text;
	const pair<int, const char *> kinds[] = { { objects, "object" }, { roads, "road" }, { polygons, "polygon" }, { rings, "ring" }, { points, "point" }, { zones, "exclusion zone" } };
	for(auto& kind : kinds)
		if(kind.first)
			items += (items.empty() ? "" : ", ") + to_string(kind.first) + " " + kind.second + (kind.first == 1 ? "" : "s");
	if(!items.empty())
		text = "Some items could not be imported: " + items + ".\n";
	if(forests)
		text += forests == 1 ? "1 forest has an unknown fill. It was imported as an area.\n" : to_string(forests) + " forests have an unknown fill. They were imported as areas.\n";
	if(facades)
		text += (facades == 1 ? "1 facade has" : to_string(facades) + " facades have") + " unknown walls. They were set to Wall 1.\n";
	if(!text.empty())
		text += "WED_Log.txt has the details.";
	if(refused.empty()) return text;

	string files = refused.size() == 1 ? "This file could not be imported as a DSF:\n" : to_string(refused.size()) + " files could not be imported as a DSF:\n";
	int listed = 0;
	for(auto& f : refused)
	{
		if(++listed > 10)
		{
			files += "and " + to_string(refused.size() - 10) + " more\n";
			break;
		}
		files += f.first + " (" + dsfErrorMessages[f.second] + ")\n";
	}
	if(replaced)
		files += string("\nExporting this package can replace ") + (refused.size() == 1 ? "it. If you still need it, copy it" : "them. If you still need them, copy them") + " to another folder first.\n";
	return files + (text.empty() ? "" : "\n") + text;
}

void WED_TellLeftOut(const DSF_LeftOut& left_out)
{
	const string text = left_out.Text();
	if(!text.empty())
		DoUserAlert(text.c_str());
}

static void AddLeftOut(const DSF_LeftOut& of_file, DSF_LeftOut * sum)
{
	if(!sum) return;
	sum->objects  += of_file.objects;
	sum->roads    += of_file.roads;
	sum->polygons += of_file.polygons;
	sum->rings    += of_file.rings;
	sum->points   += of_file.points;
	sum->zones    += of_file.zones;
	sum->forests  += of_file.forests;
	sum->facades  += of_file.facades;
}

int DSF_Import(const char * path, WED_Thing * base, DSF_LeftOut * left_out)
{
	DSF_Importer importer;
	int res = importer.do_import_dsf(path, base);
	AddLeftOut(importer.left_out, left_out);
	if(res == dsf_ErrOK && !importer.is_overlay)
		DoUserAlert("WED is a Overlay Scenery Editor,\nbut the DSF to be imported is Base Mesh Scenery.\n"
		            "All scenery elements only valid for base mesh scenery will be ignored.\n");
	return res;
}

int DSF_Import_Partial(const char* path, WED_Thing* base, const string& AptID, DSF_LeftOut * left_out)
{
	vector<Bbox2p> inBounds;
	vector<string> inAptFilter;
	inAptFilter.push_back(AptID);
	return DSF_Import_Partial(path, base, dsf_filter_all, inBounds, inAptFilter, left_out);
}

int DSF_Import_Partial(const char * path, WED_Thing * base, int inCatFilter, const vector<Bbox2p>& inBounds, const vector<string>& inAptFilter, DSF_LeftOut * left_out)
{
	DSF_Importer importer;

	importer.cull_bounds = inBounds;
	importer.dsf_cat_filter = inCatFilter;
	importer.dsf_AptID_filter = inAptFilter;

	if (!inAptFilter.empty())
	{
		importer.filter_on = true;          // off-airport stuff becomes opt-in
		for(auto& f : inAptFilter)
			if (f.empty())
			{
				importer.filter_on = false;  // so filter already effective for initial off-airport stuff before any filter atoms
				break;
			}
	}

	// do not warn about importing non-overlay DSF's when being this explicit about what to import.
	// e.g. importing roads only is almost certainly always done from base mesh DSFF's.
	int res = importer.do_import_dsf(path, base);
	AddLeftOut(importer.left_out, left_out);
	return res;
}

int WED_ImportText(const char * path, WED_Thing * base, DSF_LeftOut * left_out)
{
	DSF_Importer importer;
	int res = importer.do_import_txt(path, base);
	AddLeftOut(importer.left_out, left_out);

	if(res == dsf_ErrOK && !importer.is_overlay)
		DoUserAlert("WED is a Overlay Scenery Editor,\nbut the DSF to be imported is Base Mesh Scenery.\n"
		            "All scenery elements only valid for base mesh scenery will be ignored.\n");
	return res;
}

#if WED
	// code that uses GUI or Res/Lib/PkgMgr fuctions
	// i.e. stuff that isn't desireable in command-line applications re-using WED code

#include "WED_ToolUtils.h"
#include "WED_UIDefs.h"
#include "WED_PackageMgr.h"

int		WED_CanImportRoads(IResolver * resolver)
{
	ISelection * sel = WED_GetSelect(resolver);

	vector<WED_Thing *> things;
	sel->IterateSelectionOr(Iterate_CollectThings, &things);

	for(auto t : things)
	{
		if (auto excl = dynamic_cast<WED_ExclusionZone*>(t))
		{
			set<int> excl_types;
			excl->GetExclusions(excl_types);
			if (excl_types.count(exclude_Net)) return 1;
		}
		else if (auto excl = dynamic_cast<WED_ExclusionPoly*>(t))
		{
			set<int> excl_types;
			excl->GetExclusions(excl_types);
			if (excl_types.count(exclude_Net)) return 1;
		}
		else return 0;
	}
	return 0;
}

//void WEDfind_global_DSF(const Bbox2& bb, set<string>& matching_dsf)

static void sprintf_dsf_path(char buf[], size_t buf_size, const char* path, int lon, int lat)
{
	snprintf(buf, buf_size, "%s" DIR_STR "Earth nav data" DIR_STR "%+03d%+04d" DIR_STR "%+03d%+04d.dsf", path,
		lat > 0 ? (lat / 10) * 10 : ((-lat + 9) / 10) * -10, lon > 0 ? (lon / 10) * 10 : ((-lon + 9) / 10) * -10, lat, lon);
}

void DSF_find_global(const Bbox2& bb, set<string>& dsf_paths)
{
	pair<int, int> glob_scn = gPackageMgr->GlobalPackages();
	string path;
	char buf[256];

	for (int lon = floor(bb.xmin()); lon < ceil(bb.xmax()); lon++)
		for (int lat = floor(bb.ymin()); lat < ceil(bb.ymax()); lat++)
			for (int pkg = glob_scn.first; pkg <= glob_scn.second; pkg++)
			{
				gPackageMgr->GetNthPackagePath(pkg, path);
				string dirname(FILE_get_file_name(path));
				if (dirname.find("Demo Area") != string::npos || dirname.find("Global Scenery") != string::npos)
				{
					sprintf_dsf_path(buf, sizeof(buf), path.c_str(), lon, lat);
					if (FILE_exists(buf))
					{
						dsf_paths.insert(buf);
						break;
					}
				}
			}
}

void	WED_DoImportRoads(IResolver * resolver)
{
	ISelection * sel = WED_GetSelect(resolver);
//	if(!sel->IterateSelectionAnd(Iterate_IsClass,(void*) WED_ExclusionZone::sClass)) return;

	vector<Bbox2p> excl_bounds;
	int dsf_filters = 0;
	vector<WED_Thing *> things;

	sel->IterateSelectionOr(Iterate_CollectThings, &things);
	for(auto t : things)
	{
		if (auto excl = dynamic_cast<WED_ExclusionZone*>(t))
		{
			set<int> excl_types;
			excl->GetExclusions(excl_types);
			if (excl_types.count(exclude_Net)) dsf_filters |= dsf_filter_roads;
			if (excl_types.count(exclude_Obj)) dsf_filters |= dsf_filter_autogen;
			//		if(excl_types.count(exclude_For)) dsf_filters |= dsf_filter_forests;   // general polygon import does not (yet) support partial import
			Bbox2p b;
			excl->GetBounds(gis_Geo, b.zone);
			excl_bounds.push_back(b);
		}
		else if (auto excl = dynamic_cast<WED_ExclusionPoly*>(t))
		{
			set<int> excl_types;
			excl->GetExclusions(excl_types);
			if (excl_types.count(exclude_Net)) dsf_filters |= dsf_filter_roads;
			if (excl_types.count(exclude_Obj)) dsf_filters |= dsf_filter_autogen;
			//		if(excl_types.count(exclude_For)) dsf_filters |= dsf_filter_forests;   // general polygon import does not (yet) support partial import
			Bbox2p b;
			excl->GetBounds(gis_Geo, b.zone);
			WED_PolygonForPointSequence(excl->GetOuterRing(), b.poly, COUNTERCLOCKWISE);
			excl_bounds.push_back(b);
		}
		else
			return;
	}

	set<string> matching_dsf;

	for (const auto& bb : excl_bounds)
		DSF_find_global(bb.zone, matching_dsf);

	if(matching_dsf.size())
	{
		WED_Thing * wrl = WED_GetWorld(resolver);
		DSF_LeftOut left_out;
		wrl->StartOperation("Import Roads");
		for(auto& path : matching_dsf)
		{
			WED_Group * g = WED_Group::CreateTyped(wrl->GetArchive());
			g->SetName(path);
			g->SetParent(wrl,wrl->CountChildren());
			int result = DSF_Import_Partial(path.c_str(), g, dsf_filters, excl_bounds, vector<string>(), &left_out);
			if(result != dsf_ErrOK)
			{
				string msg = string("The file '") + path + string("' could not be imported as a DSF:\n")
							+ dsfErrorMessages[result];
				DoUserAlert(msg.c_str());
				wrl->AbortOperation();
				return;
			}
		}
		wrl->CommitOperation();
		WED_TellLeftOut(left_out);
	}
}

int		WED_CanImportDSF(IResolver * resolver)
{
	ISelection * sel = WED_GetSelect(resolver);
	WED_Thing * wrl = WED_GetWorld(resolver);
	return 1;
}

void	WED_DoImportDSF(IResolver * resolver)
{
	WED_Thing * wrl = WED_GetWorld(resolver);
	ILibrarian* lib = WED_GetLibrarian(resolver);
	string def_dir("Earth nav data");
	lib->LookupPath(def_dir);

	char * path = GetMultiFilePathFromUser("Import DSF file...", "Import", FILE_DIALOG_IMPORT_DSF, def_dir.c_str());
	if(path)
	{
		char * free_me = path;
		DSF_LeftOut left_out;

		wrl->StartOperation("Import DSF");

		while(*path)
		{
			WED_Group * g = WED_Group::CreateTyped(wrl->GetArchive());
			g->SetName(path);
			g->SetParent(wrl,wrl->CountChildren());
			int result;
			if(FILE_get_file_extension(path) == "txt")
				result = WED_ImportText(path, g, &left_out);
			else
				result = DSF_Import(path, g, &left_out);
			if(result != dsf_ErrOK)
			{
				string msg = string("The file '") + path + string("' could not be imported as a DSF:\n")
							+ dsfErrorMessages[result];
				DoUserAlert(msg.c_str());
				wrl->AbortOperation();
				free(free_me);
				return;
			}

			path = path + strlen(path) + 1;
		}
		wrl->CommitOperation();
		free(free_me);
		WED_TellLeftOut(left_out);
	}
}


static WED_Thing * find_airport_by_icao_recursive(const string& icao, WED_Thing * who)
{
	if(WED_Airport::sClass == who->GetClass())
	{
		WED_Airport * apt = dynamic_cast<WED_Airport *>(who);
		DebugAssert(apt);
		string aicao;
		apt->GetICAO(aicao);

		if(aicao == icao)
			return apt;
		else
			return NULL;
	}
	else
	{
		int n, nn = who->CountChildren();
		for(n = 0; n < nn; ++n)
		{
			WED_Thing * found_it = find_airport_by_icao_recursive(icao, who->GetNthChild(n));
			if(found_it) return found_it;
		}
	}
	return NULL;
}

#endif // #if WED
