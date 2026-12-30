#pragma once
#include "datamodel.h"

namespace peti
{
bool IsExitDoor( const Item &door );
bool ExitOpen( const Item &door );
int DoorPartner( const Chamber &room, int index );
void SetExitOpen( Chamber &room, int index, bool open );
bool SwitchDoors( Chamber &room, const Catalog &catalog, bool coop );
}
