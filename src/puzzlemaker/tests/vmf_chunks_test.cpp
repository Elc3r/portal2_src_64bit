// Exercise the VMF reader and writer shared by Hammer and VBSP. This does
// not exercise Hammer's MFC document model or instance rendering.
#include "tier0/icommandline.h"
#include "tier2/tier2.h"
#include "chunkfile.h"
#include <cstdio>
#include <cstring>
#include <set>

static bool Rewrite( const char *source, const char *destination )
{
	CChunkFile input, output;
	if ( input.Open(source,ChunkFile_Read) != ChunkFile_Ok ||
	     output.Open(destination,ChunkFile_Write) != ChunkFile_Ok ) return false;

	int depth = 0, sideDepth = 0, sideID = 0;
	std::set<int> ids;
	bool plane = false, uaxis = false, vaxis = false;
	for ( ;; )
	{
		char key[MAX_KEYVALUE_LEN], value[MAX_KEYVALUE_LEN];
		ChunkType_t type;
		ChunkFileResult_t result = input.ReadNext(key,value,sizeof(value),type);
		if ( result == ChunkFile_EOF ) break;
		if ( result == ChunkFile_EndOfChunk )
		{
			if ( sideDepth && depth == sideDepth )
			{
				if ( !plane || !uaxis || !vaxis || sideID <= 0 ) return false;
				if ( !ids.insert(sideID).second )
				{
					std::fprintf(stderr,"Duplicate side ID %d\n",sideID);
					return false;
				}
				sideDepth = 0;
			}
			if ( --depth < 0 || output.EndChunk() != ChunkFile_Ok ) return false;
			continue;
		}
		if ( result != ChunkFile_Ok )
		{
			std::fprintf(stderr,"%s\n",input.GetErrorText(result));
			return false;
		}
		if ( type == ChunkType_Chunk )
		{
			if ( ++depth >= MAX_INDENT_DEPTH || output.BeginChunk(key) != ChunkFile_Ok ) return false;
			if ( !std::strcmp(key,"side") )
			{
				if ( sideDepth ) return false;
				sideDepth = depth;
				sideID = 0;
				plane = uaxis = vaxis = false;
			}
			continue;
		}

		// Match the numeric fields consumed by CMapFace::LoadKeyCallback.
		float a,b,c,d,e,f,g,h,i;
		if ( sideDepth && depth == sideDepth && !std::strcmp(key,"id") )
		{
			if ( sideID || !CChunkFile::ReadKeyValueInt(value,sideID) ) return false;
		}
		else if ( sideDepth && depth == sideDepth && !std::strcmp(key,"plane") )
		{
			if ( plane || std::sscanf(value,"(%f %f %f) (%f %f %f) (%f %f %f)",&a,&b,&c,&d,&e,&f,&g,&h,&i) != 9 )
				return false;
			plane = true;
		}
		else if ( sideDepth && depth == sideDepth && (!std::strcmp(key,"uaxis") || !std::strcmp(key,"vaxis")) )
		{
			bool &axis = key[0] == 'u' ? uaxis : vaxis;
			if ( axis || std::sscanf(value,"[%f %f %f %f] %f",&a,&b,&c,&d,&e) != 5 ) return false;
			axis = true;
		}
		if ( output.WriteKeyValue(key,value) != ChunkFile_Ok ) return false;
	}
	return output.Close() == ChunkFile_Ok && depth == 0 && !ids.empty();
}

int main( int argc, char **argv )
{
	if ( argc != 3 ) return 1;
	CommandLine()->CreateCmdLine(argc,argv);
	InitDefaultFileSystem();
	bool ok = Rewrite(argv[1],argv[2]);
	ShutdownDefaultFileSystem();
	if ( !ok ) std::fprintf(stderr,"VMF chunk round trip failed for %s\n",argv[1]);
	return ok ? 0 : 1;
}
