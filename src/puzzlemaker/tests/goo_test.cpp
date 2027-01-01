#include "../interface.h"
#include "../itemgoo.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

using namespace peti;
using std::string;

static Item Goo( Cell p )
{
	Item item;
	item.type = "ITEM_GOO";
	item.pos = p;
	return item;
}

static size_t Count( const string &text, const string &part )
{
	size_t hits = 0;
	for ( size_t pos = 0; (pos = text.find(part,pos)) != string::npos; pos += part.size() ) ++hits;
	return hits;
}

// Inspect the actual solid independently of plane order and generated IDs.
static void CheckBounds( const string &solid, Cell low, Cell high )
{
	std::istringstream input(solid);
	string line;
	int planes = 0;
	while ( std::getline(input,line) )
	{
		if ( line.find("\"plane\"") == string::npos ) continue;
		Cell a,b,c;
		assert(std::sscanf(line.c_str()," \"plane\" \"(%d %d %d) (%d %d %d) (%d %d %d)\"",
			&a.x,&a.y,&a.z,&b.x,&b.y,&b.z,&c.x,&c.y,&c.z) == 9);
		assert(a.Inside(low,high) && b.Inside(low,high) && c.Inside(low,high));
		for ( int i = 0; i < 3; ++i )
		{
			if ( a.Axis(i) != b.Axis(i) || a.Axis(i) != c.Axis(i) ) continue;
			if ( a.Axis(i) == low.Axis(i) ) planes |= 1 << i;
			if ( a.Axis(i) == high.Axis(i) ) planes |= 1 << (i+3);
		}
	}
	assert(planes == 63);
}

// Hit and dissolve volumes are shallower than the visible water.
static void CheckTrigger( const string &entity, int x, bool hurt )
{
	const string origin = "\"origin\" \"" + std::to_string(x+64) + " 320 192\"";
	assert(entity.find(origin) != string::npos);
	assert(Count(entity,"TOOLS/TOOLSTRIGGER") == 6);
	assert(Count(entity,"\"StartDisabled\" \"0\"") == 1);
	if ( hurt )
	{
		assert(Count(entity,"\"spawnflags\" \"4097\"") == 1);
		assert(Count(entity,"\"damage\" \"1000\"") == 1);
		assert(Count(entity,"\"damagecap\" \"1000\"") == 1);
		assert(Count(entity,"\"damagetype\" \"262144\"") == 1);
	}
	else
	{
		assert(Count(entity,"\"spawnflags\" \"4104\"") == 1);
		assert(Count(entity,"\"wait\" \"0.1\"") == 1);
		assert(Count(entity,"\"OnStartTouch\"") == 2);
		assert(Count(entity,"!activator\x1bSilentDissolve\x1b\x1b" "0\x1b-1") == 1);
		assert(Count(entity,"!activator\x1bKill\x1b\x1b" "0.1\x1b-1") == 1);
	}
	CheckBounds(entity,{x,256,128},{x+128,640,hurt ? 205 : 154});
}

static void CheckWetPlatforms( const Chamber &pool, const Catalog &catalog )
{
	auto check = [&](Item item, bool submerged) {
		Chamber room = pool;
		const size_t index = room.items.size();
		assert(room.Place(catalog,item));
		assert(bool(room.ItemIssues(catalog)[index] & Submerged) == submerged);
		assert(room.Valid(catalog) == !submerged);
	};
	// The shallow floor is at the waterline. In the deep half, the
	// piston must extend through both wet cells to reach the air.
	Item lift;
	lift.type = "ITEM_RAIL_PLATFORM";
	lift.pos = {3,3,1};
	check(lift,false);
	lift.pos = {4,3,0};
	check(lift,true);
	lift.type = "ITEM_PISTON_PLATFORM";
	lift.properties["ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL"] = "1";
	check(lift,true);
	lift.properties["ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL"] = "2";
	check(lift,false);

	// The pane can lie flat over the pool, but rotating it upright
	// or lowering it one cell puts glass under water.
	Item pane;
	pane.type = "ITEM_BARRIER";
	pane.pos = {4,4,1};
	pane.angles = {90,-90,0};
	check(pane,false);
	pane.angles = {0,0,90};
	check(pane,true);
	pane.angles = {90,-90,0};
	pane.pos.z = 0;
	check(pane,true);
}

