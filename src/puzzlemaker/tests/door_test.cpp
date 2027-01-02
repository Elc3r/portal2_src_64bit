#include "../interface.h"
#include "../itemexitdoor.h"
#include "../vmf.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace peti;
using std::string;

// Check every ordered instance between the entrance and the observation
// room. Ignore generated entity IDs and any interleaved exit signs.
static string CheckDoors( const Chamber &room, const Catalog &catalog, bool elevator, bool white )
{
	const bool coop = room.Cooperative();
	string vmf;
	assert(ExportVMF(room,catalog,coop,elevator,vmf));
	const string spawn = elevator ? "$no_player_start 1" : "$no_player_start 0";
	const string frame = white ? "door_frame_white" : "door_frame_black";
	const string prefix = "\t\"classname\" \"func_instance\"\n";
	size_t cursor = 0;
	auto instance = [&](const string &name, const string &file, const string &fields) {
		const size_t pos = vmf.find(prefix,cursor);
		assert(pos != string::npos);
		string expected = prefix;
		if ( !name.empty() ) expected += "\t\"targetname\" \"" + name + "\"\n";
		expected += "\t\"file\" \"instances/p2editor/" + file + ".vmf\"\n" + fields + "}\n";
		assert(vmf.compare(pos,expected.size(),expected) == 0);
		cursor = pos + expected.size();
	};
	if ( coop )
	{
		instance("doorentry1","door_entrance_coop_1",
		         "\t\"origin\" \"192 64 0\"\n\t\"angles\" \"-90 -90 0\"\n");
	}
	else
	{
		instance("doorentry0","door_entrance_7",
		         "\t\"origin\" \"192 64 0\"\n\t\"angles\" \"-90 -90 0\"\n"
		         "\t\"replace01\" \"" + spawn + "\"\n");
		instance("",frame,"\t\"origin\" \"192 64 64\"\n\t\"angles\" \"-90 -90 0\"\n");
		instance("","elevator_entrance",
		         "\t\"fixup_style\" \"0\"\n\t\"origin\" \"-2000 2000 0\"\n"
		         "\t\"replace01\" \"" + spawn + "\"\n");
	}
	instance("",coop ? "coop_exit" : "elevator_exit",
	         "\t\"fixup_style\" \"0\"\n\t\"origin\" \"-2000 -2000 0\"\n");
	const string transition = coop ? "-3000 -3000 0" : "-2500 -2500 0";
	instance("","arrival_departure_transition_ents",
	         "\t\"fixup_style\" \"0\"\n\t\"replace01\" \"$arrival_video ???\"\n"
	         "\t\"replace02\" \"$departure_video ???\"\n\t\"origin\" \"" + transition + "\"\n");
	const string state = coop ? "$start_locked 0" : "$start_open 1";
	instance(coop ? "doorexit3" : "doorexit2",coop ? "door_exit_coop_3" : "door_exit_4",
	         "\t\"origin\" \"832 704 0\"\n\t\"angles\" \"-90 90 0\"\n"
	         "\t\"replace01\" \"$connectioncount 0\"\n\t\"replace02\" \"" + state + "\"\n"
	         "\t\"replace03\" \"" + spawn + "\"\n");
	if ( !coop )
		assert(vmf.find("\"classname\" \"info_overlay\"",cursor) < vmf.find(prefix,cursor));
	instance("",frame,"\t\"origin\" \"832 704 64\"\n\t\"angles\" \"-90 90 0\"\n");
	assert(vmf.find("\"targetname\" \"observationroom4\"",cursor) != string::npos);
	assert(vmf.find("door_frame_",cursor) == string::npos);
	return vmf;
}

int main( int argc, char **argv )
{
	assert(argc >= 2 && argc <= 4);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	assert(data->LoadFromBuffer(argv[1],source.c_str()));
	Catalog catalog;
	assert(ParseCatalog(*data,catalog));
	Chamber room;
	room.Initialize(catalog);
	if ( argc == 4 )
	{
		// These corridors reproduce the airlock positions in newchamber.bsp.
		room.items[0].properties["DoorInstanceID"] = "5";
		room.items[2].properties["DoorInstanceID"] = "0";
		string stock;
		assert(ExportVMF(room,catalog,false,true,stock));
		std::ofstream out(argv[3]);
		out << stock;
		out.close();
		assert(out.good());
	}
	room.items[0].properties["DoorInstanceID"] = "6";
	room.items[2].properties["DoorInstanceID"] = "3";
	room.items[3].properties["DoorInstanceID"] = "2";
	for ( bool coop : {false,true} )
	{
		if ( coop ) assert(SwitchDoors(room,catalog,true));
		for ( bool white : {false,true} )
		{
			room.grid.Portal({1,0,0},1) = white;
			room.grid.Portal({6,5,0},4) = white;
			CheckDoors(room,catalog,false,white);
			string vmf = CheckDoors(room,catalog,true,white);
			if ( coop && !white && argc >= 3 )
			{
				std::ofstream out(argv[2]);
				out << vmf;
				out.close();
				assert(out.good());
			}
		}
	}
	// A co-op entry always exports slot 0 even if a single-player
	// corridor index remains in a legacy chamber.
	room.items[1].properties["DoorInstanceID"] = "6";
	CheckDoors(room,catalog,false,true);
	// The separate exit frame always stays centered on the voxel.
	room.items[3].local[0] = 0.125f;
	string shifted;
	assert(ExportVMF(room,catalog,true,false,shifted));
	assert(shifted.find("door_exit_coop_3.vmf\"\n\t\"origin\" \"848 704 0\"") != string::npos);
	assert(shifted.find("door_frame_white.vmf\"\n\t\"origin\" \"832 704 64\"") != string::npos);
	std::puts("Solo and co-op corridor selection, frames, elevator keys and spawn overrides passed");
}
