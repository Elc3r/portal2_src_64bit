#pragma once
#include "datamodel.h"

namespace peti
{
// Four child handles, with only one opposite pair extended at a time.
// The offsets are local to the support so rotations and copies keep the span.
struct Rail
{
	int axis = 0, behind = 0, ahead = 0;
	int Length() const { return behind + ahead; }
	Cell Step( const Item &item ) const;
	Cell Position( const Item &item, int i ) const;
	Cell TrackAngles( const Item &item ) const;
	void Export( const Item &item, Fields &values ) const;
	bool Read( const Chamber &room, int index );
	bool Write( Chamber &room, int index ) const;
};
bool ResizeRail( Chamber &room, const Catalog &catalog, int index, const Rail &rail );
}
