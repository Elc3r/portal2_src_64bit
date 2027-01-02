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
	std::vector<RailGrip> grips;
	assert(RailGrips(room,3,grips) && grips.size() == 4);
	// No static ports in editoritems. The positive-X end carries four
	// rows and must move its attachment when the track grows.
	{
		Chamber preview = room;
		Item source;
		source.type = "ITEM_BUTTON_PEDESTAL";
		source.pos = {7,2,0};
		preview.items.push_back(source);
		preview.connections.push_back({int(preview.items.size()-1),3,"CONNECTION_STANDARD"});
		Catalog ports = catalog;
		ports[source.type].points = { {{1,0,0},{-1,5,0},{},0,0} };
		for ( int extension = 0; extension <= 2; ++extension )
		{
			if ( extension ) assert(DragRailGrip(preview,ports,3,0,1));
			auto paths = LayoutIndicators(preview,ports);
			const auto &path = paths.at(preview.connections.size()-1);
			assert(path.size() == 2 && path.front().center == Cell(888,344,0));
			const auto &run = path.back();
			assert(run.axis == Cell(-1,0,0) && run.dots == 23-8*extension);
			assert(run.center.x-8*(run.dots-1) == 520+128*extension);
		}
	}
	const Cell directions[] = {{1,0,0},{0,1,0},{-1,0,0},{0,-1,0}};
	for ( int i = 0; i < 4; ++i )
	{
		const RailGrip &grip = grips[i];
		assert(grip.id == i && grip.pos == lift.pos && grip.direction == directions[i]);
		assert(grip.outward == 0 && grip.normal == 0);
		Chamber preview = room;
		assert(DragRailGrip(preview,catalog,3,i,1));
		// Moving a handle keeps all four child identities and orientations.
		// In particular, +/-Y use slots 1 and 3, not rotated X handles.
		for ( int j = 0; j < 4; ++j )
		{
			const Item &child = preview.items[4+j];
			assert(child.angles == room.items[4+j].angles);
			assert(child.pos == (i == j ? lift.pos+directions[j] : lift.pos));
		}
		std::vector<RailGrip> ends;
		assert(RailGrips(preview,3,ends) && ends.size() == 2);
		const RailGrip &extended = ends[i/2];
		assert(extended.id == i && extended.pos == lift.pos+directions[i] && extended.outward == -0.5f);
		assert(ends[1-i/2].pos == lift.pos && ends[1-i/2].outward == 0);
		assert(!DragRailGrip(preview,catalog,3,(i+1)%4,1));
		assert(!DragRailGrip(preview,catalog,3,i,-2));
		assert(DragRailGrip(preview,catalog,3,i,-1));
		assert(RailGrips(preview,3,ends) && ends.size() == 4);
	}
	assert(!DragRailGrip(room,catalog,3,0,0) && !DragRailGrip(room,catalog,3,4,1));
	assert(!RailGrips(room,4,grips) && grips.empty());
	{
		Chamber preview = room;
		preview.grid.At({3,3,0}).solid = true;
		assert(RailGrips(preview,3,grips) && grips.size() == 3);
		assert(!DragRailGrip(preview,catalog,3,1,1));
		preview.grid.At({5,2,0}).solid = true;
		assert(DragRailGrip(preview,catalog,3,0,INT32_MAX));
		assert(rail.Read(preview,3) && rail.ahead == 1);
		assert(!DragRailGrip(preview,catalog,3,0,1));
		assert(!DragRailGrip(preview,catalog,3,0,INT32_MIN));
		assert(DragRailGrip(preview,catalog,3,2,1));
		assert(rail.Read(preview,3) && rail.ahead == 1 && rail.behind == 1);
	}
	{
		Chamber preview = room;
		assert(preview.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_OSCILLATE","0"));
		assert(DragRailGrip(preview,catalog,3,3,1));
		assert(RailGrips(preview,3,grips) && grips.size() == 1 && grips[0].id == 3);
		assert(!DragRailGrip(preview,catalog,3,1,1));
		assert(DragRailGrip(preview,catalog,3,3,-1));
		assert(RailGrips(preview,3,grips) && grips.size() == 4);
	}
	{
		Chamber preview = room;
		Item wall = preview.items[3];
		wall.pos = {0,3,1};
		wall.angles = {-90,180,0};
		assert(preview.Place(catalog,wall,3));
		assert(RailGrips(preview,3,grips) && grips.size() == 4 && grips[0].direction == Cell(0,0,1));
		assert(DragRailGrip(preview,catalog,3,0,10));
		assert(rail.Read(preview,3) && rail.ahead == 2 && rail.behind == 0);
	}
	{
		Chamber preview;
		preview.Initialize();
		preview.grid.At({3,2,0}).solid = true;
		preview.grid.At({4,2,0}).solid = true;
		preview.grid.At({6,2,0}).solid = true;
		Item raised = lift;
		raised.pos.z = 1;
		assert(preview.Place(catalog,raised));
		assert(DragRailGrip(preview,catalog,3,0,3));
		assert(rail.Read(preview,3) && rail.ahead == 1);
	}
	assert(rail.Read(room,3) && rail.Length() == 0);
	string vmf;
	assert(ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"lift_track_single.vmf") == 1);
	// A one-cell pocket at the forward end gets a grate as well as a
	// normal end segment. Turn the platform around, keeping the same
	// occupied cells, to check both world directions and the budget.
	for ( int dir : {1,-1} )
	{
		Chamber pocket = room;
		Item platform = lift;
		platform.angles.y = dir == 1 ? 0 : 180;
		assert(pocket.Place(catalog,platform,3));
		const int x = lift.pos.x+dir;
		pocket.grid.At({x+dir,2,0}).solid = true;
		pocket.grid.At({x,1,0}).solid = true;
		pocket.grid.At({x,3,0}).solid = true;
		pocket.grid.At({x,2,1}).solid = true;
		assert(DragRailGrip(pocket,catalog,3,0,1));
		assert(ExportVMF(pocket,catalog,false,false,vmf));
		const string grate = "lift_track_bottom_grate.vmf";
		assert(Count(vmf,grate) == 1);
		assert(Count(vmf,"lift_track_bottom.vmf") == 1 && Count(vmf,"lift_track_top.vmf") == 1);
		const size_t pos = vmf.find(grate);
		const string record = vmf.substr(pos,vmf.find('}',pos)-pos);
		assert(record.find(dir == 1 ? "576 320 64" : "320 320 64") != string::npos);
		assert(record.find(dir == 1 ? "\"0 0 0\"" : "\"0 180 0\"") != string::npos);
		int64_t e,b,s,o,e2,b2,s2,o2;
		assert(CountVMF(pocket,catalog,false,e,b,s,o));
		Chamber backwards = pocket;
		platform.angles.y = dir == 1 ? 180 : 0;
		Rail reversed;
		reversed.behind = 1;
		backwards.items[3].angles = platform.angles;
		assert(ResizeRail(backwards,catalog,3,reversed));
		assert(ExportVMF(backwards,catalog,false,false,vmf) && Count(vmf,grate) == 0);
		assert(CountVMF(backwards,catalog,false,e2,b2,s2,o2));
		assert(e-e2 == 2 && b-b2 == 4 && s-s2 == 24 && o == o2);
		pocket.grid.At({x,2,1}).solid = false;
		assert(ExportVMF(pocket,catalog,false,false,vmf) && Count(vmf,grate) == 0);
	}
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
	// Each extra track replaces a wall block with three hull brushes.
	assert(e-entities == 6 && b-brushes == 22 && s-sides == 144 && o == overlays);
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","1"));
	assert(!room.ItemIssues(catalog)[3]);
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","0"));
	assert(room.ItemIssues(catalog)[3] == NoConnections && room.Valid(catalog));
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_START_ACTIVE","1"));
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_OSCILLATE","0"));
	assert(room.ItemIssues(catalog)[3] == NoConnections && room.Valid(catalog));
	Rail retracted;
	assert(retracted.Read(room,3) && retracted.Length() == 0);
	assert(RailGrips(room,3,grips) && grips.size() == 4);
	assert(DragRailGrip(room,catalog,3,0,1));
	assert(room.SetProperty(catalog,3,"ITEM_PROPERTY_RAIL_OSCILLATE","0"));
	assert(retracted.Read(room,3) && retracted.ahead == 1);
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
	assert(!DragRailGrip(room,catalog,3,0,1));
	assert(rail.Read(room,3) && rail.ahead == 2 && rail.behind == 2);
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
	assert(loaded.items[5].pos == Cell(3,3,0) && loaded.items[7].pos == Cell(3,0,0));
	assert(loaded.Copy(catalog,3,{4,2,0}) && rail.Read(loaded,9) && rail.Length() == 3);
	assert(loaded.items[11].pos == Cell(4,3,0) && loaded.items[13].pos == Cell(4,0,0));
	assert(!loaded.Copy(catalog,3,{1,0,0}) && loaded.items.size() == 14);
	assert(loaded.Remove(9));
	Item rotated = loaded.items[3];
	assert(RotateOnSurface(rotated) && loaded.Place(catalog,rotated,3));
	assert(rail.Read(loaded,3) && rail.axis == 1 && rail.Length() == 3);
	assert(loaded.items[5].pos == Cell(2,2,0) && loaded.items[7].pos == Cell(5,2,0));
	assert(ExportVMF(loaded,catalog,false,false,vmf) && Count(vmf,"$travel_direction 0 270 0") == 1);
	loaded.items[5].pos = {3,3,0};
	assert(!loaded.Valid(catalog) && !ExportVMF(loaded,catalog,false,false,vmf));
	assert(room.Remove(3) && room.connections.empty() && room.items.size() == 4);
	std::puts("Rail grips, support gaps, extents, rotations, copies, collisions, VMF tracks, budget and P2C passed");
}
