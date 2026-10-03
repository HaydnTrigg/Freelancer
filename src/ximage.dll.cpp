//
// ximage.dll - BigImage component (IBigImage / IBigImage2).
//
// Decompiled to match 052103_release_1149_Ipatch_ver1254.
// Reference source: Conquest Libs/Src/daui/bigimage.cpp (K. Baird, Digital Anvil).
// Original path: C:\work\builds\dalibs\dalibs-build\build\Src\ximage\bigimage.cpp
//
// Design Notes:
//      The BigImage class will take an arbitrary sized bitmap and break it into textures of a size the video card
// can handle. Afterward, arbitrary rectangles on this image can be drawn onto rectangles.
//      When rendering, the source rectangle on the image must be mapped to the destination rectangle, breaking
// the destination up on the boundaries of the textures. They are stored in row major order.
//
// Single translation unit. Functions are emitted in target address order.
//

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIB_MAJOR 1
#define LIB_MINOR 11

#include <DACOM.h>
#include <rendpipeline.h>
#include <TSmartPointer.h>
#include <FDump.h>

//compiler will not shut up about this... not sure why
#pragma warning(disable: 4710)	//not inlined
#include <TempStr.h>
#include <TComponent.h>
#pragma warning(default: 4710)	//not inlined

#include <vector.h>
#include <TextureCoord.h>

// ---------------------------------------------------------------------------
// Pixel formats
//
// Freelancer's PixelFormat is a 4 byte handle: a PFenum, the index into a
// static table of format descriptors. (The Conquest era PixelFormat carried a
// full DDPIXELFORMAT; that one still lives in Pixel.h, hence the different
// name PixelFormatID here.) d3d_to_pf / pf_to_d3d / "pfenum" are names found
// in rp8.dll; the other two function names are descriptive.
// ---------------------------------------------------------------------------

#define PF_NUM_D3DFORMATS	22
#define PF_NUM_DESCRIPTORS	15

// Layout of one pixel format. A color component c (0-255) is stored as ((c >> right) << left),
// like the rr/rl/rwidth members of the Conquest PixelFormat.
struct PixelFormatDesc
{
	U32		pf;						// the format this entry describes (its own index)
	U32		bits;					// bits per pixel, 0 if the format is compressed
	U32		rwidth, rmask, rl, rr;	// red:   number of bits, bit mask, left shift, right shift
	U32		gwidth, gmask, gl, gr;	// green: "
	U32		bwidth, bmask, bl, br;	// blue:  "
	U32		awidth, amask, al, ar;	// alpha: "
	bool	has_alpha;				// format carries alpha (also set for the DXT formats, which have no masks)
};

const D3DFORMAT *		get_pf_to_d3d_table(void);
PFenum					d3d_to_pf(D3DFORMAT format);
const PixelFormatDesc *	pf_to_pixel_format(PFenum pf);

class PixelFormatID
{
public:
	PFenum	pf;

	PixelFormatID(void)
	{
		pf = d3d_to_pf(D3DFMT_UNKNOWN);
	}

	PixelFormatID(const PixelFormatID &other);

	U32 bits(void) const
	{
		return pf_to_pixel_format(pf)->bits;
	}
};

// ---------------------------------------------------------------------------
// IImageSource
// ---------------------------------------------------------------------------

#define IID_IImageSource DACOM_MAKE_IID("IImageSource")

struct DACOM_NO_VTABLE IImageSource : IDAComponent
{
	DEFMETHOD(GetImage) (PixelFormatID desiredFormat, void * buffer, int bufferStride, const RECT * rect = 0) = 0;
	DEFMETHOD(GetColorTable) (U32 * numColors, U32 * packedARGB) = 0;
	DEFMETHOD(GetDimensions) (U32 & width, U32 & height) const = 0;
	DEFMETHOD(GetPreferredFormat) (PixelFormatID *preferred) = 0;
};

// ---------------------------------------------------------------------------
// ITextureLibraryA (queried from the render pipeline)
// ---------------------------------------------------------------------------

#define IID_ITextureLibraryA DACOM_MAKE_IID("ITextureLibraryA")

struct DACOM_NO_VTABLE ITextureLibraryA : IDAComponent
{
	DEFMETHOD(_reserved03)(void) = 0;
	DEFMETHOD(_reserved04)(void) = 0;
	DEFMETHOD(_reserved05)(void) = 0;
	DEFMETHOD(_reserved06)(void) = 0;
	DEFMETHOD(_reserved07)(void) = 0;
	DEFMETHOD(_reserved08)(void) = 0;
	DEFMETHOD(_reserved09)(void) = 0;
	DEFMETHOD(_reserved10)(void) = 0;
	DEFMETHOD(_reserved11)(void) = 0;
	DEFMETHOD(_reserved12)(void) = 0;
	DEFMETHOD(_reserved13)(void) = 0;
	DEFMETHOD(_reserved14)(void) = 0;
	DEFMETHOD(_reserved15)(void) = 0;
	DEFMETHOD(_reserved16)(void) = 0;
	DEFMETHOD(_reserved17)(void) = 0;
	DEFMETHOD(_reserved18)(void) = 0;
	DEFMETHOD(_reserved19)(void) = 0;
	DEFMETHOD(_reserved20)(void) = 0;
	DEFMETHOD(_reserved21)(void) = 0;
	DEFMETHOD(_reserved22)(void) = 0;
	DEFMETHOD(_reserved23)(void) = 0;
	DEFMETHOD(_reserved24)(void) = 0;
	DEFMETHOD(_reserved25)(void) = 0;
	DEFMETHOD(_reserved26)(void) = 0;
	DEFMETHOD(_reserved27)(void) = 0;
	DEFMETHOD(_reserved28)(void) = 0;
	DEFMETHOD(_reserved29)(void) = 0;
	DEFMETHOD(_reserved30)(void) = 0;
	DEFMETHOD(_reserved31)(void) = 0;
	DEFMETHOD(_reserved32)(void) = 0;
	DEFMETHOD(_reserved33)(void) = 0;
	DEFMETHOD(_reserved34)(void) = 0;
	DEFMETHOD(_reserved35)(void) = 0;
	DEFMETHOD(_reserved36)(void) = 0;
	DEFMETHOD(_reserved37)(void) = 0;
	DEFMETHOD(_reserved38)(void) = 0;
	DEFMETHOD(_reserved39)(void) = 0;
	DEFMETHOD(_reserved40)(void) = 0;
	DEFMETHOD(_reserved41)(void) = 0;
	DEFMETHOD(_reserved42)(void) = 0;
	DEFMETHOD(_reserved43)(void) = 0;

