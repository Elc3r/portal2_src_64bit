#include "../vmf.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <vector>
#include "tier1/keyvalues.h"

using namespace peti;
using std::string;
const int reservedIDs = 4 + 3*27*27*27; // Three oriented faces at each lattice point.

struct ParsedOverlay
{
	std::map<string,string> kv;
	string Get( const string &k ) const
	{
		auto it = kv.find(k);
		return it == kv.end() ? string() : it->second;
	}
};

static Cell ParseVec( const string &s )
{
	int x = 0, y = 0, z = 0;
	assert(std::sscanf(s.c_str(),"%d %d %d",&x,&y,&z) == 3);
	return Cell(x,y,z);
}

static std::vector<ParsedOverlay> ParseOverlays( const string &text )
{
	std::istringstream input(text);
	string line;
	std::vector<ParsedOverlay> result;
	bool inEntity = false;
	int depth = 0;
	ParsedOverlay current;
	while ( std::getline(input,line) )
	{
		if ( line == "entity" )
		{
			inEntity = true;
			current.kv.clear();
			continue;
		}
		if ( line.find('{') != string::npos ) { ++depth; continue; }
		if ( line.find('}') != string::npos )
		{
			--depth;
			if ( inEntity && depth == 0 )
			{
				if ( current.Get("classname") == "info_overlay" )
				{
					const Basis basis(ParseVec(current.Get("angles")));
					assert(basis.x == ParseVec(current.Get("BasisU")));
					assert(basis.y == ParseVec(current.Get("BasisV")));
					assert(basis.z == ParseVec(current.Get("BasisNormal")));
					result.push_back(current);
				}
				inEntity = false;
			}
			continue;
		}
		if ( !inEntity || depth != 1 ) continue;
		size_t q0 = line.find('"');
		if ( q0 == string::npos ) continue;
		size_t q1 = line.find('"',q0+1);
		size_t q2 = q1 == string::npos ? string::npos : line.find('"',q1+1);
		size_t q3 = q2 == string::npos ? string::npos : line.find('"',q2+1);
		if ( q3 != string::npos )
			current.kv[line.substr(q0+1,q1-q0-1)] = line.substr(q2+1,q3-q2-1);
	}
	return result;
}

static void CheckAntLineOverlay( const ParsedOverlay &ov )
{
	const string mat = ov.Get("material");
	const bool corner = mat == "signage/indicator_lights/indicator_lights_corner_floor";
	const bool straight = mat == "signage/indicator_lights/indicator_lights_floor";
	assert(corner || straight);
	assert(ov.Get("origin") == ov.Get("BasisOrigin"));
	assert(ov.Get("StartU") == "0" && ov.Get("EndV") == "0");
	Cell n = ParseVec(ov.Get("BasisNormal"));
	Cell u = ParseVec(ov.Get("BasisU"));
	Cell v = ParseVec(ov.Get("BasisV"));
	auto dot = [](Cell a, Cell b) { return a.x*b.x + a.y*b.y + a.z*b.z; };
	Cell cross(u.y*v.z-u.z*v.y, u.z*v.x-u.x*v.z, u.x*v.y-u.y*v.x);
	assert(dot(n,n) == 1 && dot(u,u) == 1 && dot(v,v) == 1);
	assert(dot(n,u) == 0 && dot(n,v) == 0 && dot(u,v) == 0);
	assert(cross == n);
	Cell uv0 = ParseVec(ov.Get("uv0")), uv1 = ParseVec(ov.Get("uv1"));
	Cell uv2 = ParseVec(ov.Get("uv2")), uv3 = ParseVec(ov.Get("uv3"));
	assert(uv0.z == 0 && uv1.z == 0 && uv2.z == 0 && uv3.z == 0);
	assert(uv0.x == -8 && uv1.x == -8 && uv2.x == 8 && uv3.x == 8);
	assert(uv0.y == -uv1.y && uv2.y == uv1.y && uv3.y == uv0.y && uv1.y > 0);
	int length = uv1.y * 2;
	if ( corner )
	{
		assert(length == 16);
		assert(ov.Get("EndU") == "1" && ov.Get("StartV") == "1");
	}
	else
	{
		assert(length % 16 == 0);
		assert(ov.Get("EndU") == "0.25");
		assert(ov.Get("StartV") == std::to_string(length/16));
	}
	// Each dot is centered on an eighth of a voxel. A run with an even
	// number of dots has its origin between the two middle dots.
	const Cell center = ParseVec(ov.Get("origin"));
	for ( int axis = 0; axis < 3; ++axis )
	{
		const int first = center.Axis(axis) - v.Axis(axis)*(length/2-8);
		if ( n.Axis(axis) ) assert(first % 128 == 0);
		else assert(first % 16 == 8);
	}
	assert(!ov.Get("sides").empty());
}

static size_t Count( const string &text, const string &needle )
{
	size_t result = 0;
	for ( size_t p = text.find(needle); p != string::npos; p = text.find(needle,p+needle.size()) )
		++result;
	return result;
}

// Locate the exposed side by its three VMF points. The back and the
// four bevels must belong to this brush, including on narrow EmbedFaces.
static int CheckHullFace( const string &text, const string &front, const string &bevel, const string &material )
{
	const string plane = "\"plane\" \"" + front + "\"";
	const size_t pos = text.find(plane);
	assert(pos != string::npos && text.find(plane,pos+1) == string::npos);
	const size_t start = text.rfind("\tsolid\n",pos), end = text.find("\n\t}\n",pos);
	assert(start != string::npos && end != string::npos);
	const string brush = text.substr(start,end-start);
	assert(Count(brush,"anim_wp/framework/backpanels_cheap") == 1);
	assert(Count(brush,"anim_wp/framework/squarebeams") == 4);
	assert(brush.find("\"plane\" \"" + bevel + "\"\n\t\t\t\"material\" \"anim_wp/framework/squarebeams\"") != string::npos);
	assert(brush.find(plane + "\n\t\t\t\"material\" \"" + material + "\"") != string::npos);
	const size_t key = text.rfind("\"id\" \"",pos);
	assert(key != string::npos && key > start);
	int id = 0;
	assert(std::sscanf(text.c_str()+key,"\"id\" \"%d\"",&id) == 1);
	return id;
}

