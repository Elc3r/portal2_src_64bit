#include "../vmf.h"
#include <fstream>

// Exercise the real map tools without the external p2editor instance pack.
int main( int argc, char **argv )
{
	peti::Chamber chamber;
	chamber.Initialize();
	chamber.items.clear();
	std::string vmf;
	if ( argc != 3 || !peti::ExportVMF(chamber,{},false,false,vmf) )
		return 1;
	vmf.insert(vmf.find("cameras\n"), R"VMF(entity
{
	"id" "1"
	"classname" "info_player_start"
	"origin" "192 192 32"
}
entity
{
	"id" "2"
	"classname" "light"
	"_light" "255 255 255 400"
	"origin" "512 384 256"
}
)VMF");
	std::ofstream out(argv[1]);
	out << vmf;
	out.close();
	if ( out.fail() ) return 1;
	// VBSP only accepts limits of 32 and up. Force an actual exit code 2.
	for ( int i = 0; i < 32; ++i )
		vmf.insert(vmf.find("cameras\n"), "entity\n{\n\t\"id\" \""+std::to_string(90000+i)+
			"\"\n\t\"classname\" \"info_target\"\n\t\"origin\" \"128 128 128\"\n}\n");
	std::ofstream overLimit(argv[2]);
	overLimit << vmf;
	overLimit.close();
	return overLimit.fail();
}
