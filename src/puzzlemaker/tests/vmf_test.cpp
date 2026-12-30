#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include "tier1/keyvalues.h"

using namespace peti;
using std::string;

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
	assert(text.find("door_frame_white.vmf\"\n\t\"origin\" \"832 704 64\"") != string::npos);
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
	auto route = RouteConnection(chamber.grid,button,chamber.items[1]);
	assert(!route.empty() && route.front().face == 2 && route.back().face == 4);
	for ( size_t i = 1; i < route.size(); ++i )
		assert(route[i-1].to == route[i].from);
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
	CheckBrushes(text);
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
	std::puts("VMF geometry, IDs, preview/export, coop, I/O, fields, droppers and catapults passed");
}
