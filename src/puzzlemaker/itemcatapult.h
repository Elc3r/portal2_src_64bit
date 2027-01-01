#pragma once
#include "datamodel.h"

namespace peti
{
enum class LaunchBody { Physics, Player };
float CatapultSpeed( const Item &plate, const Item &target, float height, LaunchBody body );
bool AdjustCatapultHeight( Item &plate, const Item &target, float midpointZ );
bool VerticalLaunch( const Item &plate );
bool OppositeTarget( const Item &plate, const Item &target );
void MoveCatapultTarget( const Grid &grid, const Item &plate, Item &target );
void SetVerticalLaunch( const Grid &grid, Item &plate, Item &target, bool vertical );
void FinishCatapultMove( const Grid &grid, Item &plate, Item &target );
void RefreshCatapultTargets( Chamber &room );
}
