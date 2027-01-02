#include "../datamodel.h"
#include "../itemexitdoor.h"
#include "../itemcatapult.h"
#include "../vmf.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include "../interface.h"
#include "../save_versioning.h"

using namespace peti;

#define CHECK( expression ) do { if ( !(expression) ) { \
	std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); return 1; } } while (0)

static Item Make( const char *type, Cell pos, Cell angles = Cell() )
{
	Item item;
	item.type = type;
	item.pos = pos;
	item.angles = angles;
	return item;
}

int main( int argc, char **argv )
{
	CHECK( argc == 2 || argc == 3 );
	std::ifstream file(argv[1]);
	CHECK( file.good() );
	std::string text( (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>() );
	KeyValues::AutoDelete data( "ItemData" );
	CHECK( data->LoadFromBuffer(argv[1], text.c_str()) );
	Catalog catalog;
	CHECK( ParseCatalog(*data,catalog) && catalog.size() == 42 );
	auto &button = catalog.at("ITEM_BUTTON_PEDESTAL");
	CHECK( button.defaults.at("ITEM_PROPERTY_TIMER_DELAY") == "3" );
	CHECK( button.indices.at("ITEM_PROPERTY_TIMER_DELAY") == 1 );
	CHECK( button.variables.at("ITEM_PROPERTY_TIMER_DELAY") == "timer_delay" );
	CHECK( button.outputs.at("CONNECTION_STANDARD").at("Activate") == "instance:relay_activated;OnTrigger" );
	CHECK( button.instances.size() == 1 && button.instances.front().entities == 7 );
	CHECK( button.subtypes[0].models[0].mesh == "switch.3ds" );
	CHECK( button.subtypes[0].sounds.at("SOUND_CREATED") == "P2Editor.PlaceButton" );
	CHECK( catalog.at("ITEM_ENTRY_DOOR").embedded.size() == 36 );
	CHECK( catalog.at("ITEM_CATAPULT").overlays.size() == 3 );
	CHECK( catalog.at("ITEM_LASER_CATCHER_CENTER").faces.size() == 4 );
	CHECK( catalog.at("ITEM_CUBE").subtypes.size() == 5 );
	CHECK( !catalog.at("ITEM_OBSERVATION_ROOM").copyable );

	// Collision voxels need not be anchors. Rotate the two mounting
	// points into world space before testing the inclusive bounds.
	{
		KeyValues::AutoDelete data("ItemData");
		const char fixture[] = R"kv("ItemData" { "Item" { "Type" "TEST" "Exporting" { "OccupiedVoxels" {
			"Voxel" { "Pos" "0 0 0" "Anchor" "0" }
			"Voxel" { "Pos" "1 0 0" }
			"Voxel" { "Pos" "0 1 0" "Anchor" "1" }
		} } } })kv";
		Catalog parsed;
		CHECK( data->LoadFromBuffer("anchors",fixture) && ParseCatalog(*data,parsed) );
		const Definition &def = parsed.at("TEST");
		CHECK( def.occupied.size() == 3 && def.anchors.size() == 2 );
		const Item rotated = Make("TEST",{3,2,0},{0,90,0});
		CHECK( !rotated.AnchorIn(def,{3,2,0},{3,2,0}) );
		CHECK( rotated.AnchorIn(def,{3,3,0},{3,3,0}) && rotated.AnchorIn(def,{2,2,0},{2,2,0}) );
	}

	Chamber stock;
	stock.Initialize();
	for ( int x = 0; x < 8; ++x )
	{
		for ( int y = 0; y < 6; ++y )
			CHECK( stock.grid.Portal(Cell(x,y,0),2) == !((x < 3 && y < 3) || (x >= 5 && y == 5)) );
		for ( int z = 0; z < 4; ++z )
			CHECK( stock.grid.Portal(Cell(x,5,z),4) == !(x >= 5 && z < 2) );
	}
	CHECK( !stock.grid.Portal(Cell(7,5,1),3) && stock.grid.Portal(Cell(7,4,1),3) );

	// Isolate the 8x8 port lattice from item footprints. The two ports
	// are one dot outside their respective tiles on the same row.
	{
		Chamber room;
		room.grid = stock.grid;
		room.items = { Make("FROM",{5,2,0}), Make("TO",{1,2,0}) };
		room.connections = { {0,1,"CONNECTION_BOX_DROPPER"}, {0,1,"CONNECTION_STANDARD"} };
		Catalog ports;
		ports["FROM"].points = { {{1,0,0},{-1,4,0},{-2,5,0},0,0} };
		ports["TO"].points = { {{-1,0,0},{8,4,0},{9,5,0},1,0} };
		auto routes = LayoutIndicators(room,ports);
		CHECK( routes.size() == 1 && routes.count(1) && routes.at(1).size() == 2 );
		CHECK( routes.at(1)[0].corner != routes.at(1)[1].corner );
		for ( const auto &strip : routes.at(1) )
		{
			CHECK( strip.face == 2 && strip.cell == Cell(4,2,0) );
			if ( strip.corner )
				CHECK( strip.center == Cell(632,328,0) && strip.dots == 1 );
			else
				CHECK( strip.center == Cell(440,328,0) && strip.dots == 23 && strip.axis == Cell(-1,0,0) );
		}

		// A perpendicular wire can cross the occupied row at (456,328)
		// without a detour. Its start dot and straight span stay distinct.
		Chamber crossing = room;
		crossing.items.push_back(Make("NORTH",{3,5,0}));
		crossing.items.push_back(Make("SOUTH",{3,0,0}));
		crossing.connections.push_back({2,3,"CONNECTION_TBEAM_POLARITY"});
		ports["NORTH"].points = { {{0,1,0},{4,-1,0},{},0,0} };
		ports["SOUTH"].points = { {{0,-1,0},{4,8,0},{},0,0} };
		routes = LayoutIndicators(crossing,ports);
		CHECK( routes.size() == 2 && routes.count(2) && routes.at(2).size() == 2 );
		CHECK( routes.at(2)[0].corner != routes.at(2)[1].corner );
		for ( const auto &strip : routes.at(2) )
			if ( !strip.corner )
				CHECK( strip.center == Cell(456,376,0) && strip.axis == Cell(0,-1,0) && strip.dots == 31 );

		// A single obstructed tile forces a detour. A goo source would
		// flood the entire open floor, including both endpoints.
		ports["BLOCK"].occupied.push_back({{},0,4,{}});
		// Check every dot, including those inside a multi-tile strip.
		Chamber blocked = room;
		blocked.items.push_back(Make("BLOCK",{3,2,0}));
		routes = LayoutIndicators(blocked,ports);
		CHECK( routes.count(1) && routes.at(1).size() > 2 );
		for ( const auto &strip : routes.at(1) )
			for ( int i = 0; i < strip.dots; ++i )
			{
				const int t = 8*(2*i+1-strip.dots);
				const Cell p = strip.center + Cell(t*strip.axis.x,t*strip.axis.y,t*strip.axis.z);
				CHECK( !p.Inside({384,256,0},{511,383,127}) );
			}

		// A higher-priority receiver port wins even if it forces a bend.
		ports["TO"].points.push_back({{-1,0,0},{8,2,0},{9,3,0},0,1});
		routes = LayoutIndicators(room,ports);
		CHECK( routes.count(1) && routes.at(1).size() > 2 );
		bool reachesPort = false;
		for ( const auto &strip : routes.at(1) )
			if ( strip.axis == Cell(-1,0,0) && strip.center + Cell(-8*(strip.dots-1),0,0) == Cell(264,296,0) )
				reachesPort = true;
		CHECK( reachesPort );

		// Taking the first sender port promotes group 0's lower row.
		// It then beats the more distant group 1 port on cost.
		Chamber paired = room;
		paired.items.push_back(Make("SECOND",{1,2,0}));
		paired.connections.push_back({0,2,"CONNECTION_STANDARD"});
		Catalog grouped = ports;
		grouped["TO"].points.resize(1);
		grouped["SECOND"].points = { {{-1,0,0},{8,2,0},{},0,0} };
		grouped["FROM"].points.push_back({{1,0,0},{-1,0,0},{},0,1});
		grouped["FROM"].points.push_back({{1,0,0},{-1,2,0},{},1,0});
		routes = LayoutIndicators(paired,grouped);
		CHECK( routes.size() == 2 && routes.at(1).front().center == Cell(632,328,0) );
		CHECK( routes.at(2).size() == 2 && routes.at(2).front().center == Cell(632,296,0) );
		grouped["FROM"].points.back().group = 2;
		routes = LayoutIndicators(paired,grouped);
		CHECK( routes.at(2).front().center == Cell(632,264,0) );

		// No connected surface between the two islands. Both automatic
		// signs are centered halfway between Pos and SignageOffset.
		Chamber islands = room;
		for ( int y = 0; y < 6; ++y )
			for ( int z = 0; z < 4; ++z )
				islands.grid.At({3,y,z}).solid = true;
		ConnectionSigns signs;
		CHECK( LayoutIndicators(islands,ports,&signs).empty() );
		CHECK( signs.size() == 1 && signs.at(1).size() == 2 );
		CHECK( signs.at(1)[0].center == Cell(624,336,0) && signs.at(1)[1].center == Cell(272,304,0) );
		CHECK( !LayoutIndicators(room,ports,&signs).empty() && signs.empty() );

		// An exterior port against a step folds its whole attachment up
		// the wall. The paired shape moves another 32 units above it.
		Chamber step = room;
		step.items[0].properties["ITEM_PROPERTY_TIMER_DELAY"] = "4";
		step.items[1].visibility = ConnectionVisibility::Signage;
		step.grid.At({2,2,0}).solid = true;
		Catalog edges = ports;
		edges["TO"].points.resize(1);
		IndicatorPanels panels;
		auto edgeLayout = [&]() { return LayoutIndicators(step,edges,&signs,&panels); };
		CHECK( edgeLayout().empty() && panels.count(1) && signs.at(1).size() == 2 );
		CHECK( panels.at(1).center == Cell(256,336,16) && panels.at(1).face == 3 );
		CHECK( panels.at(1).axis == Cell(0,-1,0) && panels.at(1).cell == Cell(1,2,0) );
		CHECK( signs.at(1)[1].center == Cell(256,336,48) && signs.at(1)[1].face == 3 );

		// A laser's interior port leaves its panel on the floor. Only
		// the shape crosses the edge, sampling 8 and 16 units from it.
		edges["TO"].points = { {{-1,0,0},{6,4,0},{7,5,0},0,0} };
		CHECK( edgeLayout().empty() && panels.count(1) && signs.at(1).size() == 2 );
		CHECK( panels.at(1).center == Cell(240,336,0) && panels.at(1).face == 2 );
		CHECK( signs.at(1)[1].center == Cell(256,336,12) && signs.at(1)[1].face == 3 );
		step.grid.At({2,2,0}).solid = false;
		step.items.push_back(Make("BLOCK",{2,2,0}));
		CHECK( edgeLayout().empty() && panels.at(1).center == Cell(240,336,0) );
		CHECK( signs.at(1).size() == 1 && signs.at(1)[0].center == Cell(624,336,0) );

		// Reverse the step. The sign folds down the outside face.
		step.items.pop_back();
		step.items[1].pos.z = 1;
		step.grid.At({1,2,0}).solid = true;
		CHECK( edgeLayout().empty() && panels.at(1).center == Cell(240,336,128) );
		CHECK( signs.at(1).size() == 2 && signs.at(1)[1].cell == Cell(2,2,0) );
		CHECK( signs.at(1)[1].center == Cell(256,336,116) && signs.at(1)[1].face == 0 );

		// Rotating the receiver onto the west wall folds the same row
		// through the seam. A fold splits a strip without a corner dot.
		room.items[1] = Make("TO",{0,2,2},{-90,180,0});
		ports["TO"].points = { {{1,0,0},{-1,3,0},{},0,0} };
		routes = LayoutIndicators(room,ports);
		CHECK( routes.count(1) && routes.at(1).size() == 3 );
		int floorDots = 0, wallDots = 0, corners = 0;
		for ( const auto &strip : routes.at(1) )
		{
			if ( strip.corner ) ++corners;
			else if ( strip.face == 2 && strip.axis == Cell(-1,0,0) ) floorDots += strip.dots;
			else if ( strip.face == 0 && strip.axis == Cell(0,0,1) ) wallDots += strip.dots;
		}
		CHECK( corners == 1 && floorDots == 39 && wallDots == 16 );
		room.items[1].visibility = ConnectionVisibility::Signage;
		CHECK( LayoutIndicators(room,ports).empty() );
		room.items[1].visibility = ConnectionVisibility::Antline;
		room.items[0].visibility = ConnectionVisibility::Hidden;
		CHECK( LayoutIndicators(room,ports).empty() );
		room.items[0].visibility = ConnectionVisibility::Antline;
		room.items[1].properties["Enabled"] = "0";
		CHECK( LayoutIndicators(room,ports).empty() );
		room.items[1].properties.erase("Enabled");
		ports["TO"].points.clear();
		CHECK( LayoutIndicators(room,ports).empty() );
	}

	// Stock preview. A pedestal connects to the exit through real
	// editoritems ports on the floor and the positive-Y wall.
	{
		Chamber preview = stock;
		CHECK( preview.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{4,3,0})) );
		CHECK( preview.Connect(catalog,3,1,"CONNECTION_STANDARD") );
		const auto routes = LayoutIndicators(preview,catalog);
		CHECK( routes.count(0) );
		bool floor = false, wall = false;
		for ( const auto &strip : routes.at(0) )
		{
			CHECK( preview.grid.Exposed(strip.cell,strip.face) );
			if ( strip.face == 2 && strip.center.z == 0 ) floor = true;
			if ( strip.face == 4 && strip.center.y == 768 ) wall = true;
		}
		CHECK( floor && wall );
	}

	for ( Cell angles : { Cell(), Cell(0,180,180), Cell(-90,0,0), Cell(-90,90,0), Cell(-90,-90,0), Cell(-90,180,0) } )
	{
		Item item = Make("ITEM_LIGHT_PANEL",{},angles);
		const Basis start(angles);
		for ( int turn = 0; turn < 4; ++turn )
		{
			const Basis previous(item.angles);
			CHECK( RotateOnSurface(item) );
			CHECK( Basis(item.angles).z == start.z && Basis(item.angles).x == previous.y );
		}
		CHECK( Basis(item.angles).x == start.x );
	}

	// Outward expansion must preserve the portalability of the moved
	// surface and its neighbors on both sides of each world axis.
	const Cell boundary[] = { {0,3,2}, {3,0,2}, {3,3,0}, {7,3,2}, {3,5,2}, {3,3,3} };
	for ( int face = 0; face < 6; ++face )
		for ( bool white : { false,true } )
		{
			Chamber room;
			room.Initialize();
			std::vector<Cell> cells = {boundary[face]};
			Cell &pos = cells.front();
			Cell across = Grid::Normal((face+1)%3+3);
			Cell shift = face < 3 ? Grid::Normal(face+3) : Cell();
			room.grid.Portal(pos,face) = white;
			room.grid.Portal(pos+across,face) = !white;
			CHECK( room.EditFaces(catalog,cells,face,true) );
			CHECK( room.grid.Portal(pos,face) == white );
			CHECK( room.grid.Portal(boundary[face]+shift+across,face) == !white );
			CHECK( room.items[0].pos == Cell(1,0,0)+shift );
			CHECK( room.EditFaces(catalog,cells,face,false) );
			CHECK( room.grid.Portal(pos,face) == white && room.Valid(catalog) );
		}
	Chamber multi;
	multi.Initialize();
	CHECK( multi.grid.SelectFaces({2,2,0},{2,2,0},2,true).size() == 48 );
	for ( int y = 0; y < 6; ++y ) multi.grid.At({3,y,0}).solid = true;
	CHECK( multi.grid.SelectFaces({2,2,0},{2,2,0},2,true).size() == 18 );
	CHECK( multi.grid.SelectFaces({2,2,0},{3,2,0},2,false).empty() );
	CHECK( multi.grid.SelectFaces({2,2,0},{4,2,0},2,false).size() == 2 );
	multi.Initialize();
	auto group = multi.grid.SelectFaces({4,3,0},{3,2,0},2,false);
	CHECK( group.size() == 4 );
	CHECK( multi.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{3,2,0})) );
	CHECK( multi.Place(catalog,Make("ITEM_CUBE",{4,3,0})) );
	multi.grid.Portal({3,2,0},2) = false;
	CHECK( multi.EditPortalability(group,2,Chamber::PortalEdit::Invert) && multi.grid.Portal({3,2,0},2) &&
	       !multi.grid.Portal({4,3,0},2) );
	Chamber mixed = multi;
	CHECK( mixed.EditPortalability(group,2,Chamber::PortalEdit::Toggle) );
	for ( Cell p : group ) CHECK( !mixed.grid.Portal(p,2) );
	CHECK( mixed.EditPortalability(group,2,Chamber::PortalEdit::Toggle) );
	for ( Cell p : group ) CHECK( mixed.grid.Portal(p,2) );
	CHECK( !mixed.EditPortalability(group,2,Chamber::PortalEdit::Enable) );
	CHECK( mixed.EditPortalability(group,2,Chamber::PortalEdit::Disable) );
	CHECK( mixed.EditPortalability(group,2,Chamber::PortalEdit::Enable) );
	History history;
	history.Record(multi);
	CHECK( multi.EditFaces(catalog,group,2,true) && multi.grid.Size() == Cell(8,6,5) );
	CHECK( multi.items[3].pos == Cell(3,2,0) && multi.items[4].pos == Cell(4,3,0) );
	CHECK( multi.items[5].pos == Cell(4,3,4) && multi.items[0].pos.z == 1 );
	CHECK( multi.grid.Portal({3,2,0},2) && !multi.grid.Portal({4,3,0},2) );
	CHECK( history.Undo(multi) && multi.grid.Size() == Cell(8,6,4) && multi.items[5].pos.z == 3 );
	CHECK( history.Redo(multi) && multi.grid.Size() == Cell(8,6,5) );
	CHECK( multi.EditFaces(catalog,group,2,false) && multi.items[3].pos == Cell(3,2,1) &&
	       multi.items[4].pos == Cell(4,3,1) && multi.Valid(catalog) );
	std::vector<Cell> duplicates = {group.front(),group.front()};
	CHECK( !multi.EditFaces(catalog,duplicates,2,true) && !multi.EditPortalability(duplicates,2,Chamber::PortalEdit::Invert) );
	CHECK( multi.grid.Solid({3,2,0}) && multi.items[3].pos.z == 1 );
	multi.Initialize();
	CHECK( multi.Place(catalog,Make("ITEM_PANEL_ANGLED",{3,2,0})) );
	CHECK( !multi.EditPortalability({{3,2,0}},2,Chamber::PortalEdit::Invert) );
	CHECK( multi.EditPortalability({{3,2,0},{4,2,0}},2,Chamber::PortalEdit::Invert) );
	CHECK( multi.grid.Portal({3,2,0},2) && !multi.grid.Portal({4,2,0},2) );

	{
		Chamber vol;
		vol.Initialize();
		const Cell maxCell = vol.grid.Size() + Cell(-1,-1,-1);
		CHECK( !vol.SetVolume(catalog,Cell(),maxCell,true) );
		CHECK( !vol.SetVolume(catalog,{1,0,0},{1,0,0},true) && vol.Valid(catalog) );
		CHECK( vol.SetVolume(catalog,{2,2,1},{4,3,2},true) );
		CHECK( vol.grid.Solid({2,2,1}) && vol.grid.Solid({4,3,2}) && !vol.grid.Solid({5,3,2}) );
		CHECK( !vol.SetVolume(catalog,{2,2,1},{4,3,2},true) );
		CHECK( vol.SetVolume(catalog,{2,2,1},{4,3,2},false) && vol.Valid(catalog) );
		using Portal = Chamber::PortalEdit;
		const Cell a(3,3,1), b(4,3,1);
		CHECK( !vol.EditVolumePortalability(b,a,Portal::Invert) );
		CHECK( vol.EditVolumePortalability(a,b,Portal::Invert) );
		for ( int f = 0; f < 6; ++f )
			CHECK( !vol.grid.Portal(a,f) && !vol.grid.Portal(b,f) );
		CHECK( vol.grid.Portal({2,3,1},0) && vol.grid.Portal({5,3,1},3) );
		CHECK( vol.EditVolumePortalability(a,b,Portal::Toggle) );
		CHECK( !vol.EditVolumePortalability(a,b,Portal::Enable) );
		vol.grid.Portal(a,3) = false;
		CHECK( vol.EditVolumePortalability(a,b,Portal::Toggle) );
		CHECK( !vol.EditVolumePortalability(a,b,Portal::Disable) );
		CHECK( vol.EditVolumePortalability(a,b,Portal::Enable) );
		CHECK( vol.EditVolumePortalability(maxCell,maxCell,Portal::Disable) );
		CHECK( !vol.grid.Portal(maxCell,3) && !vol.grid.Portal(maxCell,4) && !vol.grid.Portal(maxCell,5) );
		CHECK( !vol.DeleteVolume(catalog,Cell(0,0,0),maxCell) );
		CHECK( !vol.DeleteVolume(catalog,{3,2,0},{2,2,0}) );
		CHECK( !vol.DeleteVolume(catalog,{2,3,0},{2,2,0}) );
		CHECK( !vol.DeleteVolume(catalog,{2,2,2},{2,2,1}) );
		CHECK( !vol.DeleteVolume(catalog,{-1,0,0},{1,1,1}) );
		CHECK( !vol.DeleteVolume(catalog,{0,0,0},{8,5,3}) );

		vol.grid.Portal({4,3,0},2) = false;
		vol.grid.At({6,1,0}).solid = true;
		CHECK( vol.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{2,3,0})) );
		CHECK( vol.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{6,3,0})) );
		CHECK( vol.Connect(catalog,3,1,"CONNECTION_STANDARD") );
		CHECK( vol.Connect(catalog,4,1,"CONNECTION_STANDARD") );
		CHECK( vol.Place(catalog,Make("ITEM_CUBE",{4,2,0})) );
		CHECK( vol.Place(catalog,Make("ITEM_BARRIER_HAZARD",{5,2,0})) );
		CHECK( vol.Valid(catalog) && vol.items.size() == 10 && !ExitOpen(vol.items[1]) );
		CHECK( vol.items[1].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "2" );

		History volHistory;
		volHistory.Record(vol);
		CHECK( vol.DeleteVolume(catalog,{2,1,0},{4,3,0}) && vol.Valid(catalog) );
		CHECK( vol.items.size() == 7 );
		CHECK( vol.items[0].type == "ITEM_ENTRY_DOOR" && vol.items[1].type == "ITEM_EXIT_DOOR" &&
		       vol.items[2].type == "ITEM_OBSERVATION_ROOM" );
		CHECK( vol.items[3].type == "ITEM_BUTTON_PEDESTAL" && vol.items[3].pos == Cell(6,3,0) );
		CHECK( vol.items[4].type == "ITEM_BARRIER_HAZARD" && vol.items[4].pos == Cell(5,2,0) );
		CHECK( vol.items[1].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "1" && !ExitOpen(vol.items[1]) );
		CHECK( !vol.grid.Portal({4,3,0},2) && vol.grid.Solid({6,1,0}) );

		CHECK( volHistory.Undo(vol) && vol.Valid(catalog) && vol.items.size() == 10 );
		CHECK( vol.items[1].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "2" );
		CHECK( volHistory.Redo(vol) && vol.Valid(catalog) && vol.items.size() == 7 );
		CHECK( vol.items[1].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "1" );

		CHECK( vol.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{6,1,1})) );
		CHECK( !vol.DeleteVolume(catalog,{6,1,0},{6,1,0}) && vol.grid.Solid({6,1,0}) && vol.Valid(catalog) );

		volHistory.Record(vol);
		CHECK( vol.DeleteVolume(catalog,{0,0,0},maxCell) && vol.Valid(catalog) );
		CHECK( vol.items.size() == 3 && vol.connections.empty() );
		CHECK( vol.items[0].type == "ITEM_ENTRY_DOOR" && vol.items[1].type == "ITEM_EXIT_DOOR" &&
		       vol.items[2].type == "ITEM_OBSERVATION_ROOM" );
		CHECK( vol.items[1].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "0" && ExitOpen(vol.items[1]) );
		CHECK( !vol.grid.Solid({6,1,0}) && !vol.grid.Portal({4,3,0},2) );
		CHECK( !vol.DeleteVolume(catalog,{0,0,0},maxCell) );

		CHECK( volHistory.Undo(vol) && vol.Valid(catalog) && vol.grid.Solid({6,1,0}) && vol.items.size() == 8 );
		CHECK( volHistory.Redo(vol) && vol.Valid(catalog) && !vol.grid.Solid({6,1,0}) && vol.items.size() == 3 );
	}

	Chamber c;
	c.Initialize();
	CHECK( c.Valid(catalog) && !c.OverLimits(catalog) );
	{
		Chamber check = c;
		CHECK( check.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{4,3,0})) );
		check.items[3].pos.z = 1;
		CHECK( check.ItemIssues(catalog)[3] == InvalidPosition && !check.Valid(catalog) );
		check.items[3].pos.z = 0;
		check.items[1].properties["ITEM_PROPERTY_START_OPEN"] = "0";
		CHECK( check.ItemIssues(catalog)[1] == NoConnections && check.Valid(catalog) );
		CHECK( check.Connect(catalog,3,1,"CONNECTION_STANDARD") );
		CHECK( !check.ItemIssues(catalog)[1] );
		check.items.push_back(check.items[3]);
		auto conflicts = check.ItemIssues(catalog);
		CHECK( (conflicts[3] & InvalidPosition) && (conflicts[4] & InvalidPosition) );
		check.items[4] = Make("ITEM_GOO",{4,3,0});
		CHECK( check.ItemIssues(catalog)[3] & Submerged );
	}
	{
		Chamber check = c;
		const char *vertical = "ITEM_PROPERTY_VERTICAL_ALIGNMENT";
		const char *speed = "ITEM_PROPERTY_CATAPULT_SPEED";
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT",{4,3,0})) );
		CHECK( check.items[3].catapultHeight == 3.0f );
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT_TARGET",{2,3,0}),4) );
		CHECK( check.items[3].properties.at(vertical) == "0" );
		CHECK( check.items[3].properties.at(speed) == "113.137" );
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT_TARGET",{4,3,0}),4) );
		CHECK( check.items[3].properties.at(vertical) == "1" && check.items[4].properties.at(vertical) == "1" );
		CHECK( check.items[4].pos == Cell(4,3,3) && Basis(check.items[4].angles).z.z == -1 );
		CHECK( std::fabs(std::stof(check.items[3].properties.at(speed))-678.8225f) < 0.001f );
		Item moved = check.items[3];
		moved.pos = Cell(3,3,0);
		CHECK( check.Place(catalog,moved,3) && check.items[4].pos == Cell(3,3,3) );
		CHECK( check.SetVolume(catalog,{3,3,2},{3,3,2},true) && check.items[4].pos == Cell(3,3,1) );
		CHECK( check.SetVolume(catalog,{3,3,2},{3,3,2},false) && check.items[4].pos == Cell(3,3,3) );
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT_TARGET",{1,3,0}),4) );
		CHECK( check.items[4].properties.at(vertical) == "0" );
		CHECK( check.SetProperty(catalog,4,vertical,"1") && check.items[4].pos == Cell(3,3,3) );
		CHECK( check.Valid(catalog) );
	}
	{
		// Copying either endpoint creates a new pair. Both start on the
		// picked face until the other endpoint is moved into position.
		Chamber check = c;
		const Cell wall(-90,180,0);
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT",{4,3,0})) );
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT_TARGET",{2,3,0}),4) );
		CHECK( AdjustCatapultHeight(check.items[3],check.items[4],2.25f) );
		CHECK( !check.Copy(catalog,4,{4,3,0}) && !check.Copy(catalog,4,{-1,2,0}) );
		CHECK( check.items.size() == 5 && check.connections.size() == 1 );
		CHECK( check.Copy(catalog,4,{0,2,1},&wall) );
		CHECK( check.items[5].type == "ITEM_CATAPULT_TARGET" && check.items[6].type == "ITEM_CATAPULT" );
		CHECK( check.connections.back().sender == 6 && check.connections.back().receiver == 5 );
		CHECK( check.items[6].pos == Cell(0,2,1) && check.items[6].angles == wall );
		CHECK( check.items[6].catapultHeight == 2.25f );
		Item moved = check.items[6];
		moved.pos = Cell(3,2,0);
		moved.angles = Cell();
		CHECK( check.Place(catalog,moved,6) && check.Valid(catalog) );
		CHECK( check.items[3].pos == Cell(4,3,0) && check.items[4].pos == Cell(2,3,0) );
		KeyValues::AutoDelete puzzle("portal2_puzzle");
		PuzzleFilesInfo_t info = {};
		WritePuzzle(*puzzle,check,info,true);
		bool dirty = false;
		CHECK( ReadPuzzle(*puzzle,check,info,dirty) && check.Valid(catalog) );
		CHECK( check.items[6].catapultHeight == 2.25f && check.items[5].angles == wall );
		std::string vmf;
		CHECK( ExportVMF(check,catalog,false,false,vmf) && vmf.find("catapult6-target") != std::string::npos );
		CHECK( check.Remove(5) && check.items.size() == 5 && check.Valid(catalog) );
		CHECK( check.Copy(catalog,3,{0,2,1},&wall) );
		CHECK( check.items[6].pos == Cell(0,2,1) && check.items[6].angles == wall );
		CHECK( check.Place(catalog,Make("ITEM_CATAPULT_TARGET",{3,2,0}),6) && check.Valid(catalog) );
	}
	{
		Item plate = Make("ITEM_CATAPULT",{4,3,0});
		Item target = Make("ITEM_CATAPULT_TARGET",{2,3,0});
		CHECK( AdjustCatapultHeight(plate,target,2) && plate.catapultHeight == 2 );
		CHECK( AdjustCatapultHeight(plate,target,-1) && plate.catapultHeight == 0.5f );
		// With the endpoint two cells higher the handle is at half
		// flight time. The apex lies beyond it at 2.25 cells.
		target.pos.z = 2;
		CHECK( AdjustCatapultHeight(plate,target,2) && plate.catapultHeight == 2.25f );
		CHECK( AdjustCatapultHeight(plate,target,0) && plate.catapultHeight == 2 );
		CHECK( !AdjustCatapultHeight(plate,target,NAN) && plate.catapultHeight == 2 );
		target.pos = plate.pos;
		CHECK( !AdjustCatapultHeight(plate,target,2) );
		SetVerticalLaunch(c.grid,plate,target,true);
		CHECK( AdjustCatapultHeight(plate,target,1.5f) && plate.catapultHeight == 1.5f );
		CHECK( std::fabs(CatapultSpeed(plate,target,plate.catapultHeight,LaunchBody::Physics)-480.0f) < 0.01f );
	}
	{
		Chamber check = c;
		// The stock palette excludes ceiling plates. Exercise the binary's
		// ceiling branch with an item definition that permits them.
		Catalog ceiling = catalog;
		ceiling.at("ITEM_CATAPULT").invalidSurface.clear();
		CHECK( check.Place(ceiling,Make("ITEM_CATAPULT",{4,3,3},{0,180,180})) && check.Valid(ceiling) );
		CHECK( check.items[4].pos == Cell(4,3,0) );
		CHECK( check.Place(ceiling,Make("ITEM_CATAPULT_TARGET",{3,3,0}),4) );
		auto issues = check.ItemIssues(ceiling);
		CHECK( issues[3] == Misaligned && issues[4] == Misaligned && !check.Valid(ceiling) );
		CHECK( check.Place(ceiling,Make("ITEM_CATAPULT_TARGET",{4,3,0}),4) && check.Valid(ceiling) );
		check.items[3] = Make("ITEM_CATAPULT",{0,2,1},{-90,180,0});
		check.items[4] = Make("ITEM_CATAPULT_TARGET",{0,3,1},{-90,180,0});
		issues = check.ItemIssues(catalog);
		CHECK( issues[3] == InvalidPosition && issues[4] == InvalidPosition && !check.Valid(catalog) );
	}
	{
		Chamber check = c;
		CHECK( check.Place(catalog,Make("ITEM_CUBE",{4,3,0})) );
		auto &dropper = check.items[4].properties;
		dropper["ITEM_PROPERTY_AUTO_DROP_CUBE"] = "1";
		dropper["ITEM_PROPERTY_AUTO_RESPAWN_CUBE"] = "1";
		CHECK( !check.ItemIssues(catalog)[4] );
		dropper["ITEM_PROPERTY_AUTO_DROP_CUBE"] = "0";
		CHECK( check.ItemIssues(catalog)[4] == NoConnections && check.Valid(catalog) );
	}
	// CPuzzleMaker::NewPuzzle also creates two inactive cooperative doors.
	// Their shared transforms do not take part in collision detection.
	Chamber withCoop;
	withCoop.Initialize(catalog);
	CHECK( withCoop.items.size() == 5 && withCoop.connections.size() == 2 );
	CHECK( withCoop.Valid(catalog) );
	CHECK( withCoop.items[0].pos == withCoop.items[1].pos && withCoop.items[2].pos == withCoop.items[3].pos );
	CHECK( withCoop.items[1].properties.at("DoorInstanceID") == "0" );
	CHECK( catalog.at("ITEM_ENTRY_DOOR").DoorInstanceCount() == 7 );
	CHECK( catalog.at("ITEM_COOP_ENTRY_DOOR").DoorInstanceCount() == 1 );
	CHECK( catalog.at("ITEM_EXIT_DOOR").DoorInstanceCount() == 4 );
	CHECK( catalog.at("ITEM_COOP_EXIT_DOOR").DoorInstanceCount() == 4 );
	Chamber solo = c;
	solo.items[0] = withCoop.items[0];
	solo.items[1] = withCoop.items[2];
	CHECK( withCoop.Budget(catalog) == solo.Budget(catalog) );
	{
		Chamber paired = withCoop;
		// Moving a door leaves its disabled partner in the old cell.
		// The switch transfers the current wall and orientation only.
		Item entry = paired.items[0];
		entry.pos = {0,3,0};
		entry.angles = {-90,180,0};
		entry.local[1] = 0.125f;
		entry.properties["Facing"] = "0 1 0";
		entry.properties["DoorInstanceID"] = "5";
		CHECK( paired.Place(catalog,entry,0) );
		CHECK( paired.items[1].pos == withCoop.items[1].pos && paired.items[1].angles == withCoop.items[1].angles );
		CHECK( SwitchDoors(paired,catalog,true) );
		CHECK( paired.items[1].pos == entry.pos && paired.items[1].angles == entry.angles );
		CHECK( paired.items[1].local[1] == 0 && paired.items[1].properties.at("Facing") == "0 0 0" );
		CHECK( paired.items[1].properties.at("DoorInstanceID") == "0" );
		Item exit = paired.items[3];
		exit.pos = {5,0,0};
		exit.angles = {-90,-90,0};
		CHECK( paired.Place(catalog,exit,3) && paired.items[2].pos == withCoop.items[2].pos );
		CHECK( SwitchDoors(paired,catalog,false) );
		CHECK( paired.items[2].pos == exit.pos && paired.items[2].angles == exit.angles );
		CHECK( paired.items[0].local[1] == 0.125f && paired.items[0].properties.at("Facing") == "0 1 0" );
		CHECK( paired.items[0].properties.at("DoorInstanceID") == "5" );
	}
	{
		Chamber paired = withCoop;
		CHECK( paired.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{2,3,0})) );
		CHECK( paired.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{4,3,0})) );
		// Imported counts may be stale. Use the actual first and last
		// input transitions, preserving overrides on a second wire.
		paired.items[2].properties["ITEM_PROPERTY_CONNECTION_COUNT"] = "1";
		CHECK( paired.Connect(catalog,5,2,"CONNECTION_STANDARD") && !ExitOpen(paired.items[2]) );
		CHECK( paired.SetProperty(catalog,2,"ITEM_PROPERTY_START_OPEN","1") );
		paired.items[2].properties.erase("ITEM_PROPERTY_CONNECTION_COUNT");
		CHECK( paired.Connect(catalog,6,2,"CONNECTION_STANDARD") && ExitOpen(paired.items[2]) );
		CHECK( paired.SetProperty(catalog,0,"ITEM_PROPERTY_DOOR_IS_COOP","1") );
		CHECK( paired.Cooperative() && paired.Valid(catalog) && ExitOpen(paired.items[3]) );
		CHECK( paired.items[3].pos == c.items[1].pos && paired.items[1].angles == c.items[0].angles );
		CHECK( paired.items[3].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "2" );
		CHECK( paired.SetProperty(catalog,3,"ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED","1") );
		CHECK( paired.Disconnect(5,3,"CONNECTION_STANDARD") && !ExitOpen(paired.items[3]) );
		paired.items[3].properties["ITEM_PROPERTY_CONNECTION_COUNT"] = "0";
		CHECK( paired.Remove(6) && ExitOpen(paired.items[3]) && ExitOpen(paired.items[2]) );
		CHECK( paired.Connect(catalog,5,3,"CONNECTION_STANDARD") && !ExitOpen(paired.items[3]) );
		CHECK( SwitchDoors(paired,catalog,false) && !paired.Cooperative() && !ExitOpen(paired.items[2]) );
		CHECK( paired.Disconnect(5,2,"CONNECTION_STANDARD") && ExitOpen(paired.items[2]) );
		paired.connections.pop_back();
		CHECK( !paired.Valid(catalog) );
		CHECK( !SwitchDoors(paired,catalog,true) && paired.items[0].Active() && !paired.Cooperative() );
	}
	withCoop.items[3].properties["Enabled"] = "1";
	CHECK( !withCoop.Valid(catalog) );
	// First / last input callbacks are distinct from a property edit.
	// Removing a wire by deleting its sender also remaps the recipient.
	for ( const char *type : { "ITEM_LASER_EMITTER_CENTER", "ITEM_LASER_EMITTER_OFFSET", "ITEM_LIGHT_BRIDGE",
	                          "ITEM_PANEL_STAIRS", "ITEM_PAINT_SPLAT", "ITEM_TBEAM", "ITEM_BARRIER_HAZARD" } )
	{
		Chamber wired = c;
		CHECK( wired.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{2,3,0})) );
		CHECK( wired.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{6,3,0})) );
		CHECK( wired.Place(catalog,Make(type,{4,2,0})) );
		const bool paint = wired.items[5].type == "ITEM_PAINT_SPLAT";
		const bool field = wired.items[5].type == "ITEM_BARRIER_HAZARD";
		const int target = paint ? 6 : 5;
		const char *key = wired.items[5].type == "ITEM_PANEL_STAIRS" ?
		                  "ITEM_PROPERTY_START_DEPLOYED" : "ITEM_PROPERTY_START_ENABLED";
		if ( field )
		{
			// A laser field retains an explicitly disabled starting state
			// when attached, then enables itself on the last disconnect.
			Chamber laser = wired;
			CHECK( laser.SetProperty(catalog,target,"ITEM_PROPERTY_BARRIER_HAZARD_TYPE","1") );
			CHECK( laser.SetProperty(catalog,target,key,"0") );
			CHECK( laser.Connect(catalog,3,target,"CONNECTION_STANDARD") );
			CHECK( laser.items[target].properties.at(key) == "0" );
			CHECK( laser.Disconnect(3,target,"CONNECTION_STANDARD") );
			CHECK( laser.items[target].properties.at(key) == "1" );
		}
		if ( wired.items[5].type == "ITEM_TBEAM" )
		{
			CHECK( wired.Connect(catalog,3,target,"CONNECTION_TBEAM_POLARITY") );
			CHECK( wired.items[target].properties.at(key) == "1" );
			CHECK( wired.Disconnect(3,target,"CONNECTION_TBEAM_POLARITY") );
		}
		CHECK( wired.Connect(catalog,3,target,"CONNECTION_STANDARD") );
		CHECK( wired.items[target].properties.at(key) == (field ? "1" : "0") );
		if ( paint ) CHECK( wired.items[5].properties.at(key) == "0" );
		CHECK( wired.SetProperty(catalog,target,key,"1") );
		CHECK( wired.Connect(catalog,4,target,"CONNECTION_STANDARD") );
		CHECK( wired.items[target].properties.at(key) == "1" );
		CHECK( wired.SetProperty(catalog,target,key,"0") );
		CHECK( wired.Disconnect(3,target,"CONNECTION_STANDARD") );
		CHECK( wired.items[target].properties.at(key) == "0" );
		// Imported counts may be missing. The live wire controls the transition.
		wired.items[target].properties.erase("ITEM_PROPERTY_CONNECTION_COUNT");
		if ( wired.items[5].type == "ITEM_TBEAM" )
		{
			CHECK( wired.Connect(catalog,3,target,"CONNECTION_TBEAM_POLARITY") );
			CHECK( wired.items[target].properties.at(key) == "0" );
		}
		Chamber removed = wired;
		CHECK( removed.Remove(4) && removed.items[target-1].properties.at(key) == "1" );
		CHECK( wired.Disconnect(4,target,"CONNECTION_STANDARD") );
		CHECK( wired.items[target].properties.at(key) == "1" );
		if ( paint ) CHECK( wired.items[5].properties.at(key) == "1" );
		CHECK( wired.Valid(catalog) );
	}
	CHECK( !c.Remove(0) && !c.Copy(catalog,1,Cell(4,5,0)) );
	CHECK( !c.Place(catalog, Make("ITEM_CUBE",{3,0,1},{-90,-90,0})) );
	CHECK( !c.Place(catalog, Make("ITEM_BUTTON_PEDESTAL",{2,2,2})) );
	CHECK( !c.Place(catalog, Make("ITEM_TURRET",{2,2,-1})) );
	CHECK( !c.Place(catalog, Make("ITEM_UNKNOWN",{0,0,0})) );
	CHECK( c.Place(catalog, Make("ITEM_BUTTON_PEDESTAL",{2,3,0})) );
	CHECK( !c.Place(catalog, Make("ITEM_BUTTON_FLOOR",{2,3,0})) );
	CHECK( c.Place(catalog, Make("ITEM_TBEAM",{3,2,0})) );
	CHECK( c.Connect(catalog,3,4,"CONNECTION_STANDARD") );
	CHECK( !c.Connect(catalog,3,4,"CONNECTION_STANDARD") );
	CHECK( !c.Connect(catalog,4,3,"CONNECTION_STANDARD") );
	CHECK( c.Connect(catalog,3,4,"CONNECTION_TBEAM_POLARITY") );
	CHECK( c.items[4].properties.at("ITEM_PROPERTY_CONNECTION_COUNT_POLARITY") == "1" );
	{
		// Isolate menu ordering from placement validation with a mixed-direction fixture.
		Chamber mixed = c;
		mixed.connections.push_back({ 4,1,"CONNECTION_STANDARD" });
		mixed.connections.push_back({ 2,4,"CONNECTION_BOX_DROPPER" });
		const std::vector<size_t> both = { 0,1 };
		CHECK( mixed.MenuConnections(3) == both && mixed.MenuConnections(4) == both );
		CHECK( mixed.MenuConnections(1) == std::vector<size_t>{2} );
		CHECK( mixed.MenuConnections(2).empty() && mixed.MenuConnections(-1).empty() );
	}
	CHECK( c.Disconnect(3,4,"CONNECTION_TBEAM_POLARITY") );
	CHECK( c.items[4].properties.at("ITEM_PROPERTY_CONNECTION_COUNT_POLARITY") == "0" );
	CHECK( c.Connect(catalog,3,4,"CONNECTION_TBEAM_POLARITY") );
	CHECK( c.Copy(catalog,3,{3,3,0}) && c.Connect(catalog,5,4,"CONNECTION_STANDARD") );
	CHECK( c.Remove(3) && c.connections.size() == 1 );
	CHECK( c.connections.front().sender == 4 && c.connections.front().receiver == 3 );
	CHECK( c.items[3].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "1" );
	CHECK( c.items[3].properties.at("ITEM_PROPERTY_CONNECTION_COUNT_POLARITY") == "0" );
	CHECK( c.Place(catalog, Make("ITEM_CUBE",{4,2,0})) );
	CHECK( c.items[6].type == "ITEM_DROPPER_CUBE" && c.items[6].pos == Cell(4,2,3) );
	CHECK( c.SetProperty(catalog,5,"ITEM_PROPERTY_CUBE_TYPE","2") );
	CHECK( c.items[5].Variant(catalog.at("ITEM_CUBE"))->name == "PORTAL2_PuzzleEditor_Item_reflection_cube" );
	CHECK( c.items[6].properties.at("ITEM_PROPERTY_CUBE_TYPE") == "2" );
	CHECK( !c.SetProperty(catalog,5,"ITEM_PROPERTY_CUBE_TYPE","7") );
	CHECK( c.items[5].properties.at("ITEM_PROPERTY_CUBE_TYPE") == "2" );
	CHECK( !c.Disconnect(5,6,"CONNECTION_BOX_DROPPER") );
	CHECK( c.Place(catalog,Make("ITEM_CUBE",{4,3,0}),5) );
	CHECK( c.items[6].pos == Cell(4,3,3) );
	CHECK( !c.Place(catalog,Make("ITEM_CUBE",{4,2,1}),5) );
	CHECK( c.items[5].pos == Cell(4,3,0) && c.items[6].pos == Cell(4,3,3) );
	CHECK( c.Valid(catalog) && c.Remove(5) && c.items.size() == 5 && c.connections.size() == 1 );
	CHECK( c.Place(catalog,Make("ITEM_LASER_CATCHER_CENTER",{4,2,0})) );
	CHECK( c.Place(catalog,Make("ITEM_LIGHT_PANEL",{4,2,0})) );
	CHECK( c.Place(catalog,Make("ITEM_BARRIER_HAZARD",{5,2,0})) );
	CHECK( c.Connect(catalog,5,7,"CONNECTION_STANDARD") && c.Valid(catalog) );
	Chamber incomplete = c;
	incomplete.connections.erase(incomplete.connections.begin()+1);
	CHECK( !incomplete.Valid(catalog) );
	CHECK( !c.Connect(catalog,-1,7,"CONNECTION_STANDARD") );
	CHECK( c.Remove(7) && c.items.size() == 7 && c.connections.size() == 1 );

	const char *toggle = "ITEM_PROPERTY_DROPPER_ENABLED";
	{
		// The landing marker for a dispensed cube may overlap an open
		// panel. A loose cube occupies its own physics volume there.
		Chamber pair;
		pair.Initialize();
		CHECK( pair.Place(catalog,Make("ITEM_PANEL_ANGLED",{3,3,0})) );
		CHECK( pair.Place(catalog,Make("ITEM_CUBE",{3,3,0})) && pair.Valid(catalog) );
		CHECK( !pair.SetProperty(catalog,5,toggle,"0") && pair.items[5].Active() );
		CHECK( pair.SetProperty(catalog,3,"ITEM_PROPERTY_START_DEPLOYED","0") );
		CHECK( pair.SetProperty(catalog,4,toggle,"0") && !pair.items[5].Active() );
		CHECK( !pair.SetProperty(catalog,3,"ITEM_PROPERTY_START_DEPLOYED","1") );
		CHECK( pair.SetProperty(catalog,5,toggle,"1") );
		CHECK( pair.SetProperty(catalog,3,"ITEM_PROPERTY_START_DEPLOYED","1") && pair.Valid(catalog) );
	}

	// Droppers share their parent's properties, including after saving with
	// the device off. Inactive devices can be covered by another item.
	for ( bool cube : { true,false } )
	{
		Chamber pair;
		pair.Initialize();
		Item parent = Make(cube ? "ITEM_CUBE" : "ITEM_PAINT_SPLAT",{3,2,0});
		parent.properties[toggle] = "0";
		CHECK( pair.Place(catalog,parent) && pair.Valid(catalog) );
		CHECK( pair.items.size() == 5 && pair.items[3].Active() && !pair.items[4].Active() );
		CHECK( pair.connections.size() == 1 && pair.connections[0].receiver == 4 );
		CHECK( pair.Copy(catalog,3,{4,2,0}) && !pair.items[6].Active() && pair.Valid(catalog) );
		CHECK( pair.Remove(5) && pair.items.size() == 5 );
		std::string vmf;
		CHECK( ExportVMF(pair,catalog,false,false,vmf) );
		CHECK( vmf.find(cube ? "cube_standard.vmf" : "paint_splat.vmf") != std::string::npos );
		CHECK( vmf.find(cube ? "item_dropper.vmf" : "paint_dropper.vmf") == std::string::npos );
		KeyValues::AutoDelete puzzle("portal2_puzzle");
		PuzzleFilesInfo_t info = {};
		WritePuzzle(*puzzle,pair,info,true);
		bool dirty = false;
		CHECK( ReadPuzzle(*puzzle,pair,info,dirty) && pair.Valid(catalog) && dirty );
		CHECK( !pair.items[4].Active() && pair.items[4].pos == Cell(3,2,3) );
		CHECK( pair.Place(catalog,Make("ITEM_LASER_EMITTER_CENTER",{3,2,3},{0,180,180})) );
		CHECK( !pair.SetProperty(catalog,3,toggle,"1") && !pair.items[4].Active() );
		CHECK( pair.Remove(5) && pair.SetProperty(catalog,3,toggle,"1") && pair.items[4].Active() );
		CHECK( !pair.SetProperty(catalog,3,toggle,"2") );
		Item top = pair.items[4];
		top.pos = Cell(4,2,3);
		CHECK( pair.Place(catalog,top,4) && pair.items[3].pos == Cell(4,2,0) );
		std::vector<Cell> ceiling = {top.pos};
		CHECK( pair.EditFaces(catalog,ceiling,5,true) && pair.items[4].pos == Cell(4,2,4) );
		CHECK( pair.EditFaces(catalog,ceiling,5,false) && pair.items[4].pos == top.pos );
		CHECK( pair.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{2,3,0})) );
		CHECK( pair.Connect(catalog,5,4,"CONNECTION_STANDARD") );
		CHECK( pair.SetProperty(catalog,4,toggle,"0") && pair.items[3].properties.at(toggle) == "0" );
		CHECK( ExportVMF(pair,catalog,false,false,vmf) && vmf.find("dropper4") == std::string::npos );
		CHECK( pair.SetProperty(catalog,3,toggle,"1") );
		CHECK( ExportVMF(pair,catalog,false,false,vmf) && vmf.find("dropper4") != std::string::npos );
		// Copy from the ceiling end without carrying the button wire.
		const char *variant = cube ? "ITEM_PROPERTY_CUBE_TYPE" : "ITEM_PROPERTY_PAINT_TYPE";
		CHECK( pair.SetProperty(catalog,3,variant,"2") );
		CHECK( !pair.Copy(catalog,4,top.pos) && pair.items.size() == 6 );
		CHECK( pair.Copy(catalog,4,{3,2,3}) && pair.Valid(catalog) );
		CHECK( pair.items[6].type == top.type && pair.items[7].type == parent.type );
		CHECK( pair.items[6].properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "0" );
		CHECK( pair.items[7].pos == Cell(3,2,0) && pair.items[7].properties.at(variant) == "2" );
		CHECK( pair.connections.size() == 3 && pair.connections.back().sender == 7 &&
		       pair.connections.back().receiver == 6 && pair.items[3].pos == Cell(4,2,0) );
		CHECK( ExportVMF(pair,catalog,false,false,vmf) && vmf.find("dropper6") != std::string::npos );
		CHECK( pair.Remove(6) && pair.items.size() == 6 && pair.Valid(catalog) );
		if ( cube )
			for ( int i = 0; i < 5; ++i )
			{
				std::string value = std::to_string(i);
				CHECK( pair.SetProperty(catalog,4,"ITEM_PROPERTY_CUBE_TYPE",value) );
				CHECK( ExportVMF(pair,catalog,false,false,vmf) );
				CHECK( vmf.find("$cube_type "+std::to_string(i == 4 ? 6 : i)) != std::string::npos );
				CHECK( pair.items[3].properties.at("ITEM_PROPERTY_CUBE_TYPE") == value );
				CHECK( pair.items[4].properties.at("ITEM_PROPERTY_CUBE_TYPE") == value );
			}
	}

	Chamber paint;
	paint.Initialize();
	CHECK( paint.Place(catalog,Make("ITEM_PAINT_SPLAT",{3,3,0})) );
	Item nozzle = paint.items[4];
	nozzle.pos = {0,2,1};
	nozzle.angles = {-90,180,0};
	CHECK( !paint.Place(catalog,nozzle,4) );
	nozzle.pos.y = 3;
	CHECK( paint.Place(catalog,nozzle,4) && paint.Valid(catalog) );
	Item splat = paint.items[3];
	splat.pos.x = 2;
	CHECK( paint.Place(catalog,splat,3) );
	CHECK( paint.items[4].pos == nozzle.pos && paint.items[4].angles == nozzle.angles );
	// A blocked ceiling fallback must also restore the wall orientation.
	CHECK( paint.Place(catalog,Make("ITEM_LASER_EMITTER_CENTER",{2,2,3},{0,180,180})) );
	splat.pos.y = 2;
	CHECK( !paint.Place(catalog,splat,3) );
	CHECK( paint.items[3].pos == Cell(2,3,0) && paint.items[4].pos == nozzle.pos &&
	       paint.items[4].angles == nozzle.angles && paint.Valid(catalog) );
	CHECK( paint.Remove(5) && paint.Place(catalog,splat,3) );
	CHECK( paint.items[4].pos == Cell(2,2,3) && Basis(paint.items[4].angles).z.z == -1 );
	nozzle.pos.y = 2;
	CHECK( paint.Place(catalog,nozzle,4) );
	splat.pos = {7,2,1};
	splat.angles = {-90,0,0};
	CHECK( !paint.Place(catalog,splat,3) );
	splat.pos.z = 0;
	CHECK( paint.Place(catalog,splat,3) && paint.Valid(catalog) );
	CHECK( paint.items[4].pos == nozzle.pos && paint.items[4].angles == nozzle.angles );

	std::set<int> palette;
	for ( const auto &pair : catalog )
	{
		const Definition &def = pair.second;
		for ( size_t i = 0; i < def.subtypes.size(); ++i )
		{
			const SubType &sub = def.subtypes[i];
			if ( sub.palette.x < 0 )
				continue;
			CHECK( palette.insert(sub.palette.y*4 + sub.palette.x).second );
			Chamber fresh;
			fresh.Initialize();
			Item item = Make(def.type.c_str(), {3,3,0});
			if ( item.type == "ITEM_GOO" )
			{
				std::vector<Cell> basin = {{3,3,0},{4,3,0}};
				CHECK( fresh.EditFaces(catalog,basin,2,true) );
			}
			if ( !def.subTypeProperty.empty() )
				item.properties[def.subTypeProperty] = std::to_string(i);
			if ( def.invalidSurface.find("FLOOR") != std::string::npos )
			{
				item.pos = Cell(3,0,2);
				item.angles = Cell(-90,-90,0);
			}
			CHECK( fresh.Place(catalog,item) && fresh.Valid(catalog) );
			std::string vmf;
			if ( !ExportVMF(fresh,catalog,false,false,vmf) )
			{
				std::fprintf(stderr,"Export failed for %s subtype %zu\n",def.type.c_str(),i);
				return 1;
			}
			if ( item.type == "ITEM_PAINT_SPLAT" )
			{
				std::string gel = "$paint_type " + std::to_string(i ? i+1 : 0);
				CHECK( vmf.find(gel) != std::string::npos );
				CHECK( vmf.find("$max_blob_speed 0\"") != std::string::npos );
			}
			if ( argc == 3 )
			{
				std::ofstream out(std::string(argv[2]) + "/" + def.type + "_" + std::to_string(i) + ".vmf");
				out << vmf;
				out.close();
				CHECK( out.good() );
			}
			CHECK( fresh.Remove(3) && fresh.items.size() == 3 && fresh.connections.empty() );
		}
	}
	CHECK( palette.size() == 32 );
	button.instances[0].entities = 1751;
	CHECK( c.OverLimits(catalog) );
	KeyValues::AutoDelete invalid( "ItemData" );
	CHECK( invalid->LoadFromBuffer("invalid", "\"ItemData\" { \"Item\" { \"Type\" \"ITEM_X\" \"Exporting\" { \"Offset\" \"1 nope 3\" } } }") );
	CHECK( !ParseCatalog(*invalid,catalog) && catalog.size() == 42 );
	std::puts("PuzzleMaker catalog, placement, links and limits passed");
}
