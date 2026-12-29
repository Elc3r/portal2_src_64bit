// Run with the shipped .3ds and .png paths as arguments (including subdirectories).
#include "../assets.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace peti;

static bool TestMesh( const std::vector<uint8_t> &data, size_t &count )
{
	Mesh mesh;
	if ( !Load3DS(data.data(), data.size(), mesh) || mesh.vertices.empty() || mesh.vertices.size()%3 )
		return false;
	for ( const Vertex &v : mesh.vertices )
	{
		float length = 0;
		for ( float f : v.normal )
			length += f*f;
		if ( length != 0 && !(std::abs(length-1) < 0.0001f) )
			return false;
	}
	size_t size = mesh.vertices.size();
	if ( Load3DS(data.data(), data.size()-1, mesh) || mesh.vertices.size() != size )
		return false;
	count += size / 3;
	return true;
}

static bool TestTexture( const std::vector<uint8_t> &data, size_t &count, bool first )
{
	Image image;
	if ( !LoadPNG(data.data(), data.size(), image) || !image.width || !image.height ||
	     image.rgba.size() != size_t(image.width)*image.height*4 )
		return false;
	if ( data[25] == 2 ) // RGB
		for ( size_t i = 3; i < image.rgba.size(); i += 4 )
			if ( image.rgba[i] != 255 )
				return false;
	count += image.rgba.size() / 4;
	if ( first )
	{
		auto original = image.rgba;
		if ( LoadPNG(data.data(), data.size()/2, image) || image.rgba != original )
			return false;
	}
	return true;
}

static bool TestTriangle()
{
	// Three positions, no UV chunk, one face. The 3DS size includes its header.
	uint8_t bytes[] = {
		0x4d,0x4d, 86,0,0,0, 0x3d,0x3d, 80,0,0,0, 0,0x40, 74,0,0,0, 'a',0,
		0,0x41, 66,0,0,0, 0x10,0x41, 44,0,0,0, 3,0,
		0,0,0,0, 0,0,0,0, 0,0,0,0,
		0,0,128,63, 0,0,0,0, 0,0,0,0,
		0,0,0,0, 0,0,128,63, 0,0,0,0,
		0x20,0x41, 16,0,0,0, 1,0, 0,0, 1,0, 2,0, 0,0
	};
	Mesh mesh;
	if ( !Load3DS(bytes,sizeof(bytes),mesh) || mesh.vertices.size() != 3 ||
	     mesh.vertices[1].position[0] != 1 || mesh.vertices[0].normal[2] != 1 ||
	     mesh.vertices[1].uv[1] != 0 )
		return false;
	bytes[82] = 3; // Index out of range.
	if ( Load3DS(bytes,sizeof(bytes),mesh) )
		return false;
	bytes[82] = 2;
	bytes[28] = 5; // Invalid child length.
	return !Load3DS(bytes,sizeof(bytes),mesh) && mesh.vertices.size() == 3;
}

static bool TestPalette()
{
	// A 1x2 indexed PNG. Top pixel is half-transparent red, bottom is opaque green.
	const uint8_t bytes[] = {
		137,80,78,71,13,10,26,10,0,0,0,13,73,72,
		68,82,0,0,0,1,0,0,0,2,8,3,0,0,
		0,174,95,70,21,0,0,0,6,80,76,84,69,255,
		0,0,0,255,0,210,135,239,113,0,0,0,1,116,
		82,78,83,128,173,94,91,70,0,0,0,12,73,68,
		65,84,120,156,99,96,96,96,4,0,0,5,0,2,
		245,77,65,206,0,0,0,0,73,69,78,68,174,66,96,130
	};
	Image image;
	const std::vector<uint8_t> expected = { 255,0,0,128, 0,255,0,255 };
	return LoadPNG(bytes,sizeof(bytes),image) && image.width == 1 && image.height == 2 &&
	       image.rgba == expected;
}

int main( int argc, char **argv )
{
	if ( !TestTriangle() || !TestPalette() )
		return 1;
	size_t meshes = 0, triangles = 0, textures = 0, pixels = 0;
	for ( int i = 1; i < argc; ++i )
	{
		std::ifstream stream( argv[i], std::ios::binary );
		std::vector<uint8_t> data( (std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>() );
		const char *extension = std::strrchr(argv[i], '.');
		if ( extension && !std::strcmp(extension,".3ds") && TestMesh(data,triangles) )
			++meshes;
		else if ( extension && !std::strcmp(extension,".png") && TestTexture(data,pixels,textures==0) )
			++textures;
		else
		{
			std::fprintf(stderr,"Failed asset test for %s\n",argv[i]);
			return 1;
		}
	}
	std::printf("%zu meshes, %zu triangles, %zu textures, %zu pixels\n", meshes, triangles, textures, pixels);
	return !meshes || !textures;
}
