#include "../save_versioning.h"
#include "../interface.h"
#include "vstdlib/random.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

static std::string Serialize( KeyValues &kv )
{
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	kv.RecursiveSaveToFile(text,0);
	return std::string(static_cast<const char *>(text.Base()),text.TellPut());
}

static void CheckUpgrades()
{
	using namespace peti;
	KeyValues::AutoDelete old("portal2_puzzle");
	old->UsesEscapeSequences(true);
	old->SetInt("AppID",644);
	old->SetInt("Version",9);
	old->SetString("ChamberSize","8 6 4");
	old->SetString("Description","C:\\test\\old");
	const uint64 file = 0xfedcba9876543210ULL, created = 0x100000001ULL;
	old->SetUint64("UGCHandle",file);
	old->SetUint64("TimeStamp",created);
	old->SetString("Voxels/Voxel/Position","8 6 4");
	old->SetInt("Voxels/Voxel/Solid",1);
	old->SetInt("Voxels/Voxel/Portal2",1);
	old->SetInt("Items/Other/Index",999);
	old->SetString("Items/Other/Type","ITEM_GLASS");
	old->SetInt("Connections/Other/Sender",999);
	old->SetInt("Connections/Connection/Sender",7);
	old->SetInt("Connections/Connection/Receiver",2);
	old->SetString("Connections/Connection/Type","CONNECTION_STANDARD");
	const char *types[] = { "ITEM_ENTRY_DOOR", "ITEM_EXIT_DOOR", "ITEM_BUTTON_SPHERE",
	                        "ITEM_CUBE_COMPANION", "ITEM_PAINT_WATER", "ITEM_GLASS" };
	int indices[] = {7,2,40,12,16,19};
	for ( int i = 0; i < 6; ++i )
	{
		auto item = new KeyValues("Item");
		old->FindKey("Items")->AddSubKey(item);
		item->SetString("Type",types[i]);
		item->SetInt("Index",indices[i]);
		item->SetString("VoxelPos","2 1 0");
		item->SetString("Angles","0 0 0");
	}
	const std::string original = Serialize(*old);
	// A failed intermediate backup or final replacement must be retryable.
	for ( int stop = 9; stop <= 14; ++stop )
	{
		int calls = 0;
		assert(!Upgrade(*old,[&](KeyValues &kv) {
			++calls;
			return kv.GetInt("Version") != stop;
		}));
		assert(calls == stop-8 && Serialize(*old) == original);
	}
	KeyValues::AutoDelete invalid(old->MakeCopy());
	invalid->SetString("Voxels/Voxel/Position","9 6 4");
	assert(!Upgrade(*invalid) && invalid->GetInt("Version") == 9 && invalid->FindKey("UGCHandle"));

	std::vector<std::string> versions;
	assert(Upgrade(*old,[&](KeyValues &kv) {
		const int v = kv.GetInt("Version");
		assert(v == 9+int(versions.size()));
		assert(kv.GetUint64(v < 11 ? "UGCHandle" : "FileID") == file);
		assert(kv.GetUint64(v < 11 ? "TimeStamp" : "Timestamp_Created") == created);
		assert(!V_strcmp(kv.GetString("Items/Other/Type"),"ITEM_GLASS"));
		assert((kv.FindKey("Voxels/Voxel") != nullptr) == (v <= 12));
		assert((kv.FindKey("Voxels/Solid") != nullptr) == (v >= 13));
		versions.push_back(Serialize(kv));
		const std::string &text = versions.back();
		assert((text.find("ITEM_CUBE_COMPANION") != std::string::npos) == (v == 9));
		assert((text.find("ITEM_BARRIER") != std::string::npos) == (v >= 12));
		assert((text.find("ITEM_COOP_EXIT_DOOR") != std::string::npos) == (v == 14));
		return true;
	}));
	assert(versions.size() == 6 && versions[0] == original);
	// Resume independently from every backup, including a no-op on v14.
	for ( const std::string &text : versions )
	{
		KeyValues::AutoDelete kv("portal2_puzzle");
		kv->UsesEscapeSequences(true);
		assert(kv->LoadFromBuffer("legacy.p2c",text.c_str()));
		Chamber chamber;
		PuzzleFilesInfo_t info = {};
		bool dirty = false;
		assert(ReadPuzzle(*kv,chamber,info,dirty));
		assert(Serialize(*kv) == versions.back());
		assert(info.m_uFileID == file && info.m_uTimeStamp_Created == created);
		assert(!V_strcmp(info.m_strDescription.Get(),"C:\\test\\old"));
		assert(chamber.items.size() == 8 && chamber.connections.size() == 3);
		assert(chamber.items[2].type == "ITEM_BUTTON_FLOOR" && chamber.items[3].type == "ITEM_CUBE");
		assert(chamber.items[4].type == "ITEM_PAINT_SPLAT" && chamber.items[5].type == "ITEM_BARRIER");
		assert(!chamber.items[6].Active() && !chamber.items[7].Active());
		for ( int i = 0; i < 2; ++i )
		{
			const auto &link = chamber.connections[i+1];
			assert(link.sender == i && link.receiver == 6+i && link.type == "CONNECTION_BARRIER_ANCHOR_TO_EXTENT");
		}
		const Voxel &corner = chamber.grid.At({8,6,4});
		assert(corner.solid && corner.portal[2] && !corner.portal[0] && !corner.portal[1]);
		assert(Upgrade(*kv,[](KeyValues &) { return false; }));
	}
}

