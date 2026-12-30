#include "../itemangledpanel.h"
#include "../vmf.h"
#include "../interface.h"
#include "../save_versioning.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;

int main( int argc, char **argv )
{
	assert(argc == 2);
	std::ifstream file(argv[1]);
	std::string text((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	assert(data->LoadFromBuffer(argv[1],text.c_str()));
	Catalog catalog;
	assert(ParseCatalog(*data,catalog));
	const char *type = "ITEM_PROPERTY_ANGLED_PANEL_TYPE";
	const char *animation = "ITEM_PROPERTY_ANGLED_PANEL_ANIMATION";
	const char *deployed = "ITEM_PROPERTY_START_DEPLOYED";
	const char *white = "ITEM_PROPERTY_PORTALABLE";
	const int degrees[] = {90,60,45,30};
	for ( bool glass : {false,true} )
	{
		Chamber room;
		room.Initialize();
		Item panel;
		panel.type = glass ? "ITEM_PANEL_CLEAR" : "ITEM_PANEL_ANGLED";
		panel.pos = Cell(3,3,0);
		const auto &models = catalog.at(panel.type).subtypes.front().models;
		assert(models.size() == 12);
		assert(room.Place(catalog,panel) && room.Valid(catalog));
		assert(AngledPanelModel(room.items[3]) == 2);
		for ( int i = 0; i < 4; ++i )
		{
			std::string angle = std::to_string(degrees[i]);
			std::string sequence = "ramp_"+angle+"_deg_open";
			assert(room.SetProperty(catalog,3,type,std::to_string(i)));
			assert(room.items[3].properties.at(animation) == sequence);
			assert(AngledPanelModel(room.items[3]) == i);
			assert(models[i].mesh.find("_"+angle+"deg.3ds") != std::string::npos);
			assert(room.SetProperty(catalog,3,deployed,"0"));
			assert(AngledPanelModel(room.items[3]) == 8+i);
			assert(room.SetProperty(catalog,3,deployed,"1"));
			std::string vmf;
			assert(ExportVMF(room,catalog,false,false,vmf));
			assert(vmf.find("$animation "+sequence) != std::string::npos);
			assert(vmf.find(glass ? "panel_clear.vmf" : "panel_nobrush.vmf") != std::string::npos);
			assert((vmf.find("angledPanel3_panel_top") != std::string::npos) == !glass);
			if ( !glass )
			{
				assert(vmf.find("\"parentname\" \"angledPanel3-model_arms\"") != std::string::npos);
				assert(vmf.find("angledPanel3_panel_top\x1bSetParentAttachmentMaintainOffset\x1bpanel_attach\x1b" "0.1\x1b-1") != std::string::npos);
			}
		}
		assert(!room.SetProperty(catalog,3,type,"4") && !room.SetProperty(catalog,3,type,"-1"));
		assert(!room.SetProperty(catalog,3,deployed,"2"));
		assert(room.items[3].properties.at(animation) == "ramp_30_deg_open");
		panel = room.items[3];
		panel.pos = Cell(4,3,0);
		room.grid.Portal(panel.pos,2) = false;
		assert(room.Place(catalog,panel,3));
		assert(room.items[3].properties.at(white) == "0" && AngledPanelModel(room.items[3]) == 7);
		// The panel occupies the same cell as a resting cube only while
		// retracted. Refuse redeployment until the obstruction is removed.
		Item cube;
		cube.type = "ITEM_CUBE";
		cube.pos = panel.pos;
		cube.properties["ITEM_PROPERTY_DROPPER_ENABLED"] = "0";
		assert(!room.Place(catalog,cube));
		assert(room.SetProperty(catalog,3,deployed,"0"));
		assert(room.Place(catalog,cube) && room.Valid(catalog));
		assert(!room.SetProperty(catalog,3,deployed,"1"));
		assert(room.Remove(4) && room.SetProperty(catalog,3,deployed,"1"));

		Item button;
		button.type = "ITEM_BUTTON_PEDESTAL";
		button.pos = Cell(3,2,0);
		assert(room.Place(catalog,button));
		assert(room.Connect(catalog,4,3,"CONNECTION_STANDARD"));
		assert(room.items[3].properties.at(deployed) == "0" && AngledPanelModel(room.items[3]) == 11);
		assert(room.SetProperty(catalog,3,deployed,"1"));
		assert(room.Copy(catalog,4,Cell(4,2,0)) && room.Connect(catalog,5,3,"CONNECTION_STANDARD"));
		assert(room.items[3].properties.at(deployed) == "1");
		assert(room.SetProperty(catalog,3,deployed,"0"));
		assert(room.Remove(4) && room.items[3].properties.at(deployed) == "0");
		assert(room.Disconnect(4,3,"CONNECTION_STANDARD") && room.items[3].properties.at(deployed) == "1");
		KeyValues::AutoDelete save("portal2_puzzle");
		PuzzleFilesInfo_t info = {};
		WritePuzzle(*save,room,info,true);
		bool dirty = false;
		assert(ReadPuzzle(*save,room,info,dirty) && room.Valid(catalog));
		assert(AngledPanelModel(room.items[3]) == 7 && room.items[3].properties.at(animation) == "ramp_30_deg_open");
	}

	const Cell angles[] = {{-90,180,0},{-90,-90,0},{0,0,0},{-90,0,0},{-90,90,0},{0,180,180}};
	const Cell boundary[] = {{0,3,2},{3,0,2},{3,3,0},{7,3,2},{3,5,2},{3,3,3}};
	Chamber room;
	room.Initialize();
	for ( int face = 0; face < 6; ++face )
	{
		Item item;
		item.type = "ITEM_PANEL_ANGLED";
		item.pos = boundary[face];
		item.angles = angles[face];
		for ( bool portal : {false,true} )
		{
			room.grid.Portal(item.pos,face) = portal;
			assert(SetupAngledPanel(item,room.grid));
			assert(AngledPanelModel(item) == (portal ? 2 : 6));
			auto top = BuildAngledPanelBrush(item,"test",portal);
			assert(top.side == face && top.name == "test_panel_top");
			assert(top.material.find(portal ? "tile/white" : "metal/black") == 0);
			for ( int axis = 0; axis < 3; ++axis )
				assert(top.high.Axis(axis)-top.low.Axis(axis) == (face%3 == axis ? 2 : 128));
			assert(top.origin.Axis(face%3) == (face < 3 ? 0 : room.grid.Size().Axis(face%3)*128));
		}
	}
	std::puts("Angled and glass panels, models, attachment brushes, wiring and P2C passed");
}