	// Finds the texture format the device will actually use for 'desired'.
	DEFMETHOD(choose_texture_format)(PixelFormatID *desired, PixelFormatID *out_format) = 0;
};

// ---------------------------------------------------------------------------
// IBigImage / IBigImage2
// ---------------------------------------------------------------------------

// Destination rectangle handed to the render callback.
struct BIGIMAGERECT
{
	float	x0, y1, x1, y0;
};

typedef void (__cdecl *BIGIMAGERENDERPROC)(U32 htexture, U32 color, BIGIMAGERECT *dst, TexCoord *uv);

// Describes the image to the IBigImage factory. It can be created from either an IImageSource object,
// or from a raw memory buffer.
struct BIGIMAGEDESC : DACOMDESC
{
	IRenderPipeline		*PIPE;		//pipe to use
	IImageSource		*SrcImage;	//iimagesource to chop up. Must be NULL if using a memory buffer.
	PixelFormatID		*DstFmt;	//destination pixel format desired for the textures
	PixelFormatID		*SrcFmt;	//source pixel format for the input bits.
	U8					*pBits;     //pointer to memory buffer. Must be NULL if using an IImageSource.
	int					Width, Height, Stride;
	BIGIMAGERENDERPROC	RenderProc;	//called for every visible tile in RenderRects()
};

#define IID_IBigImage  DACOM_MAKE_IID("IBigImage")
#define IID_IBigImage2 DACOM_MAKE_IID("IBigImage2")

struct DACOM_NO_VTABLE IBigImage : IDAComponent
{
	// ====== IBigImage methods ======
	virtual void __stdcall RenderSquare(RECT *src, Vector *pnts) = 0;
	virtual void __stdcall RenderRects(RECT *src, RECT *dst) = 0;
	virtual void __stdcall GetDimensions(U32 & width, U32 & height) const = 0;
	virtual void __stdcall SetAlpha(float a) = 0;
	virtual void __stdcall SetColor(Vector *color) = 0;
};

struct DACOM_NO_VTABLE IBigImage2 : IBigImage
{
	// ====== IBigImage2 methods ======
	virtual U32 __stdcall GetNumTextures(void) = 0;
	DEFMETHOD(GetTexture)(int index, U32 *out_htexture, RECT *out_rect) = 0;
	DEFMETHOD(UpdateTextures)(U8 *pBits, PixelFormatID *pf, U32 w, U32 h, int stride) = 0;
	DEFMETHOD(Reserved)(void *arg) = 0;
};

//
// Local functions
//

static	int		NextPowerOfTwo(int num);
static	BOOL	RECT_Normalize(RECT *r);

#define BIGIMAGE_FILE "C:\\work\\builds\\dalibs\\dalibs-build\\build\\Src\\ximage\\bigimage.cpp"

// GENERAL_WARNING / GENERAL_NOTICE with the original file name and line number.
#define BIGIMAGE_WARNING(line, reason) \
	(*FDUMP)(ErrorCode(ERR_GENERAL, SEV_WARNING), IDE_ERR_FMT "WARNING:" GENERAL_FMT, BIGIMAGE_FILE, line, reason)

#define BIGIMAGE_NOTICE(line, reason) \
	(*FDUMP)(ErrorCode(ERR_GENERAL, SEV_NOTICE), IDE_ERR_FMT "NOTICE:" GENERAL_FMT, BIGIMAGE_FILE, line, reason)

//
// Class and structure definitions
//

class BigImage : public IBigImage2
{
protected:
	BEGIN_DACOM_MAP_INBOUND(BigImage)
	DACOM_INTERFACE_ENTRY2(IID_IBigImage2, IBigImage2)
	DACOM_INTERFACE_ENTRY2(IID_IBigImage, IBigImage)
	END_DACOM_MAP()

	COMPTR<IRenderPipeline>		PIPE;		         // pipe to use
	COMPTR<ITextureLibraryA>	TEXLIB;              // texture library of the pipe
	U32							*THandles;           // texture handles. THandles[NumTextures]
	TexCoord					*vlist;              // list of uv pairs. vlist[NumTextures * 4], to handle full source rect.
	                                                 // Four per texture: topleft, topright, bottomleft, bottomright
	int							NumTextures;         // total number of textures created. NumX * NumY
	int							NumX;                // number of texture columns in image
	int							NumY;                // number of texture row in image.
	int							Width, Height;	     // of total large image, in pixels
	U32							Color;               // output vertex color
	U8							Alpha;               // output vertex alpha
	PixelFormatID				TexFmt;              // pixel format of the textures
	BIGIMAGERENDERPROC			RenderProc;          // draws a single tile
	U32							bSquareOnly;         // renderpipe requires square textures
	U32							MaxWidth, MaxHeight; // renderpipe max texture dimensions

public:
	BigImage(void)
	{
		THandles	=NULL;
		vlist		=NULL;
		Color		=0xFFFFFF;
		Alpha		=0xFF;
		NumTextures	=0;
		NumY		=0;
		NumX		=0;
		Height		=0;
		Width		=0;
		RenderProc	=NULL;
	}

//compiler will not shut up about this... not sure why
#pragma warning(disable: 4710)	//not inlined
	~BigImage(void)
	{
		if(THandles)
		{
			// Destroy the textures before freeing the buffer containing their handles. -TNB
			for (int i = 0; i < NumTextures; ++i)
			{
				if (THandles[i])
				{
					// Don't care about the return value here.
					PIPE->destroy_texture ((IRP_TEXTUREHANDLE)THandles[i]);
				}
			}
		}

		delete [] THandles;
		delete [] vlist;
	}
#pragma warning(default: 4710)	//not inlined

