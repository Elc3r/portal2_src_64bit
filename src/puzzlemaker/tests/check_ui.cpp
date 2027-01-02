// Read captured frames at the resolution selected by run_offscreen.py.
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
#include <jpeglib.h>

template <int W, int H, int channels>
struct Capture
{
	static const int width = W, height = H;
	std::vector<unsigned char> data;

	explicit Capture( const char *path ) : data(width*height*channels)
	{
		FILE *file = std::fopen(path,"rb");
		if ( !file ) std::exit(1);
		jpeg_decompress_struct jpeg = {};
		jpeg_error_mgr errors;
		jpeg.err = jpeg_std_error(&errors);
		jpeg_create_decompress(&jpeg);
		jpeg_stdio_src(&jpeg,file);
		jpeg_read_header(&jpeg,TRUE);
		jpeg.out_color_space = channels == 1 ? JCS_GRAYSCALE : JCS_RGB;
		jpeg_start_decompress(&jpeg);
		if ( jpeg.output_width != width || jpeg.output_height != height )
		{
			std::fprintf(stderr,"Unexpected resolution in %s\n",path);
			std::exit(1);
		}
		while ( jpeg.output_scanline < height )
		{
			JSAMPROW row = &data[jpeg.output_scanline*width*channels];
			jpeg_read_scanlines(&jpeg,&row,1);
		}
		jpeg_finish_decompress(&jpeg);
		jpeg_destroy_decompress(&jpeg);
		std::fclose(file);
	}
};

struct Frame : Capture<960,540,1>
{
	using Capture::Capture;

	int changes( const Frame &other, int x0, int y0, int x1, int y1 ) const
	{
		int changed = 0;
		for ( int y = y0; y < y1; ++y )
			for ( int x = x0; x < x1; ++x )
				if ( std::abs(data[width*y+x]-other.data[width*y+x]) > 12 ) ++changed;
		return changed;
	}

	bool bounds( int left, int top, int right, int bottom ) const
	{
		int x0 = width, x1 = 0, y0 = height, y1 = 0;
		for ( int y = 90; y < 470; ++y )
			for ( int x = 224; x < 760; ++x )
				if ( data[width*y+x] < 160 )
				{
					x0 = std::min(x0,x);
					x1 = std::max(x1,x);
					y0 = std::min(y0,y);
					y1 = std::max(y1,y);
				}
		std::printf("Chamber bounds (%d,%d) to (%d,%d)\n",x0,y0,x1,y1);
		return std::abs(x0-left) < 8 && std::abs(y0-top) < 8 &&
		       std::abs(x1-right) < 8 && std::abs(y1-bottom) < 8;
	}
};

using ContextFrame = Capture<640,480,3>;

// Find the pink heart against the neutral chamber, tolerating JPEG chroma loss.
static int HeartPixels( const ContextFrame &frame, int x0, int y0 )
{
	int count = 0;
	for ( int y = y0; y < y0+56; ++y )
		for ( int x = x0; x < x0+48; ++x )
		{
			const auto *rgb = &frame.data[(frame.width*y+x)*3];
			if ( rgb[0] > 155 && rgb[0]-rgb[1] > 32 && rgb[2]-rgb[1] > 10 ) ++count;
		}
	return count;
}

