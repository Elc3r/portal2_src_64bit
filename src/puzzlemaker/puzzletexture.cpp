#include "assets.h"
#if defined(_WIN32)
// The Win64 client does not link the POSIX libpng target.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <utility>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace peti
{
namespace
{
bool DecodePNG( const uint8_t *data, size_t size, Image &image )
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IWICImagingFactory> factory;
	ComPtr<IWICStream> stream;
	ComPtr<IWICBitmapDecoder> decoder;
	ComPtr<IWICBitmapFrameDecode> frame;
	ComPtr<IWICFormatConverter> converter;
	GUID format;
	UINT width, height;
	if ( FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
	     FAILED(factory->CreateStream(&stream)) ||
	     FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(data),DWORD(size))) ||
	     FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
	     FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng ||
	     FAILED(decoder->GetFrame(0,&frame)) || FAILED(frame->GetSize(&width,&height)) ||
	     !width || !height || width > 4096 || height > 4096 ||
	     FAILED(factory->CreateFormatConverter(&converter)) ||
	     FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
	                                  nullptr,0,WICBitmapPaletteTypeCustom)) )
		return false;
	image.width = width;
	image.height = height;
	image.rgba.resize(size_t(width)*height*4);
	return SUCCEEDED(converter->CopyPixels(nullptr,width*4,UINT(image.rgba.size()),image.rgba.data()));
}
}

bool LoadPNG( const uint8_t *data, size_t size, Image &out )
{
	if ( !data || size < 8 || size > UINT32_MAX ) return false;
	HRESULT init = CoInitializeEx(nullptr,COINIT_MULTITHREADED);
	if ( FAILED(init) && init != RPC_E_CHANGED_MODE ) return false;
	Image image;
	bool ok = DecodePNG(data,size,image);
	if ( SUCCEEDED(init) ) CoUninitialize();
	if ( ok ) out = std::move(image);
	return ok;
}
}
#else
#include "libpng/png.h"
#include <cstring>
#include <utility>

namespace peti
{
namespace
{
struct PNGInput
{
	const uint8_t *data;
	size_t left;
};

void PNGCBAPI ReadBytes( png_structp png, png_bytep dest, png_size_t n )
{
	PNGInput *input = static_cast<PNGInput *>( png_get_io_ptr(png) );
	if ( n > input->left )
		png_error( png, "Truncated PuzzleMaker texture" );
	std::memcpy( dest, input->data, n );
	input->data += n;
	input->left -= n;
}

// Keep longjmp inside a frame without objects requiring destruction.
bool Decode( png_structp png, png_infop info, PNGInput &input, Image &image )
{
	if ( setjmp(png_jmpbuf(png)) )
		return false;
	png_set_read_fn( png, &input, ReadBytes );
	png_set_user_limits( png, 4096, 4096 );
	png_read_info( png, info );
	image.width = png_get_image_width( png, info );
	image.height = png_get_image_height( png, info );
	const int format = png_get_color_type( png, info );
	if ( png_get_bit_depth(png,info) == 16 )
		png_set_strip_16( png );
	if ( format == PNG_COLOR_TYPE_PALETTE )
		png_set_palette_to_rgb( png );
	if ( format == PNG_COLOR_TYPE_GRAY && png_get_bit_depth(png,info) < 8 )
		png_set_expand_gray_1_2_4_to_8( png );
	if ( !(format & PNG_COLOR_MASK_COLOR) )
		png_set_gray_to_rgb( png );
	if ( png_get_valid(png,info,PNG_INFO_tRNS) )
		png_set_tRNS_to_alpha( png );
	else if ( !(format & PNG_COLOR_MASK_ALPHA) )
		png_set_add_alpha( png, 255, PNG_FILLER_AFTER );
	const int passes = png_set_interlace_handling( png );
	png_read_update_info( png, info );
	const size_t stride = size_t(image.width) * 4;
	if ( png_get_rowbytes(png,info) != stride )
		return false;
	image.rgba.resize( stride * image.height );
	for ( int pass = 0; pass < passes; ++pass )
		for ( uint32_t y = 0; y < image.height; ++y )
			png_read_row( png, image.rgba.data() + y*stride, nullptr );
	png_read_end( png, nullptr );
	return true;
}
}

bool LoadPNG( const uint8_t *data, size_t size, Image &out )
{
	if ( !data || size < 8 || png_sig_cmp(data,0,8) )
		return false;
	png_structp png = png_create_read_struct( PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr );
	if ( !png )
		return false;
	png_infop info = png_create_info_struct(png);
	Image image;
	PNGInput input = { data, size };
	bool ok = info && Decode( png, info, input, image );
	png_destroy_read_struct( &png, &info, nullptr );
	if ( ok )
		out = std::move(image);
	return ok;
}
}
#endif