	// Methods required for DAAggregateComponent and DAComponent templates
	// This method is called by the factory template on the object after the descriptor checks out to be
	// of the right type. -TNB
	GENRESULT	init(BIGIMAGEDESC * desc)
	{
		GENRESULT	result;

		if(desc->size <= sizeof(BIGIMAGEDESC))
		{
			RenderProc	=desc->RenderProc;
		}

		result	=GR_GENERIC;

		if(desc->PIPE)
		{
			// Save off the render pipeline and create the textures.
			PIPE	=desc->PIPE;
			PIPE->query_device_ability(RP_A_TEXTURE_SQUARE_ONLY, &bSquareOnly);
			PIPE->query_device_ability(RP_A_TEXTURE_MAX_WIDTH, &MaxWidth);
			PIPE->query_device_ability(RP_A_TEXTURE_MAX_HEIGHT, &MaxHeight);

			if(PIPE->QueryInterface(IID_ITextureLibraryA, TEXLIB) >= GR_OK)
			{
				if(desc->SrcImage)
				{
					if(CreateTextures(desc->SrcImage, desc->DstFmt))
					{
						result	=GR_OK;
					}
				}
				else
				{
					if(CreateTextures(desc->DstFmt, desc->SrcFmt, desc->pBits, desc->Width, desc->Height, desc->Stride))
					{
						result	=GR_OK;
					}
				}
			}
		}

		// Something bad happened, so return a generic error.
		// This will cause the template to delete this object and return an error to the code that
		// tried to create one of these things.
		return	result;
	}

	// ====== IBigImage methods ======
	virtual void __stdcall RenderSquare(RECT *src, Vector *pnts)
	{
	}
	virtual void __stdcall RenderRects(RECT *src, RECT *dst);
	virtual void __stdcall GetDimensions(U32 & width, U32 & height) const
	{
		width	=Width;
		height	=Height;
	}
	virtual void __stdcall SetAlpha(float a)
	{
		Alpha	=a * 255.0f;
	}
	virtual void __stdcall SetColor(Vector *color)
	{
		Color	=D3DCOLOR_COLORVALUE(color->x, color->y, color->z, 1.0f);
	}

	// ====== IBigImage2 methods ======
	virtual U32 __stdcall GetNumTextures(void)
	{
		return	NumTextures;
	}
	DEFMETHOD(GetTexture)(int index, U32 *out_htexture, RECT *out_rect)
	{
		if(index < 0 || index >= NumTextures)
		{
			return	GR_GENERIC;
		}

		*out_htexture	=THandles[index];
		SetRect(out_rect, 0, 0, Width, Height);

		return	GR_OK;
	}
	DEFMETHOD(UpdateTextures)(U8 *pBits, PixelFormatID *pf, U32 w, U32 h, int stride);
	DEFMETHOD(Reserved)(void *arg);

private:
	BOOL	CreateTextures(IImageSource *isrc, PixelFormatID *dstpf);
	BOOL	CreateTextures(PixelFormatID *dstpf, PixelFormatID *pf, U8 *pBits, int w, int h, int stride);
	void	CalcUVExtents(const RECT &srcrect);

	// Hands a single tile to the render callback.
	// The half pixel offset lines the texels up with the pixels.
	void	RenderTile(U32 htexture, float x, float y, float w, float h, TexCoord *uv)
	{
		if(RenderProc)
		{
			BIGIMAGERECT	OutRect;

			OutRect.x0	=x - 0.5;
			OutRect.y1	=y + h - 0.5;
			OutRect.x1	=x + w - 0.5;
			OutRect.y0	=y - 0.5;

			RenderProc(htexture, Color | (Alpha << 24), &OutRect, uv);
		}
	}
};

// 0x6F81000
BOOL	BigImage::CreateTextures(IImageSource *isrc, PixelFormatID *dstpf)
{
	PixelFormatID	pf;
	U32				w, h, dbpp, sbpp;
	U8				*pBits;
	BOOL			ret;

	if(isrc->GetPreferredFormat(&pf) != GR_OK)
	{
		return	FALSE;
	}
	if(isrc->GetDimensions(w, h) != GR_OK)
	{
		return	FALSE;
	}

	dbpp	=((dstpf->bits()+7)>>3);
	sbpp	=((pf.bits()+7)>>3);
	pBits	=(U8 *)malloc(w * h * dbpp);

	//try to create in dest pixel format, if fail use preferred
	if(isrc->GetImage(*dstpf, (void *)pBits, w * dbpp, NULL) == GR_OK)
	{
		ret	=CreateTextures(dstpf, dstpf, pBits, w, h, w * dbpp);
	}
	else
	{
		free(pBits);
		pBits	=(U8 *)malloc(w * h * sbpp);

		if(isrc->GetImage(pf, (void *)pBits, w * sbpp, NULL) != GR_OK)
		{
			free(pBits);
			return	FALSE;
		}
		ret	=CreateTextures(dstpf, &pf, pBits, w, h, w * sbpp);
	}

	if(pBits)
	{
		free(pBits);
	}

	return	ret;
}

