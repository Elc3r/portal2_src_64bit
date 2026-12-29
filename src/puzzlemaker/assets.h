#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace peti
{
struct Vertex
{
	float position[3]; // Cell units, Z up.
	float uv[2];       // Raw 3DS coordinates, V increases upwards.
	float normal[3];
};

struct Mesh
{
	std::vector<Vertex> vertices; // Triangle list in file order.
};

struct Image
{
	uint32_t width = 0, height = 0;
	std::vector<uint8_t> rgba; // Top row first, straight alpha.
};

// Input is borrowed only for the duration of the call. Failure leaves out intact.
bool Load3DS( const uint8_t *data, size_t size, Mesh &out );
bool LoadPNG( const uint8_t *data, size_t size, Image &out );
}