static void CheckLoadDefaults( const char *path )
{
	using namespace peti;
	std::ifstream input(path);
	std::string source((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(path,source.c_str()) && ParseCatalog(*data,catalog));
	Chamber saved, loaded;
	saved.Initialize();
	saved.items[0].properties["DoorInstanceID"] = "-1";
	for ( const char *type : { "ITEM_CUBE", "ITEM_PAINT_SPLAT", "ITEM_TBEAM", "ITEM_RAIL_PLATFORM" } )
	{
		Item item;
		item.type = type;
		saved.items.push_back(item);
	}
	saved.items[3].properties["ITEM_PROPERTY_AUTO_RESPAWN_CUBE"] = "1";
	Item hazard;
	hazard.type = "ITEM_BARRIER_HAZARD";
	hazard.properties["Facing"] = "0 -1 0";
	hazard.visibility = ConnectionVisibility::Hidden;
	saved.items.push_back(hazard);
	PuzzleFilesInfo_t info = {};
	bool dirty;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,saved,info,true);
	// Both a -1 selector and an omitted selector retain the creation roll.
	RandomSeed(67);
	const int entrance = RandomInt(0,6);
	const int exit = RandomInt(0,3);
	assert(entrance || exit);
	RandomSeed(67);
	assert(ReadPuzzle(*puzzle,loaded,info,dirty,catalog));
	assert(loaded.items[0].properties.at("DoorInstanceID") == std::to_string(entrance));
	assert(loaded.items[1].properties.at("DoorInstanceID") == std::to_string(exit));
	assert(loaded.items[0].Active() && !loaded.items[0].deletable);
	assert(catalog.at("ITEM_CUBE").defaults.at("ITEM_PROPERTY_AUTO_DROP_CUBE") == "1");
	const Fields &cube = loaded.items[3].properties;
	assert(cube.at("ITEM_PROPERTY_AUTO_DROP_CUBE") == "0");
	assert(cube.at("ITEM_PROPERTY_AUTO_RESPAWN_CUBE") == "1");
	assert(!cube.count("ITEM_PROPERTY_PAINT_TYPE"));
	assert(loaded.items[4].properties.at("ITEM_PROPERTY_PAINT_TYPE") == "3");
	assert(loaded.items[5].properties.at("ITEM_PROPERTY_START_ENABLED") == "0");
	assert(loaded.items[6].properties.at("ITEM_PROPERTY_RAIL_TRAVEL_DIRECTION") == "1");
	assert(loaded.items[6].properties.at("ITEM_PROPERTY_RAIL_START_ACTIVE") == "0");
	Item &field = loaded.items.back();
	assert(field.properties.at("ITEM_PROPERTY_BARRIER_HAZARD_TYPE") == "0");
	assert(field.properties.at("Facing") == "0 -1 0" && field.visibility == ConnectionVisibility::Hidden);
	field.properties["ITEM_PROPERTY_BARRIER_HAZARD_TYPE"] = "01";
	KeyValues::AutoDelete again("portal2_puzzle");
	WritePuzzle(*again,loaded,info,dirty);
	const std::string text = Serialize(*again);
	assert(text.find("ITEM_PROPERTY_AUTO_DROP_CUBE") < text.find("ITEM_PROPERTY_AUTO_RESPAWN_CUBE"));
	Chamber second;
	assert(ReadPuzzle(*again,second,info,dirty,catalog));
	assert(second.items.back().visibility == ConnectionVisibility::Hidden);
	for ( size_t i = 0; i < loaded.items.size(); ++i )
		assert(second.items[i].properties == loaded.items[i].properties);
}

