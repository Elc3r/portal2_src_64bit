// Feed a retail save through the same P2C reader and developer VMF exporter as the client.
#include "../save_versioning.h"
#include "../vmf.h"
#include "../interface.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;

static bool Load( KeyValues &kv, const char *path )
{
	std::ifstream input(path,std::ios::binary);
	if ( !input ) return false;
	std::string text((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
	return !input.bad() && kv.LoadFromBuffer(path,text.c_str());
}

int main( int argc, char **argv )
{
	if ( argc != 5 )
	{
		std::fprintf(stderr,"Usage: replay editoritems.txt {--new|input.p2c} output.p2c output.vmf\n");
		return 1;
	}
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	if ( !Load(*data,argv[1]) || !ParseCatalog(*data,catalog) ) return 2;
	Chamber chamber;
	PuzzleFilesInfo_t info = {};
	bool dirty = true;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	puzzle->UsesEscapeSequences(true);
	if ( std::string(argv[2]) == "--new" )
		chamber.Initialize(catalog);
	else if ( !Load(*puzzle,argv[2]) || !ReadPuzzle(*puzzle,chamber,info,dirty,catalog) )
	{
		std::fprintf(stderr,"Cannot read puzzle %s\n",argv[2]);
		return 3;
	}
	KeyValues::AutoDelete output("portal2_puzzle");
	WritePuzzle(*output,chamber,info,dirty);
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	output->RecursiveSaveToFile(text,0);
	std::string vmf;
	if ( !ExportVMF(chamber,catalog,info.m_bIsCoop,true,vmf) )
	{
		std::fprintf(stderr,"Cannot export puzzle %s\n",argv[2]);
		return 4;
	}
	std::ofstream save(argv[3]), map(argv[4]);
	save.write(static_cast<const char *>(text.Base()),text.TellPut());
	map << vmf;
	save.close();
	map.close();
	return save.fail() || map.fail();
}
