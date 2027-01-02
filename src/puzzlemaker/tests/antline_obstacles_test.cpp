#include "../datamodel.h"
#include "../interface.h"
#include "../vmf.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;

#define CHECK( expression ) do { if ( !(expression) ) { \
	std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); return 1; } } while (0)

int main( int argc, char **argv )
{
	CHECK( argc == 2 || argc == 3 );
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

	// Each item has one socket. The first path uses two of them. The
	// next two links each claim the one remaining end and the last
	// link has nowhere to put a sign. Both receivers have two inputs.
	room.items.clear();
	catalog["FROM"].points = { {{1,0,0},{-1,4,0},{-2,5,0},0,0} };
	catalog["TO"].points = { {{-1,0,0},{8,4,0},{9,5,0},0,0} };
	add("FROM",{5,2,0},{});
	add("TO",{1,2,0},{});
	add("FROM",{5,4,0},{});
	add("TO",{1,4,0},{});
	const char *standard = "CONNECTION_STANDARD";
	room.connections = {{0,1,standard},{0,3,standard},{2,3,standard},{2,1,standard}};
	IndicatorPanels panels;
	paths = LayoutIndicators(room,catalog,&signs,&panels);
	CHECK( paths.size() == 1 && paths.count(0) );
	CHECK( panels.size() == 2 && panels.count(0) && panels.count(1) );
	CHECK( panels.at(1).type == IndicatorPanelType::Check && panels.at(1).center == Cell(272,592,0) );
	CHECK( signs.size() == 2 && signs.count(1) && signs.count(2) );
	CHECK( signs.at(1).size() == 1 && signs.at(1)[0].center == Cell(304,592,0) );
	CHECK( signs.at(2).size() == 1 && signs.at(2)[0].center == Cell(624,592,0) );
	CHECK( signs.at(1)[0].material == std::string("signage/shape05") );
	CHECK( signs.at(2)[0].material == std::string("signage/shape04") );
	CHECK( LayoutIndicators(room,catalog,nullptr,&panels).size() == 1 && panels.size() == 2 );

	// The panel fits but its shifted sign hits the next tile. The
	// allocated shape still advances, even with no visible sign at all.
	catalog["TO"].points = { {{-1,0,0},{6,4,0},{7,5,0},0,0} };
	catalog["BLOCK"].occupied.push_back({{},0,4,{}});
	add("BLOCK",{2,4,0},{});
	CHECK( LayoutIndicators(room,catalog,&signs,&panels).size() == 1 && panels.count(1) );
	CHECK( signs.size() == 1 && signs.count(2) && signs.at(2)[0].material == std::string("signage/shape04") );

	// With stock items the surrounded middle panel has no free mounts.
	// It still claims the fifth of ten pedestal sockets. The final link
	// to the exit gets just the receiver timer and first shape again.
	Chamber stock;
	stock.Initialize();
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {2,3,0};
	button.visibility = ConnectionVisibility::Signage;
	CHECK( stock.Place(catalog,button) );
	for ( int i = 0; i < 10; ++i )
	{
		Item panel;
		panel.type = "ITEM_PANEL_ANGLED";
		panel.pos = Cell(4+i%3,1+i/3,0);
		CHECK( stock.Place(catalog,panel) && stock.Connect(catalog,3,4+i,standard) );
	}
	CHECK( stock.Connect(catalog,3,1,standard) && stock.Valid(catalog) );
	CHECK( LayoutIndicators(stock,catalog,&signs,&panels).empty() && HasTimerPanel(stock,panels,3) );
	CHECK( panels.size() == 10 && !panels.count(4) && panels.at(10).type == IndicatorPanelType::Timer );
	CHECK( signs.size() == 11 && signs.at(4).size() == 1 && signs.at(4)[0].center == Cell(272,368,0) );
	CHECK( signs.at(10).size() == 1 && signs.at(10)[0].center == Cell(944,768,112) );
	std::string vmf;
	CHECK( ExportVMF(stock,catalog,false,true,vmf) );
	CHECK( vmf.find("$timer_sound 1") != std::string::npos );
	auto count = [&]( const char *token ) {
		int total = 0;
		for ( size_t p = vmf.find(token); p != std::string::npos; p = vmf.find(token,p+1) ) ++total;
		return total;
	};
	CHECK( count("instances/p2editor/indicator_panel.vmf") == 10 );
	CHECK( count("signage/shape05") == 3 && count("signage/signage_shape_slash") == 1 );
	if ( argc == 3 )
	{
		std::ofstream out(argv[2],std::ios::binary);
		CHECK( (out << vmf).flush().good() );
	}
	std::puts("Antline masks, endpoint collisions, exhausted sockets and one-sided signs passed");
	return 0;
}
