#include "../datamodel.h"
#include "../interface.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;

#define CHECK( expression ) do { if ( !(expression) ) { \
	std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); return 1; } } while (0)

int main( int argc, char **argv )
{
	CHECK( argc == 2 );
	std::ifstream file(argv[1]);
	CHECK( file.good() );
	std::string text( (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>() );
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	CHECK( data->LoadFromBuffer(argv[1],text.c_str()) && ParseCatalog(*data,catalog) );

	Chamber room;
	room.Initialize();
	room.items.clear();
	auto add = [&]( const char *type, Cell pos, Cell angles ) -> Item & {
		room.items.emplace_back();
		Item &item = room.items.back();
		item.type = type;
		item.pos = pos;
		item.angles = angles;
		return item;
	};
	// Each pedestal touches both floor and wall. Yaw turns the short
	// dimension of the floor footprint from world X to world Y.
	add("ITEM_BUTTON_PEDESTAL",{0,2,0},{});
	add("ITEM_BUTTON_PEDESTAL",{3,0,0},{0,90,0});
	// Only the mounting surface requests antline collisions. The solid
	// volume must leave the adjacent floor and ceiling clear.
	add("ITEM_PANEL_ANGLED",{7,2,0},{-90,0,0});
	add("ITEM_PANEL_ANGLED",{4,5,3},{-90,90,0});
	add("ITEM_DROPPER_CUBE",{0,4,3},{});
	add("ITEM_CUBE",{5,2,0},{});
	add("ITEM_BUTTON_FLOOR",{5,3,0},{}).properties["Enabled"] = "0";

	// Distinguish the correct inward normal from the correct depth.
	// Only the first quarter reaches the ceiling and faces into the room.
	catalog["TEST"].occupied.push_back( {{},0,4,{
		{{0,0,-1},{3,3,3}}, {{0,0,-1},{1,1,2}}, {{0,0,1},{0,0,3}}
	}} );
	add("TEST",{3,3,3},{});

	std::vector<bool> colliding;
	auto masks = AntLineObstructions(room,catalog,colliding);
	CHECK( colliding.empty() );
	const Cell size = room.grid.Size();
	CHECK( masks.size() == 6 * size_t(size.x) * size.y * size.z );
	auto matches = [&]( Cell p, int face, uint64_t expected ) {
		return room.grid.Exposed(p,face) &&
			masks[6*(p.x + size.x*(p.y + size.y*p.z)) + face] == expected;
	};
	CHECK( matches({0,2,0},2,0x0000030303030000ULL) );
	CHECK( matches({0,2,0},0,0x000000003c3c3c3cULL) );
	CHECK( matches({3,0,0},2,0x0000000000003c3cULL) );
	CHECK( matches({3,0,0},1,0x000000003c3c3c3cULL) );
	CHECK( matches({7,2,0},3,UINT64_MAX) && matches({7,2,0},2,0) );
	CHECK( matches({4,5,3},4,UINT64_MAX) && matches({4,5,3},5,0) );
	CHECK( matches({0,4,3},0,UINT64_MAX) && matches({0,4,3},5,UINT64_MAX) );
	CHECK( matches({5,2,0},2,0) && matches({5,3,0},2,0) );
	CHECK( matches({3,3,3},5,0xc0c0000000000000ULL) );
	// One source floods every reachable floor cell up to its own
	// height, including the opposite wall but not the cell above.
	add("ITEM_GOO",{2,5,0},{});
	masks = AntLineObstructions(room,catalog,colliding);
	CHECK( matches({2,5,0},2,UINT64_MAX) && matches({2,5,0},4,UINT64_MAX) );
	CHECK( matches({5,2,0},2,UINT64_MAX) && matches({3,0,0},1,UINT64_MAX) );
	CHECK( matches({3,0,1},1,0) );
	// Two identical items overlap, while the link to the third remains
	// eligible. Collision suppression applies in either link direction.
	room.items.clear();
	add("ITEM_BUTTON_PEDESTAL",{2,2,0},{});
	add("ITEM_BUTTON_PEDESTAL",{2,2,0},{});
	add("ITEM_TBEAM",{6,2,0},{});
	room.connections = {{0,1,"CONNECTION_STANDARD"},{1,0,"CONNECTION_STANDARD"},{0,2,"CONNECTION_STANDARD"}};
	AntLineObstructions(room,catalog,colliding);
	CHECK( colliding.size() == 3 && colliding[0] && colliding[1] && !colliding[2] );
	ConnectionSigns signs;
	auto paths = LayoutIndicators(room,catalog,&signs);
	CHECK( signs.empty() && paths.size() == 1 && paths.count(2) );
	std::puts("Antline subcells, masks, support rotations and endpoint collisions passed");
	return 0;
}
