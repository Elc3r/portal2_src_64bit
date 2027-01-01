#include "../interface.h"
#include "../itemrailplatform.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;
using std::string;

static size_t Count( const string &text, const string &key )
{
	size_t result = 0;
	for ( size_t pos = text.find(key); pos != string::npos; pos = text.find(key,pos+key.length()) )
		++result;
	return result;
}

int main( int argc, char **argv )
{
	assert(argc == 2);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],source.c_str()) && ParseCatalog(*data,catalog));
	Chamber room;
	room.Initialize();
	Item lift;
	lift.type = "ITEM_RAIL_PLATFORM";
	lift.pos = {3,2,0};
	assert(room.Place(catalog,lift) && room.Valid(catalog));
	Rail rail;
	assert(rail.Read(room,3) && rail.Length() == 0);
	string vmf;
	assert(ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"lift_track_single.vmf") == 1);
	int64_t entities,brushes,sides,overlays;
	assert(CountVMF(room,catalog,false,entities,brushes,sides,overlays));
	rail.axis = 1;
	assert(ResizeRail(room,catalog,3,rail) && rail.Read(room,3) && rail.axis == 1);
	rail.axis = 0;
	rail.behind = 1;
	rail.ahead = 2;
	assert(ResizeRail(room,catalog,3,rail));
	assert(ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"lift_track_single.vmf") == 0);
	assert(Count(vmf,"lift_track_bottom.vmf") == 1 && Count(vmf,"lift_track_top.vmf") == 1);
	assert(Count(vmf,"lift_track_middle.vmf") == 2 && Count(vmf,"lift_platform_oscillate.vmf") == 1);
	assert(Count(vmf,"$travel_distance 384") == 1 && Count(vmf,"$starting_position 0.333333") == 1);
	assert(Count(vmf,"$travel_direction 0 0 0") == 1);
	int64_t e,b,s,o;
	assert(CountVMF(room,catalog,false,e,b,s,o));
	assert(e-entities == 6 && b-brushes == 16 && s-sides == 108 && o == overlays);
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","1"));
	assert(!room.ItemIssues(catalog)[3]);
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","0"));
	assert(room.ItemIssues(catalog)[3] == NoConnections && room.Valid(catalog));
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","1"));
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_OSCILLATE","0"));
	assert(room.ItemIssues(catalog)[3] == NoConnections && room.Valid(catalog));
	rail.behind = 2;
	assert(ResizeRail(room,catalog,3,rail) && ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"lift_platform.vmf") == 1 && Count(vmf,"$starting_position 0.5") == 1);
	assert(Count(vmf,"$travel_direction 0 180 0") == 1);
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {2,2,0};
	assert(!room.Place(catalog,button));
	button.pos = {6,2,0};
	assert(room.Place(catalog,button) && room.Connect(catalog,8,3,"CONNECTION_STANDARD"));
	assert(!room.ItemIssues(catalog)[3]);
	rail.ahead = 3;
	assert(!ResizeRail(room,catalog,3,rail));
	assert(rail.Read(room,3) && rail.ahead == 2 && rail.behind == 2);
	rail.axis = 1;
	rail.ahead = 1;
	assert(ResizeRail(room,catalog,3,rail) && ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"$travel_direction 0 270 0") == 1 && Count(vmf,"$starting_position 0.333333") == 1);
	assert(Count(vmf,"raillift3\x1binstance:counter;Add") == 1);
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	PuzzleFilesInfo_t info = {};
	WritePuzzle(*puzzle,room,info,true);
	bool dirty = false;
	Chamber loaded;
	assert(ReadPuzzle(*puzzle,loaded,info,dirty) && loaded.Valid(catalog));
	assert(rail.Read(loaded,3) && rail.axis == 1 && rail.behind == 2 && rail.ahead == 1);
	assert(loaded.Copy(catalog,3,{4,2,0}) && rail.Read(loaded,9) && rail.Length() == 3);
	assert(!loaded.Copy(catalog,3,{1,0,0}) && loaded.items.size() == 14);
	assert(loaded.Remove(9));
	Item rotated = loaded.items[3];
	assert(RotateOnSurface(rotated) && loaded.Place(catalog,rotated,3));
	assert(rail.Read(loaded,3) && rail.axis == 1 && rail.Length() == 3);
	assert(ExportVMF(loaded,catalog,false,false,vmf) && Count(vmf,"$travel_direction 0 270 0") == 1);
	loaded.items[5].pos = {3,3,0};
	assert(!loaded.Valid(catalog) && !ExportVMF(loaded,catalog,false,false,vmf));
	assert(room.Remove(3) && room.connections.empty() && room.items.size() == 4);
	std::puts("Rail extents, rotations, copies, collisions, VMF tracks, budget and P2C passed");
}
