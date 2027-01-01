#include "../interface.h"
#include "../itembarrieranchor.h"
#include "../itembarrierhazard.h"
#include "../save_versioning.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;
using std::string;

static size_t Count( const string &text, const string &key )
{
	size_t result = 0;
	for ( size_t pos = text.find(key); pos != string::npos; pos = text.find(key,pos+key.length()) )
		++result;
	return result;
}

int main( int argc, char **argv )
{
	assert(argc == 3);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],source.c_str()) && ParseCatalog(*data,catalog));
	Chamber room;
	room.Initialize();
	Item pane;
	pane.type = "ITEM_BARRIER";
	pane.pos = {3,2,0};
	assert(room.Place(catalog,pane) && room.Valid(catalog));
	Barrier span;
	assert(span.Read(room,3) && span.Tiles(room.items[3]).size() == 1);
	std::vector<BarrierGrip> grips;
	assert(BarrierGrips(room,3,grips) && grips.size() == 3);
	const Cell directions[] = {{0,1,0},{0,0,1},{0,-1,0}};
	for ( int i = 0; i < 3; ++i )
	{
		const BarrierGrip &grip = grips[i];
		assert(grip.id == i && grip.pos == pane.pos && grip.direction == directions[i]);
		assert(grip.outward == -0.25f && grip.normal == -0.25f && grip.midpoint == 0);
		assert(Basis(room.items[6-i].angles).x == directions[i]);
		assert(Basis(room.items[6-i].angles).z == Cell(1,0,0));
	}
	{
		Chamber preview = room;
		assert(!DragBarrierGrip(preview,catalog,3,0,-1));
		assert(!DragBarrierGrip(preview,catalog,3,1,0));
		assert(!DragBarrierGrip(preview,catalog,3,3,1));
		assert(DragBarrierGrip(preview,catalog,3,0,2));
		assert(DragBarrierGrip(preview,catalog,3,1,2));
		assert(DragBarrierGrip(preview,catalog,3,2,1));
		assert(BarrierGrips(preview,3,grips) && grips.size() == 3);
		assert(grips[0].pos == Cell(3,4,0) && grips[1].pos == Cell(3,2,2) && grips[2].pos == Cell(3,1,0));
		assert(!DragBarrierGrip(preview,catalog,3,1,2));
		assert(!DragBarrierGrip(preview,catalog,3,1,INT32_MIN));
		assert(DragBarrierGrip(preview,catalog,3,1,-2));
		assert(span.Read(preview,3) && span.left == 2 && span.right == 1 && span.height == 0);
	}
	assert(!BarrierGrips(room,4,grips) && grips.empty());
	{
		// Check the axes saved for the three child items at every
		// quarter turn, including straight-up and straight-down grips.
		Chamber rotated = room;
		for ( int pitch : {-90,0,90} )
			for ( int yaw : {0,90,180,270} )
				for ( int roll : {0,90,180,270} )
				{
					rotated.items[3].angles = {pitch,yaw,roll};
					const Basis basis(rotated.items[3].angles);
					assert(Barrier().Write(rotated,3));
					for ( int i = 0; i < 3; ++i )
					{
						const Basis axes(rotated.items[6-i].angles);
						assert(axes.x == basis.Apply(directions[i]) && axes.z == basis.x);
					}
				}
	}
	span.height = 1;
	span.left = span.right = 1;
	assert(ResizeBarrier(room,catalog,3,span));
	string text;
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"glass_128x128.vmf") == 6);
	assert(Count(text,"glass/glasswindow007a_less_shiny") == 12);
	assert(Count(text,"func_detail") == 6);
	assert(Count(text,"384.75 ") && Count(text,"385.25 "));
	assert(text.rfind("glass_128x128.vmf") < text.find("func_detail"));
	assert(Count(text,"\"targetname\" \"target3\"\n\t\"file\" \"instances/p2editor/glass_128x128.vmf\"") == 6);
	assert(Count(text,"[0 0.707107 0.707107 0] 0.15") == 12);
	assert(Count(text,"[0 0.707107 -0.707107 0] 0.15") == 12);
	assert(Count(text,"\"rotation\" \"45\"") == 12);
	// Turning the anchor reverses the local row order. The VMF still
	// lists clip instances by world X, then Y, then Z.
	{
		Chamber turned = room;
		turned.items[3].angles = {0,90,0};
		assert(span.Write(turned,3) && ExportVMF(turned,catalog,false,false,text));
		size_t pos = 0;
		for ( const char *point : {"320 320 64","320 320 192","448 320 64","448 320 192","576 320 64","576 320 192"} )
		{
			pos = text.find("glass_128x128.vmf",pos);
			assert(pos != string::npos);
			size_t origin = text.find(string("\"origin\" \"")+point+"\"",pos);
			assert(origin < text.find("\n}",pos));
			pos = origin;
		}
		assert(Count(text,"[0.707107 0 0.707107 0] 0.15") == 12);
		assert(Count(text,"[0.707107 0 -0.707107 0] 0.15") == 12);
		turned.items[3].pos = {0,2,2};
		turned.items[3].angles = {90,0,0};
		assert(span.Write(turned,3) && ExportVMF(turned,catalog,false,false,text));
		assert(Count(text,"[0.707107 0.707107 0 0] 0.15") == 12);
		assert(Count(text,"[0.707107 -0.707107 0 0] 0.15") == 12);
		assert(turned.SetProperty(catalog,3,"ITEM_PROPERTY_BARRIER_TYPE","1"));
		assert(ExportVMF(turned,catalog,false,false,text));
		assert(Count(text,"\"origin\" \"64 320 198\"") == 6);
		assert(Count(text,"\"rotation\" \"45\"") == 0);
	}
	assert(!room.Copy(catalog,3,{3,3,0}));
	assert(room.Copy(catalog,3,{5,2,0}));
	assert(room.SetProperty(catalog,7,"ITEM_PROPERTY_BARRIER_TYPE","1"));
	assert(!room.SetProperty(catalog,3,"ITEM_PROPERTY_BARRIER_TYPE","2"));
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"metal/metalgrate018") == 12 && Count(text,"glass_128x128.vmf") == 12);
	assert(Count(text,"\"renderfx\" \"14\"") == 6);
	assert(Count(text,"\"origin\" \"826 320 64\"") == 6);
	span.height = 4;
	assert(!ResizeBarrier(room,catalog,3,span));
	assert(span.Read(room,3) && span.height == 1);
	KeyValues::AutoDelete kv("portal2_puzzle");
	PuzzleFilesInfo_t info = {};
	WritePuzzle(*kv,room,info,true);
	bool dirty = false;
	assert(ReadPuzzle(*kv,room,info,dirty) && room.Valid(catalog));
	std::swap(room.connections[0],room.connections[2]);
	assert(span.Read(room,3) && span.left == 1 && span.right == 1 && span.height == 1);
	Item turned = room.items[3];
	assert(RotateOnSurface(turned) && room.Place(catalog,turned,3));
	assert(span.Read(room,3) && span.Tiles(turned).size() == 6);
	assert(BarrierGrips(room,3,grips) && grips.size() == 3);
	assert(grips[0].direction == Basis(turned.angles).y);
	assert(grips[0].pos == turned.pos + grips[0].direction);
	assert(room.Remove(3) && room.Valid(catalog));
	room.items[4].pos = {6,3,1};
	assert(!room.Valid(catalog) && !ExportVMF(room,catalog,false,false,text));

	// All rows share one relay. The near end steps over a raised
	// floor and the far end stops at a lowered ceiling independently.
	room.Initialize();
	Item field;
	field.type = "ITEM_BARRIER_HAZARD";
	field.pos = {3,2,0};
	assert(room.Place(catalog,field));
	{
		// 512 units floor to ceiling. Each end fits 64 units and the
		// center fits 384, with its vertical UV starting at the seam.
		assert(ExportVMF(room,catalog,false,false,text));
		// Embedding hulls in worldspawn also rotate their beam textures.
		std::string entities = text.substr(text.find("\nentity\n"));
		assert(Count(entities,"[0 0 -1 0] 0.0625") == 4);
		assert(Count(entities,"[0 0 -1 170.666667] 0.375") == 2);
		assert(Count(entities,"[0 -1 0 0] 0.125") == 6);
		assert(Count(entities,"\"rotation\" \"270\"") == 6);
		Chamber laser = room;
		assert(laser.SetProperty(catalog,3,"ITEM_PROPERTY_BARRIER_HAZARD_TYPE","1"));
		assert(ExportVMF(laser,catalog,false,false,text));
		entities = text.substr(text.find("\nentity\n"));
		assert(Count(entities,"[0 0 1 0] 1\"") == 2);
		assert(Count(entities,"[0 1 0 256] 0.25") == 2);
		assert(Count(entities,"\"rotation\" \"90\"") == 2);

		// Mount on the Y wall with the plane facing up, then sideways.
		for ( Cell angles : {Cell(-90,0,-90),Cell(0,0,-90)} )
		{
			Chamber horizontal;
			horizontal.Initialize();
			Item wall = field;
			wall.angles = angles;
			wall.pos = {3,0,1};
			assert(horizontal.Place(catalog,wall));
			assert(ExportVMF(horizontal,catalog,false,false,text));
			entities = text.substr(text.find("\nentity\n"));
			assert(Count(entities,"[0 1 0 0] 0.0625") == 4);
			if ( angles.x == -90 )
			{
				assert(Count(entities,"\"rotation\" \"90\"") == 6);
				assert(Count(entities,"[1 0 0 0] 0.125") == 6);
			}
			else
				assert(Count(entities,"[0 0 -1 0] 0.125") == 6);
		}
	}
	assert(BarrierGrips(room,3,grips) && grips.size() == 2);
	assert(grips[0].id == 0 && grips[1].id == 2);
	assert(grips[0].normal == 0.16f && grips[0].outward == -0.5f && grips[0].midpoint == 1.5f);
	assert(!DragBarrierGrip(room,catalog,3,1,1));
	{
		Chamber preview = room;
		preview.items[3].local[1] = 0.125f;
		assert(BarrierGrips(preview,3,grips) && grips.size() == 2);
		assert(grips[0].outward == -0.375f && grips[1].outward == -0.625f);
		preview.items[3].local[1] = 0;
		for ( int z = 0; z < 4; ++z ) preview.grid.At({3,4,z}).solid = true;
		preview.grid.At({3,3,0}).solid = true;
		assert(DragBarrierGrip(preview,catalog,3,0,INT32_MAX));
		assert(span.Read(preview,3) && span.left == 1);
		assert(!DragBarrierGrip(preview,catalog,3,0,1));
		assert(BarrierGrips(preview,3,grips) && grips.size() == 2);
		assert(grips[0].pos == Cell(3,3,0) && grips[0].midpoint == 1.5f);
		assert(DragBarrierGrip(preview,catalog,3,2,1));
		assert(DragBarrierGrip(preview,catalog,3,0,-1));
		assert(span.Read(preview,3) && span.left == 0 && span.right == 1);
	}
	span = Barrier();
	span.left = span.right = 1;
	assert(ResizeBarrier(room,catalog,3,span));
	room.grid.At({3,1,0}).solid = true;
	room.grid.At({3,3,3}).solid = true;
	std::vector<HazardLine> lines;
	assert(room.Valid(catalog) && HazardLines(room,3,lines));
	assert(lines.size() == 3 && lines[0].first == 1 && lines[0].last == 3);
	assert(lines[1].Length() == 4 && lines[2].first == 0 && lines[2].last == 2);
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"barrier_hazard_base.vmf") == 1 && Count(text,"barrier_hazard_model.vmf") == 6);
	assert(Count(text,"trigger_portal_cleanser") == 3 && Count(text,"EFFECTS/FIZZLER_CENTER") == 24);
	assert(Count(text,"EFFECTS/FIZZLER_L") == 6 && Count(text,"EFFECTS/FIZZLER_R") == 6);
	// All rows share one pair of model names. The base must only
	// export the open/close commands once per end, including on steps.
	for ( const char *suffix : { "_modelStart3", "_modelEnd3" } )
	{
		const string model = string("barrierhazard3")+suffix;
		assert(Count(text,"\"targetname\" \""+model+"\"") == 3);
		assert(Count(text,"OnTrue\" \""+model+"\x1binstance:hazard_model_open_rl;Trigger") == 1);
		assert(Count(text,"OnFalse\" \""+model+"\x1binstance:hazard_model_close_rl;Trigger") == 1);
	}
	assert(Count(text,"OnTrue\" \"barrierhazard3_brush\x1b" "Enable") == 1);
	assert(Count(text,"OnFalse\" \"barrierhazard3_brush\x1b" "Disable") == 1);
	assert(Count(text,"447 ") && Count(text,"449 "));
	{
		// Lower the ceiling of the middle row to one voxel. The single
		// piece replaces all three strips and keeps both seam materials.
		Chamber shortField = room;
		for ( int z = 1; z < 4; ++z ) shortField.grid.At({3,2,z}).solid = true;
		shortField.grid.At({3,1,0}).solid = false;
		assert(ExportVMF(shortField,catalog,false,false,text));
		assert(Count(text,"\"EFFECTS/FIZZLER\"") == 2 && Count(text,"EFFECTS/FIZZLER_CENTER") == 18);
		assert(Count(text,"EFFECTS/FIZZLER_L") == 4 && Count(text,"EFFECTS/FIZZLER_R") == 4);
	}
	Item button;
	button.type = "ITEM_BUTTON_PEDESTAL";
	button.pos = {3,3,0};
	// At yaw zero the button occupies x=0 on the four-part grid.
	// Rotating it moves both base squares onto the emitter strip.
	assert(room.Place(catalog,button) && room.Remove(6));
	assert(RotateOnSurface(button));
	assert(!room.Place(catalog,button));
	assert(!room.Copy(catalog,3,{3,3,0}) && room.Copy(catalog,3,{5,2,0}));
	assert(room.SetProperty(catalog,6,"ITEM_PROPERTY_BARRIER_HAZARD_TYPE","1"));
	turned = room.items[6];
	assert(RotateOnSurface(turned) && room.Place(catalog,turned,6));
	assert(HazardLines(room,6,lines) && lines.size() == 3 && room.Valid(catalog));
	KeyValues::AutoDelete fieldSave("portal2_puzzle");
	WritePuzzle(*fieldSave,room,info,true);
	assert(ReadPuzzle(*fieldSave,room,info,dirty) && room.Valid(catalog));
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"trigger_hurt") == 3 && Count(text,"$skin 2") == 6);
	assert(Count(text,"effects/laserplane") == 6 && Count(text,"tools/toolstrigger") == 18);
	assert(Count(text,"\"vrad_brush_cast_shadows\" \"0\"") == 3);
	span.height = 1;
	assert(!ResizeBarrier(room,catalog,3,span));
	for ( int z = 0; z < 4; ++z ) room.grid.At({3,1,z}).solid = true;
	assert(!room.Valid(catalog) && !ExportVMF(room,catalog,false,false,text));

	// Compile the exported brushes without the external instances.
	// panel_nobrush normally seals the panel recess. Keep the floor
	// closed in this fixture so VBSP can check the interior geometry.
	catalog.at("ITEM_PANEL_ANGLED").embedded.clear();
	room.Initialize();
	room.items.clear();
	assert(room.Place(catalog,pane));
	pane.pos = {5,2,0};
	pane.properties["ITEM_PROPERTY_BARRIER_TYPE"] = "1";
	assert(room.Place(catalog,pane));
	Item panel;
	panel.type = "ITEM_PANEL_ANGLED";
	panel.pos = {2,4,0};
	assert(room.Place(catalog,panel));
	field.pos = {6,2,0};
	assert(room.Place(catalog,field));
	field.pos = {2,2,0};
	field.properties["ITEM_PROPERTY_BARRIER_HAZARD_TYPE"] = "1";
	assert(room.Place(catalog,field) && ExportVMF(room,catalog,false,false,text));
	size_t pos = 0;
	while ( (pos=text.find("entity\n{",pos)) != string::npos )
	{
		size_t end = text.find("\n}\n",pos);
		assert(end != string::npos);
		end += 3;
		if ( text.find("\"classname\" \"func_instance\"",pos) < end )
			text.erase(pos,end-pos);
		else pos = end;
	}
	assert(Count(text,"func_instance") == 0 && Count(text,"func_brush") == 3 && Count(text,"func_detail") == 1);
	assert(Count(text,"trigger_portal_cleanser") == 1 && Count(text,"trigger_hurt") == 1);
	// A four-cell upward field uses two 64-unit ends and one center.
	assert(Count(text,"(833 256 0) (833 256 64)\"\n\t\t\t\"material\" \"EFFECTS/FIZZLER_R\"") == 1);
	assert(Count(text,"(833 256 64) (833 256 448)\"\n\t\t\t\"material\" \"EFFECTS/FIZZLER_CENTER\"") == 1);
	assert(Count(text,"(833 256 448) (833 256 512)\"\n\t\t\t\"material\" \"EFFECTS/FIZZLER_L\"") == 1);
	text.insert(text.find("cameras\n"),"entity\n{\n\t\"id\" \"1\"\n\t\"classname\" \"info_player_start\"\n\t\"origin\" \"192 192 32\"\n}\n");
	std::ofstream out(argv[2]);
	out << text;
	out.close();
	assert(out.good());
	std::puts("Barrier handles, stepped fields, collision, rotation, P2C, glass and grating export passed");
}
