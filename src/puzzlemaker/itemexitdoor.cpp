#include "itemexitdoor.h"
#include <utility>

namespace peti
{
namespace
{
const char Mode[] = "ITEM_PROPERTY_DOOR_IS_COOP";
const char Open[] = "ITEM_PROPERTY_START_OPEN";
const char Locked[] = "ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED";
const char Count[] = "ITEM_PROPERTY_CONNECTION_COUNT";
const char Pair[] = "CONNECTION_BARRIER_ANCHOR_TO_EXTENT";

bool DoorPair( const Item &solo, const Item &coop )
{
	return (solo.type == "ITEM_ENTRY_DOOR" && coop.type == "ITEM_COOP_ENTRY_DOOR") ||
	       (solo.type == "ITEM_EXIT_DOOR" && coop.type == "ITEM_COOP_EXIT_DOOR");
}
}

// GetNumDoorInstances (Mach-O 0xbb050, 0xbb930, 0xba960 and 0xb9800).
// Only the leading instances are corridors. Frames and elevators follow.
size_t Definition::DoorInstanceCount() const
{
	if ( type == "ITEM_COOP_ENTRY_DOOR" ) return instances.size() >= 5 ? 1 : 0;
	size_t tail;
	if ( type == "ITEM_ENTRY_DOOR" ) tail = 5;
	else if ( type == "ITEM_EXIT_DOOR" || type == "ITEM_COOP_EXIT_DOOR" ) tail = 2;
	else return 0;
	return instances.size() > tail ? instances.size() - tail : 0;
}

bool IsExitDoor( const Item &door )
{
	return door.type == "ITEM_EXIT_DOOR" || door.type == "ITEM_COOP_EXIT_DOOR";
}

bool ExitOpen( const Item &door )
{
	bool solo = door.type == "ITEM_EXIT_DOOR";
	auto value = door.properties.find(solo ? Open : Locked);
	return value == door.properties.end() || value->second == (solo ? "1" : "0");
}

int DoorPartner( const Chamber &room, int index )
{
	for ( const Connection &link : room.connections )
	{
		if ( link.type != Pair || (link.sender != index && link.receiver != index) ||
		     size_t(link.sender) >= room.items.size() || size_t(link.receiver) >= room.items.size() ) continue;
		if ( DoorPair(room.items[link.sender],room.items[link.receiver]) )
			return link.sender == index ? link.receiver : link.sender;
	}
	return -1;
}

void SetExitOpen( Chamber &room, int index, bool open )
{
	// OnPropertyChanged (ELF 0xd9710) mirrors StartOpen as !StartLocked.
	for ( int i : {index,DoorPartner(room,index)} )
	{
		if ( size_t(i) >= room.items.size() ) continue;
		Item &item = room.items[i];
		if ( item.type == "ITEM_EXIT_DOOR" ) item.properties[Open] = open ? "1" : "0";
		if ( item.type == "ITEM_COOP_EXIT_DOOR" ) item.properties[Locked] = open ? "0" : "1";
	}
}

bool Chamber::Cooperative() const
{
	for ( const Item &item : items )
		if ( item.type == "ITEM_COOP_ENTRY_DOOR" && item.Active() ) return true;
	return false;
}

bool SwitchDoors( Chamber &room, const Catalog &catalog, bool coop )
{
	// Switch both pairs in one history entry. TransferConnections (ELF
	// 0xd9400) moves the live inputs and outputs, leaving the pair intact.
	Chamber next = room;
	int switched = 0;
	for ( size_t i = 0; i < next.items.size(); ++i )
	{
		Item &solo = next.items[i];
		if ( solo.type != "ITEM_ENTRY_DOOR" && solo.type != "ITEM_EXIT_DOOR" ) continue;
		const int other = DoorPartner(next,int(i));
		if ( other < 0 || solo.Active() == next.items[other].Active() ) return false;
		const int from = coop ? int(i) : other, to = coop ? other : int(i);
		Item &source = next.items[from], &target = next.items[to];
		if ( !source.Active() ) return false;
		// OnPropertyChanged (ELF 0xd97dd, Mach-O 0xb7113) transfers
		// VoxelPos and calls SetAngles. Each variant keeps its own
		// LocalPos, Facing and corridor choice until the next switch.
		target.pos = source.pos;
		target.angles = source.angles;
		target.properties[Mode] = source.properties[Mode] = coop ? "1" : "0";
		source.properties["Enabled"] = "0";
		target.properties["Enabled"] = "1";
		int inputs = 0;
		for ( Connection &link : next.connections )
		{
			// Both passes in TransferConnections check for type zero.
			if ( link.type != "CONNECTION_STANDARD" ) continue;
			if ( link.sender == from ) link.sender = to;
			if ( link.receiver == from )
			{
				link.receiver = to;
				++inputs;
			}
		}
		if ( IsExitDoor(source) )
		{
			SetExitOpen(next,from,ExitOpen(source));
			source.properties[Count] = "0";
			target.properties[Count] = std::to_string(inputs);
		}
		++switched;
	}
	if ( switched != 2 || !next.Valid(catalog,Chamber::Validation::Edit) ) return false;
	room = std::move(next);
	return true;
}
}
