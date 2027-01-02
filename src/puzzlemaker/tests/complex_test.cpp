// Build a single playable chamber containing every stock palette entry.
#include "../interface.h"
#include "../itembarrieranchor.h"
#include "../itemrailplatform.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>

using namespace peti;
using std::string;

static string Save( const Chamber &room, const PuzzleFilesInfo_t &info )
{
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,room,info,true);
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	puzzle->RecursiveSaveToFile(text,0);
	return string(static_cast<const char *>(text.Base()),text.TellPut());
}

static void CheckPalette( const Chamber &room, const Catalog &catalog )
{
	std::multiset<const SubType *> expected, actual;
	for ( const auto &entry : catalog )
		for ( const SubType &sub : entry.second.subtypes )
			if ( sub.palette.x >= 0 ) expected.insert(&sub);
	for ( const Item &item : room.items )
	{
		const SubType *sub = item.Variant(catalog.at(item.type));
		if ( item.Active() && sub && sub->palette.x >= 0 ) actual.insert(sub);
	}
	assert(expected.size() == 32);
	expected.insert(&catalog.at("ITEM_LASER_EMITTER_CENTER").subtypes.front());
	assert(actual == expected);
	// Includes paired doors, automatic dispensers, movement handles and
	// the trajectory target. Of the 36 connections, eleven are user wires.
	assert(room.items.size() == 61 && room.connections.size() == 36);
	assert(room.Valid(catalog) && !room.OverLimits(catalog));
}

