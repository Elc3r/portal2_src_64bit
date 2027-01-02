#include "../interface.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <fstream>
#include <iterator>

using namespace peti;
using std::string;

static void CheckTransfers( const Catalog &catalog )
{
	const Definition &laser = catalog.at("ITEM_LASER_EMITTER_OFFSET");
	Item wall;
	wall.OrientOnFace(laser,4);
	assert(wall.angles == Cell(0,0,90)); // Retail emitter at (2,5,1).
	Item item;
	for ( int oldFace = 0; oldFace < 6; ++oldFace )
		for ( int turn = 0; turn < 4; ++turn )
		{
			item.angles = {};
			item.OrientOnFace(laser,oldFace);
			for ( int n = 0; n < turn; ++n ) assert(RotateOnSurface(item));
			const Basis before(item.angles);
			for ( int face = 0; face < 6; ++face )
			{
				Item moved = item;
				moved.OrientOnFace(laser,face);
				const Basis after(moved.angles);
				assert(after.z == Grid::Normal((face+3)%6));
				if ( face == oldFace ) assert(moved.angles == item.angles);
				if ( before.x == after.z ) assert(after.x == Grid::Normal(oldFace));
				else if ( before.x == Grid::Normal(face) ) assert(after.x == before.z);
				else assert(after.x == before.x);
				moved.OrientOnFace(laser,oldFace);
				assert(Basis(moved.angles).x == before.x);
			}
		}
	item.angles = {0,35,0};
	item.OrientOnFace(laser,2);
	assert(item.angles == Cell(0,35,0));
	for ( int face : {0,1,3,4} )
	{
		item.angles = {};
		item.OrientOnFace(catalog.at("ITEM_RAIL_PLATFORM"),face);
		assert(Basis(item.angles).x.z == -1);
		item.angles = {};
		item.OrientOnFace(catalog.at("ITEM_LIGHT_BRIDGE"),face);
		assert(Basis(item.angles).x.z == 1);
		item.angles = {};
		item.OrientOnFace(catalog.at("ITEM_PANEL_FLIP"),face);
		assert(Basis(item.angles).x.z == 0);
	}
}

static void CheckMounts( const Catalog &catalog )
{
	const struct { Cell pos, angles; } mounts[] = {
		{ {3,2,0}, {} }, { {3,2,3}, {0,180,180} },
		{ {0,2,1}, {90,0,0} }, { {7,2,1}, {-90,0,0} },
		{ {3,0,1}, {90,90,0} }, { {3,5,1}, {-90,90,0} }
	};
	for ( string part : { "EMITTER", "CATCHER", "RELAY" } )
		for ( const auto &mount : mounts )
		{
			Chamber room;
			room.Initialize(catalog);
			Item item;
			item.type = "ITEM_LASER_" + part + "_CENTER";
			item.pos = mount.pos;
			item.angles = mount.angles;
			const int index = int(room.items.size());
			assert(room.Place(catalog,item));
			const Basis start(item.angles);
			const Cell forward[] = { start.x, start.Apply({0,-1,0}), start.Apply({-1,0,0}), start.y };
			for ( int i = 0; i < 4; ++i )
			{
				Chamber edited = room;
				assert(edited.SetLaserConfig(catalog,index,i*9));
				const Item &moved = edited.items[index];
				assert(moved.type == "ITEM_LASER_" + part + "_OFFSET" && moved.pos == item.pos);
				const Basis rotated(moved.angles);
				assert(rotated.z == start.z && rotated.x == forward[i]);
				if ( rotated.x.z ) assert(moved.angles.z == 0);
				for ( float f : moved.local ) assert(f == 0);
				assert(edited.SetLaserConfig(catalog,index,11));
				assert(moved.type == item.type && Basis(moved.angles).x == rotated.x);
			}
		}
}

