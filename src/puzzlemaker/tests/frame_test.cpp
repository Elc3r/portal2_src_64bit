#include "../interface.h"
#include "../itembarrieranchor.h"
#include "../vmf.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

using namespace peti;
using std::string;

struct Frame
{
	int piece;
	Cell origin, direction, normal;
	string name;
};

static Cell Triple( const char *text )
{
	std::istringstream in(text);
	Cell value;
	assert(in >> value.x >> value.y >> value.z);
	return value;
}

static std::vector<Frame> Export( const Chamber &room, const Catalog &catalog, string &vmf )
{
	assert(room.Valid(catalog) && ExportVMF(room,catalog,false,false,vmf));
	const auto &instances = catalog.at("ITEM_BARRIER").instances;
	KeyValues::AutoDelete root("vmf");
	assert(root->LoadFromBuffer("frames.vmf",("vmf\n{\n"+vmf+"}\n").c_str()));
	std::vector<Frame> frames;
	for ( KeyValues *kv = root->GetFirstTrueSubKey(); kv; kv = kv->GetNextTrueSubKey() )
	{
		if ( string(kv->GetString("classname")) != "func_instance" ) continue;
		const string file = kv->GetString("file");
		for ( size_t i = 1; i < instances.size(); ++i )
		{
			if ( file != instances[i].name ) continue;
			const Basis axes(Triple(kv->GetString("angles")));
			frames.push_back({int(i),Triple(kv->GetString("origin")),axes.x,axes.z,kv->GetString("targetname")});
		}
	}
	return frames;
}

static void CheckLight( const string &vmf, const string &name, double x, double y, double z )
{
	const string key = "\"targetname\" \""+name+"-lighting\"";
	const size_t pos = vmf.find(key);
	assert(pos != string::npos && vmf.find(key,pos+1) == string::npos);
	const size_t start = vmf.rfind("\nentity\n",pos), end = vmf.find("\n}\n",pos);
	assert(start != string::npos && end != string::npos);
	const string light = vmf.substr(start,end-start);
	assert(light.find("\"classname\" \"info_lighting\"") != string::npos);
	const string origin = "\"origin\" \"";
	const size_t offset = light.find(origin);
	assert(offset != string::npos);
	std::istringstream in(light.substr(offset+origin.size()));
	for ( double expected : {x,y,z} )
	{
		double actual;
		assert((in >> actual) && std::fabs(actual-expected) < 0.001);
	}
}

static int64_t EntityCount( const Chamber &room, const Catalog &catalog )
{
	int64_t entities, brushes, sides, overlays;
	assert(CountVMF(room,catalog,false,entities,brushes,sides,overlays));
	return entities;
}

