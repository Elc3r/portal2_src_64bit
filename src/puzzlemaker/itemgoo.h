#pragma once
#include "datamodel.h"

namespace peti
{
// The chamber saves the emitters. Rebuild their shared volume from the
// current voxel grid after edits, moves and undo.
class GooVolume
{
public:
	explicit GooVolume( const Chamber &room );
	bool Contains( Cell p ) const;
	bool Surface( Cell p ) const;
	bool Cheap() const { return cheap; }
	Cell Bottom( Cell top ) const;

	std::vector<Cell> surfaces;

private:
	enum State : uint8_t { Dry, Submerged, Top };
	State At( Cell p ) const;
	size_t Index( Cell p ) const { return (size_t(p.x)*size.y+p.y)*size.z+p.z; }
	Cell size;
	std::vector<State> cells;
	bool cheap = false;
};
}