// The back-wall emitter in the retail stepped chamber starts disabled.
// CheckValidStartingState (ELF 0x7d1f0) checks the live standard inputs
// before testing StartEnabled. A stale count alone cannot clear the warning.
static void CheckWiredWall( const Catalog &catalog )
{
	Chamber room;
	room.Initialize(catalog);
	assert(room.SetVolume(catalog,{0,5,0},{1,5,0},true));
	Item laser, button;
	laser.type = "ITEM_LASER_EMITTER_CENTER";
	laser.pos = {2,5,1};
	laser.OrientOnFace(catalog.at(laser.type),4);
	button.type = "ITEM_BUTTON_FLOOR";
	button.pos = {4,1,0};
	const int emitter = int(room.items.size());
	assert(room.Place(catalog,laser) && room.Place(catalog,button));
	assert(room.Connect(catalog,emitter+1,emitter,"CONNECTION_STANDARD"));
	assert(room.SetLaserConfig(catalog,emitter,18));
	assert(room.items[emitter].angles == Cell(0,180,-90));
	assert(room.items[emitter].properties.at("ITEM_PROPERTY_START_ENABLED") == "0");
	assert(room.ItemIssues(catalog)[emitter] == 0);

	PuzzleFilesInfo_t info = {};
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,room,info,true);
	Chamber loaded;
	bool dirty = false;
	assert(ReadPuzzle(*puzzle,loaded,info,dirty,catalog));
	assert(loaded.items[emitter].type == "ITEM_LASER_EMITTER_OFFSET");
	assert(loaded.items[emitter].angles == Cell(0,180,-90));
	assert(loaded.ItemIssues(catalog)[emitter] == 0);
	string vmf;
	assert(ExportVMF(loaded,catalog,false,true,vmf));
	assert(loaded.ItemIssues(catalog)[emitter] == 0);

	// Reproduce the retail autosave. The extra item claims one input
	// but the original is the only one with a corresponding wire.
	const int copy = int(loaded.items.size());
	const Item duplicate = loaded.items[emitter];
	assert(duplicate.properties.at("ITEM_PROPERTY_CONNECTION_COUNT") == "1");
	assert(!loaded.Copy(catalog,emitter,duplicate.pos));
	loaded.items.push_back(duplicate);
	const auto issues = loaded.ItemIssues(catalog);
	assert(issues[emitter] == InvalidPosition);
	assert(issues[copy] == (InvalidPosition | NoConnections));
	assert(!loaded.Valid(catalog));
	assert(loaded.PreferUnwiredDuplicate(emitter) == copy);
	assert(loaded.PreferUnwiredDuplicate(copy) == copy);
	loaded.items[copy].angles = {0,0,90};
	assert(loaded.PreferUnwiredDuplicate(emitter) == emitter);
	loaded.items[copy] = duplicate;
	assert(loaded.Remove(loaded.PreferUnwiredDuplicate(emitter)));
	assert(loaded.Valid(catalog) && loaded.ItemIssues(catalog)[emitter] == 0);
	string repaired;
	assert(ExportVMF(loaded,catalog,false,true,repaired) && repaired == vmf);
}

int main( int argc, char **argv )
{
	assert(argc == 2);
	std::ifstream file(argv[1]);
	string text((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],text.c_str()) && ParseCatalog(*data,catalog));
	CheckMounts(catalog);
	CheckTransfers(catalog);
	CheckWiredWall(catalog);

	Chamber room;
	room.Initialize(catalog);
	const int first = int(room.items.size());
	for ( string part : { "EMITTER", "CATCHER", "RELAY" } )
	{
		Item laser;
		laser.type = "ITEM_LASER_" + part + "_CENTER";
		laser.pos = {2 + 2 * (int(room.items.size()) - first),3,0};
		assert(room.Place(catalog,laser));
	}
	assert(room.Connect(catalog,first+1,first,"CONNECTION_STANDARD"));
	assert(room.Connect(catalog,first+2,2,"CONNECTION_STANDARD"));
	room.items[first].visibility = ConnectionVisibility::Signage;
	const Chamber before = room;
	for ( int config : { -9, 1, 10, 11, 36 } ) assert(!room.SetLaserConfig(catalog,first,config));
	assert(!room.SetLaserConfig(catalog,0,0) && !room.SetLaserConfig(catalog,-1,0));
	Catalog blocked = catalog;
	blocked.at("ITEM_LASER_EMITTER_OFFSET").invalidSurface = "FLOOR";
	assert(!room.SetLaserConfig(blocked,first,9));
	assert(room.items[first].type == before.items[first].type && room.items[first].angles == Cell());

	History history;
	history.Record(room);
	for ( int i = first; i < first+3; ++i )
	{
		assert(room.SetLaserConfig(catalog,i,0));
		for ( int step = 0; step < 4; ++step ) assert(room.SetLaserConfig(catalog,i,27));
		assert(Basis(room.items[i].angles).x == Cell(1,0,0));
		assert(room.SetLaserConfig(catalog,i,9));
		assert(room.items[i].properties == before.items[i].properties);
	}
	assert(history.Undo(room) && room.items[first].type == before.items[first].type);
	assert(history.Redo(room) && room.items[first].type == "ITEM_LASER_EMITTER_OFFSET");
	string vmf;
	assert(ExportVMF(room,catalog,false,true,vmf));
	for ( string part : { "emitter", "catcher", "relay" } )
		assert(vmf.find("laser_" + part + "_offset.vmf") != string::npos);

	KeyValues::AutoDelete puzzle("portal2_puzzle"), loaded("portal2_puzzle");
	PuzzleFilesInfo_t info = {};
	WritePuzzle(*puzzle,room,info,true);
	CUtlBuffer buffer(0,0,CUtlBuffer::TEXT_BUFFER);
	puzzle->RecursiveSaveToFile(buffer,0);
	loaded->UsesEscapeSequences(true);
	assert(loaded->LoadFromBuffer("laser.p2c",static_cast<const char *>(buffer.Base())));
	Chamber restored;
	bool dirty = false;
	assert(ReadPuzzle(*loaded,restored,info,dirty,catalog));
	assert(restored.items.size() == before.items.size() && restored.connections.size() == before.connections.size());
	assert(restored.items[first].visibility == ConnectionVisibility::Signage);
	assert(restored.items[first].properties.at("ITEM_PROPERTY_START_ENABLED") == "0");
	for ( int i = first; i < first+3; ++i )
		assert(room.items[i].type == restored.items[i].type && room.items[i].angles == restored.items[i].angles);
	for ( size_t i = 0; i < before.connections.size(); ++i )
	{
		const Connection &a = before.connections[i], &b = restored.connections[i];
		assert(a.sender == b.sender && a.receiver == b.receiver && a.type == b.type);
	}
	string replay;
	assert(ExportVMF(restored,catalog,false,true,replay) && replay == vmf);
}