int main( int argc, char **argv )
{
	assert(argc == 4);
	std::ifstream file(argv[1]);
	string source((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
	KeyValues::AutoDelete data("ItemData");
	Catalog catalog;
	assert(data->LoadFromBuffer(argv[1],source.c_str()) && ParseCatalog(*data,catalog));
	Chamber empty;
	empty.Initialize();
	Item pane;
	pane.type = "ITEM_BARRIER";
	pane.pos = {3,2,0};
	string vmf;
	// ExportFrame (ELF 0xc0ee0) visits +Z, -Y, -Z, +Y in local space.
	// Each corner belongs to the first visited edge. Its neighbor ends short.
	for ( Cell angles : {Cell(),Cell(0,90,0),Cell(-90,0,0),Cell(90,180,90)} )
	{
		Chamber solo = empty;
		pane.angles = angles;
		assert(solo.Place(catalog,pane));
		const auto frames = Export(solo,catalog,vmf);
		assert(frames.size() == 8);
		const Basis b(angles);
		const Cell directions[] = {{0,0,1},{0,-1,0},{0,0,-1},{0,1,0}};
		const int pieces[] = {1,5,3,5,3,5,3,7};
		for ( size_t i = 0; i < frames.size(); ++i )
		{
			const Frame &frame = frames[i];
			assert(frame.name == "target3" && frame.piece == pieces[i]);
			assert(frame.origin == Cell(448,320,64));
			assert(frame.normal == b.x && frame.direction == b.Apply(directions[i/2]));
		}
		CheckLight(vmf,"target3",448-57.6*b.x.x,320-57.6*b.x.y,64-57.6*b.x.z);
		// Four 2-prop corners, four short pieces, clip, pane and light.
		assert(EntityCount(solo,catalog) == EntityCount(empty,catalog)+15);
	}
	pane.angles = {};
	Chamber one = empty;
	assert(one.Place(catalog,pane));
	{
		// Coplanar glass joins across independent items. A different
		// material restores the two facing borders on that seam.
		Chamber pair = one;
		assert(pair.Copy(catalog,3,{3,3,0}));
		assert(Export(pair,catalog,vmf).size() == 12);
		assert(pair.SetProperty(catalog,7,"ITEM_PROPERTY_BARRIER_TYPE","1"));
		assert(Export(pair,catalog,vmf).size() == 16);
	}
	{
		Chamber bend = one;
		Item perpendicular = pane;
		perpendicular.angles = {0,90,0};
		assert(bend.Place(catalog,perpendicular));
		// Both tiles address the same (-X,-Y) edge in this voxel.
		assert(Export(bend,catalog,vmf).size() == 14);
	}
	{
		// A solid cell in the notch of an L needs two convex halves.
		Chamber notch = one;
		Barrier column;
		column.height = 1;
		assert(ResizeBarrier(notch,catalog,3,column));
		Item next = pane;
		next.pos.y--;
		assert(notch.Place(catalog,next));
		const auto open = Export(notch,catalog,vmf);
		for ( const Frame &frame : open ) assert(frame.piece != 4 && frame.piece != 8);
		notch.grid.At({3,1,1}).solid = true;
		const auto closed = Export(notch,catalog,vmf);
		assert(closed.size() == open.size()+2);
		std::vector<int> convex;
		for ( const Frame &frame : closed )
			if ( frame.piece == 4 || frame.piece == 8 )
			{
				assert(frame.origin == Cell(448,320,64));
				assert(frame.direction == (frame.piece == 8 ? Cell(0,0,1) : Cell(0,-1,0)));
				convex.push_back(frame.piece);
			}
		assert(convex.size() == 2 && convex[0] == 8 && convex[1] == 4);

		// One rectangular pane clipped by the same solid corner
		// must produce the same outline without a fourth clip.
		Chamber single = one;
		column.right = 1;
		assert(ResizeBarrier(single,catalog,3,column));
		const Cell cut(3,1,1);
		assert(single.SetVolume(catalog,cut,cut,true));
		const auto clipped = Export(single,catalog,vmf);
		assert(clipped.size() == closed.size());
		convex.clear();
		for ( const Frame &frame : clipped )
		{
			assert(!(frame.origin == Cell(448,192,192)));
			if ( frame.piece == 4 || frame.piece == 8 ) convex.push_back(frame.piece);
		}
		assert(convex.size() == 2 && convex[0] == 8 && convex[1] == 4);
		assert(vmf.find("glass_128x128.vmf\"\n\t\"origin\" \"448 192 192\"") == string::npos);
		std::ofstream out(argv[3]);
		out << vmf;
		out.close();
		assert(out.good());
		assert(single.SetVolume(catalog,cut,cut,false));
		assert(Export(single,catalog,vmf).size() == 16);
	}
	// Each 3x2 pane has ten outer edges. The middle column is closest
	// to the center and its lower cell wins the tie in traversal order.
	Barrier span;
	span.left = 2;
	span.height = 1;
	assert(ResizeBarrier(one,catalog,3,span));
	assert(one.Copy(catalog,3,{5,2,0}));
	assert(one.SetProperty(catalog,7,"ITEM_PROPERTY_BARRIER_TYPE","1"));
	const auto frames = Export(one,catalog,vmf);
	assert(frames.size() == 40);
	for ( const char *target : {"target3","target7"} )
	{
		int pieces[9] = {};
		for ( const Frame &frame : frames )
			if ( frame.name == target ) ++pieces[frame.piece];
		assert(pieces[1]+pieces[5] == 4 && pieces[2]+pieces[6] == 12);
		assert(pieces[3]+pieces[7] == 4 && pieces[4]+pieces[8] == 0);
	}
	CheckLight(vmf,"target3",390.4,448,64);
	CheckLight(vmf,"target7",646.4,448,64);
	std::ofstream out(argv[2]);
	out << vmf;
	out.close();
	assert(out.good());
	std::puts("Barrier frame corners, joins, shared edges, lighting and entity counts passed");
}
