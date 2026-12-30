#include "../vmf.h"
#include <fstream>

// Exercise the real map tools without the external p2editor instance pack.
int main( int argc, char **argv )
{
	peti::Chamber chamber;
	chamber.Initialize();
	chamber.items.clear();
	std::string vmf;
	if ( argc != 2 || !peti::ExportVMF(chamber,{},false,false,vmf) )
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
	return out.fail();
}
