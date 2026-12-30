#include "../itempistonplatform.h"
#include "../interface.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <utility>

using namespace peti;

int main( int argc, char **argv )
{
	assert(argc == 2);
	std::ifstream file(argv[1]);
	std::string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],source.c_str()) && ParseCatalog(*data,catalog));
	const char *bottom = "ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL";
	const char *top = "ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL";
	const char *up = "ITEM_PROPERTY_PISTON_LIFT_START_UP";
	const char *trigger = "ITEM_PROPERTY_PISTON_ALLOW_AUTO_TRIGGER";
	Chamber room;
	room.Initialize();
	Item piston;
	piston.type = "ITEM_PISTON_PLATFORM";
	piston.pos = Cell(3,3,0);
	assert(room.Place(catalog,piston) && room.Valid(catalog));
	assert(room.items.size() == 6 && room.connections.size() == 2);
	assert(room.items[4].properties.at("EndHandle") == "0" && room.items[5].properties.at("EndHandle") == "1");
	assert(room.items[4].pos == piston.pos && room.items[5].pos == piston.pos);
	assert(!room.SetProperty(catalog,3,top,"4")); // No clearance under this ceiling.
	std::vector<Cell> ceiling = {{3,3,3}};
	assert(room.EditFaces(catalog,ceiling,5,true));
	for ( int hi = 1; hi <= 4; ++hi )
		for ( int lo = 0; lo < hi; ++lo )
			for ( int raised = 0; raised <= 1; ++raised )
			{
				assert(room.SetProperty(catalog,3,top,std::to_string(hi)));
				assert(room.SetProperty(catalog,3,bottom,std::to_string(lo)));
				assert(room.SetProperty(catalog,3,up,std::to_string(raised)));
				assert(room.items[4].pos == Cell(3,3,raised ? hi : lo));
				assert(room.items[5].pos == Cell(3,3,raised ? lo : hi-1));
				Fields values;
				assert(PistonExport(room,3,values));
				assert(values.at(top) == std::to_string(hi) && values.at(bottom) == std::to_string(lo));
				assert(values.at(up) == std::to_string(raised) && values.at(trigger) == "1");

				std::vector<OccupiedVoxel> local;
				assert(PistonOccupancy(room,3,local) && local.size() == size_t(hi+2));
				assert(local[1].surfaces.size() == 16 && local[1].against == 4);
				for ( int level = 0; level < hi; ++level )
				{
					const OccupiedVoxel &cell = local[level+2];
					assert(cell.pos == Cell(0,0,level) && cell.type == 1);
					assert(cell.against == (level < lo ? 0x63u : 0x61u));
				}
				std::vector<PistonModel> parts;
				assert(PistonModels(room,3,parts));
				assert(parts.back().index == 5 && parts.back().offset == (raised ? lo : hi));
				for ( const PistonModel &part : parts )
					assert(size_t(part.index) < catalog.at(piston.type).subtypes.front().models.size());
			}

	assert(!room.SetProperty(catalog,3,top,"3"));
	assert(!room.SetProperty(catalog,3,bottom,"-1"));
	assert(!room.SetProperty(catalog,3,top,"10"));
	assert(!room.SetProperty(catalog,3,up,"2"));
	assert(!room.EditFaces(catalog,ceiling,5,false));
	assert(room.items[4].pos == Cell(3,3,4));
	assert(room.SetProperty(catalog,3,bottom,"1"));
	Item moved = room.items[3];
	moved.pos = Cell(0,3,1);
	moved.angles = Cell(-90,180,0);
	assert(room.Place(catalog,moved,3) && room.Valid(catalog));
	assert(room.items[4].pos == Cell(4,3,1) && room.items[5].pos == Cell(1,3,1));
	assert(room.items[4].angles == moved.angles && room.items[5].angles == moved.angles);
	assert(room.items[3].properties.at(trigger) == "0");
	Item blocker;
	blocker.type = "ITEM_BUTTON_PEDESTAL";
	blocker.pos = moved.pos;
	blocker.angles = moved.angles;
	assert(!room.Place(catalog,blocker));

	// Original saves use the EndHandle flag, independent of link order.
	// Reconstruct from the actual handles even if parent fields are stale.
	std::swap(room.connections[0],room.connections[1]);
	room.items[3].properties[top] = "2";
	room.items[3].properties[trigger] = "1";
	PuzzleFilesInfo_t info = {};
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,room,info,true);
	Chamber loaded;
	bool dirty = false;
	assert(ReadPuzzle(*puzzle,loaded,info,dirty) && loaded.Valid(catalog));
	std::string vmf;
	assert(ExportVMF(loaded,catalog,false,false,vmf));
	for ( const char *part : { "lift_standalone.vmf", "$top_level 4", "$bottom_level 1", "$start_up 1", "$allow_auto_trigger 0" } )
		assert(vmf.find(part) != std::string::npos);
	assert(loaded.items[3].properties.at(top) == "2");
	loaded.items[5].properties["EndHandle"] = "0";
	assert(!loaded.Valid(catalog) && !ExportVMF(loaded,catalog,false,false,vmf));
	loaded.items[5].properties["EndHandle"] = "1";
	loaded.items[5].pos.y++;
	assert(!loaded.Valid(catalog));
	std::puts("Piston handle positions, collision masks, orientation, P2C and VMF passed");
}
