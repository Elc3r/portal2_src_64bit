#include "itemangledpanel.h"

namespace peti
{
namespace
{
const char Type[] = "ITEM_PROPERTY_ANGLED_PANEL_TYPE";
const char Animation[] = "ITEM_PROPERTY_ANGLED_PANEL_ANIMATION";
const char Deployed[] = "ITEM_PROPERTY_START_DEPLOYED";
const char Portalable[] = "ITEM_PROPERTY_PORTALABLE";

int ReadIndex( const Fields &values, const char *key, int last, int fallback )
{
	auto it = values.find(key);
	if ( it == values.end() ) return fallback;
	const std::string &s = it->second;
	if ( s.size() != 1 || s[0] < '0' || s[0] > '0'+last ) return -1;
	return s[0]-'0';
}

int MountingFace( const Item &item )
{
	const Cell normal = Basis(item.angles).z;
	for ( int i = 0; i < 6; ++i )
		if ( Grid::Normal((i+3)%6) == normal ) return i;
	return -1;
}
}

bool IsAngledPanel( const Item &item )
{
	return item.type == "ITEM_PANEL_ANGLED" || item.type == "ITEM_PANEL_CLEAR";
}

int AngledPanelDegrees( int type )
{
	// CItemAngledPanel::SetAnimationName, ELF 0xbd140.
	static const int degrees[] = {90,60,45,30};
	return type >= 0 && type < 4 ? degrees[type] : 0;
}

int AngledPanelModel( const Item &item )
{
	// GetModelIndex at 0xbcb70 reads one of three four-entry tables
	// at 0x28b7ec, 0x28b7fc and 0x28b80c. The glass panel shares them.
	const int type = ReadIndex(item.properties,Type,3,2);
	const int deployed = ReadIndex(item.properties,Deployed,1,1);
	const int white = ReadIndex(item.properties,Portalable,1,1);
	if ( type < 0 || deployed < 0 || white < 0 ) return -1;
	return type + (!deployed ? 8 : white ? 0 : 4);
}

bool UpdateAngledPanel( Fields &values )
{
	const int degrees = AngledPanelDegrees(ReadIndex(values,Type,3,2));
	if ( !degrees || ReadIndex(values,Deployed,1,1) < 0 || ReadIndex(values,Portalable,1,1) < 0 )
		return false;
	values[Animation] = "ramp_" + std::to_string(degrees) + "_deg_open";
	return true;
}

bool SetupAngledPanel( Item &item, const Grid &grid )
{
	// OnCreated and OnMoved at 0xbcb20/0xbcb40 copy the surface color.
	const int face = MountingFace(item);
	if ( !grid.Exposed(item.pos,face) || !UpdateAngledPanel(item.properties) ) return false;
	const Cell p = face < 3 ? item.pos : item.pos + Grid::Normal(face);
	item.properties[Portalable] = grid.At(p).portal[face%3] ? "1" : "0";
	return true;
}

void PanelInputsChanged( Item &item, int inputs )
{
	// AddInput/RemoveInput, ELF 0xbe140/0xbe1e0. Keep manual overrides
	// when counting unrelated edits or adding a second control.
	auto it = item.properties.find("ITEM_PROPERTY_CONNECTION_COUNT");
	const bool hadInput = it != item.properties.end() && it->second != "0";
	if ( !hadInput && inputs == 1 ) item.properties[Deployed] = "0";
	else if ( hadInput && inputs == 0 ) item.properties[Deployed] = "1";
}

AngledPanelBrush BuildAngledPanelBrush( const Item &item, const std::string &name, bool white )
{
	// CreateAngledPanelBrush, ELF 0xbd330. The origin is the exposed
	// plane center. The 128 x 128 x 2 solid extends into the wall.
	AngledPanelBrush result;
	const Cell normal = Basis(item.angles).z;
	result.side = MountingFace(item);
	const Cell center(item.pos.x*128+64,item.pos.y*128+64,item.pos.z*128+64);
	result.origin = center + Cell(-64*normal.x,-64*normal.y,-64*normal.z);
	const Cell solidCenter = result.origin + Cell(-normal.x,-normal.y,-normal.z);
	const Cell half(normal.x ? 1 : 64, normal.y ? 1 : 64, normal.z ? 1 : 64);
	result.low = solidCenter + Cell(-half.x,-half.y,-half.z);
	result.high = solidCenter + half;
	if ( white )
		result.material = result.side == 2 ? "tile/white_floor_tile002a" :
		                  result.side == 5 ? "tile/white_wall_tile003f" : "tile/white_wall_tile003a";
	else
		result.material = normal.z ? "metal/black_floor_metal_001c" : "metal/black_wall_metal_002c";
	result.name = name + "_panel_top";
	result.properties = {
		{"_minlight","0"}, {"disableshadowdepth","0"}, {"drawinfastreflection","0"},
		{"shadowdepthnocache","0"}, {"disablereceiveshadows","0"}, {"disableshadows","0"},
		{"InputFilter","0"}, {"invert_exclusion","0"}, {"renderamt","255"},
		{"rendercolor","255 255 255"}, {"renderfx","0"}, {"rendermode","0"},
		{"solidbsp","1"}, {"Solidity","0"}, {"spawnflags","2"}, {"StartDisabled","0"},
		{"vrad_brush_cast_shadows","0"}, {"parentname",name+"-model_arms"}
	};
	result.onSpawn = result.name + "\x1bSetParentAttachmentMaintainOffset\x1bpanel_attach\x1b" "0.1\x1b-1";
	return result;
}
}