static void CheckPedestalPanel( const string &text, int index, const string &origin,
                                const string &angles, int timer )
{
	const string name = "indicator_panel" + std::to_string(index);
	const string instance =
		"\"targetname\" \"" + name + "\"\n"
		"\t\"file\" \"instances/p2editor/indicator_panel.vmf\"\n"
		"\t\"origin\" \"" + origin + "\"\n"
		"\t\"angles\" \"" + angles + "\"\n"
		"\t\"replace01\" \"$is_timer " + (timer ? "1" : "0") + "\"\n"
		"\t\"replace02\" \"$timer_delay " + std::to_string(timer ? timer : 3) + "\"";
	assert(Count(text,instance) == 1);
	// A timer receives a single start pulse and runs to completion.
	// A checkmark follows both edges of the pedestal relay.
	const string on = "\"instance:relay_activated;OnTrigger\" \"" + name + "\x1binstance:";
	const string off = "\"instance:relay_deactivated;OnTrigger\" \"" + name + "\x1binstance:";
	const string trigger = ";Trigger\x1b\x1b" "0\x1b-1\"";
	assert(Count(text,on+(timer ? "indicator_timer_start_rl" : "indicator_on_rl")+trigger) == 1);
	assert(Count(text,off+"indicator_off_rl"+trigger) == (timer ? 0u : 1u));
	assert(Count(text,"\"" + name + "\x1b") == (timer ? 1u : 2u));
}

static void CheckBrushes( const string &text )
{
	// An outward normal makes the center of the solid lie behind each plane.
	// This uses the order of the cross product in CMapFile::PlaneFromPoints.
	std::istringstream input(text);
	string line;
	std::set<int> ids, sideIDs;
	int currentID = -1;
	int a[6][3], b[6][3], c[6][3], side = 0, depth = 0;
	while ( std::getline(input,line) )
	{
		if ( line.find('{') != string::npos ) ++depth;
		if ( line.find('}') != string::npos ) --depth;
		assert(depth >= 0);
		int id;
		if ( std::sscanf(line.c_str()," \"id\" \"%d\"",&id) == 1 )
		{
			assert(id > 0 && ids.insert(id).second);
			currentID = id;
		}
		const size_t sides = line.find("\"sides\" \"");
		if ( sides != string::npos )
		{
			const size_t start = sides + 9;
			std::istringstream inputIDs(line.substr(start,line.find('"',start)-start));
			// A strip crossing an opening can resume on a lower lattice
			// ID after all the additional faces of the previous cell.
			int lastTile = 0, lastExtra = 0;
			std::set<int> referenced;
			while ( inputIDs >> id )
			{
				assert(sideIDs.count(id) && referenced.insert(id).second);
				if ( id <= reservedIDs )
				{
					assert(id > lastTile);
					lastTile = id;
					lastExtra = 0;
				}
				else
				{
					assert(id > lastExtra);
					lastExtra = id;
				}
			}
			assert(inputIDs.eof() && !referenced.empty());
		}
		if ( line.find("\"plane\"") == string::npos ) continue;
		assert(currentID > 0 && sideIDs.insert(currentID).second);
		assert(std::sscanf(line.c_str()," \"plane\" \"(%d %d %d) (%d %d %d) (%d %d %d)\"",
			&a[side][0],&a[side][1],&a[side][2],&b[side][0],&b[side][1],&b[side][2],
			&c[side][0],&c[side][1],&c[side][2]) == 9);
		if ( ++side != 6 ) continue;
		for ( int i = 0; i < 6; ++i )
		{
			int64_t distance = 0;
			for ( int axis = 0; axis < 3; ++axis )
			{
				int u = (axis+1)%3, v = (axis+2)%3;
				int normal = (a[i][u]-b[i][u])*(c[i][v]-b[i][v]) - (a[i][v]-b[i][v])*(c[i][u]-b[i][u]);
				int twiceCenter = b[axis][axis]+b[axis+3][axis];
				distance += int64_t(normal)*(2*b[i][axis]-twiceCenter);
			}
			assert(distance > 0);
		}
		side = 0;
	}
	assert(depth == 0 && side == 0);
}

static void CheckExitSigns( const Chamber &chamber, const Catalog &catalog, const string &stock )
{
	auto check = [](const string &text, Cell figure, Cell arrow, Cell n, Cell u, Cell v) {
		int seen = 0;
		for ( const ParsedOverlay &sign : ParseOverlays(text) )
		{
			if ( sign.Get("targetname").find("exitdoor_") != 0 ) continue;
			assert(sign.Get("targetname") == (seen ? "exitdoor_arrow" : "exitdoor_stickman"));
			assert(sign.Get("material") == (seen ? "signage/signage_overlay_arrow" : "signage/signage_exit"));
			assert(!sign.Get("sides").empty() && sign.Get("origin") == sign.Get("BasisOrigin"));
			assert(ParseVec(sign.Get("origin")) == (seen ? arrow : figure));
			assert(ParseVec(sign.Get("BasisNormal")) == n);
			assert(ParseVec(sign.Get("BasisU")) == (seen ? u : Cell(-n.y,n.x,0)));
			assert(ParseVec(sign.Get("BasisV")) == (seen ? v : Cell(0,0,1)));
			++seen;
		}
		assert(seen == 2);
	};
	check(stock,{784,768,144},{816,768,144},{0,-1,0},{1,0,0},{0,0,1});
	// With the top edge folded onto a ceiling, use the next wall group.
	Chamber low = chamber;
	low.grid.At({6,5,1}).solid = true;
	string text;
	assert(ExportVMF(low,catalog,false,false,text));
	check(text,{912,768,112},{912,768,80},{0,-1,0},{0,0,-1},{1,0,0});
	// A side group can wrap onto the adjacent wall.
	Chamber corner = low;
	corner.grid.At({7,5,0}).solid = true;
	assert(ExportVMF(corner,catalog,false,false,text));
	check(text,{896,752,112},{896,752,80},{-1,0,0},{0,0,-1},{0,-1,0});
	// A visible link consumes the first slot in that group.
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {2,3,0};
	button.visibility = ConnectionVisibility::Signage;
	low.items.push_back(button);
	low.connections.push_back({3,1,"CONNECTION_STANDARD"});
	assert(ExportVMF(low,catalog,false,false,text));
	check(text,{912,768,80},{912,768,48},{0,-1,0},{0,0,-1},{1,0,0});

	// With two free slots on the opposite side the arrow reverses.
	Catalog reduced = catalog;
	auto &points = reduced.at("ITEM_EXIT_DOOR").points;
	points.erase(std::remove_if(points.begin(),points.end(),[](const ConnectionPoint &p) {
		return p.group != 2 || p.priority > 1;
	}),points.end());
	assert(ExportVMF(chamber,reduced,false,false,text));
	check(text,{752,768,112},{752,768,80},{0,-1,0},{0,0,1},{-1,0,0});
	// One slot per group cannot make a pair.
	points.back().group = 1;
	assert(ExportVMF(chamber,reduced,false,false,text));
	assert(text.find("exitdoor_") == string::npos);
}

