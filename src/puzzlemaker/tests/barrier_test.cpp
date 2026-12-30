#include "../interface.h"
#include "../itembarrieranchor.h"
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
	span.height = 1;
	span.left = span.right = 1;
	assert(ResizeBarrier(room,catalog,3,span));
	string text;
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"glass_128x128.vmf") == 6);
	assert(Count(text,"glass/glasswindow007a_less_shiny") == 12);
	assert(Count(text,"func_detail") == 6);
	assert(Count(text,"384.75 ") && Count(text,"385.25 "));
	assert(!room.Copy(catalog,3,{3,3,0}));
	assert(room.Copy(catalog,3,{5,2,0}));
	assert(room.SetProperty(catalog,7,"ITEM_PROPERTY_BARRIER_TYPE","1"));
	assert(!room.SetProperty(catalog,3,"ITEM_PROPERTY_BARRIER_TYPE","2"));
	assert(ExportVMF(room,catalog,false,false,text));
	assert(Count(text,"metal/metalgrate018") == 12 && Count(text,"glass_128x128.vmf") == 12);
	assert(Count(text,"\"renderfx\" \"14\"") == 6);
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
	assert(room.Remove(3) && room.Valid(catalog));
	room.items[4].pos = {6,3,1};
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
	assert(room.Place(catalog,panel) && ExportVMF(room,catalog,false,false,text));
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
	assert(Count(text,"func_instance") == 0 && Count(text,"func_brush") == 2 && Count(text,"func_detail") == 1);
	text.insert(text.find("cameras\n"),"entity\n{\n\t\"id\" \"1\"\n\t\"classname\" \"info_player_start\"\n\t\"origin\" \"192 192 32\"\n}\n");
	std::ofstream out(argv[2]);
	out << text;
	out.close();
	assert(out.good());
	std::puts("Barrier handles, collision, rotation, P2C, glass and grating export passed");
}
