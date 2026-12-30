#include "../save_versioning.h"
#include "../interface.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace peti;
	Chamber original, loaded;
	original.Initialize();
	assert(original.grid.Size() == Cell(8,6,4));
	assert(original.grid.Resize({25,6,4}));
	assert(!original.grid.Resize({26,6,4}));
	original.grid.Portal({0,0,0},3) = true;
	assert(original.grid.Portal({1,0,0},0));
	original.items[1].properties["DoorInstanceID"] = "15";
	original.items[0].local[1] = 0.125f;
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
	assert(loaded.items[0].local[1] == 0.125f && loaded.connections[0].receiver == 1);
	for ( int z = 0; z <= 4; ++z )
		for ( int y = 0; y <= 6; ++y )
			for ( int x = 0; x <= 25; ++x )
			{
				Voxel a = original.grid.At({x,y,z}), b = loaded.grid.At({x,y,z});
				assert(a.solid == b.solid);
				for ( int i = 0; i < 3; ++i ) assert(a.portal[i] == b.portal[i]);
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