int main( int argc, char **argv )
{
	assert(argc == 4);
	std::ifstream file(argv[1]);
	assert(file);
	string text((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],text.c_str()) && ParseCatalog(*data,catalog));
	Chamber room;
	room.Initialize(catalog);
	// Pin the normally random door variants, including inactive partners.
	for ( int i = 0; i < 4; ++i )
		room.items[i].properties["DoorInstanceID"] = i == 0 ? "5" : "0";

	// Grow the stock room from the positive faces so the fixtures move with them.
	for ( int face : {3,4} )
	{
		std::vector<Cell> wall;
		Cell size = room.grid.Size();
		for ( int x = 0; x < size.x; ++x )
			for ( int y = 0; y < size.y; ++y )
				for ( int z = 0; z < size.z; ++z )
					if ( room.grid.Exposed({x,y,z},face) ) wall.emplace_back(x,y,z);
		for ( int i = 0; i < (face == 3 ? 4 : 3); ++i ) assert(room.EditFaces(catalog,wall,face,true));
	}
	std::vector<Cell> basin = {{8,4,0},{9,4,0},{8,5,0},{9,5,0}};
	assert(room.EditFaces(catalog,basin,2,true));
	assert(room.grid.Size() == Cell(12,9,5));

	auto place = [&](const char *name, Cell pos, int subtype, Cell angles) {
		const Definition &def = catalog.at(name);
		Item item;
		item.type = name;
		item.pos = pos;
		item.angles = angles;
		if ( !def.subTypeProperty.empty() ) item.properties[def.subTypeProperty] = std::to_string(subtype);
		const int index = int(room.items.size());
		if ( !room.Place(catalog,item) )
		{
			std::fprintf(stderr,"Cannot place %s subtype %d at %d %d %d\n",name,subtype,pos.x,pos.y,pos.z);
			std::abort();
		}
		return index;
	};
	const int pedestal = place("ITEM_BUTTON_PEDESTAL",{5,7,1},0,{});
	assert(room.SetProperty(catalog,pedestal,"ITEM_PROPERTY_TIMER_DELAY","4"));
	const int weight = place("ITEM_BUTTON_FLOOR",{2,2,1},0,{});
	const int box = place("ITEM_BUTTON_FLOOR",{4,2,1},1,{});
	const int ball = place("ITEM_BUTTON_FLOOR",{6,2,1},2,{});
	for ( int i = 0; i < 5; ++i ) place("ITEM_CUBE",{3+i,1,1},i,{});
	for ( int i = 0; i < 4; ++i ) place("ITEM_PAINT_SPLAT",{7+i,7,1},i,{});
	place("ITEM_GOO",basin.front(),0,{});

	// The horizontal beam reaches the catcher above the floor relay.
	// Aim a second emitter straight down at the relay.
	const int laser = place("ITEM_LASER_EMITTER_CENTER",{0,6,1},0,{-90,180,0});
	const int vertical = place("ITEM_LASER_EMITTER_CENTER",{4,6,4},0,{0,180,180});
	const int relay = place("ITEM_LASER_RELAY_CENTER",{4,6,1},0,{});
	const int catcher = place("ITEM_LASER_CATCHER_CENTER",{11,6,1},0,{-90,0,0});
	const int bridge = place("ITEM_LIGHT_BRIDGE",{11,4,1},0,{-90,0,0});
	const int beam = place("ITEM_TBEAM",{0,2,2},0,{-90,180,0});
	place("ITEM_LIGHT_PANEL",{3,3,4},0,{0,180,180});
	place("ITEM_SECONDARY_OBSERVATION_ROOM",{6,0,3},0,{-90,-90,0});
	place("ITEM_TURRET",{10,1,1},0,{0,0,0});

	const int piston = place("ITEM_PISTON_PLATFORM",{1,5,1},0,{});
	const int rail = place("ITEM_RAIL_PLATFORM",{2,4,1},0,{});
	Rail track;
	track.ahead = 2;
	assert(ResizeRail(room,catalog,rail,track));
	const int stairs = place("ITEM_PANEL_STAIRS",{5,4,1},0,{});
	place("ITEM_PANEL_CLEAR",{7,3,1},0,{});
	place("ITEM_PANEL_ANGLED",{8,2,1},0,{});
	place("ITEM_PANEL_FLIP",{9,0,2},0,{-90,-90,0});
	const int plate = place("ITEM_CATAPULT",{1,3,1},0,{});
	Item target = room.items[plate+1];
	target.pos = {4,3,1};
	assert(room.Place(catalog,target,plate+1));

	const int glass = place("ITEM_BARRIER",{10,2,1},0,{});
	Barrier pane;
	pane.height = 1;
	assert(ResizeBarrier(room,catalog,glass,pane));
	const int fizzler = place("ITEM_BARRIER_HAZARD",{5,5,1},0,{});
	const int hazard = place("ITEM_BARRIER_HAZARD",{10,5,1},1,{});

	auto wire = [&](int from, int to) {
		if ( !room.Connect(catalog,from,to,"CONNECTION_STANDARD") )
		{
			std::fprintf(stderr,"Cannot connect %d -> %d\n",from,to);
			std::abort();
		}
	};
	wire(pedestal,2);
	wire(weight,beam);
	assert(room.Connect(catalog,box,beam,"CONNECTION_TBEAM_POLARITY"));
	wire(box,bridge);
	wire(ball,laser);
	wire(ball,vertical);
	wire(relay,piston);
	wire(catcher,fizzler);
	wire(weight,rail);
	wire(box,stairs);
	wire(relay,hazard);
	UpdateTimerSounds(room,catalog);
	assert(room.items[pedestal].properties.at("ITEM_PROPERTY_TIMER_SOUND") == "1");
	CheckPalette(room,catalog);

	PuzzleFilesInfo_t info = {};
	info.m_strPuzzleTitle = "Palette integration";
	info.m_uTimeStamp_Created = info.m_uTimeStamp_Modified = 1700000000;
	string save = Save(room,info), vmf;
	assert(ExportVMF(room,catalog,false,true,vmf));
	KeyValues::AutoDelete loaded("portal2_puzzle");
	loaded->UsesEscapeSequences(true);
	Chamber restored;
	PuzzleFilesInfo_t metadata = {};
	bool dirty = false;
	assert(loaded->LoadFromBuffer(argv[2],save.c_str()));
	assert(ReadPuzzle(*loaded,restored,metadata,dirty,catalog));
	CheckPalette(restored,catalog);
	assert(dirty && !metadata.m_bIsCoop && room.grid.Size() == restored.grid.Size());
	for ( size_t i = 0; i < room.items.size(); ++i )
	{
		const Item &a = room.items[i], &b = restored.items[i];
		assert(a.type == b.type && a.pos == b.pos && a.angles == b.angles);
	}
	for ( size_t i = 0; i < room.connections.size(); ++i )
	{
		const Connection &a = room.connections[i], &b = restored.connections[i];
		assert(a.sender == b.sender && a.receiver == b.receiver && a.type == b.type);
	}
	string replay;
	assert(ExportVMF(restored,catalog,false,true,replay));
	assert(save == Save(restored,metadata) && replay == vmf);
	std::ofstream puzzle(argv[2]), map(argv[3]);
	puzzle << save;
	map << vmf;
	puzzle.close();
	map.close();
	assert(puzzle && map);
	std::printf("32 palette entries, %zu items, %zu connections, budget %.2f\n",room.items.size(),room.connections.size(),room.Budget(catalog));
}