int main( int argc, char **argv )
{
	CheckUpgrades();
	if ( argc == 2 ) CheckLoadDefaults(argv[1]);
	using namespace peti;
	Chamber original, loaded;
	original.Initialize();
	assert(original.grid.Size() == Cell(8,6,4));
	assert(!original.grid.At({8,0,0}).solid && original.grid.Solid({8,0,0}));
	assert(original.grid.Resize({25,6,4}));
	assert(original.grid.Solid({8,0,0}));
	assert(!original.grid.Resize({26,6,4}));
	original.grid.Portal({0,0,0},3) = true;
	assert(original.grid.Portal({1,0,0},0));
	original.items[1].properties["DoorInstanceID"] = "15";
	original.items[0].local[1] = 0.125f;
	original.items[0].visibility = ConnectionVisibility::Signage;
	original.items[1].visibility = ConnectionVisibility::Hidden;
	original.connections.push_back({0,1,"CONNECTION_STANDARD"});
	PuzzleFilesInfo_t info = {}, result = {};
	info.m_strPuzzleTitle = "Komora č. 7";
	info.m_strDescription = "Line 1\nA \"quoted\" path C:\\name";
	info.m_uFileID = 0xfedcba9876543210ULL;
	info.m_uTimeStamp_Created = 0x100000001ULL;
	info.m_uTimeStamp_Modified = 0x200000002ULL;
	info.m_bIsCoop = true;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,original,info,true);
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	puzzle->RecursiveSaveToFile(text,0);
	KeyValues::AutoDelete parsed("portal2_puzzle");
	parsed->UsesEscapeSequences(true);
	assert(parsed->LoadFromBuffer("roundtrip.p2c",static_cast<const char *>(text.Base())));
	bool dirty = false;
	assert(ReadPuzzle(*parsed,loaded,result,dirty));
	assert(result.m_uFileID == info.m_uFileID && result.m_uTimeStamp_Created == info.m_uTimeStamp_Created);
	assert(result.m_uTimeStamp_Modified == info.m_uTimeStamp_Modified && dirty && result.m_bIsCoop);
	assert(!V_strcmp(result.m_strPuzzleTitle.Get(),info.m_strPuzzleTitle.Get()));
	assert(!V_strcmp(result.m_strDescription.Get(),info.m_strDescription.Get()));
	assert(loaded.items.size() == 3 && loaded.items[1].properties.at("DoorInstanceID") == "15");
	// Linux v14 writes decimal door selectors, even for integral indices.
	assert(Serialize(*puzzle).find("\"DoorInstanceID\"\t\t\"15.000000\"") != std::string::npos);
	{
		Chamber imported;
		KeyValues *door = parsed->FindKey("Items/Item");
		door->SetString("DoorInstanceID","6.000000");
		assert(ReadPuzzle(*parsed,imported,result,dirty));
		assert(imported.items[0].properties.at("DoorInstanceID") == "6");
		for ( const char *invalid : { "2.5", "nan", "7oops", "1e100", "-2" } )
		{
			door->SetString("DoorInstanceID",invalid);
			assert(!ReadPuzzle(*parsed,imported,result,dirty));
		}
		door->SetInt("DoorInstanceID",0);
		assert(ReadPuzzle(*parsed,imported,result,dirty));
		assert(imported.items[0].properties.at("DoorInstanceID") == "0");
	}
	assert(loaded.items[0].visibility == ConnectionVisibility::Signage);
	assert(loaded.items[1].visibility == ConnectionVisibility::Hidden);
	assert(loaded.items[2].visibility == ConnectionVisibility::Antline);
	assert(!loaded.items[1].properties.count("ConnectionVisiblity"));
	assert(loaded.items[0].local[1] == 0.125f && loaded.connections[0].receiver == 1);
	for ( int z = 0; z <= 4; ++z )
		for ( int y = 0; y <= 6; ++y )
			for ( int x = 0; x <= 25; ++x )
			{
				Voxel a = original.grid.At({x,y,z}), b = loaded.grid.At({x,y,z});
				assert(a.solid == b.solid);
				for ( int i = 0; i < 3; ++i ) assert(a.portal[i] == b.portal[i]);
			}
	{
		Chamber plates, copy;
		plates.Initialize();
		plates.items[0].type = "ITEM_CATAPULT";
		plates.items[0].catapultHeight = 2.375f;
		KeyValues::AutoDelete data("portal2_puzzle");
		WritePuzzle(*data,plates,info,false);
		KeyValues *first = data->FindKey("Items/Item");
		assert(first && first->GetFloat("CatapultHeight") == 2.375f);
		assert(ReadPuzzle(*data,copy,result,dirty) && copy.items[0].catapultHeight == 2.375f);
		assert(!copy.items[0].properties.count("CatapultHeight"));
		KeyValues *height = first->FindKey("CatapultHeight");
		first->RemoveSubKey(height);
		height->deleteThis();
		assert(ReadPuzzle(*data,copy,result,dirty) && copy.items[0].catapultHeight == 3.0f);
	}
	parsed->SetString("Voxels/Solid/Z0/Y0","f1");
	assert(!ReadPuzzle(*parsed,loaded,result,dirty));
	assert(loaded.grid.Size() == Cell(25,6,4));
	parsed->SetInt("Version",15);
	assert(!Upgrade(*parsed));
	puzzle->SetInt("Version",9);
	puzzle->SetUint64("UGCHandle",info.m_uFileID);
	puzzle->FindKey("Voxels")->Clear();
	puzzle->SetString("Voxels/Voxel/Position","0 0 0");
	puzzle->SetInt("Voxels/Voxel/Portal0",1);
	assert(Upgrade(*puzzle));
	assert(puzzle->GetInt("Version") == 14);
	assert(ReadPuzzle(*puzzle,loaded,result,dirty));
	assert(loaded.items.size() == 5 && loaded.connections.size() == 3);
	assert(loaded.grid.At({0,0,0}).portal[0]);
	History history;
	history.Record(loaded);
	loaded.items.clear();
	assert(history.Undo(loaded) && loaded.items.size() == 5);
	assert(history.Redo(loaded) && loaded.items.empty());
	puts("P2C round trip, upgrade, invalid data and history passed");
}
