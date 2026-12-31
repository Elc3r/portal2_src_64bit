#pragma once

#include "interface.h"

namespace peti
{
// GetCurrentCompileProgress at ELF 0xf79f0 and Mach-O 0xf4b00 estimates
// progress from cumulative output. QProcess joins stdout and stderr with
// two newlines. IProcess already combines the streams on the same pipe.
inline float EstimateCompileProgress( PuzzleCompileSteps stage, uint64 bytes )
{
	float scale;
	switch ( stage )
	{
	case PUZZLE_COMPILE_VBSP: scale = 1300.0f; break;
	case PUZZLE_COMPILE_VVIS: scale = 650.0f; break;
	case PUZZLE_COMPILE_VRAD: scale = 7100.0f; break;
	default: return 0.0f;
	}
	const float ratio = (float(bytes)+2.0f)/scale;
	return ratio/(0.2f+ratio);
}
}
