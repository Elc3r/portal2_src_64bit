#include "itemrailplatform.h"
#include "itemexitdoor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <limits>

namespace peti
{
namespace
{
// GetXYonPlane (Mach-O 0x10f730): canonical in-plane X axis per surface orientation.
Cell PlaneX( int face )
{
	static const Cell axes[] = { {0,1,0}, {-1,0,0}, {1,0,0}, {0,-1,0}, {1,0,0}, {1,0,0} };
	return axes[face];
}

Cell Mul( Cell p, int n ) { return Cell(p.x*n,p.y*n,p.z*n); }
int Dot( Cell a, Cell b ) { return a.x*b.x + a.y*b.y + a.z*b.z; }
int Direction( Cell p )
{
	for ( int i = 0; i < 6; ++i )
		if ( Grid::Normal(i) == p ) return i;
	return -1;
}
int Opposite( int face ) { return (face+3)%6; }

// A point lies on an exposed plane, 8 Hammer units from the nearest
// grid line on each tangent. Positions stay integral through both folds.
struct Point
{
	Cell cell, pos;
	int face;
};

struct Port
{
	int index, priority;
	std::vector<int> lead;  // attachment P through the free end Q
	std::vector<int> outward;
};

// All offsets are in the world basis, relative to a support tile.
struct Mount
{
	Cell cell, dir, delta, sign;
	int priority, group;
};

// Rail platforms have no catalog points. RecomputeConnectionPoints
// (ELF 0xe9900) walks each handle back to the base, adding four ports
// per exposed edge via AddTransformedConnectionPoints (0xe91a0).
std::vector<Mount> Mounts( const Chamber &room, int index, const Definition &def )
{
	std::vector<Mount> result;
	const Item &item = room.items[index];
	const Basis b(item.angles);
	if ( item.type == "ITEM_RAIL_PLATFORM" )
	{
		Rail rail;
		if ( !rail.Read(room,index) ) return result;
		auto edge = [&](Cell cell, Cell tangent, Cell outward) {
			for ( int i = 0; i < 4; ++i )
			{
				Cell offset = Mul(outward,72)+Mul(tangent,32*i-56);
				result.push_back({cell,Mul(outward,-1),offset,offset+Mul(tangent+outward,16),0,0});
			}
		};
		for ( const Connection &link : room.connections )
		{
			if ( link.sender != index || link.type != "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
			const Item &handle = room.items[link.receiver];
			Cell cell = handle.pos, f = Basis(handle.angles).x, n = b.z;
			const Cell offset = cell+Mul(item.pos,-1);
			int length = Dot(offset,f);
			if ( length < 0 || !(offset == Mul(f,length)) || Dot(f,n) ) continue;
			const Cell right(f.y*n.z-f.z*n.y,f.z*n.x-f.x*n.z,f.x*n.y-f.y*n.x);
			edge(cell,right,f);
			for ( int i = 0; i < length; ++i )
			{
				edge(cell,f,right);
				edge(cell,f,Mul(right,-1));
				cell = cell+Mul(f,-1);
			}
		}
		return result;
	}

	for ( float f : item.local )
		if ( !std::isfinite(f) || std::fabs(f) > Grid::MaxSize ) return result;
	const Cell local(int(std::round(item.local[0]*128)),int(std::round(item.local[1]*128)),
	                 int(std::round(item.local[2]*128)));
	auto offset = [&](Cell p) { return local+b.Apply({16*p.x-56,16*p.y-56,16*p.z}); };
	for ( const ConnectionPoint &cp : def.points )
		result.push_back({item.pos,b.Apply(cp.dir),offset(cp.pos),offset(cp.signageOffset),cp.priority,cp.group});
	return result;
}

bool ByPriority( const Port &a, const Port &b ) { return a.priority < b.priority; }

// P and S are opposite dot centers of the receiver's 32-unit square.
// Both are transformed around the same edge before taking the midpoint.
struct Attachment
{
	Point p;
	Cell sign, outward;
	int priority, group;
	Cell Center() const
	{
		const Cell sum = p.pos+sign;
		return Cell(sum.x/2,sum.y/2,sum.z/2);
	}
};

struct Terminals
{
	std::vector<Port> ports;
	std::vector<Attachment> mounts;
	std::vector<int> signOrder;

	void Order()
	{
		std::stable_sort(ports.begin(),ports.end(),ByPriority);
		std::stable_sort(signOrder.begin(),signOrder.end(),[&](int a, int b) {
			return mounts[a].priority < mounts[b].priority;
		});
	}

	// ConnectItemToConnectionPoint (ELF 0x7f380) promotes unused
	// siblings one priority level, after the existing points there.
	void Claim( int index )
	{
		const int group = mounts[index].group;
		signOrder.erase(std::remove(signOrder.begin(),signOrder.end(),index),signOrder.end());
		for ( Attachment &m : mounts )
			if ( m.group == group && m.priority > 0 ) --m.priority;
		ports.erase(std::remove_if(ports.begin(),ports.end(),[&](const Port &p) { return p.index == index; }),ports.end());
		for ( Port &port : ports ) port.priority = mounts[port.index].priority;
		Order();
	}
};

struct Node
{
	int cost, parent, heading;
	int generation = 0;
	bool visited, reserved;
	uint8_t occupied = 0;
};
using Page = std::array<Node,64>;

class Router
{
public:
	Router( const Chamber &chamber, const Catalog &catalog, std::vector<bool> &colliding ) :
		grid(chamber.grid), size(grid.Size()), blocked(AntLineObstructions(chamber,catalog,colliding)),
		pages(blocked.size(),nullptr) {}

	Terminals Ports( const Item &item, const std::vector<Mount> &mounts ) const;
	bool ShiftShape( Attachment &a ) const;
	bool Connect( const std::vector<Port> &from, const std::vector<Port> &to,
	              std::vector<IndicatorStrip> &strips, int &sender, int &receiver );

private:
	const Grid &grid;
	const Cell size;
	const std::vector<uint64_t> blocked;
	// Allocate only reached faces. Generation changes discard the previous
	// search without disturbing the two crossing flags of an accepted path.
	std::vector<Page *> pages;
	std::deque<Page> storage;
	int generation = 0;
	Node &At( int id )
	{
		Page *&page = pages[id/64];
		if ( !page )
		{
			storage.emplace_back();
			page = &storage.back();
		}
		Node &node = (*page)[id%64];
		if ( node.generation != generation )
		{
			node.generation = generation;
			node.cost = std::numeric_limits<int>::max();
			node.visited = node.reserved = false;
			node.parent = -1;
			node.heading = -1;
		}
		return node;
	}

	int Index( const Point &p ) const;
	Point Decode( int id ) const;
	Point Step( Point p, int &heading ) const;
	bool Search( const std::vector<Port> &from, const std::vector<Port> &to, size_t first, size_t end,
	             std::vector<int> &path, int &sender, int &receiver );
	void Compress( const std::vector<int> &path, std::vector<IndicatorStrip> &strips );
};

// GetAntLineNode (ELF 0x67200). The storage axes always increase in
// world space, independently of the orientation used to enumerate turns.
int Router::Index( const Point &p ) const
{
	if ( !grid.Exposed(p.cell,p.face) ) return -1;
	const int axis = p.face%3;
	const Cell offset = p.pos + Mul(p.cell,-128);
	const int u = axis == 0 ? offset.y : offset.x;
	const int v = axis == 2 ? offset.y : offset.z;
	if ( u < 0 || u >= 128 || v < 0 || v >= 128 ) return -1;
	const int face = 6*(p.cell.x+size.x*(p.cell.y+size.y*p.cell.z))+p.face;
	const int bit = u/16 + 8*(v/16);
	return (blocked[face] >> bit) & 1 ? -1 : face*64+bit;
}

Point Router::Decode( int id ) const
{
	const int voxel = id/(6*64), face = (id/64)%6;
	const Cell cell(voxel%size.x,(voxel/size.x)%size.y,voxel/(size.x*size.y));
	const int u = 8+16*(id%8), v = 8+16*((id/8)%8), n = face < 3 ? 0 : 128;
	const Cell offset = face%3 == 0 ? Cell(n,u,v) : face%3 == 1 ? Cell(u,n,v) : Cell(u,v,n);
	return {cell,Mul(cell,128)+offset,face};
}

// NeighboringSurfaces (ELF 0x67570). Travel half a dot to the seam
// and half a dot along the new tangent, including convex outside folds.
Point Router::Step( Point p, int &heading ) const
{
	const Cell step = Grid::Normal(heading);
	const Cell offset = p.pos + Mul(p.cell,-128);
	const int dist = Dot(offset,step);
	if ( dist == (heading < 3 ? -8 : 120) )
	{
		const Cell adjacent = p.cell+step;
		const Cell behind = adjacent+Grid::Normal(p.face);
		if ( grid.Solid(adjacent) )
		{
			const int old = p.face;
			p.face = heading;
			heading = Opposite(old);
		}
		else if ( !grid.Solid(behind) )
		{
			p.cell = behind;
			const int old = p.face;
			p.face = Opposite(heading);
			heading = old;
		}
		else p.cell = adjacent;
	}
	p.pos = p.pos + Mul(step+Grid::Normal(heading),8);
	return p;
}

// RecomputeConnectionPoints (ELF 0x81790, Mach-O 0x32580). Interior
// ports extend to the first dot across the edge. Exterior ports extend
// three additional dots on the surface that carries their attachment.
Terminals Router::Ports( const Item &item, const std::vector<Mount> &mounts ) const
{
	Terminals result;
	if ( !grid.Contains(item.pos) ) return result;
	auto &ports = result.ports;
	const Basis b(item.angles);
	for ( const Mount &cp : mounts )
	{
		const Cell origin = Mul(cp.cell,128)+Cell(64,64,64)+Mul(b.z,-64);
		const Cell dir = cp.dir;
		int heading = Direction(Mul(dir,-1));
		if ( heading < 0 || Dot(dir,b.z) ) continue;
		const Cell delta = cp.delta;
		const int distance = 64-Dot(delta,dir);
		Point p = {cp.cell,origin+delta,Direction(Mul(b.z,-1))};
		Cell sign = origin+cp.sign;
		int steps = (136-distance)/16;
		if ( distance > 128 )
		{
			p.cell = p.cell+Mul(dir,-(distance/128));
			const int extra = distance%128;
			if ( grid.Solid(p.cell) )
			{
				p.cell = p.cell+dir;
				p.pos = p.pos+Mul(dir+b.z,extra);
				sign = sign+Mul(dir+b.z,extra+16);
				p.face = Direction(Mul(dir,-1));
				heading = Direction(b.z);
			}
			else if ( !grid.Solid(p.cell+Mul(b.z,-1)) )
			{
				p.cell = p.cell+Mul(b.z,-1);
				p.pos = p.pos+Mul(dir+Mul(b.z,-1),extra);
				sign = sign+Mul(dir+Mul(b.z,-1),extra+16);
				p.face = Direction(dir);
				heading = Direction(Mul(b.z,-1));
			}
			steps = 3;
		}
		if ( steps < 1 || steps > 8 ) continue;
		if ( Index(p) < 0 )
		{
			p.pos = p.pos+Mul(Grid::Normal(heading),16);
			sign = sign+Mul(Grid::Normal(heading),16);
			--steps;
		}
		// Signage only requires a valid P. Keep it even when the path
		// to Q is obstructed and this lead cannot seed the flood.
		if ( Index(p) < 0 ) continue;
		Port port = {int(result.mounts.size()),cp.priority,{},{}};
		result.signOrder.push_back(port.index);
		result.mounts.push_back({p,sign,Grid::Normal(heading),cp.priority,cp.group});
		for ( int j = 0; j <= steps; ++j )
		{
			const int id = Index(p);
			if ( id < 0 ) break;
			port.lead.push_back(id);
			port.outward.push_back(heading);
			if ( j < steps ) p = Step(Decode(id),heading);
		}
		if ( int(port.lead.size()) == steps+1 ) ports.push_back(port);
	}
	result.Order();
	return result;
}

// SignagePanel_t::Init (ELF 0x8a040, Mach-O 0x3dba0). A receiver
// showing both a panel and an identifying shape moves the shape out
// by two dots. At an edge its two samples project onto the next face.
bool Router::ShiftShape( Attachment &a ) const
{
	const Cell n = Grid::Normal(Opposite(a.p.face)), out = a.outward;
	const Cell center = Mul(a.p.cell,128)+Cell(64,64,64)+Mul(n,-64);
	auto toEdge = [&](Cell p) { return 64-Dot(p+Mul(center,-1),out); };
	int fold = 0;
	if ( toEdge(a.sign) < 32 )
	{
		const Cell adjacent = a.p.cell+out;
		if ( grid.Solid(adjacent) ) fold = 1;
		else if ( !grid.Solid(adjacent+Mul(n,-1)) )
		{
			fold = -1;
			a.p.cell = adjacent+Mul(n,-1);
		}
	}
	if ( fold )
	{
		a.p.pos = a.p.pos+Mul(out,toEdge(a.p.pos))+Mul(n,8*fold);
		a.sign = a.sign+Mul(out,toEdge(a.sign))+Mul(n,16*fold);
		a.p.face = Direction(Mul(out,fold));
	}
	else
	{
		// The square can straddle two coplanar tiles. Each corner
		// samples its own obstruction mask.
		const Cell base = a.p.cell;
		if ( toEdge(a.p.pos) < 32 ) a.p.cell = base+out;
		const Cell signCell = toEdge(a.sign) < 32 ? base+out : base;
		a.p.pos = a.p.pos+Mul(out,32);
		a.sign = a.sign+Mul(out,32);
		return Index(a.p) >= 0 && Index({signCell,a.sign,a.p.face}) >= 0;
	}
	return Index(a.p) >= 0 && Index({a.p.cell,a.sign,a.p.face}) >= 0;
}

int AxisBit( int face, int heading )
{
	return Dot(PlaneX(face),Grid::Normal(heading)) ? 1 : 2;
}

// RecomputeAntLine / FloodMap (ELF 0x89040 / 0x89c70). Seed from
// receivers and leave each sender's free end open for the wave to reach.
bool Router::Search( const std::vector<Port> &from, const std::vector<Port> &to, size_t first, size_t end,
                     std::vector<int> &path, int &sender, int &receiver )
{
	++generation;
	for ( const Port &port : from )
		for ( size_t i = 0; i+1 < port.lead.size(); ++i )
		{
			Node &node = At(port.lead[i]);
			node.visited = node.reserved = true;
			node.heading = Opposite(port.outward[i]);
			node.cost = 0;
		}

	// All queued distances are within ten of the current bucket. Pop
	// equal-cost nodes newest first, just like CUtlVector::Tail.
	std::array<std::vector<int>,11> buckets;
	size_t pending = 0;
	for ( size_t k = first; k < end; ++k )
	{
		const Port &port = to[k];
		// 0x39954 checks the reserved leads before writing predecessors.
		if ( std::any_of(port.lead.begin(),port.lead.end(),[&](int id) { return At(id).visited; }) )
			continue;
		for ( size_t i = 0; i < port.lead.size(); ++i )
		{
			Node &node = At(port.lead[i]);
			node.visited = i+1 < port.lead.size();
			node.cost = int(i);
			node.parent = i ? port.lead[i-1] : -1;
			node.heading = port.outward[i];
		}
		buckets[port.lead.size()-1].push_back(port.lead.back());
		++pending;
	}

	int best = std::numeric_limits<int>::max();
	for ( int cost = 0; pending && cost <= best; ++cost )
	{
		auto &bucket = buckets[cost%11];
		while ( !bucket.empty() )
		{
			int id = bucket.back();
			bucket.pop_back();
			--pending;
			Node &node = At(id);
			if ( node.visited || node.cost != cost ) continue;
			node.visited = true;
			for ( const Port &port : from )
			{
				if ( port.priority != from.front().priority ) break;
				if ( id == port.lead.back() ) best = cost;
			}
			if ( cost >= best ) continue;
			const Point p = Decode(id);
			const Cell u = PlaneX(p.face);
			const Cell v = p.face%3 == 2 ? Cell(0,p.face == 2 ? 1 : -1,0) : Cell(0,0,1);
			const int dirs[] = { Direction(u),Direction(v),Direction(Mul(u,-1)),Direction(Mul(v,-1)) };
			for ( int dir : dirs )
			{
				if ( dir == Opposite(node.heading) ) continue;
				const int axis = AxisBit(p.face,dir);
				if ( node.occupied & axis ) continue;
				int heading = dir;
				const Point q = Step(p,heading);
				const int neighbor = Index(q);
				if ( neighbor < 0 ) continue;
				Node &next = At(neighbor);
				if ( next.visited || (p.face == q.face && (next.occupied & axis)) ) continue;
				const int distance = cost + (dir == node.heading ? 1 : 10);
				if ( distance >= next.cost ) continue;
				next.cost = distance;
				next.parent = id;
				next.heading = heading;
				buckets[distance%11].push_back(neighbor);
				++pending;
			}
		}
	}

	const Port *chosen = nullptr;
	for ( const Port &port : from )
	{
		if ( chosen && port.priority != chosen->priority ) break;
		const Node &endNode = At(port.lead.back());
		if ( endNode.visited && !endNode.reserved && (!chosen || endNode.cost < At(chosen->lead.back()).cost) )
			chosen = &port;
	}
	if ( !chosen ) return false;
	sender = chosen->index;
	path.assign(chosen->lead.begin(),chosen->lead.end()-1);
	for ( int id = chosen->lead.back(); id >= 0; id = At(id).parent ) path.push_back(id);
	for ( size_t i = first; i < end; ++i )
		if ( path.back() == to[i].lead.front() )
		{
			receiver = to[i].index;
			return true;
		}
	return false;
}

// ComputeAntLinePath (ELF 0x889d0). Turns take a single full-size dot.
// Folds split the straight runs but do not produce a planar corner.
void Router::Compress( const std::vector<int> &path, std::vector<IndicatorStrip> &strips )
{
	for ( size_t i = 0; i < path.size(); )
	{
		const Point p = Decode(path[i]);
		const int heading = At(path[i]).heading;
		const bool corner = !i || (At(path[i-1]).heading != heading && Decode(path[i-1]).face%3 != heading%3);
		size_t end = i+1;
		if ( !corner )
			while ( end < path.size() && At(path[end]).heading == heading && Decode(path[end]).face == p.face )
				++end;
		for ( size_t j = i; j < end; ++j )
			At(path[j]).occupied = corner ? 3 : AxisBit(p.face,heading);
		const Cell sum = p.pos+Decode(path[end-1]).pos;
		const Cell axis = end == i+1 ? PlaneX(p.face) : Grid::Normal(Opposite(heading));
		strips.push_back({p.cell,p.face,{sum.x/2,sum.y/2,sum.z/2},axis,int(end-i),corner});
		i = end;
	}
}

bool Router::Connect( const std::vector<Port> &from, const std::vector<Port> &to,
                      std::vector<IndicatorStrip> &strips, int &sender, int &receiver )
{
	if ( from.empty() ) return false;
	for ( size_t first = 0; first < to.size(); )
	{
		size_t end = first+1;
		while ( end < to.size() && to[end].priority == to[first].priority ) ++end;
		std::vector<int> path;
		if ( Search(from,to,first,end,path,sender,receiver) )
		{
			Compress(path,strips);
			return true;
		}
		first = end;
	}
	return false;
}

// GetIndicatorPanelType (ELF 0x875f0, Mach-O 0x3b6e0). Hidden
// connections remain logical inputs. Polarity has its own input count.
IndicatorPanelType PanelFor( const Item &sender, const Item &receiver, const Catalog &catalog,
                             const std::array<int,2> &inputs, bool polarity )
{
	const char *key = "ITEM_PROPERTY_TIMER_DELAY";
	const auto timer = sender.properties.find(key);
	const auto def = catalog.find(sender.type);
	std::string delay;
	if ( timer != sender.properties.end() ) delay = timer->second;
	else if ( def != catalog.end() )
	{
		auto value = def->second.defaults.find(key);
		if ( value != def->second.defaults.end() ) delay = value->second;
	}
	if ( !delay.empty() && delay != "0" )
		return receiver.type == "ITEM_DROPPER_CUBE" && inputs[0] == 1
			? IndicatorPanelType::None : IndicatorPanelType::Timer;
	if ( inputs[polarity] > 1 || receiver.type == "ITEM_EXIT_DOOR" || receiver.type == "ITEM_COOP_EXIT_DOOR" )
		return IndicatorPanelType::Check;
	return IndicatorPanelType::None;
}

void PlaceSigns( const Router &router, const Attachment *from, const Attachment *to, bool panel,
                 ConnectionSigns &signs, size_t index, size_t shapeIndex )
{
	// CAntLineTextureManager (Mach-O 0x7894, 0x88d3, 0x96d0).
	static const struct Shape { const char *texture, *material; } shapes[] = {
		{ "signage_shape_box.png", "signage/shape05" },
		{ "signage_shape_cross.png", "signage/shape04" },
		{ "signage_shape_dot.png", "signage/shape01" },
		{ "signage_shape_moon.png", "signage/shape02" },
		{ "signage_shape_slash.png", "signage/signage_shape_slash" },
		{ "signage_shape_triangle.png", "signage/shape03" },
		{ "signage_shape_sine.png", "signage/signage_shape_sine" },
		{ "signage_shape_star.png", "signage/signage_shape_star" },
		{ "signage_shape_circle.png", "signage/signage_shape_circle" },
		{ "signage_shape_wavy.png", "signage/signage_shape_wavy" }
	};
	const Shape &shape = shapes[shapeIndex % (sizeof(shapes)/sizeof(shapes[0]))];
	auto add = [&](const Attachment &a) {
		signs[index].push_back({a.p.cell,a.Center(),PlaneX(a.p.face),a.p.face,shape.texture,shape.material});
	};
	if ( from ) add(*from);
	if ( to )
	{
		Attachment target = *to;
		if ( !panel || router.ShiftShape(target) ) add(target);
	}
}

// FindExitSignagePoints (ELF 0xd9900). Keep the priority order within
// each group, then use the lowest group ID with two free wall positions.
void PlaceExitSigns( const Terminals &ports, ConnectionSigns &signs, size_t index )
{
	std::map<int,std::vector<int>> groups;
	for ( int i : ports.signOrder )
	{
		const Attachment &a = ports.mounts[i];
		if ( a.group >= 0 && !Grid::Normal(a.p.face).z ) groups[a.group].push_back(i);
	}
	for ( const auto &group : groups )
	{
		if ( group.second.size() < 2 ) continue;
		const Attachment &man = ports.mounts[group.second[0]];
		const Attachment &arrow = ports.mounts[group.second[1]];
		// ExportDoorSignage (Mach-O 0xb9ee8). The figure stays upright.
		// The arrow's V axis points away from the door, even across a fold.
		const Cell v = arrow.outward, n = Mul(Grid::Normal(arrow.p.face),-1);
		const Cell u(v.y*n.z-v.z*n.y,v.z*n.x-v.x*n.z,v.x*n.y-v.y*n.x);
		signs[index] = {
			{man.p.cell,man.Center(),PlaneX(man.p.face),man.p.face,"signage_doorexit02.png","signage/signage_exit"},
			{arrow.p.cell,arrow.Center(),u,arrow.p.face,"signage_doorexit01.png","signage/signage_overlay_arrow"}
		};
		break;
	}
}
}

// CItemPedestalButton::OnPreExport (ELF 0xe28f0, Mach-O 0xc9f80).
// Sound depends on the panel at the far end of any output, not just delay.
bool HasTimerPanel( const Chamber &chamber, const IndicatorPanels &panels, int sender )
{
	for ( const auto &panel : panels )
		if ( panel.second.type == IndicatorPanelType::Timer &&
		     chamber.connections[panel.first].sender == sender ) return true;
	return false;
}

void UpdateTimerSounds( Chamber &chamber, const Catalog &catalog )
{
	IndicatorPanels panels;
	bool haveLayout = false;
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		Item &item = chamber.items[i];
		if ( item.type != "ITEM_BUTTON_PEDESTAL" ) continue;
		if ( !haveLayout )
		{
			LayoutIndicators(chamber,catalog,nullptr,&panels);
			haveLayout = true;
		}
		item.properties["ITEM_PROPERTY_TIMER_SOUND"] = HasTimerPanel(chamber,panels,int(i)) ? "1" : "0";
	}
}

IndicatorRoutes LayoutIndicators( const Chamber &chamber, const Catalog &catalog,
                                  ConnectionSigns *signs, IndicatorPanels *panels, ConnectionSigns *exitSigns )
{
	IndicatorRoutes routes;
	if ( signs ) signs->clear();
	if ( panels ) panels->clear();
	if ( exitSigns ) exitSigns->clear();
	if ( chamber.connections.empty() && !exitSigns ) return routes;
	std::vector<bool> colliding;
	Router router(chamber,catalog,colliding);
	std::vector<std::array<int,2>> inputs(chamber.items.size(),{{0,0}});
	for ( const Connection &link : chamber.connections )
		if ( link.UserLink(link.sender) && size_t(link.receiver) < inputs.size() && size_t(link.sender) < inputs.size() )
			++inputs[link.receiver][link.type == "CONNECTION_TBEAM_POLARITY"];
	std::map<int,Terminals> available;
	auto ports = [&](int index) -> Terminals & {
		auto inserted = available.emplace(index,Terminals());
		auto &list = inserted.first->second;
		if ( inserted.second )
		{
			const Item &item = chamber.items[index];
			auto def = catalog.find(item.type);
			if ( def != catalog.end() ) list = router.Ports(item,Mounts(chamber,index,def->second));
		}
		return list;
	};
	size_t shapeIndex = 0;
	for ( size_t i = 0; i < chamber.connections.size(); ++i )
	{
		const Connection &link = chamber.connections[i];
		if ( colliding[i] || !link.UserLink(link.sender) || link.sender == link.receiver ||
		     size_t(link.sender) >= chamber.items.size() || size_t(link.receiver) >= chamber.items.size() ) continue;
		const Item &a = chamber.items[link.sender], &b = chamber.items[link.receiver];
		const auto mode = LinkVisibility(a,b);
		if ( !a.Active() || !b.Active() || mode == ConnectionVisibility::Hidden ) continue;
		auto &from = ports(link.sender), &to = ports(link.receiver);
		int sender, receiver;
		std::vector<IndicatorStrip> strips;
		const bool routed = mode == ConnectionVisibility::Antline &&
		                    router.Connect(from.ports,to.ports,strips,sender,receiver);
		if ( routed ) routes.emplace(i,std::move(strips));
		else
		{
			// RecomputeAntLine (ELF 0x897fc, 0x89b3c, 0x89be6 and Mach-O
			// 0x39e06–0x39f4c) claims each available end independently.
			if ( from.signOrder.empty() && to.signOrder.empty() ) continue;
			sender = from.signOrder.empty() ? -1 : from.signOrder.front();
			receiver = to.signOrder.empty() ? -1 : to.signOrder.front();
		}
		const auto type = PanelFor(a,b,catalog,inputs[link.receiver],link.type == "CONNECTION_TBEAM_POLARITY");
		const Attachment *start = sender < 0 ? nullptr : &from.mounts[sender];
		const Attachment *end = receiver < 0 ? nullptr : &to.mounts[receiver];
		if ( end && panels && type != IndicatorPanelType::None )
			panels->emplace(i,IndicatorPanel{end->p.cell,end->Center(),PlaneX(end->p.face),end->p.face,type});
		// Shape selection precedes the receiver's shift, which can fail
		// even when the panel itself fits.
		if ( !routed && signs )
			PlaceSigns(router,start,end,type != IndicatorPanelType::None,*signs,i,shapeIndex++);
		if ( start ) from.Claim(sender);
		if ( end ) to.Claim(receiver);
	}
	if ( exitSigns )
		for ( size_t i = 0; i < chamber.items.size(); ++i )
			if ( IsExitDoor(chamber.items[i]) && chamber.items[i].Active() )
				PlaceExitSigns(ports(int(i)),*exitSigns,i);
	return routes;
}
}