int main( int argc, char **argv )
{
	if ( argc == 3 && !std::strcmp(argv[1],"--properties") )
	{
		Frame frame(argv[2]);
		// The frame must stop above the hint, including its thick lower
		// right corner. Leave a gap between the property rows and rim.
		const auto pixel = [&](int x, int y) { return frame.data[y*frame.width+x]; };
		if ( pixel(740,537) > 120 || pixel(954,529) > 120 ||
		     pixel(937,81) < 180 || pixel(912,77) > 120 )
		{
			std::fprintf(stderr,"Editor frame overlaps the properties or footer\n");
			return 1;
		}
		return 0;
	}
	if ( argc == 4 && !std::strcmp(argv[1],"--goo") )
	{
		ContextFrame dry(argv[2]), flooded(argv[3]);
		int tinted = 0;
		for ( int y = 180; y < 390; ++y )
			for ( int x = 225; x < 425; ++x )
			{
				const auto *before = &dry.data[3*(y*dry.width+x)];
				const auto *after = &flooded.data[3*(y*dry.width+x)];
				if ( after[2]-after[0] > before[2]-before[0]+10 && after[1] > after[0]+5 )
					++tinted;
			}
		std::printf("Goo tint changed %d pixels inside the chamber\n",tinted);
		return tinted > 500 ? 0 : 1;
	}
	if ( argc == 5 && !std::strcmp(argv[1],"--exit-panel") )
	{
		// A bare antline only colors a narrow stripe in this region.
		// A working panel fills most of it before and after the press.
		for ( int i = 0; i < 3; ++i )
		{
			ContextFrame frame(argv[2+i]);
			int lit = 0;
			for ( int y = 156; y < 177; ++y )
				for ( int x = 274; x < 287; ++x )
				{
					const auto *rgb = &frame.data[(y*frame.width+x)*3];
					const int blue = rgb[2]-rgb[0];
					if ( (i == 1 ? -blue : blue) > 40 ) ++lit;
				}
			std::printf("Exit panel frame %d has %d %s pixels\n",i,lit,i == 1 ? "orange" : "cyan");
			if ( lit*3 < 2*13*21 ) return 1;
		}
		return 0;
	}
	if ( argc == 7 )
	{
		// In the editor only the field changes color. In the compiled
		// chamber, sample each row separately, away from the crosshair.
		auto blue = []( const char *path, int left, int right, int top, int bottom ) {
			ContextFrame frame(path);
			int sum = 0;
			for ( int y = top; y < bottom; ++y )
				for ( int x = left; x < right; ++x )
				{
					const auto *rgb = &frame.data[(y*frame.width+x)*3];
					sum += rgb[2]-rgb[0];
				}
			return float(sum)/((right-left)*(bottom-top));
		};
		float field[3], left[3], right[3];
		for ( int i = 0; i < 3; ++i )
		{
			field[i] = blue(argv[1+i],311,337,180,270);
			left[i] = blue(argv[4+i],250,285,123,195);
			right[i] = blue(argv[4+i],355,390,123,195);
			std::printf("Field color B-R in editor %.1f, preview rows %.1f, %.1f\n",field[i],left[i],right[i]);
		}
		if ( field[0] < field[1]+4 || field[2] > -5 ) return 1;
		for ( const float *row : {left,right} )
			if ( row[0] < row[1]+5 || row[2] < row[1]+5 ) return 1;
		return 0;
	}
	if ( argc == 10 )
	{
		// Compare chamber pixels only. The property panel also changes
		// when dragging, even if the 3D view fails to update.
		auto changed = []( const ContextFrame &before, const ContextFrame &after ) {
			int count = 0;
			for ( int y = 164; y < 321; ++y )
				for ( int x = 262; x < 425; ++x )
				{
					const int i = (y*640+x)*3;
					for ( int c = 0; c < 3; ++c )
						if ( std::abs(before.data[i+c]-after.data[i+c]) > 25 )
						{
							++count;
							break;
						}
				}
			return count;
		};
		for ( int i = 1; i <= 7; i += 2 )
		{
			ContextFrame before(argv[i]), after(argv[i+1]);
			const int pixels = changed(before,after);
			std::printf("3D extent edit %d changed %d pixels\n",(i+1)/2,pixels);
			if ( pixels < 80 ) return 1;
		}
		ContextFrame before(argv[7]), edited(argv[8]), canceled(argv[9]);
		// Escape removes selection highlighting, but keeps the new span.
		return changed(edited,canceled) < changed(before,canceled) ? 0 : 1;
	}
	if ( argc == 5 )
	{
		auto yellow = []( const ContextFrame &frame, int cx, int cy ) {
			int count = 0;
			for ( int y = cy-9; y <= cy+9; ++y )
				for ( int x = cx-9; x <= cx+9; ++x )
				{
					const auto *rgb = &frame.data[(frame.width*y+x)*3];
					if ( rgb[0] > 120 && rgb[1] > 100 && rgb[0]-rgb[2] > 55 && rgb[1]-rgb[2] > 40 )
						++count;
				}
			return count;
		};
		ContextFrame placed(argv[1]), aimed(argv[2]), lowered(argv[3]), vertical(argv[4]);
		const int initial = yellow(placed,268,195), before = yellow(aimed,268,195);
		const int after = yellow(lowered,269,236), straight = yellow(vertical,330,200);
		std::printf("Height grip pixels at placement %d, aimed %d, lowered %d, vertical %d\n",
		            initial,before,after,straight);
		return initial == 0 && before >= 15 && after >= 15 && straight >= 15 &&
		       yellow(lowered,268,195) == 0 && yellow(aimed,269,236) == 0 ? 0 : 1;
	}
	if ( argc == 4 )
	{
		// The alert is a small self-illuminated white sign above the button.
		// Sample the dark wall behind it, excluding the entry/exit signage.
		auto alert = []( const ContextFrame &frame, int cx, int cy ) {
			int count = 0;
			for ( int y = cy-10; y <= cy+10; ++y )
				for ( int x = cx-10; x <= cx+10; ++x )
				{
					const auto *rgb = &frame.data[(frame.width*y+x)*3];
					if ( rgb[0] > 200 && rgb[1] > 200 && rgb[2] > 200 ) ++count;
				}
			return count;
		};
		ContextFrame error(argv[1]), clear(argv[2]), undo(argv[3]);
		const int before = alert(error,330,236);
		const int corrected = alert(clear,330,236) + alert(clear,212,255);
		const int restored = alert(undo,330,236);
		std::printf("Alert pixels before repair %d, corrected %d, undo %d\n",before,corrected,restored);
		return before >= 30 && corrected <= 2 && restored >= 30 ? 0 : 1;
	}
	if ( argc == 9 )
	{
		ContextFrame normal(argv[1]), hover(argv[2]), leave(argv[3]);
		const int success = HeartPixels(ContextFrame(argv[4]),334,174);
		const int done = HeartPixels(ContextFrame(argv[5]),334,174);
		const int open = HeartPixels(normal,186,232);
		const int hidden = HeartPixels(ContextFrame(argv[6]),186,232);
		const int breaking = HeartPixels(ContextFrame(argv[7]),186,232);
		const int broken = HeartPixels(ContextFrame(argv[8]),186,232);
		std::printf("Heart pixels on connect %d -> %d, menu %d -> %d, disconnect %d -> %d\n",
		            success,done,open,hidden,breaking,broken);
		if ( success < 10 || open < 10 || breaking < 5 || done > 2 || hidden > 2 || broken > 2 ) return 1;
		// The exit menu begins at x=358. Sample only the exposed connection
		// between the button and door, away from the bouncing heart.
		int warm = 0, restored = 0;
		for ( int y = 238; y < 288; ++y )
			for ( int x = 236; x < 350; ++x )
			{
				int i = (normal.width*y+x)*3;
				int before = normal.data[i]-normal.data[i+2];
				int during = hover.data[i]-hover.data[i+2];
				int after = leave.data[i]-leave.data[i+2];
				if ( during-before > 32 )
				{
					++warm;
					if ( std::abs(after-before) < 12 ) ++restored;
				}
			}
		std::printf("Connection hover shifted %d pixels toward orange, restored %d\n",warm,restored);
		return warm >= 8 && restored*10 >= warm*9 ? 0 : 1;
	}
	if ( argc != 6 ) return 1;
	Frame idle(argv[1]), toolbar(argv[2]), palette(argv[3]), hover(argv[4]), file(argv[5]);
	// Bounds measured in the supplied 1890 x 1063 client area, scaled to 960 x 540.
	if ( !idle.bounds(284,133,689,432) || !hover.bounds(313,152,656,405) ) return 1;
	// Sample the same strip of white floor near the wall and further in.
	// Average over grout lines and JPEG noise. Flat shading differs by < 5.
	int contrast = 0;
	for ( int y = 305; y < 311; ++y )
		for ( int x = 394; x < 415; ++x )
			contrast += idle.data[(y+23)*960+x] - idle.data[y*960+x];
	contrast /= 21*6;
	Capture<960,540,3> room(argv[1]);
	auto blueMinusRed = [&](int x, int y) {
		const auto *rgb = &room.data[3*(y*room.width+x)];
		return int(rgb[2])-int(rgb[0]);
	};
	int glass = 0, ring = 0, opening = 0;
	for ( int y = 168; y < 217; ++y )
		for ( int x = 606; x < 641; ++x )
			if ( blueMinusRed(x,y) > 13 ) ++glass;
	// Looking through the entrance from outside, the blue-grey floor
	// should be visible inside a dark ring, even on the first frame.
	for ( int y = 381; y < 407; ++y )
		for ( int x = 416; x < 451; ++x )
			if ( idle.data[y*960+x] < 60 ) ++ring;
	for ( int y = 388; y < 401; ++y )
		for ( int x = 421; x < 443; ++x )
			opening += blueMinusRed(x,y);
	std::printf("Floor contrast %d, glass %d, entrance rim %d, opening blue-red %d\n",
	            contrast,glass,ring,opening);
	if ( contrast < 20 || glass < 500 || ring < 65 || opening <= 0 ) return 1;
	int reveal = idle.changes(toolbar,0,0,960,25);
	int drawer = toolbar.changes(palette,15,84,200,448);
	// The title strip is above the drawer. Changes here cannot be caused
	// by closing the drawer when the File menu opens.
	int menu = hover.changes(file,5,25,220,66);
	int caption = palette.changes(hover,16,446,193,456);
	int motion = idle.changes(toolbar,240,90,760,470) + toolbar.changes(palette,240,90,760,470)
	           + hover.changes(file,288,90,760,470);
	std::printf("Changed pixels in toolbar %d, drawer %d, caption %d, menu %d, chamber %d\n",
	            reveal,drawer,caption,menu,motion);
	return reveal > 1000 && drawer > 9000 && caption > 30 && menu > 1000 && motion < 100 ? 0 : 1;
}
