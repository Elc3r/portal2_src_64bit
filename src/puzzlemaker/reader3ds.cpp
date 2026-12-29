#include "assets.h"
#include <cmath>
#include <cstring>

namespace peti
{
namespace
{
// Reader3DS::ParseChunk, ELF 0x10dff0. The PeTI meshes contain positions
// already transformed to cell coordinates. The 0x4160 matrix isn't applied.
enum ChunkID : uint16_t
{
	Main = 0x4d4d, Version = 0x0002, Editor = 0x3d3d, Object = 0x4000,
	TriMesh = 0x4100, Positions = 0x4110, Faces = 0x4120, UVs = 0x4140
};

struct Bytes
{
	const uint8_t *p;
	size_t left;

	void Skip( size_t n ) { p += n; left -= n; }

	uint16_t Read16()
	{
		uint16_t value = uint16_t( p[0] | (p[1] << 8) );
		Skip(2);
		return value;
	}

	uint32_t Read32()
	{
		uint32_t lo = Read16();
		return lo | (uint32_t(Read16()) << 16);
	}

	bool ReadFloat( float &value )
	{
		static_assert( sizeof(float) == sizeof(uint32_t), "3DS requires binary32" );
		const uint32_t bits = Read32();
		std::memcpy( &value, &bits, sizeof(value) );
		return std::isfinite(value);
	}

	bool Next( uint16_t &id, Bytes &body )
	{
		if ( left < 6 )
			return false;
		id = Read16();
		const uint32_t length = Read32();
		if ( length < 6 || length - 6 > left )
			return false;
		body = { p, length - 6 };
		Skip( body.left );
		return true;
	}
};

void FaceNormal( Vertex *tri )
{
	// Use double for the cross product to avoid overflowing on finite inputs.
	double ab[3], ac[3], normal[3];
	for ( int i = 0; i < 3; ++i )
	{
		ab[i] = double(tri[1].position[i]) - tri[0].position[i];
		ac[i] = double(tri[2].position[i]) - tri[0].position[i];
	}
	double squared = 0;
	for ( int i = 0; i < 3; ++i )
	{
		int j = (i+1)%3, k = (i+2)%3;
		normal[i] = ab[j]*ac[k] - ac[j]*ab[k];
		squared += normal[i]*normal[i];
	}
	const double scale = squared > 0 ? 1.0 / std::sqrt(squared) : 0;
	for ( int i = 0; i < 3; ++i )
		tri[0].normal[i] = tri[1].normal[i] = tri[2].normal[i] = float(normal[i]*scale);
}

bool ReadMesh( Bytes mesh, Mesh &out )
{
	// Gather views first. The face array can precede the mapping coordinates.
	Bytes positions = {}, faces = {}, uv = {};
	while ( mesh.left )
	{
		Bytes body;
		uint16_t id;
		if ( !mesh.Next(id,body) )
			return false;
		Bytes *field = id == Positions ? &positions : id == Faces ? &faces : id == UVs ? &uv : nullptr;
		if ( field )
		{
			if ( field->p || body.left < 2 )
				return false;
			*field = body;
		}
	}
	if ( !positions.p || !faces.p )
		return false;
	const uint16_t count = positions.Read16();
	const uint16_t triangles = faces.Read16();
	if ( positions.left != count*12u || faces.left < triangles*8u ||
	     (uv.p && (uv.Read16() != count || uv.left != count*8u)) )
		return false;

	std::vector<Vertex> vertices(count);
	for ( Vertex &v : vertices )
	{
		for ( float &coord : v.position )
			if ( !positions.ReadFloat(coord) )
				return false;
		if ( uv.p && (!uv.ReadFloat(v.uv[0]) || !uv.ReadFloat(v.uv[1])) )
			return false;
	}

	for ( uint16_t i = 0; i < triangles; ++i )
	{
		Vertex tri[3];
		for ( Vertex &corner : tri )
		{
			uint16_t index = faces.Read16();
			if ( index >= count )
				return false;
			corner = vertices[index];
		}
		faces.Skip(2); // Edge visibility flags.
		FaceNormal(tri);
		out.vertices.insert( out.vertices.end(), tri, tri+3 );
	}
	// Face material and smoothing chunks are irrelevant to picking.
	while ( faces.left )
	{
		Bytes ignored;
		uint16_t id;
		if ( !faces.Next(id,ignored) )
			return false;
	}
	return true;
}

bool ReadChildren( uint16_t parent, Bytes chunk, Mesh &out )
{
	while ( chunk.left )
	{
		uint16_t id;
		Bytes body;
		if ( !chunk.Next(id,body) )
			return false;
		if ( parent == Main && id == Version )
		{
			if ( body.left != 4 || body.Read32() < 3 )
				return false;
		}
		else if ( parent == Main && id == Editor )
		{
			if ( !ReadChildren(Editor,body,out) )
				return false;
		}
		else if ( parent == Editor && id == Object )
		{
			const uint8_t *end = static_cast<const uint8_t *>( std::memchr(body.p,0,body.left) );
			if ( !end )
				return false;
			body.Skip( end - body.p + 1 );
			if ( !ReadChildren(Object,body,out) )
				return false;
		}
		else if ( parent == Object && id == TriMesh && !ReadMesh(body,out) )
			return false;
	}
	return true;
}
}

bool Load3DS( const uint8_t *data, size_t size, Mesh &out )
{
	Bytes file = { data, size }, root;
	uint16_t id;
	Mesh result;
	if ( !data || !file.Next(id,root) || id != Main || file.left ||
	     !ReadChildren(Main,root,result) || result.vertices.empty() )
		return false;
	out.vertices.swap(result.vertices);
	return true;
}
}
