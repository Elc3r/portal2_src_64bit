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

struct ParsedOverlay
{
	std::map<string,string> kv;
	string Get( const string &k ) const
	{
		auto it = kv.find(k);
		return it == kv.end() ? string() : it->second;
	}
};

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
					result.push_back(current);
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

static Cell ParseVec( const string &s )
{
	int x = 0, y = 0, z = 0;
	assert(std::sscanf(s.c_str(),"%d %d %d",&x,&y,&z) == 3);
	return Cell(x,y,z);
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
		assert(length == 64 || length == 48 || length == 32);
		assert(ov.Get("EndU") == "0.25");
		assert(ov.Get("StartV") == std::to_string(length/16));
	}
}

static size_t Count( const string &text, const string &needle )
{
	size_t result = 0;
	for ( size_t p = text.find(needle); p != string::npos; p = text.find(needle,p+needle.size()) )
		++result;
	return result;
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
		if ( std::sscanf(line.c_str()," \"sides\" \"%d\"",&id) == 1 )
			assert(sideIDs.count(id));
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

int main( int argc, char **argv )
{
	assert(argc >= 2 && argc <= 4);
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
	assert(Count(text,"anim_wp/framework/backpanels_cheap") == 180);
	assert(Count(text,"anim_wp/framework/squarebeams") == 180*4);
	assert(Count(text,"instances/p2editor/point_light.vmf") == 4);
	assert(Count(text,"\"sides\" \"13616\"") == 2);
	assert(text.find("\"origin\" \"784 768 144\"") != string::npos);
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
	assert(Count(dev,"$no_player_start 0") == 2);
	assert(Count(dev,"$no_player_start 1") == 0);
	assert(dev.find("door_entrance_coop_1.vmf") != string::npos);
	assert(dev.find("coop_exit.vmf") != string::npos);
	assert(dev.find("elevator_exit.vmf") == string::npos);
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
	{
		Chamber paired = chamber;
		paired.items[1].visibility = ConnectionVisibility::Signage;
		auto signs = LayoutConnectionSigns(paired,catalog);
		assert(signs.size() == 1 && signs.begin()->second.size() == 2);
		for ( const ConnectionSign &sign : signs.begin()->second )
			assert(paired.grid.Exposed(sign.cell,sign.face));
		string output;
		assert(ExportVMF(paired,catalog,false,true,output));
		assert(Count(output,"signage/shape05") == 2 && !Count(output,"indicator_toggle.vmf"));
		assert(output.find("doorexit1\x1binstance:counter;Add") != string::npos);
		paired.items.back().visibility = ConnectionVisibility::Hidden;
		assert(LayoutConnectionSigns(paired,catalog).empty());
		assert(ExportVMF(paired,catalog,false,true,output));
		assert(!Count(output,"signage/shape05") && !Count(output,"indicator_toggle.vmf"));
		assert(output.find("doorexit1\x1binstance:counter;Add") != string::npos);
	}
	auto route = RouteConnection(chamber.grid,button,chamber.items[1]);
	assert(!route.empty() && route.front().face == 2 && route.back().face == 4);
	for ( size_t i = 1; i < route.size(); ++i )
		assert(route[i-1].to == route[i].from);
	{
		auto parsed = ParseOverlays(text);
		int64_t pe, pb, ps, po;
		assert(CountVMF(chamber,catalog,false,pe,pb,ps,po));
		assert(int64_t(parsed.size()) == po);
		MapBudget b = chamber.MeasureBudget(catalog);
		assert(b.fractions[3] == po/512.0f);
		int straight64 = 0, straight48 = 0, corners = 0;
		bool foundCorner = false, foundIn = false, foundOut = false;
		for ( const auto &ov : parsed )
		{
			if ( ov.Get("targetname") != "@button3_indicator" ) continue;
			CheckAntLineOverlay(ov);
			if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor" )
			{
				++corners;
				if ( ov.Get("origin") == "832 448 0" )
				{
					assert(ov.Get("BasisNormal") == "0 0 1");
					assert(ov.Get("BasisU") == "0 -1 0");
					assert(ov.Get("BasisV") == "1 0 0");
					foundCorner = true;
				}
			}
			else
			{
				if ( ov.Get("StartV") == "4" ) ++straight64;
				else if ( ov.Get("StartV") == "3" ) ++straight48;
				if ( ov.Get("origin") == "792 448 0" )
				{
					assert(ov.Get("StartV") == "3" && ov.Get("BasisV") == "1 0 0" && ov.Get("BasisU") == "0 -1 0");
					foundIn = true;
				}
				if ( ov.Get("origin") == "832 488 0" )
				{
					assert(ov.Get("StartV") == "3" && ov.Get("BasisV") == "0 1 0" && ov.Get("BasisU") == "1 0 0");
					foundOut = true;
				}
			}
		}
		assert(corners == 1 && straight48 == 2 && straight64 == 11);
		assert(foundCorner && foundIn && foundOut);
		assert(po == 2 + 14);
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
	CheckBrushes(text);
	chamber.items[hazard].properties["ITEM_PROPERTY_BARRIER_HAZARD_TYPE"] = "1";
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"$skin 2") == 2);
	assert(Count(text,"trigger_hurt") == 1);
	assert(Count(text,"\"targetname\" \"barrierhazard3_brush\"") == 2);
	assert(Count(text,"trigger_portal_cleanser") == 0);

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
	assert(Count(text,"\"replace04\" \"$max_blob_speed 0\"") == 1);
	assert(Count(text,"$blobs_per_second 10") == 1);
	assert(Count(text,"\"paintinmap\" \"1\"") == 1);
	assert(Count(text,"instance:animate_angled_relay;Trigger") == 1);
	assert(Count(text,"signage/signage_overlay_catapult") == 2);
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
		// A wall mount offsets the origin along its normal, not Z.
		launcher.properties["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] = "0";
		launcher.angles = {-90,-90,0};
		launcher.pos = {2,0,1};
		vertical.items[target] = chamber.items[target];
		assert(ExportVMF(vertical,catalog,false,false,vmf));
		assert(Count(vmf,"\"origin\" \"320 4 192\"") == 1);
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
	assert(CountVMF(chamber,catalog,false,entities,brushes,sides,overlays));
	Item wall = chamber.items[4];
	wall.pos = {0,3,1};
	wall.angles = {-90,180,0};
	assert(chamber.Place(catalog,wall,4) && chamber.Valid(catalog));
	assert(ExportVMF(chamber,catalog,false,false,text));
	assert(Count(text,"\"targetname\" \"paintdropper4-target\"\n\t\"origin\" \"448 448 0\"") == 1);
	assert(Count(text,"\"targetname\" \"paintdropper4-catapult\"\n\t\"origin\" \"48 448 192\"") == 1);
	assert(Count(text,"\"physicsSpeed\" \"392.173\"") == 1);
	int64_t e, b, s, o;
	assert(CountVMF(chamber,catalog,false,e,b,s,o));
	assert(e == entities+2 && b == brushes+1 && s == sides+6 && o == overlays);
	CheckBrushes(text);
	if ( argc == 4 )
	{
		std::ofstream out(argv[3]);
		out << text;
		out.close();
		assert(out.good());
	}

	// Antline corner coverage: straight-with-3D-fold (no coplanar corner),
	// 3D outside fold around a pillar (no coplanar corner), wall and ceiling
	// coplanar 90-degree corners, multiple links per sender (shared prefix,
	// T-junction, shared corner, no duplicates, one toggle), and cutout skip.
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
			std::set<std::tuple<string,string,string>> unique;
			std::vector<ParsedOverlay> mine;
			for ( const auto &ov : all )
			{
				if ( ov.Get("targetname") != senderName ) continue;
				CheckAntLineOverlay(ov);
				assert(unique.insert(std::make_tuple(ov.Get("targetname"),ov.Get("material"),ov.Get("origin"))).second);
				if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor" )
					++cornerCount;
				else
					++straightCount;
				mine.push_back(ov);
			}
			return mine;
		};

		// 1. Straight floor-to-wall 3D inside fold: no coplanar corner.
		Chamber c;
		c.Initialize();
		Item b;
		b.type = "ITEM_BUTTON_PEDESTAL";
		b.pos = {6,3,0};
		c.items.push_back(b);
		c.connections.push_back({3,1,"CONNECTION_STANDARD"});
		int sc = 0, cc = 0;
		auto ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc == 0 && sc == 5);
		for ( const auto &ov : ovs ) assert(ov.Get("StartV") == "4");

		// 2. 3D outside fold over a solid step across the chamber: no coplanar corner.
		c.Initialize();
		for ( int y = 0; y < 6; ++y ) c.grid.At({4,y,0}).solid = true;
		b.pos = {3,2,0};
		c.items.push_back(b);
		Item r;
		r.type = "ITEM_LIGHT_BRIDGE";
		r.pos = {5,2,0};
		c.items.push_back(r);
		c.connections.push_back({3,4,"CONNECTION_STANDARD"});
		auto stepRoute = RouteConnection(c.grid,c.items[3],c.items[4]);
		assert(!stepRoute.empty());
		bool sawOutsideFace = false;
		for ( const auto &seg : stepRoute )
			if ( seg.face == 3 || seg.face == 0 ) sawOutsideFace = true;
		assert(sawOutsideFace);
		ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc == 0 && sc == int(stepRoute.size()));
		for ( const auto &ov : ovs ) assert(ov.Get("StartV") == "4");

		// 3. Coplanar 90-degree corners on all non-floor orientations (walls 0,1,3,4 and ceiling 5).
		struct FaceCase { Cell a, b, angles, cornerOrigin, normal, u, v; const char *link; };
		const FaceCase faceCases[] = {
			{ {0,1,0}, {0,3,2}, {-90,180,0}, {0,448,64},    {1,0,0},  {0,0,-1}, {0,1,0},  "CONNECTION_STANDARD" },
			{ {2,0,0}, {4,0,2}, {-90,-90,0}, {576,0,64},    {0,1,0},  {0,0,-1}, {-1,0,0}, "CONNECTION_STANDARD" },
			{ {7,1,0}, {7,3,2}, {-90,0,0},   {1024,448,64}, {-1,0,0}, {0,0,-1}, {0,-1,0}, "CONNECTION_STANDARD" },
			{ {1,5,0}, {3,5,2}, {-90,90,0},  {448,768,64},  {0,-1,0}, {0,0,-1}, {1,0,0},  "CONNECTION_STANDARD" },
			{ {1,1,3}, {3,3,3}, {0,180,180}, {448,192,512}, {0,0,-1}, {0,1,0},  {1,0,0},  "CONNECTION_TBEAM_POLARITY" },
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
			assert(cc == 1);
			bool cornerOk = false;
			for ( const auto &ov : ovs )
			{
				if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_corner_floor" )
				{
					assert(ParseVec(ov.Get("origin")) == fc.cornerOrigin);
					assert(ParseVec(ov.Get("BasisNormal")) == fc.normal);
					assert(ParseVec(ov.Get("BasisU")) == fc.u);
					assert(ParseVec(ov.Get("BasisV")) == fc.v);
					cornerOk = true;
				}
			}
			assert(cornerOk);
		}

		// 4. Multiple links per sender: shared prefix, T-junction at (4,3,0),
		// second corner at (6,3,0), duplicate-free segments/corners, single toggle.
		c.Initialize();
		b.pos = {2,3,0};
		c.items.push_back(b); // 3
		Item r1, r2;
		r1.type = "ITEM_LIGHT_BRIDGE";
		r1.pos = {7,3,0};
		c.items.push_back(r1); // 4
		r2.type = "ITEM_TBEAM";
		r2.pos = {4,5,0};
		c.items.push_back(r2); // 5
		c.connections.push_back({3,4,"CONNECTION_STANDARD"});      // straight to (7,3,0)
		c.connections.push_back({3,5,"CONNECTION_STANDARD"});      // turns +Y at (4,3,0)
		c.connections.push_back({3,5,"CONNECTION_TBEAM_POLARITY"}); // identical route to (4,5,0): must not duplicate
		c.connections.push_back({3,1,"CONNECTION_STANDARD"});      // turns +Y at (6,3,0) -> exit
		string multiOut;
		assert(ExportVMF(c,catalog,false,false,multiOut));
		assert(Count(multiOut,"indicator_toggle.vmf") == 1);
		assert(Count(multiOut,"button3_toggle") == 3); // Activate + Deactivate wire + toggle targetname
		ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc == 2);
		int tArms = 0;
		for ( const auto &ov : ovs )
		{
			if ( ov.Get("material") == "signage/indicator_lights/indicator_lights_floor" )
			{
				string o = ov.Get("origin");
				// T-junction at (4,3,0) = (576,448,0): incoming (536,448,0), straight (616,448,0), turn (576,488,0)
				if ( o == "536 448 0" || o == "616 448 0" || o == "576 488 0" )
				{
					assert(ov.Get("StartV") == "3");
					++tArms;
				}
			}
		}
		assert(tArms == 3);

		// 5. Cutout directly at a coplanar 90-degree corner cell (4,3,0): skip both corner and segments on cutout.
		c.Initialize();
		b.pos = {2,3,0};
		c.items.push_back(b); // 3
		Item rCut;
		rCut.type = "ITEM_LIGHT_BRIDGE";
		rCut.pos = {4,5,0};
		c.items.push_back(rCut); // 4
		Item panel;
		panel.type = "ITEM_PANEL_ANGLED";
		panel.pos = {4,3,0};
		c.items.push_back(panel); // 5 (embedded cutout at (4,3,-1))
		c.connections.push_back({3,4,"CONNECTION_STANDARD"});
		ovs = checkAntlineChamber(c,"@button3_indicator",sc,cc);
		assert(cc == 0);
		for ( const auto &ov : ovs )
		{
			Cell p = ParseVec(ov.Get("origin"));
			assert(!(p.x >= 512 && p.x < 640 && p.y >= 384 && p.y < 512 && p.z == 0));
		}
	}
	std::puts("VMF geometry, IDs, preview/export, coop, I/O, fields, droppers, catapults and antline corners passed");
}