int main( int argc, char **argv )
{
	assert(argc >= 2 && argc <= 5);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues *data = new KeyValues("ItemData");
	assert(data->LoadFromBuffer(argv[1],source.c_str()));
	Catalog catalog;
	assert(ParseCatalog(*data,catalog));
	data->deleteThis();
	Chamber chamber;
	chamber.Initialize();
	string text, dev;
	assert(ExportVMF(chamber,catalog,false,false,text));
	CheckBrushes(text);
	// The first 368 world brushes of newchamber.bsp contain 188 solid
	// tiles plus 65 hull faces per door and 50 around the observation room.
	assert(Count(text,"\tsolid\n") == 368);
	assert(Count(text,"\t\tside\n") == 368*6);
	{
		// The small window and the entry door share part of their recess.
		Chamber shared = chamber;
		Item window;
		window.type = "ITEM_SECONDARY_OBSERVATION_ROOM";
		window.pos = {3,0,2};
		window.angles = {-90,-90,0};
		assert(shared.Place(catalog,window) && shared.Valid(catalog));
		string vmf;
		assert(ExportVMF(shared,catalog,false,false,vmf));
		CheckBrushes(vmf);
		assert(Count(vmf,"\"plane\" \"(256 0 256) (256 0 128) (384 0 128)\"") == 1);
	}
	assert(Count(text,"anim_wp/framework/backpanels_cheap") == 180);
	assert(Count(text,"anim_wp/framework/squarebeams") == 180*4);
	assert(Count(text,"instances/p2editor/point_light.vmf") == 4);
	{
		Chamber tall = chamber;
		assert(tall.grid.Resize({8,6,5}));
		for ( int x = 0; x < 8; ++x )
			for ( int y = 0; y < 6; ++y )
				tall.grid.At({x,y,4}).solid = false;
		tall.grid.At({0,4,4}).solid = true;
		string layered;
		assert(ExportVMF(tall,catalog,false,false,layered));
		const string light = "instances/p2editor/point_light.vmf\"\n\t\"origin\" \"";
		assert(Count(layered,light) == 7);
		size_t cursor = 0;
		for ( const char *point : {"64 64 64","64 576 64","576 64 64","576 576 64",
		                           "64 64 576","576 64 576","576 576 576"} )
		{
			cursor = layered.find(light+point+"\"",cursor);
			assert(cursor != string::npos);
			++cursor;
		}
	}
	assert(Count(text,"\"sides\" \"13616\"") == 2);
	const string aboveExit = "(896 768 128) (768 768 128) (768 768 256)";
	const string exitBevel = "(892 772 128) (896 768 128) (896 768 256)";
	assert(CheckHullFace(text,aboveExit,exitBevel,"metal/black_wall_metal_002c") == 13616);
	CheckExitSigns(chamber,catalog,text);
	assert(text.find("\"origin\" \"192 64 0\"") != string::npos);
	assert(text.find("\"origin\" \"832 704 0\"") != string::npos);
	assert(text.find("door_frame_black.vmf\"\n\t\"origin\" \"192 64 64\"") != string::npos);
	assert(text.find("door_frame_black.vmf\"\n\t\"origin\" \"832 704 64\"") != string::npos);
	Chamber portalableExit = chamber;
	portalableExit.grid.Portal(Cell(6,5,0),4) = true;
	assert(ExportVMF(portalableExit,catalog,false,false,dev));
	assert(dev.find("door_frame_white.vmf\"\n\t\"origin\" \"832 704 64\"") != string::npos);
	assert(Count(text,"$no_player_start 0") == 3);
	assert(Count(text,"$no_player_start 1") == 0);
	int64_t entities, brushes, sides, overlays;
	assert(CountVMF(chamber,catalog,false,entities,brushes,sides,overlays));
	assert(entities > 4 && brushes >= 368 && sides >= 368*6 && overlays == 2);
	MapBudget usage = chamber.MeasureBudget(catalog);
	assert(usage.fractions[0] == entities/1750.0f && usage.fractions[1] == brushes/8192.0f);
	assert(usage.fractions[2] == sides/65536.0f && usage.fractions[3] == overlays/512.0f);
	usage.Calculate(875,0,0,0);
	assert(usage.peak == 0.5f && usage.mean == 0.125f && usage.progress == 0.3125f);
	usage.Calculate(0,8192,0,0);
	assert(usage.peak == 1 && usage.progress == 1);
	usage.Calculate(0,0,65537,0);
	assert(usage.progress > 1 && usage.progress == usage.peak);
	usage.Calculate(0,0,0,513);
	assert(usage.progress > 1 && usage.progress == usage.peak);
	assert(ExportVMF(chamber,catalog,false,true,dev));
	assert(Count(dev,"$no_player_start 1") == 3);
	assert(Count(dev,"$no_player_start 0") == 0);
	assert(ExportVMF(chamber,catalog,true,false,dev));
	assert(dev.find("exitdoor_") == string::npos);
	assert(Count(dev,"$no_player_start 0") == 1);
	assert(Count(dev,"$no_player_start 1") == 0);
	assert(dev.find("door_entrance_coop_1.vmf") != string::npos);
	assert(dev.find("coop_exit.vmf") != string::npos);
	assert(dev.find("elevator_exit.vmf") == string::npos);
	// The co-op exit caps its second occupied voxel with an EmbedFace.
	// The door itself stays black when only that upper tile turns white.
	Chamber coop = chamber;
	coop.grid.Portal({6,5,1},4) = true;
	assert(ExportVMF(coop,catalog,true,false,dev));
	assert(CheckHullFace(dev,aboveExit,exitBevel,"tile/white_wall_tile003a") == 13613);
	assert(dev.find("door_frame_black.vmf\"\n\t\"origin\" \"832 704 64\"") != string::npos);
	CheckBrushes(dev);
	{
		Chamber laser = chamber;
		Item item;
		item.type = "ITEM_LASER_EMITTER_CENTER";
		item.pos = {1,1,0};
		laser.items.push_back(item);
		assert(ExportVMF(laser,catalog,false,false,dev));
		// Five walls of the recess, four strips around the 64x64 opening.
		assert(Count(dev,"anim_wp/framework/backpanels_cheap") == 180+5+4);
		assert(CheckHullFace(dev,"(160 160 0) (128 160 0) (128 224 0)",
			"(156 224 -4) (156 160 -4) (160 160 0)","metal/black_floor_metal_001c") > reservedIDs);
		CheckBrushes(dev);

		// With the emitter on the far wall, the local 2x2 strip lies
		// above the opening. The light strip subdivides its own tile.
		Item &offset = laser.items.back();
		offset.type = "ITEM_LASER_EMITTER_OFFSET";
		offset.pos = {3,5,1};
		offset.angles = {-90,90,0};
		item.type = "ITEM_LIGHT_PANEL";
		item.pos = {2,5,0};
		item.angles = offset.angles;
		laser.items.push_back(item);
		for ( bool white : {false,true} )
		{
			laser.grid.Portal({3,5,1},4) = white;
			laser.grid.Portal({2,5,0},4) = white;
			assert(ExportVMF(laser,catalog,false,false,dev));
			assert(CheckHullFace(dev,"(512 768 192) (384 768 192) (384 768 256)",
				"(508 772 192) (512 768 192) (512 768 256)",
				white ? "tile/white_wall_tile003c" : "metal/black_wall_metal_002a") > reservedIDs);
			const string light = "\"plane\" \"(384 768 0) (256 768 0) (256 768 128)\"\n\t\t\t\"material\" \"";
			assert(Count(dev,light + (white ? "tile/white_wall_tile003f\"" : "metal/black_wall_metal_002b\"")) == 1);
		}
	}
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {2,3,0};
	chamber.items.push_back(button);
	chamber.connections.push_back({int32_t(chamber.items.size()-1),1,"CONNECTION_STANDARD"});
	assert(ExportVMF(chamber,catalog,false,true,text));
	if ( argc >= 3 )
	{
		std::ofstream out(argv[2]);
		out << text;
		out.close();
		assert(out.good());
	}
	assert(text.find("instance:relay_activated;OnTrigger") != string::npos);
	assert(text.find("doorexit1\x1binstance:counter;Add\x1b\x1b" "0\x1b-1") != string::npos);
	assert(text.find("doorexit1\x1binstance:counter;Subtract") != string::npos);
	assert(text.find("$connectioncount 1") != string::npos);
	assert(text.find("$indicator_name @button3_indicator") != string::npos);
	assert(text.find("indicator_toggle.vmf") != string::npos);
	assert(text.find("signage/indicator_lights/indicator_lights_floor") != string::npos);
	assert(text.find("signage/indicator_lights/indicator_lights_corner_floor") != string::npos);
	// Four saved items, four generated point lights and one toggle
	// precede the first generated panel. The exit is on the +Y wall.
	CheckPedestalPanel(text,9,"752 704 112","-90 90 0",3);
	assert(Count(text,"$timer_sound 1") == 1);
	{
		Chamber check = chamber;
		UpdateTimerSounds(check,catalog);
		assert(check.items.back().properties.at("ITEM_PROPERTY_TIMER_SOUND") == "1");
		check.items.back().properties["ITEM_PROPERTY_TIMER_DELAY"] = "0";
		string output;
		assert(ExportVMF(check,catalog,false,true,output));
		assert(Count(output,"$timer_sound 0") == 1);
		UpdateTimerSounds(check,catalog);
		assert(check.items.back().properties.at("ITEM_PROPERTY_TIMER_SOUND") == "0");
		CheckPedestalPanel(output,9,"752 704 112","-90 90 0",0);
		assert(check.items.size() == 4 && check.connections.size() == 1);
		if ( argc >= 5 )
		{
			std::ofstream out(argv[4]);
			out << output;
			out.close();
			assert(out.good());
		}
	}
	{
		Chamber paired = chamber;
		paired.items[1].visibility = ConnectionVisibility::Signage;
		ConnectionSigns signs;
		assert(LayoutIndicators(paired,catalog,&signs).empty());
		assert(signs.size() == 1 && signs.begin()->second.size() == 2);
		for ( const ConnectionSign &sign : signs.begin()->second )
			assert(paired.grid.Exposed(sign.cell,sign.face));
		string output;
		assert(ExportVMF(paired,catalog,false,true,output));
		assert(Count(output,"signage/shape05") == 2 && Count(output,"indicator_toggle.vmf") == 1);
		assert(!Count(output,"signage/indicator_lights/"));
		assert(Count(output,"\"targetname\" \"@button3_indicator\"") == 2);
		CheckPedestalPanel(output,9,"912 704 112","-90 90 0",3);
		assert(output.find("doorexit1\x1binstance:counter;Add") != string::npos);
		int64_t se, sb, ss, so, he, hb, hs, ho;
		assert(CountVMF(paired,catalog,false,se,sb,ss,so));
		paired.items.back().visibility = ConnectionVisibility::Hidden;
		assert(LayoutIndicators(paired,catalog,&signs).empty() && signs.empty());
		assert(ExportVMF(paired,catalog,false,true,output));
		assert(!Count(output,"signage/shape05") && Count(output,"indicator_toggle.vmf") == 1);
		assert(!Count(output,"signage/indicator_lights/") && !Count(output,"indicator_panel"));
		assert(Count(output,"indicator_toggle8") == 3);
		assert(output.find("doorexit1\x1binstance:counter;Add") != string::npos);
		assert(CountVMF(paired,catalog,false,he,hb,hs,ho));
		// The panel instance contributes 9 entities, 2 brushes and 12
		// sides. Each of the two shape overlays adds another entity.
		assert(se-he == 11 && sb-hb == 2 && ss-hs == 12 && so-ho == 2);
	}
	{
		// Isolate the exit behind a solid partition. The original user
		// visibility stays unchanged when the route falls back to signs.
		Chamber split = chamber;
		for ( int y = 0; y < 6; ++y )
			for ( int z = 0; z < 4; ++z )
				split.grid.At({4,y,z}).solid = true;
		string output;
		assert(ExportVMF(split,catalog,false,true,output));
		assert(Count(output,"signage/shape05") == 2 && Count(output,"indicator_toggle.vmf") == 1);
		assert(Count(output,"instances/p2editor/indicator_panel.vmf") == 1);
		assert(output.find("doorexit1\x1binstance:counter;Add") != string::npos);
		assert(LinkVisibility(split.items.back(),split.items[1]) == ConnectionVisibility::Antline);
	}
	{
		const auto routes = LayoutIndicators(chamber,catalog);
		assert(routes.size() == 1 && routes.count(0));
		const auto &route = routes.at(0);
		assert(!route.empty() && route.front().face == 2 && route.back().face == 4);
		auto parsed = ParseOverlays(text);
		int64_t pe, pb, ps, po;
		assert(CountVMF(chamber,catalog,false,pe,pb,ps,po));
		assert(int64_t(parsed.size()) == po && po == 2 + int64_t(route.size()));
		MapBudget b = chamber.MeasureBudget(catalog);
		assert(b.fractions[3] == po/512.0f);
		// The exit signs are independent of the wire. Match each editor
		// strip to exactly one overlay, including the floor-to-wall fold.
		std::vector<bool> matched(route.size());
		for ( const auto &ov : parsed )
		{
			if ( ov.Get("targetname") != "@button3_indicator" ) continue;
			CheckAntLineOverlay(ov);
			const bool corner = ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor";
			auto it = std::find_if(route.begin(),route.end(),[&](const IndicatorStrip &strip) {
				return strip.center == ParseVec(ov.Get("origin")) && strip.axis == ParseVec(ov.Get("BasisV")) &&
				       strip.corner == corner && std::to_string(strip.dots) == ov.Get("StartV") &&
				       Grid::Normal((strip.face+3)%6) == ParseVec(ov.Get("BasisNormal"));
			});
			assert(it != route.end() && !matched[it-route.begin()]);
			matched[it-route.begin()] = true;
		}
		assert(std::find(matched.begin(),matched.end(),false) == matched.end());
	}
	CheckBrushes(text);
	dev = text;
	chamber.connections.front().receiver = -1;
	assert(!ExportVMF(chamber,catalog,false,false,text) && text == dev);
	chamber.connections.clear();
	chamber.items.back().properties["ITEM_PROPERTY_TIMER_DELAY"] = "3\"\n";
	assert(!ExportVMF(chamber,catalog,false,false,text) && text == dev);

	chamber.Initialize();
	auto append = [&](const char *type, Cell pos, Cell angles = Cell()) {
		Item item;
		item.type = type;
		item.pos = pos;
		item.angles = angles;
		chamber.items.push_back(item);
		return int32_t(chamber.items.size()-1);
	};
	Item emitter;
	emitter.type = "ITEM_BARRIER_HAZARD";
	emitter.pos = {4,0,0};
	emitter.angles = {-90,-90,0};
	int32_t hazard = int32_t(chamber.items.size());
	assert(chamber.Place(catalog,emitter));
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"barrier_hazard_model.vmf") == 2);
	assert(Count(text,"instance:hazard_model_close_rl;Trigger") == 2);
	assert(Count(text,"instance:hazard_model_open_rl;Trigger") == 2);
	assert(Count(text,"trigger_portal_cleanser") == 1);
	assert(Count(text,"EFFECTS/FIZZLER_CENTER") == 8);
	// The field subdivides the wall under each emitter, including
	// the opposite end with no separate item at that position.
	const string smallTile = "\"\n\t\t\t\"material\" \"tile/white_wall_tile003f\"";
	assert(Count(text,"\"plane\" \"(512 0 128) (512 0 0) (640 0 0)" + smallTile) == 1);
	assert(Count(text,"\"plane\" \"(640 768 0) (512 768 0) (512 768 128)" + smallTile) == 1);
	CheckBrushes(text);
	chamber.items[hazard].properties["ITEM_PROPERTY_BARRIER_HAZARD_TYPE"] = "1";
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"$skin 2") == 2);
	assert(Count(text,"trigger_hurt") == 1);
	assert(Count(text,"\"targetname\" \"barrierhazard3_brush\"") == 2);
	assert(Count(text,"trigger_portal_cleanser") == 0);
	for ( const char *type : { "01", "1.000000", "0x1", "2" } )
	{
		Chamber imported = chamber;
		imported.items[hazard].properties["ITEM_PROPERTY_BARRIER_HAZARD_TYPE"] = type;
		assert(ExportVMF(imported,catalog,false,false,dev));
		assert(Count(dev,"$skin 2") == 2 && !Count(dev,"trigger_portal_cleanser"));
		const bool laser = string(type) != "2";
		assert(Count(dev,"trigger_hurt") == (laser ? 1 : 0));
		assert(Count(dev,"effects/laserplane") == (laser ? 2 : 0));
	}

	int32_t cube = append("ITEM_CUBE",{3,2,0});
	int32_t dropper = append("ITEM_DROPPER_CUBE",{3,2,3},{0,180,180});
	chamber.connections.push_back({cube,dropper,"CONNECTION_BOX_DROPPER"});
	int32_t gel = append("ITEM_PAINT_SPLAT",{1,4,0});
	int32_t paint = append("ITEM_DROPPER_PAINT",{1,4,3},{0,180,180});
	chamber.connections.push_back({gel,paint,"CONNECTION_PAINT_DROPPER"});
	int32_t plate = append("ITEM_CATAPULT",{2,2,0});
	int32_t target = append("ITEM_CATAPULT_TARGET",{2,4,0});
	chamber.connections.push_back({plate,target,"CONNECTION_CATAPULT_TARGET"});
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"item_dropper.vmf") == 1);
	assert(Count(text,"cube_standard.vmf") == 0);
	assert(Count(text,"paint_splat.vmf") == 0);
	assert(Count(text,"instances/p2editor/placement_helper.vmf") == 1);
	assert(Count(text,"instances/p2editor/faith_plate_target.vmf\"\n\t\"origin\" \"320 576 64\"") == 1);
	assert(Count(text,"\"replace04\" \"$max_blob_speed 0\"") == 1);
	assert(Count(text,"$blobs_per_second 10") == 1);
	assert(Count(text,"\"paintinmap\" \"1\"") == 1);
	assert(Count(text,"instance:animate_angled_relay;Trigger") == 1);
	assert(Count(text,"signage/signage_overlay_catapult") == 2);
	// Both strips are candidates for each pictogram, even when its
	// center falls entirely inside the other strip.
	const int first = CheckHullFace(text,"(384 256 0) (256 256 0) (256 288 0)",
		"(380 288 -4) (380 256 -4) (384 256 0)","metal/black_floor_metal_001c");
	const int second = CheckHullFace(text,"(384 352 0) (256 352 0) (256 384 0)",
		"(380 384 -4) (380 352 -4) (384 352 0)","metal/black_floor_metal_001c");
	assert(first > reservedIDs && second > first);
	const string plateSides = std::to_string(first) + " " + std::to_string(second);
	assert(Count(text,"\"sides\" \"" + plateSides + "\"") == 3);
	assert(CountVMF(chamber,catalog,false,entities,brushes,sides,overlays) && overlays == 5);
	assert(Count(text,"\"launchTarget\" \"catapult10-target\"") == 1);
	assert(Count(text,"\"physicsSpeed\" \"113.137\"") == 1);
	assert(Count(text,"\"playerSpeed\" \"111.736\"") == 1);
	CheckBrushes(text);
	assert(Count(text,"\"origin\" \"320 576 0\"") >= 1);
	assert(Count(text,"\"origin\" \"320 320 4\"") == 1);
	assert(Count(text,"-helperTrigger") == 0);
	{
		Chamber vertical = chamber;
		Item &launcher = vertical.items[plate];
		launcher.properties["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] = "1";
		vertical.items[target].pos = {2,2,3};
		vertical.items[target].angles = {0,180,180};
		vertical.items[target].properties["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] = "1";
		launcher.catapultHeight = 55.5f/128;
		string vmf;
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"\"origin\" \"320 320 55.5\"") == 1);
		assert(Count(vmf,"faith_plate_target.vmf") == 0);
		assert(Count(vmf,"-helperTrigger") == 0);
		assert(Count(vmf,"instance:animate_angled_relay;Trigger") == 1);
		int64_t e, b, s, o;
		assert(CountVMF(vertical,catalog,false,e,b,s,o));

		launcher.catapultHeight = 56.0f/128;
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"\"targetname\" \"catapult10-target\"") == 0);
		assert(Count(vmf,"\"origin\" \"320 320 56\"") == 1);
		assert(Count(vmf,"\"launchTarget\" \"catapult10-helperTrigger\"") == 1);
		assert(Count(vmf,"\"launchDirection\" \"-90 180 0\"") == 1);
		assert(Count(vmf,"faith_plate_target.vmf") == 0);
		assert(Count(vmf,"catapult10-helperTrigger\x1b" "Disable\x1b\x1b" "0\x1b-1") == 1);
		assert(Count(vmf,"catapult10-helperTrigger\x1b" "Enable\x1b\x1b" "0\x1b-1") == 1);
		assert(Count(vmf,"instance:animate_straightup_relay;Trigger") == 1);
		int64_t he, hb, hs, ho;
		assert(CountVMF(vertical,catalog,false,he,hb,hs,ho));
		assert(he == e && hb == b+1 && hs == s+6 && ho == o);
		CheckBrushes(vmf);
		launcher.angles.y = 90;
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"\"launchDirection\" \"-90 -90 0\"") == 1);
		// The separate target decal appears exactly at ceiling height.
		launcher.catapultHeight = 4;
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"faith_plate_target.vmf\"\n\t\"origin\" \"320 320 448\"\n\t\"angles\" \"0 180 180\"") == 1);
		assert(CountVMF(vertical,catalog,false,e,b,s,o));
		assert(e == he+2 && b == hb && s == hs && o == ho);
		// A wall mount offsets the origin along its normal, not Z.
		launcher.properties["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] = "0";
		launcher.angles = {-90,-90,0};
		launcher.pos = {2,0,1};
		vertical.items[target] = chamber.items[target];
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"\"origin\" \"320 4 192\"") == 1);
		assert(Count(vmf,"faith_plate_target.vmf") == 1);
		assert(Count(vmf,"-helperTrigger") == 0);
		CheckBrushes(vmf);
	}
	// A wall nozzle sits 48 units into the chamber. The floor target
	// is 400 units away horizontally and 320 units below it.
	chamber.items[paint].pos = {1,0,2};
	chamber.items[paint].angles = {-90,-90,0};
	chamber.items[gel].pos = {1,3,0};
	for ( int flow = 0; flow < 4; ++flow )
	{
		chamber.items[paint].properties["ITEM_PROPERTY_PAINT_FLOW_TYPE"] = std::to_string(flow);
		assert(ExportVMF(chamber,catalog,false,false,text));
		assert(Count(text,"$max_blob_speed 387.298\"") == 1);
	}
	chamber.items[paint].pos.z = 1;
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"$max_blob_speed 500\"") == 1);
	chamber.items[gel].pos.z = 2;
	assert(!ExportVMF(chamber,catalog,false,false,text));
	chamber.items[gel].pos.z = 0;
	chamber.items[dropper].properties["ITEM_PROPERTY_DROPPER_ENABLED"] = "0";
	chamber.items[paint].properties["ITEM_PROPERTY_PAINT_FLOW_TYPE"] = "4";
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"cube_standard.vmf") == 1);
	assert(Count(text,"paint_dropper_bomb.vmf") == 1);
	assert(Count(text,"$max_blob_speed") == 0);
	assert(Count(text,"$blobs_per_second") == 0);
	assert(Count(text,"\"launchTarget\" \"paintdropper9-target\"") == 1);
	assert(Count(text,"\"physicsSpeed\" \"392.173\"") == 1);
	assert(Count(text,"\"playerSpeed\" \"392.173\"") == 1);
	CheckBrushes(text);

	chamber.Initialize();
	Item splat;
	splat.type = "ITEM_PAINT_SPLAT";
	splat.pos = {3,3,0};
	assert(chamber.Place(catalog,splat));
	assert(chamber.SetProperty(catalog,4,"ITEM_PROPERTY_PAINT_FLOW_TYPE","4"));
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"paint_dropper_bomb.vmf") == 1 && Count(text,"trigger_catapult") == 0);
	assert(Count(text,"placement_helper.vmf") == 1);
	assert(CountVMF(chamber,catalog,false,entities,brushes,sides,overlays));
	Item wall = chamber.items[4];
	wall.pos = {0,3,1};
	wall.angles = {-90,180,0};
	assert(chamber.Place(catalog,wall,4) && chamber.Valid(catalog));
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"\"targetname\" \"paintdropper4-target\"\n\t\"origin\" \"448 448 0\"") == 1);
	assert(Count(text,"\"targetname\" \"paintdropper4-catapult\"\n\t\"origin\" \"48 448 192\"") == 1);
	assert(Count(text,"\"targetname\" \"placement_helper9\"\n"
	                  "\t\"file\" \"instances/p2editor/placement_helper.vmf\"\n"
	                  "\t\"origin\" \"448 448 64\"\n\t\"angles\" \"0 0 0\"\n"
	                  "\t\"replace01\" \"$connectioncount 0\"\n\t\"replace02\" \"$start_enabled 1\"\n"
	                  "\t\"replace03\" \"$helper_radius 64\"\n\t\"replace04\" \"$use_helper_angles 0\"\n"
	                  "\t\"replace05\" \"$force_placement 0\"") == 1);
	assert(chamber.items.size() == 5);
	assert(Count(text,"\"physicsSpeed\" \"392.173\"") == 1);
	int64_t e, b, s, o;
	assert(CountVMF(chamber,catalog,false,e,b,s,o));
	assert(e == entities+2 && b == brushes+1 && s == sides+6 && o == overlays);
	CheckBrushes(text);
	if ( argc >= 4 )
	{
		std::ofstream out(argv[3]);
		out << text;
		out.close();
		assert(out.good());
	}

	// Check compressed antline strips, folds, rotated ports and shared toggles.
	{
		auto checkAntlineChamber = [&](const Chamber &c, const string &senderName,
		                               int &straightCount, int &cornerCount) -> std::vector<ParsedOverlay> {
			string out;
			assert(ExportVMF(c,catalog,false,false,out));
			CheckBrushes(out);
			int64_t ce, cb, cs, co;
			assert(CountVMF(c,catalog,false,ce,cb,cs,co));
			auto all = ParseOverlays(out);
			assert(int64_t(all.size()) == co);
			MapBudget mb = c.MeasureBudget(catalog);
			assert(mb.fractions[3] == co/512.0f);
			straightCount = cornerCount = 0;
			std::set<std::tuple<string,string,string,string>> unique;
			std::vector<ParsedOverlay> mine;
			for ( const auto &ov : all )
			{
				if ( ov.Get("targetname") != senderName ) continue;
				CheckAntLineOverlay(ov);
				assert(unique.insert(std::make_tuple(ov.Get("material"),ov.Get("origin"),ov.Get("BasisV"),ov.Get("StartV"))).second);
				if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor" )
					++cornerCount;
				else
					++straightCount;
				mine.push_back(ov);
			}
			return mine;
		};

		// The pedestal's west port and the funnel's east port align at
		// y = 456. BasisV points west but all four brush IDs increase.
		Chamber c;
		c.Initialize();
		Item b;
		b.type = "ITEM_BUTTON_PEDESTAL";
		b.pos = {6,3,0};
		c.items.push_back(b);
		Item r;
		r.type = "ITEM_TBEAM";
		r.pos = {1,3,0};
		c.items.push_back(r);
		c.connections.push_back({3,4,"CONNECTION_STANDARD"});
		// Isolate a bridge's interior point with a clear backing tile.
		// The panel occupies x=160. Its matching sign crosses x=128.
		{
			Chamber seam = c;
			seam.items[4].type = "ITEM_LIGHT_BRIDGE";
			seam.items[4].visibility = ConnectionVisibility::Signage;
			Catalog ports = catalog;
			auto &bridge = ports.at("ITEM_LIGHT_BRIDGE");
			bridge.points.resize(1);
			bridge.occupied.clear();
			string output;
			assert(ExportVMF(seam,ports,false,true,output));
			bool found = false;
			for ( const auto &sign : ParseOverlays(output) )
			{
				if ( sign.Get("origin") != "128 400 0" ) continue;
				assert(sign.Get("material") == "signage/shape05");
				assert(sign.Get("targetname") == "@button3_indicator");
				assert(sign.Get("sides") == "249 2436");
				found = true;
			}
			assert(found);
		}
		int sc = 0, cc = 0;
		auto ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc == 1 && sc == 1);
		{
			Chamber floor = c;
			floor.items[3].properties["ITEM_PROPERTY_TIMER_DELAY"] = "17";
			floor.connections[0].type = "CONNECTION_TBEAM_POLARITY";
			string output;
			assert(ExportVMF(floor,catalog,false,false,output));
			CheckPedestalPanel(output,10,"272 464 64","0 90 0",17);
		}
		for ( const auto &ov : ovs )
		{
			if ( ov.Get("StartV") == "1" )
			{
				assert(ov.Get("origin") == "760 456 0");
				assert(ov.Get("sides") == "11184");
			}
			else
			{
				assert(ov.Get("origin") == "504 456 0");
				assert(ov.Get("StartV") == "31" && ov.Get("BasisV") == "-1 0 0");
				assert(ov.Get("sides") == "4623 6810 8997 11184");
			}
		}

		// The same wire climbs both sides of a step. Each change of
		// surface splits the run without adding a planar corner.
		Chamber step = c;
		for ( int y = 0; y < 6; ++y ) step.grid.At({4,y,0}).solid = true;
		ovs = checkAntlineChamber(step,"@button3_indicator",sc,cc);
		assert(cc == 1 && sc == 5);
		int walls = 0;
		for ( const auto &ov : ovs )
		{
			Cell normal = ParseVec(ov.Get("BasisNormal"));
			if ( !normal.x ) continue;
			assert(ov.Get("StartV") == "8");
			walls |= normal.x > 0 ? 1 : 2;
		}
		assert(walls == 3);

		// A panel in the path blocks the whole floor tile (4,3,0).
		Item panel;
		panel.type = "ITEM_PANEL_ANGLED";
		panel.pos = {4,3,0};
		c.items.push_back(panel);
		ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc > 1 && sc > 1);
		for ( const auto &ov : ovs )
		{
			std::istringstream sides(ov.Get("sides"));
			int id;
			while ( sides >> id ) assert(id != 8997);
		}

		// A turn and the sender dot use the canonical in-plane axes on
		// each wall and on the ceiling, including a polarity connection.
		struct FaceCase { Cell a, b, angles, normal, u, v; const char *link; };
		const FaceCase faceCases[] = {
			{ {0,1,0}, {0,3,2}, {-90,180,0}, {1,0,0},  {0,0,-1}, {0,1,0},  "CONNECTION_STANDARD" },
			{ {2,0,0}, {4,0,2}, {-90,-90,0}, {0,1,0},  {0,0,-1}, {-1,0,0}, "CONNECTION_STANDARD" },
			{ {7,1,0}, {7,3,2}, {-90,0,0},   {-1,0,0}, {0,0,-1}, {0,-1,0}, "CONNECTION_STANDARD" },
			{ {1,5,0}, {3,5,2}, {-90,90,0},  {0,-1,0}, {0,0,-1}, {1,0,0},  "CONNECTION_STANDARD" },
			{ {1,1,3}, {3,3,3}, {0,180,180}, {0,0,-1}, {0,1,0},  {1,0,0},  "CONNECTION_TBEAM_POLARITY" },
		};
		for ( const FaceCase &fc : faceCases )
		{
			c.Initialize();
			Item s, t;
			s.type = "ITEM_LASER_CATCHER_CENTER";
			s.pos = fc.a;
			s.angles = fc.angles;
			t.type = "ITEM_TBEAM";
			t.pos = fc.b;
			t.angles = fc.angles;
			c.items.push_back(s);
			c.items.push_back(t);
			c.connections.push_back({3,4,fc.link});
			ovs = checkAntlineChamber(c,"@lasercatch3_indicator",sc,cc);
			// Both the first dot and the strip leaving it project onto
			// the four beveled strips of the recessed catcher.
			assert(cc == 2 && sc == 2);
			std::vector<int> catcher;
			int backed = 0;
			for ( const auto &ov : ovs )
			{
				std::istringstream sides(ov.Get("sides"));
				std::vector<int> extras;
				int id;
				while ( sides >> id )
					if ( id > reservedIDs ) extras.push_back(id);
				if ( !extras.empty() )
				{
					++backed;
					if ( catcher.empty() ) catcher = extras;
					assert(extras.size() == 4 && extras == catcher);
				}
				if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor" )
				{
					assert(ParseVec(ov.Get("BasisNormal")) == fc.normal);
					assert(ParseVec(ov.Get("BasisU")) == fc.u);
					assert(ParseVec(ov.Get("BasisV")) == fc.v);
				}
			}
			assert(backed == 2);
		}

		// Standard and polarity links can use different point pairs.
		// All links from the same sender still share a single toggle.
		c.Initialize();
		b.pos = {2,3,0};
		c.items.push_back(b);
		Item r1, r2;
		r1.type = "ITEM_LIGHT_BRIDGE";
		r1.pos = {7,3,0};
		c.items.push_back(r1);
		r2.type = "ITEM_TBEAM";
		r2.pos = {4,5,0};
		c.items.push_back(r2);
		c.connections.push_back({3,4,"CONNECTION_STANDARD"});
		c.connections.push_back({3,5,"CONNECTION_STANDARD"});
		c.connections.push_back({3,5,"CONNECTION_TBEAM_POLARITY"});
		c.connections.push_back({3,1,"CONNECTION_STANDARD"});
		string multiOut;
		assert(ExportVMF(c,catalog,false,false,multiOut));
		assert(Count(multiOut,"indicator_toggle.vmf") == 1);
		assert(Count(multiOut,"indicator_toggle10") == 3); // Activate + Deactivate wire + toggle targetname
		assert(Count(multiOut,"instances/p2editor/indicator_panel.vmf") == 4);
		for ( int i = 11; i <= 14; ++i )
			assert(Count(multiOut,"indicator_panel"+std::to_string(i)+"\x1binstance:indicator_timer_start_rl") == 1);
		ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		const auto routes = LayoutIndicators(c,catalog);
		assert(routes.size() == c.connections.size());
		size_t strips = 0;
		for ( const auto &entry : routes )
		{
			assert(!entry.second.empty());
			strips += entry.second.size();
		}
		assert(ovs.size() == strips);
	}
	std::puts("VMF geometry, IDs, preview/export, coop, I/O, fields, droppers, catapults and antline corners passed");
}
