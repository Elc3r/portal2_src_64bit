#include "../vmf.h"
#include "../compileprogress.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <utility>

// Exercise the real map tools without the external p2editor instance pack.
int main( int argc, char **argv )
{
	// Each tool reaches half progress after one fifth of its reference
	// output size, including the two separators in readAllStandardOutput.
	assert(peti::EstimateCompileProgress(PUZZLE_COMPILE_NONE,0) == 0);
	assert(peti::EstimateCompileProgress(PUZZLE_COMPILE_EXPORT,0) == 0);
	for ( const auto &test : { std::make_pair(PUZZLE_COMPILE_VBSP,258),
	                           std::make_pair(PUZZLE_COMPILE_VVIS,128),
	                           std::make_pair(PUZZLE_COMPILE_VRAD,1418) } )
	{
		const float half = peti::EstimateCompileProgress(test.first,test.second);
		assert(std::fabs(half-0.5f) < 1e-6f);
		assert(peti::EstimateCompileProgress(test.first,0) < half);
		assert(peti::EstimateCompileProgress(test.first,test.second*5+8) > 0.83f);
		float previous = 0;
		for ( uint64 bytes : { 0ULL, 1ULL, 16384ULL, 32768ULL, 0x100000001ULL } )
		{
			float progress = peti::EstimateCompileProgress(test.first,bytes);
			assert(progress >= previous && progress <= 1.0f);
			previous = progress;
		}
	}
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
