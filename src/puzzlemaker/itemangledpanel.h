#pragma once

#include "datamodel.h"

namespace peti
{
bool IsAngledPanel( const Item &item );
int AngledPanelDegrees( int type );
int AngledPanelModel( const Item &item );
bool SetupAngledPanel( Item &item, const Grid &grid );
bool UpdateAngledPanel( Fields &values );
void PanelInputsChanged( Item &item, int inputs );

// panel_nobrush.vmf supplies the arm. Its moving top and attachment
// controller are separate entities in the enclosing chamber VMF.
struct AngledPanelBrush
{
	Cell origin, low, high;
	int side;
	std::string name, material, onSpawn;
	Fields properties;
};
AngledPanelBrush BuildAngledPanelBrush( const Item &item, const std::string &name, bool white );
}
