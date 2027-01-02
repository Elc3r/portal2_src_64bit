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
	std::vector<PistonGrip> grips;
	assert(PistonGrips(room,3,grips) && grips.size() == 2);
	assert(!grips[0].end && !grips[0].descending && grips[0].offset == 0.3f);
	assert(grips[1].end && !grips[1].descending && grips[1].offset == 1.25f);
	{
		Chamber saved = room, copy;
		saved.items[4].properties.erase("EndHandle");
		saved.items[5].properties["EndHandle"] = "2";
		PuzzleFilesInfo_t info = {};
		KeyValues::AutoDelete data("portal2_puzzle");
		WritePuzzle(*data,saved,info,false);
		KeyValues *handle[2] = {};
		for ( KeyValues *item = data->FindKey("Items/Item"); item; item = item->GetNextTrueSubKey() )
		{
			int index = item->GetInt("Index");
			if ( index < 4 )
			{
				assert(!item->FindKey("EndHandle"));
				continue;
			}
			assert(index < 6);
			handle[index-4] = item;
			assert(item->GetDataType("EndHandle") == KeyValues::TYPE_INT);
			assert(item->GetInt("EndHandle") == index-4);
			assert(item->FindKey("ConnectionVisiblity")->GetNextValue() == item->FindKey("EndHandle"));
		}
		assert(handle[0] && handle[1]);
		bool dirty = false;
		for ( int i = 0; i < 2; ++i )
		{
			KeyValues *flag = handle[i]->FindKey("EndHandle");
			handle[i]->RemoveSubKey(flag);
			flag->deleteThis();
			assert(ReadPuzzle(*data,copy,info,dirty,catalog));
			assert(copy.items[4+i].properties.at("EndHandle") == "0");
			// A missing second flag also means start, so both handles
			// now identify the same end and cannot define a stroke.
			assert(copy.Valid(catalog) == (i == 0));
		}
		// Nonzero identifies the end even on the first link. Dragging
		// the arrow must now move the first extent, leaving the other.
		handle[0]->SetString("EndHandle","-3");
		assert(ReadPuzzle(*data,copy,info,dirty,catalog) && copy.Valid(catalog));
		assert(copy.items[4].properties.at("EndHandle") == "1");
		assert(DragPistonGrip(copy,catalog,3,true,1));
		assert(copy.items[4].pos == Cell(3,3,1) && copy.items[5].pos == piston.pos);
	}
	{
		Chamber dragged = room;
		assert(!DragPistonGrip(dragged,catalog,3,true,0));
		assert(!DragPistonGrip(dragged,catalog,3,false,-1));
		assert(!DragPistonGrip(dragged,catalog,4,true,1));
		// The ceiling leaves room for the start at 3 and end at 2.
		assert(DragPistonGrip(dragged,catalog,3,true,8));
		assert(dragged.items[5].pos == Cell(3,3,2));
		assert(!DragPistonGrip(dragged,catalog,3,true,1));
		assert(DragPistonGrip(dragged,catalog,3,false,8));
		assert(dragged.items[4].pos == Cell(3,3,3));
		assert(dragged.items[3].properties.at(bottom) == "2");
		assert(dragged.items[3].properties.at(top) == "3");
		assert(dragged.items[3].properties.at(up) == "1");
		assert(PistonGrips(dragged,3,grips));
		assert(grips[0].descending && grips[0].offset == 3.3f);
		assert(grips[1].descending && grips[1].offset == 1.75f);
		assert(DragPistonGrip(dragged,catalog,3,false,-1));
		assert(dragged.items[3].properties.at(up) == "0");
		assert(DragPistonGrip(dragged,catalog,3,true,-8));
		assert(dragged.items[5].pos == piston.pos && dragged.items[3].properties.at(up) == "1");
		assert(DragPistonGrip(dragged,catalog,3,false,-8));
		assert(dragged.items[3].properties == room.items[3].properties);
	}
	{
		Chamber wall;
		wall.Initialize();
		Item side = piston;
		side.pos = {4,0,0};
		side.angles = {-90,-90,0};
		assert(wall.Place(catalog,side));
		Item button;
		button.type = "ITEM_BUTTON_PEDESTAL";
		button.pos = {4,1,0};
		assert(wall.Place(catalog,button));
		assert(!DragPistonGrip(wall,catalog,3,true,1));
		assert(wall.items[5].pos == side.pos && wall.items[3].properties.at(top) == "1");
		assert(wall.Remove(6));
		assert(DragPistonGrip(wall,catalog,3,true,8));
		assert(wall.items[5].pos == Cell(4,3,0));
		assert(DragPistonGrip(wall,catalog,3,false,8));
		assert(wall.items[4].pos == Cell(4,4,0));
		assert(wall.items[3].properties.at(trigger) == "0");
	}
	{
		Chamber inverted;
		inverted.Initialize();
		Item upsideDown = piston;
		upsideDown.pos = {3,3,3};
		upsideDown.angles = {0,180,180};
		assert(inverted.Place(catalog,upsideDown));
		assert(DragPistonGrip(inverted,catalog,3,true,2));
		assert(inverted.items[5].pos == Cell(3,3,1));
		assert(inverted.items[3].properties.at(trigger) == "0");
	}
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
	// CopyItemData and OnMoved derive the stroke from the source handles.
	// The cached top (2) would fit at floor level under a normal ceiling,
	// but the actual start (4) only fits under the raised ceiling.
	{
		Chamber edited = loaded;
		Item floor = edited.items[3];
		floor.angles = {};
		floor.pos = {4,2,0};
		assert(!edited.Place(catalog,floor,3));
		assert(!edited.Copy(catalog,3,floor.pos,&floor.angles));
		assert(edited.items.size() == 6 && edited.items[3].properties.at(top) == "2");
		assert(edited.Copy(catalog,3,{0,2,1}));
		assert(edited.items[7].pos == Cell(4,2,1) && edited.items[8].pos == Cell(1,2,1));
		assert(edited.items[6].properties.at(top) == "4" && edited.items[6].properties.at(trigger) == "0");
		floor.pos = {3,3,0};
		assert(edited.Remove(6) && edited.Place(catalog,floor,3));
		assert(edited.items[4].pos == Cell(3,3,4) && edited.items[5].pos == Cell(3,3,1));
		assert(edited.items[3].properties.at(top) == "4" && edited.items[3].properties.at(trigger) == "1");
		assert(edited.Valid(catalog));
	}
	{
		Chamber edited = loaded;
		assert(edited.SetProperty(catalog,3,bottom,"2"));
		assert(edited.items[4].pos == Cell(4,3,1) && edited.items[5].pos == Cell(2,3,1));
		assert(edited.items[3].properties.at(top) == "4");
	}
	assert(DragPistonGrip(loaded,catalog,3,true,1));
	assert(loaded.items[5].pos == Cell(2,3,1) && loaded.items[4].pos == Cell(4,3,1));
	assert(loaded.items[3].properties.at(top) == "4" && loaded.items[3].properties.at(bottom) == "2");
	KeyValues::AutoDelete draggedSave("portal2_puzzle");
	WritePuzzle(*draggedSave,loaded,info,true);
	Chamber restored;
	assert(ReadPuzzle(*draggedSave,restored,info,dirty) && restored.Valid(catalog));
	assert(ExportVMF(restored,catalog,false,false,vmf));
	assert(vmf.find("$bottom_level 2") != std::string::npos && vmf.find("$start_up 1") != std::string::npos);
	loaded.items[5].properties["EndHandle"] = "0";
	assert(!PistonGrips(loaded,3,grips) && grips.empty());
	assert(!DragPistonGrip(loaded,catalog,3,true,1));
	assert(!loaded.Valid(catalog) && !ExportVMF(loaded,catalog,false,false,vmf));
	loaded.items[5].properties["EndHandle"] = "1";
	loaded.items[5].pos.y++;
	assert(!loaded.Valid(catalog));
	std::puts("Piston grip drags, reversal, clearance, collision masks, orientation, P2C and VMF passed");
}