int main( int argc, char **argv )
{
	assert(argc == 3);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	assert(data->LoadFromBuffer(argv[1],source.c_str()));
	Catalog catalog;
	assert(ParseCatalog(*data,catalog));

	// Excavate a two-by-three pool. A second cut lowers the right
	// half without changing the height of the left-hand seed.
	Chamber room;
	room.Initialize();
	std::vector<Cell> floor = {{3,2,0},{3,3,0},{3,4,0},{4,2,0},{4,3,0},{4,4,0}};
	assert(room.EditFaces(catalog,floor,2,true));
	std::vector<Cell> deep = {{4,2,0},{4,3,0},{4,4,0}};
	assert(room.EditFaces(catalog,deep,2,true));
	assert(room.items[0].pos.z == 2 && room.items[1].pos.z == 2);
	assert(GooVolume(room).surfaces.empty());
	assert(room.Place(catalog,Goo({3,2,1})) && room.Valid(catalog));

	const GooVolume pool(room);
	assert(pool.surfaces.size() == 6 && !pool.Cheap());
	for ( int x = 3; x <= 4; ++x )
		for ( int y = 2; y <= 4; ++y )
		{
			const Cell p(x,y,1);
			assert(pool.surfaces[(x-3)*3+y-2] == p);
			assert(pool.Surface(p) && pool.Contains(p) && !pool.Contains({x,y,2}));
			assert(pool.Bottom(p) == Cell(x,y,x == 3 ? 1 : 0));
			assert(!pool.Surface({x,y,0}) && pool.Contains({x,y,0}) == (x == 4));
		}
	assert(!pool.Contains({2,2,1}) && !pool.Contains({4,3,-1}) && !pool.Surface(room.grid.Size()));
	// A picked surface anchors the two stock types that accept liquid.
	// A regular floor button at the same air cell has no solid support.
	for ( const char *type : {"ITEM_CUBE","ITEM_PAINT_SPLAT","ITEM_BUTTON_PEDESTAL"} )
	{
		Chamber above = room;
		Item item;
		item.type = type;
		item.pos = {4,4,2};
		const bool accepts = item.type != "ITEM_BUTTON_PEDESTAL";
		assert(above.Place(catalog,item) == accepts);
		assert(above.Valid(catalog));
		if ( accepts )
		{
			assert(above.items[4].pos == item.pos);
			assert(above.items[5].pos == Cell(4,4,5));
			// Dragging the dispenser across a deep column stops the cube
			// above the water, but its paint counterpart aims at the floor.
			Item dispenser = above.items[5];
			dispenser.pos = {4,3,5};
			assert(above.Place(catalog,dispenser,5) && above.Valid(catalog));
			assert(above.items[4].pos == Cell(4,3,item.type == "ITEM_CUBE" ? 2 : 0));
			dispenser.pos = {2,3,5};
			assert(above.Place(catalog,dispenser,5) && above.Valid(catalog));
			assert(above.items[4].pos == Cell(2,3,2));
		}
	}
	CheckWetPlatforms(room,catalog);
	for ( const char *type : {"ITEM_PANEL_ANGLED","ITEM_PANEL_CLEAR"} )
	{
		Chamber hinged = room;
		Item panel;
		panel.type = type;
		panel.pos = {3,3,1};
		assert(hinged.Place(catalog,panel) && hinged.Valid(catalog));
		hinged.items.back().pos = {4,3,0};
		assert(hinged.ItemIssues(catalog).back() & Submerged);
		assert(!hinged.Valid(catalog));
	}
	// Changing the world can flood a required door. The user must
	// still be able to edit the room and remove the source.
	Chamber open;
	open.Initialize();
	assert(open.Place(catalog,Goo({3,2,0})));
	assert(!open.Valid(catalog) && open.Valid(catalog,Chamber::Validation::Edit));
	assert(open.ItemIssues(catalog)[0] & Submerged);
	assert(open.ItemIssues(catalog)[3] == 0);
	assert(open.SetVolume(catalog,{3,4,0},{3,4,0},true));
	assert(open.Remove(3) && open.Valid(catalog) && GooVolume(open).surfaces.empty());
	Chamber invalid = room;
	invalid.items.back().properties["Enabled"] = "0";
	assert(GooVolume(invalid).surfaces.empty());
	invalid.items.back() = Goo({4,3,1});
	assert(GooVolume(invalid).surfaces.empty());
	invalid.items.back().angles = {-90,0,0};
	assert(GooVolume(invalid).surfaces == pool.surfaces);
	// A flooded cell far from the seed blocks both a pedestal and
	// antline routes at the bottom of the deeper column.
	Chamber blocked = room;
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {4,4,0};
	blocked.items.push_back(button);
	assert(blocked.ItemIssues(catalog).back() & Submerged);
	assert(!blocked.Valid(catalog));
	std::vector<bool> colliding;
	const auto masks = AntLineObstructions(room,catalog,colliding);
	const Cell size = room.grid.Size();
	for ( int z = 0; z <= 1; ++z )
		for ( int face = 0; face < 6; ++face )
			assert(masks[6*(4 + size.x*(4 + size.y*z))+face] == UINT64_MAX);

	Chamber duplicate = room;
	duplicate.items.push_back(Goo({3,4,1}));
	assert(GooVolume(duplicate).surfaces == pool.surfaces);
	// A higher donor can replace a previously flooded lower surface.
	duplicate.items.insert(duplicate.items.begin(),Goo({4,2,0}));
	const GooVolume raised(duplicate);
	assert(!raised.Cheap() && raised.surfaces == pool.surfaces && !raised.Surface({4,2,0}));

	string vmf;
	assert(ExportVMF(room,catalog,false,false,vmf));
	const string water = "NATURE/TOXICSLIME_A2_BRIDGE_INTRO";
	assert(Count(vmf,water) == 6);
	size_t column = 0;
	for ( Cell p : pool.surfaces )
	{
		column = vmf.find(water,column);
		assert(column != string::npos);
		const size_t start = vmf.rfind("\tsolid\n",column), end = vmf.find("\n\t}\n",column);
		assert(start != string::npos && end != string::npos);
		const string solid = vmf.substr(start,end-start);
		assert(Count(solid,"TOOLS/TOOLSNODRAW") == 5);
		assert(Count(solid,"\"uaxis\" \"[1 0 0 0] 1\"") == 1);
		assert(Count(solid,"\"vaxis\" \"[0 -1 0 0] 1\"") == 1);
		CheckBounds(solid,{128*p.x,128*p.y,p.x == 3 ? 128 : 0},{128*(p.x+1),128*(p.y+1),224});
		column = end;
	}
	assert(Count(vmf,"\"classname\" \"trigger_hurt\"") == 2);
	assert(Count(vmf,"\"classname\" \"trigger_multiple\"") == 2);
	int64_t entities, brushes, sides, overlays;
	assert(CountVMF(room,catalog,false,entities,brushes,sides,overlays));
	Chamber dry = room;
	assert(dry.Remove(3));
	int64_t dryEntities, dryBrushes, drySides, dryOverlays;
	assert(CountVMF(dry,catalog,false,dryEntities,dryBrushes,drySides,dryOverlays));
	assert(entities == dryEntities+4 && brushes == dryBrushes+10 && sides == drySides+60);
	assert(overlays == dryOverlays);
	for ( bool hurt : {true,false} )
	{
		const string key = hurt ? "\"classname\" \"trigger_hurt\"" : "\"classname\" \"trigger_multiple\"";
		size_t pos = 0;
		for ( int x : {384,512} )
		{
			pos = vmf.find(key,pos);
			assert(pos != string::npos);
			const size_t end = vmf.find("\n}\n",pos);
			assert(end != string::npos);
			CheckTrigger(vmf.substr(pos,end-pos),x,hurt);
			pos = end;
		}
	}
	std::ofstream out(argv[2]);
	out << vmf;
	out.close();
	assert(out.good());

	// The P2C stores the seed. Undo, redo and reload must derive the
	// whole surface again without persisting stale flooded cells.
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	PuzzleFilesInfo_t info = {};
	WritePuzzle(*puzzle,room,info,true);
	History history;
	history.Record(room);
	assert(room.Remove(3) && GooVolume(room).surfaces.empty());
	assert(history.Undo(room) && GooVolume(room).surfaces == pool.surfaces);
	assert(history.Redo(room) && GooVolume(room).surfaces.empty());
	bool dirty = false;
	assert(ReadPuzzle(*puzzle,room,info,dirty) && dirty && room.Valid(catalog));
	assert(room.items.size() == 4 && GooVolume(room).surfaces == pool.surfaces);

	// A second, isolated basin with a lower waterline switches both
	// surfaces to the cheap material. The intervening wall stays dry.
	assert(room.DeleteVolume(catalog,{1,3,0},{1,4,1}));
	assert(!GooVolume(room).Contains({1,3,0}));
	assert(room.Place(catalog,Goo({1,3,0})));
	const GooVolume two(room);
	assert(two.Cheap() && two.surfaces.size() == 8);
	assert(two.Surface({1,4,0}) && !two.Contains({1,4,1}) && !two.Contains({2,4,0}));
	assert(ExportVMF(room,catalog,false,false,vmf));
	assert(Count(vmf,"toxicslime_puzzlemaker_cheap") == 8);
	assert(Count(vmf,"\"classname\" \"trigger_hurt\"") == 3);
	assert(Count(vmf,"\"classname\" \"trigger_multiple\"") == 3);
	// Interrupt one Y run without disconnecting the pool. Reaching
	// the end of the grid must flush the final run as well.
	Chamber split = room;
	split.grid.At({3,3,1}).solid = true;
	split.grid.At({3,5,1}).solid = false;
	assert(ExportVMF(split,catalog,false,false,vmf));
	assert(Count(vmf,"\"classname\" \"trigger_hurt\"") == 4);
	assert(Count(vmf,"\"classname\" \"trigger_multiple\"") == 4);
	std::puts("Goo flood, depth, trigger spans, P2C, history and distinct liquid levels passed");
}
