#include "../datamodel.h"
#include "../interface.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;

#define CHECK( expression ) do { if ( !(expression) ) { \
	std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); return 1; } } while (0)

static Item Make( const char *type, Cell pos )
{
	Item item;
	item.type = type;
	item.pos = pos;
	return item;
}

int main( int argc, char **argv )
{
	CHECK( argc == 2 );
	std::ifstream file(argv[1]);
	CHECK( file.good() );
	std::string text( (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>() );
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	CHECK( data->LoadFromBuffer(argv[1],text.c_str()) && ParseCatalog(*data,catalog) );

	const char *delay = "ITEM_PROPERTY_TIMER_DELAY";
	const char *standard = "CONNECTION_STANDARD", *polarity = "CONNECTION_TBEAM_POLARITY";
	Chamber stock;
	stock.Initialize();
	Chamber room;
	room.grid = stock.grid;
	room.items = { Make("FROM",{5,2,0}), Make("TO",{1,2,0}) };
	// Reserve index zero for an unrelated mechanical link.
	room.connections = { {0,1,"CONNECTION_BOX_DROPPER"}, {0,1,standard} };
	Catalog ports;
	ports["FROM"].points = { {{1,0,0},{-1,4,0},{-2,5,0},0,0} };
	ports["TO"].points = { {{-1,0,0},{8,4,0},{9,5,0},0,0} };
	ConnectionSigns signs;
	IndicatorPanels panels;
	auto layout = [&]() { return LayoutIndicators(room,ports,&signs,&panels); };
	auto hasPanel = [&](IndicatorPanelType type) {
		return panels.size() == 1 && panels.count(1) && panels.at(1).type == type;
	};

	// GetIndicatorPanelType (ELF 0x875f0) checks the sender's timer.
	// An explicit zero or empty string overrides the catalog value.
	room.items[1].properties[delay] = "7";
	CHECK( layout().count(1) && panels.empty() );
	ports["FROM"].defaults[delay] = "3";
	CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Timer) );
	// P = (264,328,0), S = (280,344,0). The panel takes their midpoint.
	CHECK( panels.at(1).cell == Cell(2,2,0) && panels.at(1).face == 2 );
	CHECK( panels.at(1).center == Cell(272,336,0) && panels.at(1).axis == Cell(1,0,0) );
	for ( const char *value : {"0",""} )
	{
		room.items[0].properties[delay] = value;
		CHECK( layout().count(1) && panels.empty() );
	}

	// When signs and a panel coexist the receiver's shape moves one
	// sign width outward. Hiding either endpoint clears both outputs.
	room.items[0].properties[delay] = "4";
	room.items[1].visibility = ConnectionVisibility::Signage;
	CHECK( layout().empty() && hasPanel(IndicatorPanelType::Timer) );
	CHECK( panels.at(1).center == Cell(272,336,0) && signs.at(1).size() == 2 );
	bool senderSign = false, receiverSign = false;
	for ( const auto &sign : signs.at(1) )
	{
		if ( sign.center == Cell(624,336,0) ) senderSign = true;
		if ( sign.center == Cell(304,336,0) ) receiverSign = true;
	}
	CHECK( senderSign && receiverSign );
	// The first claim promotes its group. A promoted socket follows
	// existing priority-zero sockets even when it was declared first.
	{
		Chamber two = room;
		two.items.push_back(Make("FROM",{5,4,0}));
		two.connections.push_back({2,1,standard});
		Catalog grouped = ports;
		grouped["TO"].points = {
			{{-1,0,0},{8,2,0},{9,3,0},1,0},
			{{-1,0,0},{8,4,0},{9,5,0},0,0},
			{{-1,0,0},{8,6,0},{9,7,0},0,1}
		};
		CHECK( LayoutIndicators(two,grouped,&signs,&panels).empty() && panels.size() == 2 );
		CHECK( panels.at(1).center == Cell(272,336,0) && panels.at(2).center == Cell(272,368,0) );
	}
	room.items[0].visibility = ConnectionVisibility::Hidden;
	CHECK( layout().empty() && signs.empty() && panels.empty() );
	room.items[0].visibility = room.items[1].visibility = ConnectionVisibility::Antline;

	// The exterior point of a floor item against the west wall folds
	// upwards, carrying the panel onto the wall as well.
	room.items[1].pos = {0,2,0};
	ports["TO"].points = ports["FROM"].points;
	CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Timer) );
	CHECK( panels.at(1).face == 0 && panels.at(1).cell == Cell(0,2,0) );
	CHECK( panels.at(1).center == Cell(0,336,16) && panels.at(1).axis == Cell(0,1,0) );
	room.items[1].pos = {1,2,0};
	ports["TO"].points = { {{-1,0,0},{8,4,0},{9,5,0},0,0} };

	// Hidden inputs still count, but only within the same connection type.
	room.items[0].properties[delay] = "0";
	room.items.push_back(Make("FROM",{5,4,0}));
	room.items.back().visibility = ConnectionVisibility::Hidden;
	room.connections.push_back({2,1,polarity});
	CHECK( layout().count(1) && panels.empty() );
	room.connections[1].type = polarity;
	CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Check) );
	room.connections[1].type = room.connections[2].type = standard;
	CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Check) );

	// A timer is suppressed specifically for a cube dropper with one
	// standard input. A second polarity input does not lift that exception.
	room.items[1].type = "ITEM_DROPPER_CUBE";
	ports[room.items[1].type] = ports["TO"];
	room.items[0].properties[delay] = "4";
	CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Timer) );
	room.connections[2].type = polarity;
	CHECK( layout().count(1) && panels.empty() );
	room.connections.pop_back();
	room.items[0].properties[delay] = "0";
	for ( const char *type : {"ITEM_EXIT_DOOR","ITEM_COOP_EXIT_DOOR"} )
	{
		room.items[1].type = type;
		ports[type] = ports["TO"];
		CHECK( layout().count(1) && hasPanel(IndicatorPanelType::Check) );
	}

	// Exercise the real pedestal and exit definitions used by the preview.
	CHECK( stock.Place(catalog,Make("ITEM_BUTTON_PEDESTAL",{4,3,0})) );
	CHECK( stock.Connect(catalog,3,1,standard) );
	CHECK( LayoutIndicators(stock,catalog,&signs,&panels).count(0) && signs.empty() );
	CHECK( panels.size() == 1 && panels.at(0).type == IndicatorPanelType::Timer );
	CHECK( panels.at(0).face == 4 && panels.at(0).center == Cell(752,768,112) );
	stock.items[3].properties[delay] = "0";
	CHECK( LayoutIndicators(stock,catalog,&signs,&panels).count(0) );
	CHECK( panels.size() == 1 && panels.at(0).type == IndicatorPanelType::Check );
	CHECK( panels.at(0).center == Cell(752,768,112) );
	std::puts("Indicator panel selection, signs, floor and wall positions passed");
	return 0;
}