// 0x6F81180
//creation for raw bits instead of iimagesource
BOOL	BigImage::CreateTextures(PixelFormatID *dstpf, PixelFormatID *pf, U8 *pBits, int w, int h, int stride)
{
	int				BitOfs, wt, ht, i, j, bd;
	int				np2h, cur;

	i	=0;

	if(TEXLIB->choose_texture_format(dstpf, &TexFmt) < GR_OK)
	{
		return	FALSE;
	}

	NumTextures	=(w/MaxWidth + ((w % MaxWidth)? 1 : 0)) * (h/MaxHeight + ((h % MaxHeight)? 1 : 0));
	Width		=w;
	Height		=h;
	wt			=w / MaxWidth;
	ht			=h / MaxHeight;
	bd			=((pf->bits()+7)>>3);

	if(NumTextures)
	{
		vlist		=new TexCoord[NumTextures * 4];
		THandles	=new U32[NumTextures];

		memset(THandles, 0, sizeof(U32) * NumTextures);

		for(j=cur=0;j < ht;j++)
		{
			for(i=0;i < wt;i++)	//full size block here
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(PIPE->create_texture(MaxWidth, MaxHeight, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
				{
					BIGIMAGE_WARNING(377, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
					return	FALSE;
				}

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, MaxWidth, MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_WARNING(383, " failed to set texture level data ");
					PIPE->destroy_texture((IRP_TEXTUREHANDLE)THandles[cur]);
					THandles[cur]	=0;
					return	FALSE;
				}
				cur++;
			}
			if(w % MaxWidth)	//make the leftover
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(bSquareOnly)
				{
					if(PIPE->create_texture(MaxWidth, MaxHeight, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(399, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}
				else
				{
					if(PIPE->create_texture(NextPowerOfTwo(w % MaxWidth), MaxHeight, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(407, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, w % MaxWidth, MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_WARNING(415, " failed to set texture level data ");
					PIPE->destroy_texture((IRP_TEXTUREHANDLE)THandles[cur]);
					THandles[cur]	=0;
					return	FALSE;
				}
				cur++;
			}
		}

		if(h % MaxHeight)	//make the leftover w full, h pad
		{
			np2h	=NextPowerOfTwo(h % MaxHeight);

			for(i=0;i < wt;i++)
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(bSquareOnly)
				{
					if(PIPE->create_texture(MaxWidth, MaxHeight, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(438, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}
				else
				{
					if(PIPE->create_texture(MaxWidth, np2h, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(446, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, MaxWidth, h % MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_WARNING(453, " failed to set texture level data ");
					PIPE->destroy_texture((IRP_TEXTUREHANDLE)THandles[cur]);
					THandles[cur]	=0;
					return	FALSE;
				}
				cur++;
			}

			if(w % MaxWidth)	//make the leftover w pad, h pad
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(bSquareOnly)
				{
					U32	max;

					if(NextPowerOfTwo(w % MaxWidth) > np2h)
					{
						max	=NextPowerOfTwo(w % MaxWidth);
					}
					else
					{
						max	=np2h;
					}
					if(PIPE->create_texture(max, max, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(481, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}
				else
				{
					if(PIPE->create_texture(NextPowerOfTwo(w % MaxWidth), np2h, (const PFenum *)&TexFmt, 1, 0, (IRP_TEXTUREHANDLE *)&THandles[cur]) != GR_OK)
					{
						BIGIMAGE_WARNING(489, TEMPSTR("Failed to allocate %d by %d, %d bpp texture.", w, h, 16));
						return	FALSE;
					}
				}
				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, w % MaxWidth, h % MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_WARNING(495, " failed to set texture level data ");
					PIPE->destroy_texture((IRP_TEXTUREHANDLE)THandles[cur]);
					THandles[cur]	=0;
					return	FALSE;
				}
				cur++;
			}
		}
		NumX	=i + ((w % MaxWidth)? 1 : 0);
		NumY	=j + ((h % MaxHeight)? 1 : 0);
	}

	return	TRUE;
}

// 0x6F81A10
static	int	NextPowerOfTwo(int num)
{
	int	p2	=1;

	if(num & (num - 1))
	{
		while(num)
		{
			num	>>=1;
			p2	<<=1;
		}
	}
	else
	{
		while(num)
		{
			num	>>=1;
			p2	<<=1;
		}
		p2	>>=1;
	}
	return	p2;
}

// 0x6F81A40 is TempStr::TempStr(char *fmt, ...)

// 0x6F81A70
PixelFormatID::PixelFormatID(const PixelFormatID &other)
{
	pf	=other.pf;
}

// 0x6F81A80
//refreshes the texture contents from raw bits. The image must have the same dimensions as the bigimage.
GENRESULT	__stdcall	BigImage::UpdateTextures(U8 *pBits, PixelFormatID *pf, U32 w, U32 h, int stride)
{
	int				BitOfs, wt, ht, i, j, bd;
	int				cur;

	i	=0;

	if(w != (U32)Width || h != (U32)Height)
	{
		return	GR_INVALID_PARMS;
	}
	if(!pBits || !pf)
	{
		return	GR_INVALID_PARMS;
	}

	wt			=w / MaxWidth;
	ht			=h / MaxHeight;
	bd			=((pf->bits()+7)>>3);

	if(NumTextures)
	{
		for(j=cur=0;j < ht;j++)
		{
			for(i=0;i < wt;i++)	//full size block here
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, MaxWidth, MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_NOTICE(542, " failed to set texture level data ");
					return	GR_GENERIC;
				}
				cur++;
			}
			if(w % MaxWidth)	//the leftover
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, w % MaxWidth, MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_NOTICE(555, " failed to set texture level data ");
					return	GR_GENERIC;
				}
				cur++;
			}
		}

		if(h % MaxHeight)	//the leftover w full, h pad
		{
			for(i=0;i < wt;i++)
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, MaxWidth, h % MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_NOTICE(574, " failed to set texture level data ");
					return	GR_GENERIC;
				}
				cur++;
			}

			if(w % MaxWidth)	//the leftover w pad, h pad
			{
				BitOfs	=(i*MaxWidth*bd)+(j*MaxHeight*stride);

				if(PIPE->set_texture_level_data((IRP_TEXTUREHANDLE)THandles[cur], 0, w % MaxWidth, h % MaxHeight, stride, (const PFenum *)pf, pBits+BitOfs, NULL, NULL) != GR_OK)
				{
					BIGIMAGE_NOTICE(588, " failed to set texture level data ");
					return	GR_GENERIC;
				}
			}
		}
	}

	return	GR_OK;
}

// 0x6F81DE0
GENRESULT	__stdcall	BigImage::Reserved(void *arg)
{
	return	GR_NOT_IMPLEMENTED;
}

// 0x6F81DF0
void	BigImage::CalcUVExtents(const RECT	&srcrect)
{
	// Set the uv coordinates of all the vertices in the vertex list for this image.

	U32		i, j, np2w, np2h;
	float	leftu, rightu, topv, bottomv;

	// For each column of textures...
	for(i=0;i < (U32)NumX;i++)
	{
		// If the left side of the source rectangle is on or to the left of this column AND
		// the right side of the source rectangle is on or to the right of this column, i.e. if the
		// source rectangle intersects this column...
		if((srcrect.left / MaxWidth) <=i && (srcrect.right / MaxWidth) >=i)
		{
			// Calculate the width of this column of textures.
			// If this column is not the last, it must be the maximum size...
			if(i < (U32)NumX-1)	//middles are always MaxWidth
			{
				np2w	=MaxWidth;
			}
			// else we are on the last column. If the total image width is not an even multiple of the max
			// texture width, the last column's size is the remainder.
			else if(Width % MaxWidth)
			{
				np2w	=(Width % MaxWidth);
			}
			// else the last column is the maximum width.
			else
			{
				np2w	=MaxWidth;
			}

			// If the left side of the source rectangle lies in this column, the u value for the left side of
			// the current square will be set according to where the source rectangle lies in this texture.
			// Otherwise, it will be set to the left side of the texture.
			if((srcrect.left / MaxWidth) == i)
			{
				leftu	=(float)(srcrect.left % MaxWidth) / (float)np2w;
			}
			else
			{
				leftu	=0.0f;
			}

			// If the right side of the source rectangle lies in this row, the u value for the right side of the
			// current square will be set according to where the source rectangle lies in this texture.
			// Otherwise, it will be set to the right side of the texture.
			if((srcrect.right / MaxWidth) == i)
			{
				rightu	=(float)(srcrect.right % MaxWidth) / (float)np2w;
			}
			else
			{
				rightu	=1.0f;
			}

			// For each row in this column...
			for(j=0;j < (U32)NumY;j++)
			{
				// The 4 uv pairs for this portion are indexed in vlist[] in row major order.
				// Get the index to the first one
				int	vidx	=4*(i+j*NumX);

				// If the top of the source rectangle is on or above this row AND
				// the bottom of the source rectangle is on or below this row, i.e. if the
				// source rectangle intersects this row...
				if((srcrect.top / MaxHeight) <=j && (srcrect.bottom / MaxHeight) >=j)
				{
					// Calculate the height of this row of textures.
					// If this row is not the last, it must be the maximum size...
					if(j < (U32)NumY-1)	//middles are always MaxHeight
					{
						np2h	=MaxHeight;
					}
					// else we are on the last row. If the total image height is not an even multiple of the max
					// texture height, the last row's size is the remainder.
					else if(Height % MaxHeight)
					{
						np2h	=(Height % MaxHeight);
					}
					// else the last row is the maximum height.
					else
					{
						np2h	=MaxHeight;
					}

					// If the top side of the source rectangle lies in this row, the v value for the top side of the
					// current square will be set according to where the source rectangle lies in this texture.
					// Otherwise, it will be set to the top side of the texture.
					if((srcrect.top / MaxHeight) == j)
					{
						topv	=(float)(srcrect.top % MaxHeight) / (float)np2h;
					}
					else
					{
						topv	=0.0f;
					}

					// If the bottom side of the source rectangle lies in this row, the v value for the bottom side of the
					// current square will be set according to where the source rectangle lies in this texture.
					// Otherwise, it will be set to the bottom side of the texture.
					if((srcrect.bottom / MaxHeight) == j)
					{
						bottomv	=(float)(srcrect.bottom % MaxHeight) / (float)np2h;
					}
					else
					{
						bottomv	=1.0f;
					}

					// Store the u and v values into the 4 uv pairs for this square.
					vlist[vidx + 0].u	=leftu;
					vlist[vidx + 0].v	=topv;
					vlist[vidx + 1].u	=rightu;
					vlist[vidx + 1].v	=topv;
					vlist[vidx + 2].u	=leftu;
					vlist[vidx + 2].v	=bottomv;
					vlist[vidx + 3].u	=rightu;
					vlist[vidx + 3].v	=bottomv;
				}
				// The source rectangle does not intersect this row. Set the v coordinates for this row to zero
				// and the u coordinates for this column to their correct values.
				else
				{
					vlist[vidx + 0].u	=leftu;
					vlist[vidx + 1].u	=rightu;
					vlist[vidx + 2].u	=leftu;
					vlist[vidx + 3].u	=rightu;
					for(int k=0;k < 4;k++)
					{
						vlist[vidx + k].v	=0.0f;
					}
				}
			}
		}
		// The source rectangle does not intersect this column. Set the uv coordinates for all the
		// squares in this column to 0.
		else
		{
			for(j=0;j < (U32)NumY;j++)
			{
				for(int k=0;k < 4;k++)
				{
					vlist[4*(i+j*NumX) + k].u	=0.0f;
					vlist[4*(i+j*NumX) + k].v	=0.0f;
				}
			}
		}
	}
}

// 0x6F82060
void	__stdcall	BigImage::RenderRects(RECT *src, RECT *dst)
{
	static	U16	vrt_index[6]	={ 0, 1, 2, 1, 3, 2 };
	int			i, j;
	float		LastX, LastY;
	RECT		srcrect;

	// If a source rectangle is not provided, use the full source image rectangle.
	if(src)
	{
		srcrect	=*src;

		if(!RECT_Normalize(&srcrect))
		{
			srcrect.right	=Width;
			srcrect.bottom	=Height;
			srcrect.top		=0;
			srcrect.left	=0;
		}
	}
	else
	{
		srcrect.right	=Width;
		srcrect.bottom	=Height;
		srcrect.top		=0;
		srcrect.left	=0;
	}

	// Fill out the UV coordinates for each of the tiles. Tiles that do not intersect the source rectangle
	// are set to (0,0).
	CalcUVExtents(srcrect);

	// An empty source rectangle has nothing to draw (and no scale).
	if(!(srcrect.right - srcrect.left) || !(srcrect.bottom - srcrect.top))
	{
		return;
	}

	// The easiest way to think about this is as a series of coordinate changes.
	// The coordinate systems in use are:
	// 1) Source image coordinates: 0-Width, 0-Height
	// 2) Tile coordinates: 0-NumX, 0-NumY
	// 3) Destination Coordinates: dst->left - dst->right, dst->top - dst->bottom
	// 4) Source rectangle coordinates: srcrect.left - srcrect.right, srcrect.top - srcrect.bottom
	// The scales from source image coordinates to destination coordinates is:
	//    Xscale => (dst->right - dst->left)/(srcrect.right - srcrect.left);
	//    Yscale => (dst->bottom - dst->top)/(srcrect.bottom - srcrect.top);
	// Given a coordinate in source image space, the destination coordinate is:
	//    Xdest = (Xsrc - srcrect.left) * Xscale + dst->left;
	//    Ydest = (Ysrc - srcrect.top) * Yscale + dst->top;
	// The size of each drawn tile in source image space can be had by taking each drawn tile's U or V span
	// and using it as a scale for the source tile in destination space, which is simply Xscale or Yscale times
	// MaxWidth or (Width%MaxWidth), and MaxHeight or (Height%MaxHeight), respectively.

	LastX	=dst->left;

	float	Xscale	=(float)(dst->right - dst->left)/(float)(srcrect.right - srcrect.left);
	float	Yscale	=(float)(dst->bottom - dst->top)/(float)(srcrect.bottom - srcrect.top);

	for(i=0;i < NumX;i++)
	{
		// The U coordinates are normalized, so the U distance of this tile can be used as a general
		// ratio of the width of the intersection of the source rectangle with this source tile to the width
		// of this source tile. Using ratios from there, we can calculate the coorsponding with of this tile
		// in the destination rect.

		LastY	=dst->top;

		float	columnScale	=vlist[4*i+1].u - vlist[4*i].u;
		float	tileWidth;

		if(i == (NumX -1) && (Width % MaxWidth))
		{
			tileWidth = (float)(Width % MaxWidth) * Xscale;
		}
		else
		{
			tileWidth = MaxWidth * Xscale;
		}
		tileWidth *= columnScale;

		for(j=0;j < NumY;j++)
		{
			int		vidx	=4*(i+j*NumX);
			float	rowScale =    vlist[vidx+2].v - vlist[vidx].v;
			float   tileHeight;

			if(j == (NumY -1) && (Height % MaxHeight))
			{
				tileHeight = (float)(Height % MaxHeight) * Yscale;
			}
			else
			{
				tileHeight = MaxHeight * Yscale;
			}
			tileHeight *= rowScale;

			// If this tile intersected the source rectangle...
			if(columnScale != 0.0f)
			{
				// Hand the tile to whoever is drawing it, using the width and height calculated for it.
				RenderTile(THandles[(i+j*NumX)], LastX, LastY, tileWidth, tileHeight, vlist+(vidx));

				// Do the next row.
				LastY	+= tileHeight;
			}
		}

		// Do the next column
		LastX	+= tileWidth;
	}
}

// 0x6F822D0
//returns false if the rect is empty
static	BOOL	RECT_Normalize(RECT *r)
{
	int	i;

	if(!(r->right - r->left) || !(r->bottom - r->top))
	{
		return	FALSE;
	}
	if((r->right - r->left) < 0)
	{
		i			=r->left;
		r->left		=r->right;
		r->right	=i;
	}
	if((r->bottom - r->top) <= 0)
	{
		i			=r->top;
		r->top		=r->bottom;
		r->bottom	=i;
	}

	return	TRUE;
}

// 0x6F82320
void	bigimage_startup(void)
{
	ICOManager			*DACOM	=DACOM_Acquire();
	IComponentFactory	*server;

	server	=new DAComponentFactory<DAComponent<BigImage>,BIGIMAGEDESC>("BigImage");

	DACOM->RegisterComponent(server, "BigImage", DACOM_LOW_PRIORITY);

	server->Release();
}

// 0x6F828D0
BOOL	WINAPI	DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
	switch(fdwReason)
	{
	case	DLL_PROCESS_ATTACH:
		bigimage_startup();
		break;
	}

	return	TRUE;
}

// ---------------------------------------------------------------------------
// Pixel format tables (statically linked pixel format library)
//
// Not part of bigimage.cpp: this is Src\RenderPipeline\RPUL\Pixel.cpp of the
// RPUL library. rp8.dll, shading.dll, flmaterials.dll, deformable2.dll and
// Freelancer.exe link the same two tables; rp8.dll also keeps the file name
// and the reverse lookup, pf_to_d3d(), which calls the index a "pfenum".
//
// An object of its own in the original, built with the same compiler as
// bigimage.cpp but without /G6: pf_to_pixel_format scales the index with a
// chain of lea (/G6: imul) and the loop of d3d_to_pf is not
// padded to a 16 byte boundary (/G6 pads it). Neither can be had in this /G6
// translation unit, with or without #pragma optimize.
// ---------------------------------------------------------------------------

// The D3DFORMAT of every pixel format. A PixelFormatID is an index into this table.
//  0 -  8	the uncompressed formats
//  9		unused, ends the uncompressed formats
// 10 - 14	the DXT compressed formats
// 15 - 21	Digital Anvil's own FOURCCs (PF_4CC_DAOP ... PF_4CC_DAA8 in Pixel.h); these have no descriptor
static	D3DFORMAT	pf_to_d3d_table[PF_NUM_D3DFORMATS]	=
{
	D3DFMT_UNKNOWN,
	D3DFMT_P8,
	D3DFMT_R8G8B8,
	D3DFMT_R5G6B5,
	D3DFMT_X1R5G5B5,
	D3DFMT_A4R4G4B4,
	D3DFMT_A1R5G5B5,
	D3DFMT_A8R8G8B8,
	D3DFMT_X8R8G8B8,
	D3DFMT_UNKNOWN,
	D3DFMT_DXT1,
	D3DFMT_DXT2,
	D3DFMT_DXT3,
	D3DFMT_DXT4,
	D3DFMT_DXT5,
	(D3DFORMAT)MAKEFOURCC('D','A','O','P'),
	(D3DFORMAT)MAKEFOURCC('D','A','O','T'),
	(D3DFORMAT)MAKEFOURCC('D','A','A','A'),
	(D3DFORMAT)MAKEFOURCC('D','A','A','L'),
	(D3DFORMAT)MAKEFOURCC('D','A','A','1'),
	(D3DFORMAT)MAKEFOURCC('D','A','A','4'),
	(D3DFORMAT)MAKEFOURCC('D','A','A','8'),
};

// The descriptors of the formats 0 - 14, in the order of pf_to_d3d_table.
static	PixelFormatDesc	pf_to_pixel_format_table[PF_NUM_DESCRIPTORS]	=
{
//	 pf  bits   red                      green                    blue                     alpha                    has_alpha
	{  0,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    false },	// D3DFMT_UNKNOWN
	{  1,  8,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    false },	// D3DFMT_P8
	{  2, 24,   8, 0x00FF0000, 16, 0,    8, 0x0000FF00,  8, 0,    8, 0x000000FF,  0, 0,    0, 0x00000000,  0, 0,    false },	// D3DFMT_R8G8B8
	{  3, 16,   5, 0x0000F800, 11, 3,    6, 0x000007E0,  5, 2,    5, 0x0000001F,  0, 3,    0, 0x00000000,  0, 0,    false },	// D3DFMT_R5G6B5
	{  4, 16,   5, 0x00007C00, 10, 3,    5, 0x000003E0,  5, 3,    5, 0x0000001F,  0, 3,    0, 0x00000000,  0, 0,    false },	// D3DFMT_X1R5G5B5
	{  5, 16,   4, 0x00000F00,  8, 4,    4, 0x000000F0,  4, 4,    4, 0x0000000F,  0, 4,    4, 0x0000F000, 12, 4,    true  },	// D3DFMT_A4R4G4B4
	{  6, 16,   5, 0x00007C00, 10, 3,    5, 0x000003E0,  5, 3,    5, 0x0000001F,  0, 3,    1, 0x00008000, 15, 7,    true  },	// D3DFMT_A1R5G5B5
	{  7, 32,   8, 0x00FF0000, 16, 0,    8, 0x0000FF00,  8, 0,    8, 0x000000FF,  0, 0,    8, 0xFF000000, 24, 0,    true  },	// D3DFMT_A8R8G8B8
	{  8, 32,   8, 0x00FF0000, 16, 0,    8, 0x0000FF00,  8, 0,    8, 0x000000FF,  0, 0,    0, 0x00000000,  0, 0,    false },	// D3DFMT_X8R8G8B8
	{  9,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    false },	// unused
	{ 10,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    1, 0x00000000,  0, 0,    true  },	// D3DFMT_DXT1
	{ 11,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    true  },	// D3DFMT_DXT2
	{ 12,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    true  },	// D3DFMT_DXT3
	{ 13,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    true  },	// D3DFMT_DXT4
	{ 14,  0,   0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    0, 0x00000000,  0, 0,    true  },	// D3DFMT_DXT5
};

// 0x6F828F0
const D3DFORMAT *	get_pf_to_d3d_table(void)
{
	return	pf_to_d3d_table;
}

// 0x6F82900
PFenum	d3d_to_pf(D3DFORMAT format)
{
	const D3DFORMAT	*formats	=get_pf_to_d3d_table();

	for(int i=0;i < PF_NUM_D3DFORMATS;i++)
	{
		if(formats[i] == format)
		{
			return	(PFenum)i;
		}
	}

	return	(PFenum)0;
}

// 0x6F82920
const PixelFormatDesc *	pf_to_pixel_format(PFenum pf)
{
	if(pf > PF_NUM_DESCRIPTORS - 1)
	{
		return	&pf_to_pixel_format_table[0];
	}

	return	&pf_to_pixel_format_table[pf];
}

// ---------------------------------------------------------------------------
// C runtime (startup code and import thunks pulled in from msvcrt.lib)
//
// None of this is Digital Anvil code. It is what the linker took out of the
// MSVC 6.0 msvcrt.lib to complete the DLL, reproduced here so that the tail
// of .text (0x6F82940 - 0x6F82AE0) has a counterpart:
//
//	- the jump thunks of the msvcrt.dll functions that are called without
//	  __declspec(dllimport): operator new/delete, _purecall, _ftol, _initterm
//	- _chkstk, the stack probe (chkstk.asm)
//	- _CRT_INIT and _DllMainCRTStartup, the DLL entry point (crtdll.c)
//
// The thunks and _chkstk are assembly in the original, hence the naked
// functions. crtdll.c was compiled for size (/O1), without /G6 and by the
// stock VC6 code generator (c2.dll 12.00.x) when msvcrt.lib was built. As an
// object of its own, built that way, _CRT_INIT and _DllMainCRTStartup come
// out identical. In this file (/O2 /G6, Processor Pack code generator
// 13.00.9044) they can not:
//	- /G6 moves one compare up in each of the two functions
//	- the newer code generator enters the onexit loop of _CRT_INIT with a
//	  jump to the test at its bottom (the old one tests at the top) and
//	  loads the constant 1 with "xor eax,eax / inc eax" (old: "push 1 /
//	  pop eax")
// ---------------------------------------------------------------------------

extern "C"
{

typedef void (__cdecl *_PVFV)(void);

// Import address table entries of msvcrt.dll. The decorated names of the two
// C++ imports (__imp_??2@YAPAXI@Z, __imp_??3@YAXPAX@Z) can not be spelled in
// source, so those two go by a made up name.
extern void *	(__cdecl *_imp__operator_new)(size_t);
extern void		(__cdecl *_imp__operator_delete)(void *);
extern int		(__cdecl *_imp___purecall)(void);
extern void		(__cdecl *_imp___ftol)(void);
extern void		(__cdecl *_imp___initterm)(_PVFV *, _PVFV *);
extern int *	_imp___adjust_fdiv;

void __cdecl	_chkstk(void);
int __cdecl		_purecall(void);
void __cdecl	_ftol(void);
void __cdecl	_initterm(_PVFV *, _PVFV *);

}

// 0x6F82940
__declspec(naked) void * __cdecl operator new(size_t)
{
	__asm	jmp		dword ptr [_imp__operator_new]
}

#define _PAGESIZE_	0x1000

// 0x6F82950
// _chkstk - check stack upon procedure entry
// entry: eax = size of the local frame, exit: esp = new stack pointer.
__declspec(naked) void __cdecl _chkstk(void)
{
	__asm
	{
		push	ecx						; save ecx
		cmp		eax, _PAGESIZE_			; more than one page requested?
		lea		ecx, [esp] + 8			; compute new stack pointer in ecx, correct for return address and saved ecx
		jb		short lastpage			; no

probepages:
		sub		ecx, _PAGESIZE_			; yes, move down a page
		sub		eax, _PAGESIZE_			; adjust request and...
		test	dword ptr [ecx], eax	; ...probe it
		cmp		eax, _PAGESIZE_			; more than one page requested?
		jae		short probepages		; yes

lastpage:
		sub		ecx, eax				; move stack down by eax
		mov		eax, esp				; save current tos and do a...
		test	dword ptr [ecx], eax	; ...probe in case a page was crossed
		mov		esp, ecx				; set the new stack pointer
		mov		ecx, dword ptr [eax]	; recover ecx
		mov		eax, dword ptr [eax + 4]	; recover return address
		push	eax						; prepare return address
		ret
	}
}

// 0x6F82980
__declspec(naked) void __cdecl operator delete(void *)
{
	__asm	jmp		dword ptr [_imp__operator_delete]
}

// 0x6F82986
__declspec(naked) int __cdecl _purecall(void)
{
	__asm	jmp		dword ptr [_imp___purecall]
}

// 0x6F8298C
__declspec(naked) void __cdecl _ftol(void)
{
	__asm	jmp		dword ptr [_imp___ftol]
}

extern "C"
{

// pointers to the initialization section of the C++ initializers
extern _PVFV	__xc_a[], __xc_z[];

// flag set iff _CRT_INIT was called with DLL_PROCESS_ATTACH
static int		__proc_attached = 0;

// local copy of the Pentium FDIV adjustment flag
extern int		_adjust_fdiv;

// Beginning and end of the table of function pointers manipulated by _onexit()/atexit().
// Pointing them at a malloc-ed block marks this module as a DLL.
extern _PVFV	*__onexitbegin;
extern _PVFV	*__onexitend;

// Optional hook that sees every notification before (attach) / after (detach) the runtime does.
BOOL (WINAPI *_pRawDllMain)(HANDLE, DWORD, LPVOID);

BOOL WINAPI	_CRT_INIT(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved);
BOOL WINAPI	_DllMainCRTStartup(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved);

}

// crtdll.c was compiled for size (/O1); this is the closest this translation unit can get to that
// (same code as /O1 /G6 would give; no other letter of #pragma optimize gets any closer).
#pragma optimize("s", on)

// 0x6F82992
// C++ initialization / termination of the DLL.
BOOL WINAPI _CRT_INIT(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved)
{
	// A process detach must have been preceded by a (successful) process attach.
	if ( dwReason == DLL_PROCESS_DETACH ) {
		if ( __proc_attached > 0 )
			__proc_attached--;
		else
			return FALSE;
	}

	// Set the local copy of the Pentium FDIV adjustment flag
	_adjust_fdiv = * _imp___adjust_fdiv;

	if ( dwReason == DLL_PROCESS_ATTACH ) {

		// create the onexit table. Failing that fails the load of the DLL.
		if ( (__onexitbegin = (_PVFV *)malloc(32 * sizeof(_PVFV))) == NULL )
			return FALSE;

		*(__onexitbegin) = (_PVFV) NULL;

		__onexitend = __onexitbegin;

		// Invoke C++ constructors
		_initterm(__xc_a,__xc_z);

		__proc_attached++;

	}
	else if ( dwReason == DLL_PROCESS_DETACH ) {

		// do the _onexit/atexit() terminators, last one first
		if (__onexitbegin) {
			_PVFV * pfend = __onexitend;

			while ( -- pfend >= __onexitbegin )
				// call thru the table entries that are not NULL
				if ( *pfend != NULL )
					(**pfend)();

			free(__onexitbegin);

			__onexitbegin = NULL;
		}
	}

	return TRUE;
}

// 0x6F82A3D
// Entry point of the DLL: runs the C runtime initialization around the user's DllMain.
BOOL WINAPI _DllMainCRTStartup(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved)
{
	BOOL retcode = TRUE;

	// A process detach must have been preceded by a process attach.
	if ( (dwReason == DLL_PROCESS_DETACH) && (__proc_attached == 0) )
		return FALSE;

	if ( dwReason == DLL_PROCESS_ATTACH || dwReason == DLL_THREAD_ATTACH )
	{
		if ( _pRawDllMain )
			retcode = (*_pRawDllMain)(hDllHandle, dwReason, lpreserved);

		if ( retcode )
			retcode = _CRT_INIT(hDllHandle, dwReason, lpreserved);

		if ( !retcode )
			return FALSE;
	}

	retcode = DllMain((HINSTANCE)hDllHandle, dwReason, lpreserved);

	// DllMain refused the process attach: clean up the runtime again by imitating a
	// process detach (this also clears __proc_attached, so the real one does nothing).
	if ( (dwReason == DLL_PROCESS_ATTACH) && !retcode )
		_CRT_INIT(hDllHandle, DLL_PROCESS_DETACH, lpreserved);

	if ( (dwReason == DLL_PROCESS_DETACH) ||
		 (dwReason == DLL_THREAD_DETACH) )
	{
		if ( _CRT_INIT(hDllHandle, dwReason, lpreserved) == FALSE )
			retcode = FALSE ;

		if ( retcode && _pRawDllMain )
			retcode = (*_pRawDllMain)(hDllHandle, dwReason, lpreserved);
	}

	return retcode ;
}

#pragma optimize("", on)

// 0x6F82ADA
__declspec(naked) void __cdecl _initterm(_PVFV *, _PVFV *)
{
	__asm	jmp		dword ptr [_imp___initterm]
}
