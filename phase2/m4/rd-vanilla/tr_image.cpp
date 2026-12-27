/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// tr_image.c

#include "../server/exe_headers.h"

#include "tr_local.h"
#include "../rd-common/tr_common.h"
#include <png.h>
#include <map>
#ifdef __3DS__
#include "../source/jk_loadprof.h" /* M5B37 LOADPROF */
#endif

static byte			 s_intensitytable[256];
static unsigned char s_gammatable[256];

int		gl_filter_min = GL_LINEAR_MIPMAP_NEAREST;
int		gl_filter_max = GL_LINEAR;

#define FILE_HASH_SIZE		1024	// actually, the shader code needs this (from another module, great).
//static	image_t*		hashTable[FILE_HASH_SIZE];

/*
** R_GammaCorrect
*/
void R_GammaCorrect( byte *buffer, int bufSize ) {
	int i;

	for ( i = 0; i < bufSize; i++ ) {
		buffer[i] = s_gammatable[buffer[i]];
	}
}

typedef struct {
	const char *name;
	int	minimize, maximize;
} textureMode_t;

textureMode_t modes[] = {
	{"GL_NEAREST", GL_NEAREST, GL_NEAREST},
	{"GL_LINEAR", GL_LINEAR, GL_LINEAR},
	{"GL_NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST, GL_NEAREST},
	{"GL_LINEAR_MIPMAP_NEAREST", GL_LINEAR_MIPMAP_NEAREST, GL_LINEAR},
	{"GL_NEAREST_MIPMAP_LINEAR", GL_NEAREST_MIPMAP_LINEAR, GL_NEAREST},
	{"GL_LINEAR_MIPMAP_LINEAR", GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR}
};

static const size_t numTextureModes = ARRAY_LEN(modes);

/*
================
return a hash value for the filename
================
*/
long generateHashValue( const char *fname ) {
	int		i;
	long	hash;
	char	letter;

	hash = 0;
	i = 0;
	while (fname[i] != '\0') {
		letter = tolower(fname[i]);
		if (letter =='.') break;				// don't include extension
		if (letter =='\\') letter = '/';		// damn path names
		hash+=(long)(letter)*(i+119);
		i++;
	}
	hash &= (FILE_HASH_SIZE-1);
	return hash;
}

// makeup a nice clean, consistant name to query for and file under, for map<> usage...
//
char *GenerateImageMappingName( const char *name )
{
	static char sName[MAX_QPATH];
	int		i=0;
	char	letter;

	while (name[i] != '\0' && i<MAX_QPATH-1)
	{
		letter = tolower(name[i]);
		if (letter =='.') break;				// don't include extension
		if (letter =='\\') letter = '/';		// damn path names
		sName[i++] = letter;
	}
	sName[i]=0;

	return &sName[0];
}

/*
===============
GL_TextureMode
===============
*/
void GL_TextureMode( const char *string ) {
	size_t	i;
	image_t	*glt;

	for ( i = 0; i < numTextureModes ; i++ ) {
		if ( !Q_stricmp( modes[i].name, string ) ) {
			break;
		}
	}

	if ( i == numTextureModes ) {
		ri.Printf (PRINT_ALL, "bad filter name\n");
		for ( i = 0; i < numTextureModes ; i++ ) {
			ri.Printf( PRINT_ALL, "%s\n", modes[i].name);
		}
		return;
	}

	gl_filter_min = modes[i].minimize;
	gl_filter_max = modes[i].maximize;

	// If the level they requested is less than possible, set the max possible...
	if ( r_ext_texture_filter_anisotropic->value > glConfig.maxTextureFilterAnisotropy )
	{
		ri.Cvar_SetValue( "r_ext_texture_filter_anisotropic", glConfig.maxTextureFilterAnisotropy );
	}

	// change all the existing mipmap texture objects
//	int iNumImages =
	   				 R_Images_StartIteration();
	while ( (glt   = R_Images_GetNextIteration()) != NULL)
	{
		if ( glt->mipmap ) {
			GL_Bind (glt);
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);

			if(glConfig.maxTextureFilterAnisotropy>0) {
				if(r_ext_texture_filter_anisotropic->integer>1) {
					qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, r_ext_texture_filter_anisotropic->value);
				} else {
					qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 1.0f);
				}
			}
		}
	}
}

static float R_BytesPerTex (int format)
{
	switch ( format ) {
	case 1:
		//"I    "
		return 1;
		break;
	case 2:
		//"IA   "
		return 2;
		break;
	case 3:
		//"RGB  "
		return glConfig.colorBits/8.0f;
		break;
	case 4:
		//"RGBA "
		return glConfig.colorBits/8.0f;
		break;

	case GL_RGBA4:
		//"RGBA4"
		return 2;
		break;
	case GL_RGB5:
		//"RGB5 "
		return 2;
		break;

	case GL_RGBA8:
		//"RGBA8"
		return 4;
		break;
	case GL_RGB8:
		//"RGB8"
		return 4;
		break;

	case GL_RGB4_S3TC:
		//"S3TC "
		return 0.33333f;
		break;
	case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
		//"DXT1 "
		return 0.33333f;
		break;
	case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
		//"DXT5 "
		return 1;
		break;
	default:
		//"???? "
		return 4;
	}
}

/*
===============
R_SumOfUsedImages
===============
*/
float R_SumOfUsedImages( qboolean bUseFormat )
{
	int	total = 0;
	image_t *pImage;

	   				  R_Images_StartIteration();
	while ( (pImage = R_Images_GetNextIteration()) != NULL)
	{
		if ( pImage->frameUsed == tr.frameCount- 1 ) {//it has already been advanced for the next frame, so...
			if (bUseFormat)
			{
				float  bytePerTex = R_BytesPerTex (pImage->internalFormat);
				total += bytePerTex * (pImage->width * pImage->height);
			}
			else
			{
				total += pImage->width * pImage->height;
			}
		}
	}

	return total;
}

/*
===============
R_ImageList_f
===============
*/
void R_ImageList_f( void ) {
	int		i=0;
	image_t	*image;
	int		texels = 0;
//	int		totalFileSizeK = 0;
	float	texBytes = 0.0f;
	const char *yesno[] = {"no ", "yes"};

	ri.Printf (PRINT_ALL, "\n      -w-- -h-- -fsK- -mm- -if- wrap --name-------\n");

	int iNumImages = R_Images_StartIteration();
	while ( (image = R_Images_GetNextIteration()) != NULL)
	{
		texels   += image->width*image->height;
		texBytes += image->width*image->height * R_BytesPerTex (image->internalFormat);
//		totalFileSizeK += (image->imgfileSize+1023)/1024;
		//ri.Printf (PRINT_ALL,  "%4i: %4i %4i %5i  %s ",
		//	i, image->width, image->height,(image->fileSize+1023)/1024, yesno[image->mipmap] );
		ri.Printf (PRINT_ALL,  "%4i: %4i %4i  %s ",
			i, image->width, image->height,yesno[image->mipmap] );

		switch ( image->internalFormat ) {
		case 1:
			ri.Printf( PRINT_ALL, "I    " );
			break;
		case 2:
			ri.Printf( PRINT_ALL, "IA   " );
			break;
		case 3:
			ri.Printf( PRINT_ALL, "RGB  " );
			break;
		case 4:
			ri.Printf( PRINT_ALL, "RGBA " );
			break;
		case GL_RGBA8:
			ri.Printf( PRINT_ALL, "RGBA8" );
			break;
		case GL_RGB8:
			ri.Printf( PRINT_ALL, "RGB8 " );
			break;
		case GL_RGB4_S3TC:
			ri.Printf( PRINT_ALL, "S3TC " );
			break;
		case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
			ri.Printf( PRINT_ALL, "DXT1 " );
			break;
		case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
			ri.Printf( PRINT_ALL, "DXT5 " );
			break;
		case GL_RGBA4:
			ri.Printf( PRINT_ALL, "RGBA4" );
			break;
		case GL_RGB5:
			ri.Printf( PRINT_ALL, "RGB5 " );
			break;
		default:
			ri.Printf( PRINT_ALL, "???? " );
		}

		switch ( image->wrapClampMode ) {
		case GL_REPEAT:
			ri.Printf( PRINT_ALL, "rept " );
			break;
		case GL_CLAMP:
			ri.Printf( PRINT_ALL, "clmp " );
			break;
		case GL_CLAMP_TO_EDGE:
			ri.Printf( PRINT_ALL, "clpE " );
			break;
		default:
			ri.Printf( PRINT_ALL, "%4i ", image->wrapClampMode );
			break;
		}

		ri.Printf( PRINT_ALL, "%s\n", image->imgName );
		i++;
	}
	ri.Printf (PRINT_ALL, " ---------\n");
	ri.Printf (PRINT_ALL, "      -w-- -h-- -mm- -if- wrap --name-------\n");
	ri.Printf (PRINT_ALL, " %i total texels (not including mipmaps)\n", texels );
//	ri.Printf (PRINT_ALL, " %iMB total filesize\n", (totalFileSizeK+1023)/1024 );
	ri.Printf (PRINT_ALL, " %.2fMB total texture mem (not including mipmaps)\n", texBytes/1048576.0f );
	ri.Printf (PRINT_ALL, " %i total images\n\n", iNumImages );
}

//=======================================================================


/*
================
R_LightScaleTexture

Scale up the pixel values in a texture to increase the
lighting range
================
*/
static void R_LightScaleTexture (unsigned *in, int inwidth, int inheight, qboolean only_gamma )
{
	if ( only_gamma )
	{
		if ( !glConfig.deviceSupportsGamma )
		{
			int		i, c;
			byte	*p;

			p = (byte *)in;

			c = inwidth*inheight;
			for (i=0 ; i<c ; i++, p+=4)
			{
				p[0] = s_gammatable[p[0]];
				p[1] = s_gammatable[p[1]];
				p[2] = s_gammatable[p[2]];
			}
		}
	}
	else
	{
		int		i, c;
		byte	*p;

		p = (byte *)in;

		c = inwidth*inheight;

		if ( glConfig.deviceSupportsGamma )
		{
			for (i=0 ; i<c ; i++, p+=4)
			{
				p[0] = s_intensitytable[p[0]];
				p[1] = s_intensitytable[p[1]];
				p[2] = s_intensitytable[p[2]];
			}
		}
		else
		{
			for (i=0 ; i<c ; i++, p+=4)
			{
				p[0] = s_gammatable[s_intensitytable[p[0]]];
				p[1] = s_gammatable[s_intensitytable[p[1]]];
				p[2] = s_gammatable[s_intensitytable[p[2]]];
			}
		}
	}
}


/*
================
R_MipMap2

Uses temp mem, but then copies back to input, quartering the size of the texture
Proper linear filter
================
*/
static void R_MipMap2( unsigned *in, int inWidth, int inHeight ) {
	int			i, j, k;
	byte		*outpix;
	int			inWidthMask, inHeightMask;
	int			total;
	int			outWidth, outHeight;
	unsigned	*temp;

	outWidth = inWidth >> 1;
	outHeight = inHeight >> 1;
	temp = (unsigned int *) R_Malloc( outWidth * outHeight * 4, TAG_TEMP_WORKSPACE, qfalse );

	inWidthMask = inWidth - 1;
	inHeightMask = inHeight - 1;

	for ( i = 0 ; i < outHeight ; i++ ) {
		for ( j = 0 ; j < outWidth ; j++ ) {
			outpix = (byte *) ( temp + i * outWidth + j );
			for ( k = 0 ; k < 4 ; k++ ) {
				total =
					1 * ((byte *)&in[ ((i*2-1)&inHeightMask)*inWidth + ((j*2-1)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2-1)&inHeightMask)*inWidth + ((j*2)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2-1)&inHeightMask)*inWidth + ((j*2+1)&inWidthMask) ])[k] +
					1 * ((byte *)&in[ ((i*2-1)&inHeightMask)*inWidth + ((j*2+2)&inWidthMask) ])[k] +

					2 * ((byte *)&in[ ((i*2)&inHeightMask)*inWidth + ((j*2-1)&inWidthMask) ])[k] +
					4 * ((byte *)&in[ ((i*2)&inHeightMask)*inWidth + ((j*2)&inWidthMask) ])[k] +
					4 * ((byte *)&in[ ((i*2)&inHeightMask)*inWidth + ((j*2+1)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2)&inHeightMask)*inWidth + ((j*2+2)&inWidthMask) ])[k] +

					2 * ((byte *)&in[ ((i*2+1)&inHeightMask)*inWidth + ((j*2-1)&inWidthMask) ])[k] +
					4 * ((byte *)&in[ ((i*2+1)&inHeightMask)*inWidth + ((j*2)&inWidthMask) ])[k] +
					4 * ((byte *)&in[ ((i*2+1)&inHeightMask)*inWidth + ((j*2+1)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2+1)&inHeightMask)*inWidth + ((j*2+2)&inWidthMask) ])[k] +

					1 * ((byte *)&in[ ((i*2+2)&inHeightMask)*inWidth + ((j*2-1)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2+2)&inHeightMask)*inWidth + ((j*2)&inWidthMask) ])[k] +
					2 * ((byte *)&in[ ((i*2+2)&inHeightMask)*inWidth + ((j*2+1)&inWidthMask) ])[k] +
					1 * ((byte *)&in[ ((i*2+2)&inHeightMask)*inWidth + ((j*2+2)&inWidthMask) ])[k];
				outpix[k] = total / 36;
			}
		}
	}

	memcpy( in, temp, outWidth * outHeight * 4 );
	R_Free( temp );
}

/*
================
R_MipMap

Operates in place, quartering the size of the texture
================
*/
static void R_MipMap (byte *in, int width, int height) {
	int		i, j;
	byte	*out;
	int		row;

	if ( width == 1 && height == 1 ) {
		return;
	}

	if ( !r_simpleMipMaps->integer ) {
		R_MipMap2( (unsigned *)in, width, height );
		return;
	}

	row = width * 4;
	out = in;
	width >>= 1;
	height >>= 1;

	if ( width == 0 || height == 0 ) {
		width += height;	// get largest
		for (i=0 ; i<width ; i++, out+=4, in+=8 ) {
			out[0] = ( in[0] + in[4] )>>1;
			out[1] = ( in[1] + in[5] )>>1;
			out[2] = ( in[2] + in[6] )>>1;
			out[3] = ( in[3] + in[7] )>>1;
		}
		return;
	}

	for (i=0 ; i<height ; i++, in+=row) {
		for (j=0 ; j<width ; j++, out+=4, in+=8) {
			out[0] = (in[0] + in[4] + in[row+0] + in[row+4])>>2;
			out[1] = (in[1] + in[5] + in[row+1] + in[row+5])>>2;
			out[2] = (in[2] + in[6] + in[row+2] + in[row+6])>>2;
			out[3] = (in[3] + in[7] + in[row+3] + in[row+7])>>2;
		}
	}
}


/*
==================
R_BlendOverTexture

Apply a color blend over a set of pixels
==================
*/
static void R_BlendOverTexture( byte *data, int pixelCount, byte blend[4] ) {
	int		i;
	int		inverseAlpha;
	int		premult[3];

	inverseAlpha = 255 - blend[3];
	premult[0] = blend[0] * blend[3];
	premult[1] = blend[1] * blend[3];
	premult[2] = blend[2] * blend[3];

	for ( i = 0 ; i < pixelCount ; i++, data+=4 ) {
		data[0] = ( data[0] * inverseAlpha + premult[0] ) >> 9;
		data[1] = ( data[1] * inverseAlpha + premult[1] ) >> 9;
		data[2] = ( data[2] * inverseAlpha + premult[2] ) >> 9;
	}
}

byte	mipBlendColors[16][4] = {
	{0,0,0,0},
	{255,0,0,128},
	{0,255,0,128},
	{0,0,255,128},
	{255,0,0,128},
	{0,255,0,128},
	{0,0,255,128},
	{255,0,0,128},
	{0,255,0,128},
	{0,0,255,128},
	{255,0,0,128},
	{0,255,0,128},
	{0,0,255,128},
	{255,0,0,128},
	{0,255,0,128},
	{0,0,255,128},
};


/*
===============
Upload32

===============
*/
#ifdef __3DS__
/* JK M5B42 JPGHALF: when a picmip texture would be decoded at full size
 * and then halved by R_MipMap, LoadJPG decodes it at half size directly
 * (libjpeg's scaled IDCT): about a quarter of the pixel work and memory.
 * jkJpegHalfHint asks for it; jkPicmipCredit says it happened, so Upload32
 * runs one picmip step fewer and the uploaded size is unchanged. */
int jkJpegHalfHint = 0;
int jkJpegHalved = 0;
static int jkPicmipCredit = 0;
static int jkJpegHalfCount = 0;
#endif
static void Upload32( unsigned *data,
						  GLenum format,
						  qboolean mipmap,
						  qboolean picmip,
						  qboolean isLightmap,
						  qboolean allowTC,
						  int *pformat,
						  word *pUploadWidth, word *pUploadHeight )
{
	if (format == GL_RGBA)
	{
	    int			samples;
	    int			i, c;
	    byte		*scan;
	    float		rMax = 0, gMax = 0, bMax = 0;
	    int			width = *pUploadWidth;
	    int			height = *pUploadHeight;

	    //
	    // perform optional picmip operation
	    //
	    if ( picmip ) {
#ifdef __3DS__
		    const int jkPicmipSteps = r_picmip->integer - jkPicmipCredit;
		    jkPicmipCredit = 0;
		    for(i = 0; i < jkPicmipSteps; i++) {
#else
		    for(i = 0; i < r_picmip->integer; i++) {
#endif
			    R_MipMap( (byte *)data, width, height );
			    width >>= 1;
			    height >>= 1;
			    if (width < 1) {
				    width = 1;
			    }
			    if (height < 1) {
				    height = 1;
			    }
		    }
	    }

	    //
	    // clamp to the current upper OpenGL limit
	    // scale both axis down equally so we don't have to
	    // deal with a half mip resampling
	    //
	    while ( width > glConfig.maxTextureSize	|| height > glConfig.maxTextureSize ) {
		    R_MipMap( (byte *)data, width, height );
		    width >>= 1;
		    height >>= 1;
	    }

	    //
	    // scan the texture for each channel's max values
	    // and verify if the alpha channel is being used or not
	    //
	    c = width*height;
	    scan = ((byte *)data);
	    samples = 3;
	    for ( i = 0; i < c; i++ )
	    {
		    if ( scan[i*4+0] > rMax )
		    {
			    rMax = scan[i*4+0];
		    }
		    if ( scan[i*4+1] > gMax )
		    {
			    gMax = scan[i*4+1];
		    }
		    if ( scan[i*4+2] > bMax )
		    {
			    bMax = scan[i*4+2];
		    }
		    if ( scan[i*4 + 3] != 255 )
		    {
			    samples = 4;
			    break;
		    }
	    }

	    // select proper internal format
	    if ( samples == 3 )
	    {
		    if ( glConfig.textureCompression == TC_S3TC && allowTC )
		    {
			    *pformat = GL_RGB4_S3TC;
		    }
		    else if ( glConfig.textureCompression == TC_S3TC_DXT && allowTC )
		    {	// Compress purely color - no alpha
			    if ( r_texturebits->integer == 16 ) {
				    *pformat = GL_COMPRESSED_RGB_S3TC_DXT1_EXT;	//this format cuts to 16 bit
			    }
			    else {//if we aren't using 16 bit then, use 32 bit compression
				    *pformat = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
			    }
		    }
		    else if ( isLightmap && r_texturebitslm->integer > 0 )
		    {
			    // Allow different bit depth when we are a lightmap
			    if ( r_texturebitslm->integer == 16 )
			    {
				    *pformat = GL_RGB5;
			    }
			    else if ( r_texturebitslm->integer == 32 )
			    {
				    *pformat = GL_RGB8;
			    }
		    }
		    else if ( r_texturebits->integer == 16 )
		    {
			    *pformat = GL_RGB5;
		    }
		    else if ( r_texturebits->integer == 32 )
		    {
			    *pformat = GL_RGB8;
		    }
		    else
		    {
			    *pformat = 3;
		    }
	    }
	    else if ( samples == 4 )
	    {
		    if ( glConfig.textureCompression == TC_S3TC_DXT && allowTC)
		    {	// Compress both alpha and color
			    *pformat = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
		    }
		    else if ( r_texturebits->integer == 16 )
		    {
			    *pformat = GL_RGBA4;
		    }
		    else if ( r_texturebits->integer == 32 )
		    {
			    *pformat = GL_RGBA8;
		    }
		    else
		    {
			    *pformat = 4;
		    }
	    }

		*pUploadWidth = width;
		*pUploadHeight = height;

	    // copy or resample data as appropriate for first MIP level
	    if (!mipmap)
	    {
		    qglTexImage2D (GL_TEXTURE_2D, 0, *pformat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
		    goto done;
	    }

		R_LightScaleTexture (data, width, height, (qboolean)!mipmap);

	    qglTexImage2D (GL_TEXTURE_2D, 0, *pformat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );

#ifdef __3DS__
	    /* JK M5B34 NOMIPCHAIN (load speed): since M5B31 the GL
	     * layer allocates every texture single-level (the M5B4
	     * pin means levels 1+ were never sampled), and every
	     * caller level >0 is converted and then DROPPED at the
	     * door ("upload dropped -- exceeds allocated mip chain").
	     * The CPU chain below was therefore pure load cost: a
	     * full R_MipMap pass per level, a convertPixels copy per
	     * level, and a log line per level, for every mipmapped
	     * image. Skip it. The deferred build still fires with
	     * the mipmap class at the MIN_FILTER statement in done:
	     * below (texParamCommon -> texBuildPending(wantMips=1)),
	     * so the built texture -- ETC1/ETC1A4 single-level, or
	     * the ladder's 16-bit fallback -- is the same object the
	     * level-1 arrival used to build. Guard: that only holds
	     * when the texture mode's min filter IS a mipmap filter
	     * (r_textureMode default GL_LINEAR_MIPMAP_LINEAR); under
	     * a non-mip texture mode the old chain runs, because its
	     * level-1 arrival is then what makes the texture ETC. */
	    if (mipmap && gl_filter_min != GL_LINEAR_MIPMAP_LINEAR && gl_filter_min != GL_LINEAR_MIPMAP_NEAREST
	        && gl_filter_min != GL_NEAREST_MIPMAP_LINEAR && gl_filter_min != GL_NEAREST_MIPMAP_NEAREST)
#else
	    if (mipmap)
#endif
	    {
		    int		miplevel;

		    miplevel = 0;
		    while (width > 1 || height > 1)
		    {
			    R_MipMap( (byte *)data, width, height );
			    width >>= 1;
			    height >>= 1;
			    if (width < 1)
				    width = 1;
			    if (height < 1)
				    height = 1;
			    miplevel++;

			    if ( r_colorMipLevels->integer )
			    {
				    R_BlendOverTexture( (byte *)data, width * height, mipBlendColors[miplevel] );
			    }

			    qglTexImage2D (GL_TEXTURE_2D, miplevel, *pformat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );
		    }
	    }
	}
	else
	{

	}

done:

	if (mipmap)
	{
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
		if( r_ext_texture_filter_anisotropic->integer > 1 && glConfig.maxTextureFilterAnisotropy > 0 )
		{
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, r_ext_texture_filter_anisotropic->value );
		}
	}
	else
	{
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	}

	GL_CheckErrors();
}

class CStringComparator
{
public:
	bool operator()(const char *s1, const char *s2) const { return(Q_stricmp(s1, s2) < 0); }
};

typedef std::map <const char *, image_t *, CStringComparator>	AllocatedImages_t;
AllocatedImages_t AllocatedImages;
AllocatedImages_t::iterator itAllocatedImages;

int giTextureBindNum = 1024;	// will be set to this anyway at runtime, but wtf?

int R_Images_StartIteration(void)
{
	itAllocatedImages = AllocatedImages.begin();
	return AllocatedImages.size();
}

image_t *R_Images_GetNextIteration(void)
{
	if (itAllocatedImages == AllocatedImages.end())
		return NULL;

	image_t *pImage = (*itAllocatedImages).second;
	++itAllocatedImages;
	return pImage;
}

// clean up anything to do with an image_t struct, but caller will have to clear the internal to an image_t struct ready for either struct free() or overwrite...
//
static void R_Images_DeleteImageContents( image_t *pImage )
{
	assert(pImage);	// should never be called with NULL
	if (pImage)
	{
		qglDeleteTextures( 1, &pImage->texnum );
		R_Free(pImage);
	}
}

static void GL_ResetBinds(void)
{
	memset( glState.currenttextures, 0, sizeof( glState.currenttextures ) );
	if ( qglActiveTextureARB ) {
		GL_SelectTexture( 1 );
		qglBindTexture( GL_TEXTURE_2D, 0 );
		GL_SelectTexture( 0 );
		qglBindTexture( GL_TEXTURE_2D, 0 );
	} else {
		qglBindTexture( GL_TEXTURE_2D, 0 );
	}
}

// special function used in conjunction with "devmapbsp"...
//
void R_Images_DeleteLightMaps(void)
{
	for (AllocatedImages_t::iterator itImage = AllocatedImages.begin(); itImage != AllocatedImages.end(); /* empty */)
	{
		image_t *pImage = (*itImage).second;

		if (pImage->imgName[0] == '$' /*&& strstr(pImage->imgName,"lightmap")*/)	// loose check, but should be ok
		{
			R_Images_DeleteImageContents(pImage);

			AllocatedImages.erase(itImage++);
		}
		else
		{
			++itImage;
		}
	}

	GL_ResetBinds();
}

// special function currently only called by Dissolve code...
//
void R_Images_DeleteImage(image_t *pImage)
{
	// Even though we supply the image handle, we need to get the corresponding iterator entry...
	//
	AllocatedImages_t::iterator itImage = AllocatedImages.find(pImage->imgName);
	if (itImage != AllocatedImages.end())
	{
		R_Images_DeleteImageContents(pImage);
		AllocatedImages.erase(itImage);
	}
	else
	{
		assert(0);
	}
}

// called only at app startup, vid_restart, app-exit
//
void R_Images_Clear(void)
{
	image_t *pImage;
	//	int iNumImages =
	   				  R_Images_StartIteration();
	while ( (pImage = R_Images_GetNextIteration()) != NULL)
	{
		R_Images_DeleteImageContents(pImage);
	}

	AllocatedImages.clear();
	giTextureBindNum = 1024;
}


void RE_RegisterImages_Info_f( void )
{
	image_t *pImage	= NULL;
	int iImage		= 0;
	int iTexels		= 0;

	int iNumImages	= R_Images_StartIteration();
	while ( (pImage	= R_Images_GetNextIteration()) != NULL)
	{
		ri.Printf( PRINT_ALL, "%d: (%4dx%4dy) \"%s\"",iImage, pImage->width, pImage->height, pImage->imgName);
		ri.Printf( PRINT_ALL, ", levused %d",pImage->iLastLevelUsedOn);
		ri.Printf( PRINT_ALL, "\n");

		iTexels += pImage->width * pImage->height;
		iImage++;
	}
	ri.Printf( PRINT_ALL, "%d Images. %d (%.2fMB) texels total, (not including mipmaps)\n",iNumImages, iTexels, (float)iTexels / 1024.0f / 1024.0f);
	ri.Printf( PRINT_DEVELOPER, "RE_RegisterMedia_GetLevel(): %d",RE_RegisterMedia_GetLevel());
}

// currently, this just goes through all the images and dumps any not referenced on this level...
//
#ifdef __3DS__
static void JK_TcStats(const char *why);
#endif
#ifdef __3DS__
static void JK_TpSave(const char *why);
static void JK_TpStats(const char *why);
#endif
qboolean RE_RegisterImages_LevelLoadEnd(void)
{
#ifdef __3DS__
	JK_TcStats("levelloadend");
	JK_TpSave("levelloadend");	/* M5B59 TEXPACK: before the purge below frees last level's images */
	JK_TpStats("levelloadend");
#endif
	//ri.Printf( PRINT_DEVELOPER, "RE_RegisterImages_LevelLoadEnd():\n");

	qboolean imageDeleted = qfalse;
	for (AllocatedImages_t::iterator itImage = AllocatedImages.begin(); itImage != AllocatedImages.end(); /* blank */)
	{
		qboolean bEraseOccured = qfalse;

		image_t *pImage = (*itImage).second;

		// don't un-register system shaders (*fog, *dlight, *white, *default), but DO de-register lightmaps ("$<mapname>/lightmap%d")
		if (pImage->imgName[0] != '*')
		{
			// image used on this level?
			//
			if ( pImage->iLastLevelUsedOn != RE_RegisterMedia_GetLevel() )
			{	// nope, so dump it...
				//ri.Printf( PRINT_DEVELOPER, "Dumping image \"%s\"\n",pImage->imgName);
				R_Images_DeleteImageContents(pImage);

				AllocatedImages.erase(itImage++);
				bEraseOccured = qtrue;
				imageDeleted = qtrue;
			}
		}

		if ( !bEraseOccured )
		{
			++itImage;
		}
	}

	//ri.Printf( PRINT_DEVELOPER, "RE_RegisterImages_LevelLoadEnd(): Ok\n");

	GL_ResetBinds();

	return imageDeleted;
}



// returns image_t struct if we already have this, else NULL. No disk-open performed
//	(important for creating default images).
//
// This is called by both R_FindImageFile and anything that creates default images...
//
static image_t *R_FindImageFile_NoLoad(const char *name, qboolean mipmap, qboolean allowPicmip, qboolean allowTC, int glWrapClampMode )
{
	if (!name) {
		return NULL;
	}

	char *pName = GenerateImageMappingName(name);

	//
	// see if the image is already loaded
	//
	AllocatedImages_t::iterator itAllocatedImage = AllocatedImages.find(pName);
	if (itAllocatedImage != AllocatedImages.end())
	{
		image_t *pImage = (*itAllocatedImage).second;

		// the white image can be used with any set of parms, but other mismatches are errors...
		//
		if ( strcmp( pName, "*white" ) ) {
			if ( pImage->mipmap != !!mipmap ) {
				ri.Printf( PRINT_WARNING, "WARNING: reused image %s with mixed mipmap parm\n", pName );
			}
			if ( pImage->allowPicmip != !!allowPicmip ) {
				ri.Printf( PRINT_WARNING, "WARNING: reused image %s with mixed allowPicmip parm\n", pName );
			}
			if ( pImage->wrapClampMode != glWrapClampMode ) {
				ri.Printf( PRINT_WARNING, "WARNING: reused image %s with mixed glWrapClampMode parm\n", pName );
			}
		}

		pImage->iLastLevelUsedOn = RE_RegisterMedia_GetLevel();

		return pImage;
	}

	return NULL;
}


/*
================
R_CreateImage

This is the only way any image_t are created
================
*/
image_t *R_CreateImage( const char *name, const byte *pic, int width, int height,
					   GLenum format, qboolean mipmap, qboolean allowPicmip, qboolean allowTC, int glWrapClampMode)
{
	image_t		*image;
	qboolean	isLightmap = qfalse;

	if (strlen(name) >= MAX_QPATH ) {
		Com_Error (ERR_DROP, "R_CreateImage: \"%s\" is too long\n", name);
	}

	if(glConfig.clampToEdgeAvailable && glWrapClampMode == GL_CLAMP) {
		glWrapClampMode = GL_CLAMP_TO_EDGE;
	}

	if (name[0] == '$')
	{
		isLightmap = qtrue;
	}

	if ( (width&(width-1)) || (height&(height-1)) )
	{
		Com_Error( ERR_FATAL, "R_CreateImage: %s dimensions (%i x %i) not power of 2!\n",name,width,height);
	}

	image = R_FindImageFile_NoLoad(name, mipmap, allowPicmip, allowTC, glWrapClampMode );
	if (image) {
		return image;
	}

	image = (image_t*) R_Malloc( sizeof( image_t ), TAG_IMAGE_T, qtrue );

	//image->imgfileSize=fileSize;

	image->texnum = 1024 + giTextureBindNum++;	// ++ is of course staggeringly important...

	// record which map it was used on...
	//
	image->iLastLevelUsedOn = RE_RegisterMedia_GetLevel();

	image->mipmap = !!mipmap;
	image->allowPicmip = !!allowPicmip;

	Q_strncpyz(image->imgName, name, sizeof(image->imgName));

	image->width = width;
	image->height = height;
	image->wrapClampMode = glWrapClampMode;

	if ( qglActiveTextureARB ) {
		GL_SelectTexture( 0 );
	}

	GL_Bind(image);

	Upload32( (unsigned *)pic,	format,
								(qboolean)image->mipmap,
								allowPicmip,
								isLightmap,
								allowTC,
								&image->internalFormat,
								&image->width,
								&image->height );

	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glWrapClampMode );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glWrapClampMode );

	qglBindTexture( GL_TEXTURE_2D, 0 );	//jfm: i don't know why this is here, but it breaks lightmaps when there's only 1
	glState.currenttextures[glState.currenttmu] = 0;	//mark it not bound

	const char *psNewName = GenerateImageMappingName(name);
	Q_strncpyz(image->imgName, psNewName, sizeof(image->imgName));
	AllocatedImages[ image->imgName ] = image;

	return image;
}

#ifdef __3DS__
/* ===== JK M5B43 TEXCACHE =====================================
 * Every file image used to be inflated from its pk3, decoded
 * (JPEG/PNG/TGA), shrunk (picmip), light-scaled, then ETC1-encoded
 * or packed and swizzled by the GL layer: ~110 s of M5B41's load.
 * The finished GPU-ready level 0 is now saved once per image to
 * sdmc:/jka/cache/t/XX/<hash>.jtc (built on the player's own 3DS
 * from their own data) and later loads read it straight back.
 * Delete sdmc:/jka/cache to rebuild it. r_texcache 0 turns it off. */
/* The renderer's include path finds an older jka_gl_platform.h first
 * (rd-vanilla/ link to the m2 copy), so the M5B43 entry points are
 * declared here; this must match gl-layer/include/jka_gl_platform.h. */
extern "C" {
typedef struct
{
    unsigned gpuFmt;
    int w, h, srcW, srcH, bpp;
    int etc, etcAlpha, fmt565, fmtRgba4, fmt5551, packed16, mipmapped, ladderHalf;
    unsigned bytes;
} JkaTexCacheRec;
void jkaGLTexCaptureArm(void);
int  jkaGLTexCaptureTake(JkaTexCacheRec *rec, void **bytes);
int  jkaGLTexImageCached(const JkaTexCacheRec *rec, const void *bytes);
int  jkaGLTexCacheInfo(unsigned name, JkaTexCacheRec *rec, const void **data);	/* M5B59 TEXPACK */
int  jkaGLTexImageCachedRead(const JkaTexCacheRec *rec, int (*readFn)(void *dst, unsigned n, void *ctx), void *ctx, unsigned expectFnv);
unsigned jkaGLTexHash(const void *p, unsigned n);
void jkaGLTexReleaseCpuCopy(void);
void jkaGLSetStaticArtHint(int on);	/* M5B51 ETCART */
}
typedef char jkTcRecSizeCheck[(sizeof(JkaTexCacheRec) == 60) ? 1 : -1];

#define JK_TC_MAGIC		0x43544B4Au	/* "JKTC" */
#define JK_TC_VERSION	2	/* M5B44: 2 (M5B43 files written through stdio are rebuilt) */
#define JK_TC_ROOT		"/jka/cache"	/* SD archive path (M5B44 SDFILE: no "sdmc:" prefix) */
/* M5B44 SDFILE (source/jk_sdfile.cpp): direct FS-service file I/O.
 * M5B43 used stdio, which moved the cache through the SD card 1 KiB
 * at a time (~45 KB/s: 12 s per 512x512 texture). */
extern "C" {
void JK_SdMkdir(const char *path);
int  JK_SdWriteParts(const char *path, const void *const *parts, const unsigned *sizes,
                     const unsigned *offsets, int count);
int  JK_SdOpenRead(const char *path, unsigned *handleOut);
int  JK_SdRead(unsigned handle, unsigned offset, void *dst, unsigned size);
void JK_SdClose(unsigned handle);
void JK_SdDelete(const char *path);
void HLog(const char *fmt, ...);
}

typedef struct
{
	unsigned	magic, version;
	unsigned	keyHash;
	int			mipmap, allowPicmip, allowTC, picmip;
	int			internalFormat, uploadW, uploadH;
	int			nameLen;
	JkaTexCacheRec rec;
} jkTexCacheHdr_t;

static cvar_t	*r_texcache = NULL;
static unsigned	jkTcHits = 0, jkTcMisses = 0, jkTcWrites = 0, jkTcWriteFails = 0, jkTcBad = 0;
static unsigned	jkTcHitBytes = 0, jkTcWriteBytes = 0;
static int		jkTcDirsMade = 0;
/* M5B44 WRITEBUDGET: SD time spent saving the cache this session. If
 * saving ever costs more than JK_TC_WRITE_BUDGET_MS in one session,
 * saving stops (reads keep working): a slow card must never turn the
 * first load into the M5B43 four-minute stall again. */
#define JK_TC_WRITE_BUDGET_MS	45000u
static unsigned long long jkTcWriteTicks = 0;
static int		jkTcWriteStopped = 0;

static unsigned JK_TcHash(const char *s, unsigned h)
{
	while (*s) { h ^= (unsigned char)tolower((unsigned char)*s++); h *= 16777619u; }
	return h;
}

static void JK_TcPath(char *out, int outSize, unsigned h)
{
	Com_sprintf(out, outSize, JK_TC_ROOT "/t/%02x/%08x.jtc", h >> 24, h);
}

static unsigned JK_TcMs(unsigned long long ticks)
{
	return (unsigned)(ticks / 268111u);	/* SYSCLOCK_ARM11 / 1000 */
}

static void JK_TcStats(const char *why)
{
	/* "LOADPROF" in the line makes the harness log flush it at once */
	HLog("M5B44 TEXCACHE LOADPROF %s hits=%u (%u KB) misses=%u writes=%u (%u KB in %u ms) writefails=%u bad=%u stopped=%d",
		why, jkTcHits, jkTcHitBytes >> 10, jkTcMisses, jkTcWrites, jkTcWriteBytes >> 10,
		JK_TcMs(jkTcWriteTicks), jkTcWriteFails, jkTcBad, jkTcWriteStopped);
}

static int JK_TcEnabled(void)
{
	if (!r_texcache)
		r_texcache = ri.Cvar_Get("r_texcache_on", "0", 0);	/* M5B45: off. Nate's SD card took ~55 KB/s for cache saves even with direct
		                                                         * FS writes (M5B44: 2.5 MB in 47 s), so a full cache would cost half an hour
		                                                         * of saving. New name so the old archived r_texcache 1 doesn't turn it on. */
	return r_texcache && r_texcache->integer;
}

static void JK_TcKey(const char *name, qboolean mipmap, qboolean allowPicmip, qboolean allowTC, jkTexCacheHdr_t *hdr)
{
	memset(hdr, 0, sizeof(*hdr));
	hdr->magic = JK_TC_MAGIC;
	hdr->version = JK_TC_VERSION;
	hdr->mipmap = mipmap ? 1 : 0;
	hdr->allowPicmip = allowPicmip ? 1 : 0;
	hdr->allowTC = allowTC ? 1 : 0;
	hdr->picmip = r_picmip ? r_picmip->integer : 0;
	unsigned h = JK_TcHash(name, 2166136261u);
	h ^= (unsigned)(hdr->mipmap | (hdr->allowPicmip << 1) | (hdr->allowTC << 2) | (hdr->picmip << 3));
	h *= 16777619u;
	hdr->keyHash = h;
	hdr->nameLen = (int)strlen(name);
}

/* Reads a cached texture for `name`. Returns malloc'd level-0 bytes (caller
 * frees) and fills *outHdr, or NULL. *mayWrite says whether a fresh save
 * may take this slot: yes for no file or a bad file (deleted here), no for
 * a good file that belongs to another name (hash collision: keep it). */
static void *JK_TcRead(const char *name, const jkTexCacheHdr_t *key, jkTexCacheHdr_t *outHdr, int *mayWrite)
{
	char path[128];
	unsigned fh = 0;
	*mayWrite = 1;
	JK_TcPath(path, sizeof(path), key->keyHash);
	if (!JK_SdOpenRead(path, &fh)) return NULL;
	void *bytes = NULL;
	char nameBuf[MAX_QPATH + 1];
	if (!JK_SdRead(fh, 0, outHdr, sizeof(*outHdr))) goto bad;
	if (outHdr->magic != JK_TC_MAGIC || outHdr->version != JK_TC_VERSION
		|| outHdr->keyHash != key->keyHash || outHdr->mipmap != key->mipmap
		|| outHdr->allowPicmip != key->allowPicmip || outHdr->allowTC != key->allowTC
		|| outHdr->picmip != key->picmip || outHdr->nameLen != key->nameLen
		|| outHdr->nameLen <= 0 || outHdr->nameLen > MAX_QPATH
		|| outHdr->rec.bytes == 0 || outHdr->rec.bytes > 1024 * 1024)
		goto bad;
	if (!JK_SdRead(fh, sizeof(*outHdr), nameBuf, outHdr->nameLen)) goto bad;
	nameBuf[outHdr->nameLen] = 0;
	if (Q_stricmp(nameBuf, name)) { JK_SdClose(fh); *mayWrite = 0; return NULL; }	/* collision: plain miss */
	bytes = malloc(outHdr->rec.bytes);
	if (!bytes) { JK_SdClose(fh); *mayWrite = 0; return NULL; }
	if (!JK_SdRead(fh, sizeof(*outHdr) + outHdr->nameLen, bytes, outHdr->rec.bytes)) goto bad;
	JK_SdClose(fh);
	return bytes;
bad:
	free(bytes);
	JK_SdClose(fh);
	jkTcBad++;
	JK_SdDelete(path);	/* truncated or stale: rebuild it on this load */
	return NULL;
}

static void JK_TcMkdirs(unsigned h)
{
	char d[96];
	if (!jkTcDirsMade)
	{
		JK_SdMkdir("/jka");
		JK_SdMkdir(JK_TC_ROOT);
		JK_SdMkdir(JK_TC_ROOT "/t");
		jkTcDirsMade = 1;
	}
	Com_sprintf(d, sizeof(d), JK_TC_ROOT "/t/%02x", h >> 24);
	JK_SdMkdir(d);
}

/* One open, four in-order writes, one close: the header with a zero magic,
 * the name, the bytes, then the magic word. A file cut short by a power-off
 * has no magic and is deleted on its next read. */
static void JK_TcWrite(const char *name, jkTexCacheHdr_t *hdr, const void *bytes)
{
	char path[128];
	if (jkTcWriteStopped) return;
	if (hdr->rec.w < 8 || hdr->rec.h < 8) return;	/* the cached path takes >= 8x8 (tiled) only */
	const unsigned long long t0 = jkProfNow();
	JK_TcPath(path, sizeof(path), hdr->keyHash);
	jkTexCacheHdr_t unsealed = *hdr;
	unsealed.magic = 0;
	const unsigned magic = hdr->magic;
	const void *parts[4] = { &unsealed, name, bytes, &magic };
	const unsigned sizes[4] = { (unsigned)sizeof(unsealed), (unsigned)hdr->nameLen, hdr->rec.bytes, 4u };
	const unsigned offs[4] = { 0u, (unsigned)sizeof(unsealed), (unsigned)sizeof(unsealed) + (unsigned)hdr->nameLen, 0u };
	int ok = JK_SdWriteParts(path, parts, sizes, offs, 4);
	if (!ok)
	{
		JK_TcMkdirs(hdr->keyHash);
		ok = JK_SdWriteParts(path, parts, sizes, offs, 4);
	}
	jkTcWriteTicks += jkProfNow() - t0;
	if (!ok)
	{
		JK_SdDelete(path);
		if (jkTcWriteFails++ == 0) HLog("M5B44 TEXCACHE LOADPROF cannot write %s - saving stops after 8 failures", path);
		return;
	}
	jkTcWrites++;
	jkTcWriteBytes += hdr->rec.bytes;
	if (jkTcWrites == 1 || (jkTcWrites % 128) == 0) JK_TcStats("saving");
	if (JK_TcMs(jkTcWriteTicks) > JK_TC_WRITE_BUDGET_MS)
	{
		jkTcWriteStopped = 1;
		JK_TcStats("writebudget-spent-saving-stopped");
	}
}

/* R_CreateImage for a cache hit: same image_t bookkeeping, but the GL
 * texture is built from the cached GPU bytes instead of Upload32. */
static image_t *JK_TcCreateImage(const char *name, const jkTexCacheHdr_t *hdr, const void *bytes, int glWrapClampMode)
{
	image_t *image = (image_t*) R_Malloc( sizeof( image_t ), TAG_IMAGE_T, qtrue );
	image->texnum = 1024 + giTextureBindNum++;
	image->iLastLevelUsedOn = RE_RegisterMedia_GetLevel();
	image->mipmap = !!hdr->mipmap;
	image->allowPicmip = !!hdr->allowPicmip;
	Q_strncpyz(image->imgName, name, sizeof(image->imgName));
	image->width = hdr->uploadW;
	image->height = hdr->uploadH;
	image->wrapClampMode = glWrapClampMode;
	image->internalFormat = hdr->internalFormat;

	if ( qglActiveTextureARB ) {
		GL_SelectTexture( 0 );
	}
	GL_Bind(image);
	if (!jkaGLTexImageCached(&hdr->rec, bytes))
	{
		qglBindTexture( GL_TEXTURE_2D, 0 );
		glState.currenttextures[glState.currenttmu] = 0;
		qglDeleteTextures( 1, &image->texnum );
		R_Free(image);
		return NULL;
	}
	/* Upload32's done: block */
	if (hdr->mipmap)
	{
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
		if( r_ext_texture_filter_anisotropic->integer > 1 && glConfig.maxTextureFilterAnisotropy > 0 )
		{
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, r_ext_texture_filter_anisotropic->value );
		}
	}
	else
	{
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	}
	/* R_CreateImage's tail */
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glWrapClampMode );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glWrapClampMode );
	qglBindTexture( GL_TEXTURE_2D, 0 );
	glState.currenttextures[glState.currenttmu] = 0;

	const char *psNewName = GenerateImageMappingName(name);
	Q_strncpyz(image->imgName, psNewName, sizeof(image->imgName));
	AllocatedImages[ image->imgName ] = image;
	return image;
}

/* ===== JK M5B59 TEXPACK ======================================
 * M5B58's console log: about 70 of the 110 s yavin1 load went to
 * texture work that gives the same bytes every run (pk3 inflate,
 * JPEG/TGA/PNG decode, picmip shrink, light scale, ETC1 encode or
 * 16-bit pack and swizzle). M5B43's per-texture cache files cost ~150
 * ms each to create on the SD card (FAT directory work), so saving ran
 * at ~55 KB/s. Now every finished texture goes into ONE data file,
 * sdmc:/jka/cache/tex.jtd, appended in one go when a level finishes
 * loading, with a small index, tex.jti. Later loads read each texture
 * straight into its GPU memory and check it against the hash saved
 * with it; anything missing, unreadable or changed loads from the pk3
 * as before. The cache is built on the player's own 3DS from their own
 * game files. r_texpack 0 turns it off; deleting sdmc:/jka/cache
 * rebuilds it.
 *
 * Key: the image name, its load flags, and a hash of every setting the
 * upload reads (picmip, texture bits, size limit, compression, the
 * gamma and intensity tables). Only textures already built when the
 * level finishes loading are saved (a texture is built at its first
 * draw); the rest are saved after a later load. */
#define JK_TP_MAGIC		0x50544B4Au	/* "JKTP" */
#define JK_TP_VERSION	1
#define JK_TP_PROC		1			/* bump when the GL layer's encoders change their output */
#define JK_TP_INDEX		JK_TC_ROOT "/tex.jti"
#define JK_TP_DATA		JK_TC_ROOT "/tex.jtd"
#define JK_TP_MAXDATA	0x30000000u	/* 768 MB: stop appending past this */
/* JK M5B61 TPSPREAD: at most this much is added to the pack at one save
 * point; the rest stays noted and goes in at the next one (the next map
 * load's start, then its end). M5B60's first console load wrote all
 * 25.7 MB at once and took 41 s. */
#define JK_TP_SAVECAP	(10u * 1024u * 1024u)
#define JK_TP_TMPEXT	".tmp"

typedef struct { unsigned magic, version, count, dataBytes, reserved[4]; } jkTpIdxHdr_t;
typedef struct { unsigned keyHash, offset, size, blobFnv, settings; } jkTpIdxEnt_t;
typedef struct { char name[MAX_QPATH]; jkTexCacheHdr_t hdr; unsigned settings; } jkTpPending_t;

extern "C" int JK_SdSize(const char *path, unsigned *sizeOut);	/* jk_sdfile.cpp (M5B59) */
extern "C" int JK_SdReplace(const char *from, const char *to);	/* jk_sdfile.cpp (M5B59) */

static cvar_t		*r_texpack = NULL;
static int			jkTpLoaded = 0;			/* index read this session (or found absent) */
static jkTpIdxEnt_t	*jkTpIdx = NULL;
static unsigned		jkTpCount = 0, jkTpCap = 0, jkTpDataBytes = 0;
static int			*jkTpTable = NULL;		/* open addressing on keyHash -> index entry, -1 empty */
static unsigned		jkTpTableSize = 0;
static unsigned		jkTpReadHandle = 0;
static int			jkTpReadOpen = 0;
static jkTpPending_t *jkTpPend = NULL;
static unsigned		jkTpPendCount = 0, jkTpPendCap = 0;
static unsigned		jkTpHits = 0, jkTpMisses = 0, jkTpBad = 0, jkTpSaved = 0, jkTpSavedBytes = 0, jkTpUnbuilt = 0;
static unsigned long long jkTpHitTicks = 0, jkTpSaveTicks = 0;
static int			jkTpBroken = 0;			/* a save failed: stop saving this session */

static int JK_TpEnabled(void)
{
	if (!r_texpack) r_texpack = ri.Cvar_Get("r_texpack", "1", 0);
	return r_texpack && r_texpack->integer;
}

static unsigned JK_TpSettings(void)
{
	unsigned h = 2166136261u;
	const int vals[6] = { JK_TP_PROC, r_picmip ? r_picmip->integer : 0, r_texturebits ? r_texturebits->integer : 0,
		glConfig.maxTextureSize, (int)glConfig.textureCompression, r_colorMipLevels ? r_colorMipLevels->integer : 0 };
	const unsigned char *p = (const unsigned char *)vals;
	for (unsigned i = 0; i < sizeof(vals); i++) { h ^= p[i]; h *= 16777619u; }
	for (int i = 0; i < 256; i++) { h ^= s_gammatable[i]; h *= 16777619u; h ^= s_intensitytable[i]; h *= 16777619u; }
	h ^= (unsigned)glConfig.deviceSupportsGamma; h *= 16777619u;
	return h ? h : 1;
}

static void JK_TpTableBuild(void)
{
	unsigned want = 64;
	while (want < jkTpCount * 2 + 16) want <<= 1;
	if (want != jkTpTableSize)
	{
		int *nt = (int *)realloc(jkTpTable, want * sizeof(int));
		if (!nt) { free(jkTpTable); jkTpTable = NULL; jkTpTableSize = 0; return; }
		jkTpTable = nt; jkTpTableSize = want;
	}
	for (unsigned i = 0; i < jkTpTableSize; i++) jkTpTable[i] = -1;
	for (unsigned e = 0; e < jkTpCount; e++)
	{
		unsigned slot = jkTpIdx[e].keyHash & (jkTpTableSize - 1);
		while (jkTpTable[slot] >= 0) slot = (slot + 1) & (jkTpTableSize - 1);
		jkTpTable[slot] = (int)e;
	}
}

static int JK_TpIdxGrow(unsigned need)
{
	if (need <= jkTpCap) return 1;
	unsigned nc = jkTpCap ? jkTpCap : 256;
	while (nc < need) nc <<= 1;
	jkTpIdxEnt_t *ni = (jkTpIdxEnt_t *)realloc(jkTpIdx, nc * sizeof(jkTpIdxEnt_t));
	if (!ni) return 0;
	jkTpIdx = ni; jkTpCap = nc;
	return 1;
}

/* Reads tex.jti once a session. A bad or mismatched index removes both
 * files so the next save starts a clean pack. */
static void JK_TpLoadIndex(void)
{
	if (jkTpLoaded) return;
	jkTpLoaded = 1;
	jkTpCount = 0; jkTpDataBytes = 0;
	unsigned fh = 0, dataSize = 0;
	if (!JK_SdOpenRead(JK_TP_INDEX, &fh)) { JK_TpTableBuild(); return; }
	jkTpIdxHdr_t ih;
	int ok = JK_SdRead(fh, 0, &ih, sizeof(ih)) && ih.magic == JK_TP_MAGIC && ih.version == JK_TP_VERSION
		&& ih.count < 200000 && JK_TpIdxGrow(ih.count)
		&& (ih.count == 0 || JK_SdRead(fh, sizeof(ih), jkTpIdx, ih.count * sizeof(jkTpIdxEnt_t)));
	JK_SdClose(fh);
	if (ok) ok = JK_SdSize(JK_TP_DATA, &dataSize) && dataSize >= ih.dataBytes;
	if (ok)
		for (unsigned e = 0; e < ih.count && ok; e++)
			ok = jkTpIdx[e].size >= sizeof(jkTexCacheHdr_t) && jkTpIdx[e].offset <= ih.dataBytes
				&& jkTpIdx[e].size <= ih.dataBytes - jkTpIdx[e].offset;
	if (!ok)
	{
		HLog("M5B59 TEXPACK LOADPROF index unreadable or does not match the data file; starting a new pack");
		JK_SdDelete(JK_TP_INDEX);
		JK_SdDelete(JK_TP_DATA);
		JK_TpTableBuild();
		return;
	}
	jkTpCount = ih.count;
	jkTpDataBytes = ih.dataBytes;
	JK_TpTableBuild();
	HLog("M5B59 TEXPACK LOADPROF index %u textures, %u KB", jkTpCount, jkTpDataBytes >> 10);
}

typedef struct { unsigned handle, offset; } jkTpReadCtx_t;
static int JK_TpReadFn(void *dst, unsigned n, void *ctx)
{
	const jkTpReadCtx_t *c = (const jkTpReadCtx_t *)ctx;
	return JK_SdRead(c->handle, c->offset, dst, n);
}

/* A hit makes the image from the pack; NULL means load the file. */
static image_t *JK_TpLookup(const char *name, const jkTexCacheHdr_t *key, unsigned settings, int glWrapClampMode)
{
	JK_TpLoadIndex();
	if (!jkTpCount || !jkTpTable) return NULL;
	const unsigned kh = key->keyHash ^ settings;
	for (unsigned slot = kh & (jkTpTableSize - 1); jkTpTable[slot] >= 0; slot = (slot + 1) & (jkTpTableSize - 1))
	{
		const jkTpIdxEnt_t *e = &jkTpIdx[jkTpTable[slot]];
		if (e->keyHash != kh || e->settings != settings) continue;
		if (!jkTpReadOpen)
		{
			if (!JK_SdOpenRead(JK_TP_DATA, &jkTpReadHandle)) return NULL;
			jkTpReadOpen = 1;
		}
		jkTexCacheHdr_t hdr;
		char nameBuf[MAX_QPATH];
		if (!JK_SdRead(jkTpReadHandle, e->offset, &hdr, sizeof(hdr))) { jkTpBad++; return NULL; }
		if (hdr.magic != JK_TC_MAGIC || hdr.nameLen <= 0 || hdr.nameLen >= MAX_QPATH) { jkTpBad++; continue; }
		if (hdr.mipmap != key->mipmap || hdr.allowPicmip != key->allowPicmip || hdr.allowTC != key->allowTC || hdr.picmip != key->picmip) continue;
		if (!JK_SdRead(jkTpReadHandle, e->offset + sizeof(hdr), nameBuf, hdr.nameLen)) { jkTpBad++; return NULL; }
		nameBuf[hdr.nameLen] = 0;
		if (Q_stricmp(nameBuf, name)) continue;	/* hash collision: another texture */
		const unsigned blobOfs = e->offset + ((sizeof(hdr) + hdr.nameLen + 3u) & ~3u);
		if (hdr.rec.bytes == 0 || blobOfs + hdr.rec.bytes > e->offset + e->size) { jkTpBad++; return NULL; }
		jkTpReadCtx_t ctx = { jkTpReadHandle, blobOfs };
		image_t *image = (image_t*) R_Malloc( sizeof( image_t ), TAG_IMAGE_T, qtrue );
		image->texnum = 1024 + giTextureBindNum++;
		image->iLastLevelUsedOn = RE_RegisterMedia_GetLevel();
		image->mipmap = !!hdr.mipmap;
		image->allowPicmip = !!hdr.allowPicmip;
		Q_strncpyz(image->imgName, name, sizeof(image->imgName));
		image->width = hdr.uploadW;
		image->height = hdr.uploadH;
		image->wrapClampMode = glWrapClampMode;
		image->internalFormat = hdr.internalFormat;
		if ( qglActiveTextureARB ) GL_SelectTexture( 0 );
		GL_Bind(image);
		if (!jkaGLTexImageCachedRead(&hdr.rec, JK_TpReadFn, &ctx, e->blobFnv))
		{
			qglBindTexture( GL_TEXTURE_2D, 0 );
			glState.currenttextures[glState.currenttmu] = 0;
			qglDeleteTextures( 1, &image->texnum );
			R_Free(image);
			jkTpBad++;
			return NULL;
		}
		/* the same parameters JK_TcCreateImage (Upload32 + R_CreateImage) sets */
		if (hdr.mipmap)
		{
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
			if( r_ext_texture_filter_anisotropic->integer > 1 && glConfig.maxTextureFilterAnisotropy > 0 )
				qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, r_ext_texture_filter_anisotropic->value );
		}
		else
		{
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
			qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		}
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glWrapClampMode );
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glWrapClampMode );
		qglBindTexture( GL_TEXTURE_2D, 0 );
		glState.currenttextures[glState.currenttmu] = 0;
		const char *psNewName = GenerateImageMappingName(name);
		Q_strncpyz(image->imgName, psNewName, sizeof(image->imgName));
		AllocatedImages[ image->imgName ] = image;
		return image;
	}
	return NULL;
}

static void JK_TpNoteMiss(const char *name, const jkTexCacheHdr_t *key, unsigned settings)
{
	if (jkTpBroken) return;
	if (jkTpPendCount == jkTpPendCap)
	{
		const unsigned nc = jkTpPendCap ? jkTpPendCap * 2 : 128;
		jkTpPending_t *np = (jkTpPending_t *)realloc(jkTpPend, nc * sizeof(jkTpPending_t));
		if (!np) return;	/* not saved this time; loads from the file again next time */
		jkTpPend = np; jkTpPendCap = nc;
	}
	jkTpPending_t *p = &jkTpPend[jkTpPendCount++];
	Q_strncpyz(p->name, name, sizeof(p->name));
	p->hdr = *key;
	p->settings = settings;
}

/* Appends every noted texture that is still loaded and built to tex.jtd
 * in one write, then rewrites tex.jti. Called before the level-end purge,
 * so textures loaded earlier (menus) are still here. */
static unsigned jkTpDeferred = 0;	/* M5B61 TPSPREAD: entries left for a later save point */
static void JK_TpSave(const char *why)
{
	if (!jkTpPendCount) return;
	const unsigned long long t0 = jkProfNow();
	JK_TpLoadIndex();
	const unsigned oldData = jkTpDataBytes;
	if (jkTpReadOpen) { JK_SdClose(jkTpReadHandle); jkTpReadOpen = 0; }
	unsigned n = 0, hdrBytes = 0, unbuilt = 0;
	for (unsigned i = 0; i < jkTpPendCount; i++) hdrBytes += (sizeof(jkTexCacheHdr_t) + strlen(jkTpPend[i].name) + 3u) & ~3u;
	unsigned char *hbuf = (unsigned char *)malloc(hdrBytes ? hdrBytes : 4);
	const void **parts = (const void **)malloc(jkTpPendCount * 2 * sizeof(void *));
	unsigned *sizes = (unsigned *)malloc(jkTpPendCount * 2 * sizeof(unsigned));
	unsigned *offs = (unsigned *)malloc(jkTpPendCount * 2 * sizeof(unsigned));
	jkTpIdxEnt_t *ents = (jkTpIdxEnt_t *)malloc(jkTpPendCount * sizeof(jkTpIdxEnt_t));
	if (!hbuf || !parts || !sizes || !offs || !ents || !JK_TpIdxGrow(jkTpCount + jkTpPendCount))
	{
		free(hbuf); free(parts); free(sizes); free(offs); free(ents);
		HLog("M5B59 TEXPACK LOADPROF %s: no memory to save %u textures; they load from the files next time", why, jkTpPendCount);
		jkTpPendCount = 0;
		return;
	}
	unsigned hofs = 0, fofs = jkTpDataBytes, np = 0, keep = 0;
	for (unsigned i = 0; i < jkTpPendCount; i++)
	{
		jkTpPending_t *p = &jkTpPend[i];
		AllocatedImages_t::iterator it = AllocatedImages.find(GenerateImageMappingName(p->name));
		if (it == AllocatedImages.end()) continue;	/* already purged */
		image_t *img = it->second;
		JkaTexCacheRec rec;
		const void *data = NULL;
		if (!jkaGLTexCacheInfo(img->texnum, &rec, &data))
		{	/* not drawn yet, so not built: kept for the next save (the next level's load end) */
			unbuilt++;
			if (keep != i) jkTpPend[keep] = *p;
			keep++;
			continue;
		}
		/* the same name may have been noted twice (loaded, purged, loaded again) */
		const unsigned kh = p->hdr.keyHash ^ p->settings;
		int dup = 0;
		for (unsigned k = 0; k < n && !dup; k++) dup = ents[k].keyHash == kh && ents[k].settings == p->settings;
		if (!dup && jkTpTable)	/* or saved by an earlier save */
			for (unsigned slot = kh & (jkTpTableSize - 1); jkTpTable[slot] >= 0 && !dup; slot = (slot + 1) & (jkTpTableSize - 1))
				dup = jkTpIdx[jkTpTable[slot]].keyHash == kh && jkTpIdx[jkTpTable[slot]].settings == p->settings;
		if (dup) continue;
		if (n && (fofs - oldData) + ((sizeof(jkTexCacheHdr_t) + strlen(p->name) + 3u) & ~3u) + rec.bytes > JK_TP_SAVECAP)
		{	/* M5B61 TPSPREAD: saved at the next save point if still loaded */
			jkTpDeferred++;
			if (keep != i) jkTpPend[keep] = *p;
			keep++;
			continue;
		}
		jkTexCacheHdr_t hdr = p->hdr;
		hdr.rec = rec;
		hdr.internalFormat = img->internalFormat;
		hdr.uploadW = img->width;
		hdr.uploadH = img->height;
		hdr.nameLen = (int)strlen(p->name);
		const unsigned hlen = (sizeof(hdr) + hdr.nameLen + 3u) & ~3u;
		if (fofs + hlen + rec.bytes > JK_TP_MAXDATA) break;
		memset(hbuf + hofs, 0, hlen);
		memcpy(hbuf + hofs, &hdr, sizeof(hdr));
		memcpy(hbuf + hofs + sizeof(hdr), p->name, hdr.nameLen);
		parts[np] = hbuf + hofs; sizes[np] = hlen; offs[np] = fofs; np++;
		parts[np] = data; sizes[np] = rec.bytes; offs[np] = fofs + hlen; np++;
		ents[n].keyHash = kh;
		ents[n].offset = fofs;
		ents[n].size = hlen + rec.bytes;
		ents[n].blobFnv = jkaGLTexHash(data, rec.bytes);
		ents[n].settings = p->settings;
		n++;
		hofs += hlen;
		fofs += hlen + rec.bytes;
	}
	jkTpUnbuilt += unbuilt;
	jkTpPendCount = keep;	/* the unbuilt ones, packed at the front (written slots are all behind them) */
	int ok = 1;
	if (n)
	{
		JK_SdMkdir("/jka");
		JK_SdMkdir(JK_TC_ROOT);
		ok = JK_SdWriteParts(JK_TP_DATA, parts, sizes, offs, (int)np);
		if (ok)
		{
			/* the index goes last: a save cut short leaves the old index, which never points past its own data */
			memcpy(jkTpIdx + jkTpCount, ents, n * sizeof(jkTpIdxEnt_t));
			jkTpIdxHdr_t ih;
			memset(&ih, 0, sizeof(ih));
			ih.magic = JK_TP_MAGIC; ih.version = JK_TP_VERSION;
			ih.count = jkTpCount + n; ih.dataBytes = fofs;
			const void *ip[2] = { &ih, jkTpIdx };
			const unsigned is[2] = { sizeof(ih), ih.count * (unsigned)sizeof(jkTpIdxEnt_t) };
			const unsigned io[2] = { 0, sizeof(ih) };
			JK_SdDelete(JK_TP_INDEX JK_TP_TMPEXT);
			ok = JK_SdWriteParts(JK_TP_INDEX JK_TP_TMPEXT, ip, is, io, 2) && JK_SdReplace(JK_TP_INDEX JK_TP_TMPEXT, JK_TP_INDEX);
			if (ok) { jkTpCount = ih.count; jkTpDataBytes = fofs; JK_TpTableBuild(); }
		}
		if (!ok)
		{
			jkTpBroken = 1;
			HLog("M5B59 TEXPACK LOADPROF %s: saving failed; the pack keeps what it had and saving stops this session", why);
		}
	}
	free(hbuf); free(parts); free(sizes); free(offs); free(ents);
	const unsigned long long dt = jkProfNow() - t0;
	jkTpSaveTicks += dt;
	const unsigned savedBytes = (ok && n) ? fofs - oldData : 0;
	if (ok && n) { jkTpSaved += n; jkTpSavedBytes += savedBytes; }
	HLog("M5B59 TEXPACK LOADPROF %s saved=%u (%u KB) unbuilt=%u in %u ms; pack now %u textures %u KB; M5B61 left for the next save point=%u",
		why, ok ? n : 0, savedBytes >> 10, unbuilt, JK_TcMs(dt), jkTpCount, jkTpDataBytes >> 10, keep - unbuilt);
}

static void JK_TpStats(const char *why)
{
	HLog("M5B59 TEXPACK LOADPROF %s hits=%u in %u ms misses=%u bad=%u saved=%u unbuilt=%u save=%u ms",
		why, jkTpHits, JK_TcMs(jkTpHitTicks), jkTpMisses, jkTpBad, jkTpSaved, jkTpUnbuilt, JK_TcMs(jkTpSaveTicks));
}
#endif /* __3DS__ TEXCACHE */

/*
===============
R_FindImageFile

Finds or loads the given image.
Returns NULL if it fails, not a default image.
==============
*/
image_t	*R_FindImageFile( const char *name, qboolean mipmap, qboolean allowPicmip, qboolean allowTC, int glWrapClampMode ) {
	image_t	*image;
	int		width, height;
	byte	*pic;

	if (!name) {
		return NULL;
	}

	// need to do this here as well as in R_CreateImage, or R_FindImageFile_NoLoad() may complain about
	//	different clamp parms used...
	//
	if(glConfig.clampToEdgeAvailable && glWrapClampMode == GL_CLAMP) {
		glWrapClampMode = GL_CLAMP_TO_EDGE;
	}

	image = R_FindImageFile_NoLoad(name, mipmap, allowPicmip, allowTC, glWrapClampMode );
	if (image) {
		return image;
	}

#ifdef __3DS__
	/* JK M5B59 TEXPACK */
	const int jkTpOn = JK_TpEnabled() && name[0] != '*' && name[0] != '$' && strlen(name) < MAX_QPATH;
	jkTexCacheHdr_t jkTpKey;
	unsigned jkTpSet = 0;
	if (jkTpOn)
	{
		const unsigned long long jkTpT0 = jkProfNow();
		JK_TcKey(name, mipmap, allowPicmip, allowTC, &jkTpKey);
		jkTpSet = JK_TpSettings();
		image = JK_TpLookup(name, &jkTpKey, jkTpSet, glWrapClampMode);
		jkTpHitTicks += jkProfNow() - jkTpT0;
		if (image)
		{
			jkTpHits++;
			jkProfTicks[JKP_PNGDECODE] += jkProfNow() - jkTpT0;	/* texcachehit */
			jkProfCount[JKP_PNGDECODE]++;
			return image;
		}
		jkTpMisses++;
	}
	jkTexCacheHdr_t jkTcKey;
	int jkTcMayWrite = 0;
	const int jkTcOn = JK_TcEnabled() && name[0] != '*' && name[0] != '$' && strlen(name) < MAX_QPATH;
	if (jkTcOn)
	{
		unsigned long long jkTcT0 = jkProfNow();
		jkTexCacheHdr_t jkTcHdr;
		JK_TcKey(name, mipmap, allowPicmip, allowTC, &jkTcKey);
		void *jkTcBytes = JK_TcRead(name, &jkTcKey, &jkTcHdr, &jkTcMayWrite);
		if (jkTcBytes)
		{
			image = JK_TcCreateImage(name, &jkTcHdr, jkTcBytes, glWrapClampMode);
			free(jkTcBytes);
			jkProfTicks[JKP_PNGDECODE] += jkProfNow() - jkTcT0;	/* texcachehit */
			jkProfCount[JKP_PNGDECODE]++;
			if (image)
			{
				jkTcHits++;
				jkTcHitBytes += jkTcHdr.rec.bytes;
				if (jkTcHits == 1 || (jkTcHits % 256) == 0) JK_TcStats("progress");
				return image;
			}
		}
		jkTcMisses++;
	}
#endif
	//
	// load the pic from disk
	//
#ifdef __3DS__
	unsigned long long jkT0 = jkProfNow(); /* M5B37 LOADPROF */
#endif
#ifdef __3DS__
	jkJpegHalfHint = (allowPicmip && r_picmip->integer > 0) ? 1 : 0;
	jkJpegHalved = 0;
#endif
	R_LoadImage( name, &pic, &width, &height );
#ifdef __3DS__
	jkJpegHalfHint = 0;
	unsigned long long jkT1 = jkProfNow();
	jkProfTicks[JKP_IMGDECODE] += jkT1 - jkT0;
	jkProfCount[JKP_IMGDECODE]++;
#endif
	if ( !pic ) {
        return NULL;
	}

#ifdef __3DS__
	if (jkJpegHalved)
	{
		jkPicmipCredit = 1;	/* consumed by this image's Upload32 */
		jkJpegHalved = 0;
		if (jkJpegHalfCount++ == 0)
			Com_Printf("M5B42 JPGHALF first half-size decode %s (%dx%d)\n", name, width, height);
	}
#endif
#ifdef __3DS__
	if (jkTcOn && jkTcMayWrite && !jkTcWriteStopped && jkTcWriteFails < 8) jkaGLTexCaptureArm();
#endif
#ifdef __3DS__
	/* JK M5B51 ETCART: single-level art loaded from a file may be stored
	 * ETC1 by the GL layer when it is big and fully opaque. Fonts stay
	 * 16-bit (crisp glyph edges). */
	if (!mipmap && Q_stricmpn(name, "fonts/", 6) != 0) jkaGLSetStaticArtHint(1);
#endif
	image = R_CreateImage( ( char * ) name, pic, width, height, GL_RGBA, mipmap, allowPicmip, allowTC, glWrapClampMode );
#ifdef __3DS__
	if (jkTpOn && image) JK_TpNoteMiss(name, &jkTpKey, jkTpSet);	/* M5B59 TEXPACK: saved at level end once built */
	jkaGLSetStaticArtHint(0);
	jkPicmipCredit = 0;	/* not consumed if the name was already loaded */
	{
		JkaTexCacheRec jkTcRec;
		void *jkTcBytes = NULL;
		if (jkaGLTexCaptureTake(&jkTcRec, &jkTcBytes))
		{
			if (image)
			{
				unsigned long long jkTcT0 = jkProfNow();
				jkTcKey.rec = jkTcRec;
				jkTcKey.internalFormat = image->internalFormat;
				jkTcKey.uploadW = image->width;
				jkTcKey.uploadH = image->height;
				JK_TcWrite(name, &jkTcKey, jkTcBytes);
				jkProfTicks[JKP_JPGDECODE] += jkProfNow() - jkTcT0;	/* texcachewrite */
				jkProfCount[JKP_JPGDECODE]++;
			}
			free(jkTcBytes);
		}
		/* M5B43 NOSUBCOPY: file images are never TexSub'd; drop the
		 * GL layer's retained CPU copy of an uncompressed build. */
		if (image)
		{
			GL_Bind(image);
			jkaGLTexReleaseCpuCopy();
			qglBindTexture( GL_TEXTURE_2D, 0 );
			glState.currenttextures[glState.currenttmu] = 0;
		}
	}
#endif
	R_Free( pic );
#ifdef __3DS__
	jkProfTicks[JKP_IMGUPLOAD] += jkProfNow() - jkT1;
	jkProfCount[JKP_IMGUPLOAD]++;
#endif
	return image;
}


/*
================
R_CreateDlightImage
================
*/
#define	DLIGHT_SIZE	64
static void R_CreateDlightImage( void )
{
#ifdef JK2_MODE
	int		x,y;
	byte	data[DLIGHT_SIZE][DLIGHT_SIZE][4];
	int		xs, ys;
	int b;

	// The old code claims to have made a centered inverse-square falloff blob for dynamic lighting
	//	and it looked nasty, so, just doing something simpler that seems to have a much softer result
	for ( x = 0; x < DLIGHT_SIZE; x++ )
	{
		for ( y = 0; y < DLIGHT_SIZE; y++ )
		{
			xs = (DLIGHT_SIZE * 0.5f - x);
			ys = (DLIGHT_SIZE * 0.5f - y);

            b = 255 - sqrt((double) xs * xs + ys * ys ) * 9.0f; // try and generate numbers in the range of 255-0

			// should be close, but clamp anyway
			if ( b > 255 )
			{
				b = 255;
			}
			else if ( b < 0 )
			{
				b = 0;
			}
			data[y][x][0] =
			data[y][x][1] =
			data[y][x][2] = b;
			data[y][x][3] = 255;
		}
	}
	tr.dlightImage = R_CreateImage("*dlight", (byte *)data, DLIGHT_SIZE, DLIGHT_SIZE, GL_RGBA, qfalse, qfalse, qfalse, GL_CLAMP );
#else
	int		width, height;
	byte	*pic;

	R_LoadImage("gfx/2d/dlight", &pic, &width, &height);
	if (pic)
	{
		tr.dlightImage = R_CreateImage("*dlight", pic, width, height, GL_RGBA, qfalse, qfalse, qfalse, GL_CLAMP );
		R_Free(pic);
	}
	else
	{	// if we dont get a successful load
		int		x,y;
		byte	data[DLIGHT_SIZE][DLIGHT_SIZE][4];
		int		b;

		// make a centered inverse-square falloff blob for dynamic lighting
		for (x=0 ; x<DLIGHT_SIZE ; x++) {
			for (y=0 ; y<DLIGHT_SIZE ; y++) {
				float	d;

				d = ( DLIGHT_SIZE/2 - 0.5f - x ) * ( DLIGHT_SIZE/2 - 0.5f - x ) +
					( DLIGHT_SIZE/2 - 0.5f - y ) * ( DLIGHT_SIZE/2 - 0.5f - y );
				b = 4000 / d;
				if (b > 255) {
					b = 255;
				} else if ( b < 75 ) {
					b = 0;
				}
				data[y][x][0] =
					data[y][x][1] =
					data[y][x][2] = b;
				data[y][x][3] = 255;
			}
		}
		tr.dlightImage = R_CreateImage("*dlight", (byte *)data, DLIGHT_SIZE, DLIGHT_SIZE, GL_RGBA, qfalse, qfalse, qfalse, GL_CLAMP );
	}
#endif
}

/*
=================
R_InitFogTable
=================
*/
void R_InitFogTable( void ) {
	int		i;
	float	d;
	float	exp;

	exp = 0.5;

	for ( i = 0 ; i < FOG_TABLE_SIZE ; i++ ) {
		d = pow ( (float)i/(FOG_TABLE_SIZE-1), exp );

		tr.fogTable[i] = d;
	}
}

/*
================
R_FogFactor

Returns a 0.0 to 1.0 fog density value
This is called for each texel of the fog texture on startup
and for each vertex of transparent shaders in fog dynamically
================
*/
float	R_FogFactor( float s, float t ) {
	float	d;

	s -= 1.0/512;
	if ( s < 0 ) {
		return 0;
	}
	if ( t < 1.0/32 ) {
		return 0;
	}
	if ( t < 31.0/32 ) {
		s *= (t - 1.0f/32.0f) / (30.0f/32.0f);
	}

	// we need to leave a lot of clamp range
	s *= 8;

	if ( s > 1.0 ) {
		s = 1.0;
	}

	d = tr.fogTable[ (int)(s * (FOG_TABLE_SIZE-1)) ];

	return d;
}

/*
================
R_CreateFogImage
================
*/
#define	FOG_S	256
#define	FOG_T	32
static void R_CreateFogImage( void ) {
	int		x,y;
	byte	*data;
	float	d;
	float	borderColor[4];

	data = (byte*) R_Malloc( FOG_S * FOG_T * 4, TAG_TEMP_WORKSPACE, qfalse );

	// S is distance, T is depth
	for (x=0 ; x<FOG_S ; x++) {
		for (y=0 ; y<FOG_T ; y++) {
			d = R_FogFactor( ( x + 0.5f ) / FOG_S, ( y + 0.5f ) / FOG_T );

			data[(y*FOG_S+x)*4+0] =
			data[(y*FOG_S+x)*4+1] =
			data[(y*FOG_S+x)*4+2] = 255;
			data[(y*FOG_S+x)*4+3] = 255*d;
		}
	}
	// standard openGL clamping doesn't really do what we want -- it includes
	// the border color at the edges.  OpenGL 1.2 has clamp-to-edge, which does
	// what we want.
	tr.fogImage = R_CreateImage("*fog", (byte *)data, FOG_S, FOG_T, GL_RGBA, qfalse, qfalse, qfalse, GL_CLAMP);
	R_Free( data );

	borderColor[0] = 1.0;
	borderColor[1] = 1.0;
	borderColor[2] = 1.0;
	borderColor[3] = 1;

	qglTexParameterfv( GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor );
}

/*
==================
R_CreateDefaultImage
==================
*/
#define	DEFAULT_SIZE	16
static void R_CreateDefaultImage( void ) {
	int		x;
	byte	data[DEFAULT_SIZE][DEFAULT_SIZE][4];

	// the default image will be a box, to allow you to see the mapping coordinates
	memset( data, 32, sizeof( data ) );
	for ( x = 0 ; x < DEFAULT_SIZE ; x++ ) {
		data[0][x][0] =
		data[0][x][1] =
		data[0][x][2] =
		data[0][x][3] = 255;

		data[x][0][0] =
		data[x][0][1] =
		data[x][0][2] =
		data[x][0][3] = 255;

		data[DEFAULT_SIZE-1][x][0] =
		data[DEFAULT_SIZE-1][x][1] =
		data[DEFAULT_SIZE-1][x][2] =
		data[DEFAULT_SIZE-1][x][3] = 255;

		data[x][DEFAULT_SIZE-1][0] =
		data[x][DEFAULT_SIZE-1][1] =
		data[x][DEFAULT_SIZE-1][2] =
		data[x][DEFAULT_SIZE-1][3] = 255;
	}
	tr.defaultImage = R_CreateImage("*default", (byte *)data, DEFAULT_SIZE, DEFAULT_SIZE, GL_RGBA, qtrue, qfalse, qtrue, GL_REPEAT);
}

/*
==================
R_CreateBuiltinImages
==================
*/
void R_UpdateSaveGameImage(const char *filename);

void R_CreateBuiltinImages( void ) {
	int		x,y;
	byte	data[DEFAULT_SIZE][DEFAULT_SIZE][4];

	R_CreateDefaultImage();

	// we use a solid white image instead of disabling texturing
	memset( data, 255, sizeof( data ) );

	tr.whiteImage = R_CreateImage("*white", (byte *)data, 8, 8, GL_RGBA, qfalse, qfalse, qtrue, GL_REPEAT);

	tr.screenImage = R_CreateImage("*screen", (byte *)data, 8, 8, GL_RGBA, qfalse, qfalse, qfalse, GL_REPEAT );


#ifdef __3DS__
	/* JK M5B48: no dynamic glow on this GL (rectangle textures are not
	 * offered; g_bDynamicGlowSupported stays false), so the three glow
	 * images are not created. Creating them left GL_INVALID_ENUM pending
	 * for the next texture upload's GL_CheckErrors. The numbers are still
	 * reserved so texture numbering matches the earlier builds. */
	tr.screenGlow = 1024 + giTextureBindNum++;
	tr.sceneImage = 1024 + giTextureBindNum++;
	tr.blurImage = 1024 + giTextureBindNum++;
	if (0)
	{
#endif
	// Create the scene glow image. - AReis
	tr.screenGlow = 1024 + giTextureBindNum++;
	qglDisable( GL_TEXTURE_2D );
	qglEnable( GL_TEXTURE_RECTANGLE_ARB );
	qglBindTexture( GL_TEXTURE_RECTANGLE_ARB, tr.screenGlow );
	qglTexImage2D( GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA16, glConfig.vidWidth, glConfig.vidHeight, 0, GL_RGB, GL_FLOAT, 0 );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );

	// Create the scene image. - AReis
	tr.sceneImage = 1024 + giTextureBindNum++;
	qglBindTexture( GL_TEXTURE_RECTANGLE_ARB, tr.sceneImage );
	qglTexImage2D( GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA16, glConfig.vidWidth, glConfig.vidHeight, 0, GL_RGB, GL_FLOAT, 0 );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );

	// Create the minimized scene blur image.
	if ( r_DynamicGlowWidth->integer > glConfig.vidWidth  )
	{
		r_DynamicGlowWidth->integer = glConfig.vidWidth;
	}
	if ( r_DynamicGlowHeight->integer > glConfig.vidHeight  )
	{
		r_DynamicGlowHeight->integer = glConfig.vidHeight;
	}
	tr.blurImage = 1024 + giTextureBindNum++;
	qglBindTexture( GL_TEXTURE_RECTANGLE_ARB, tr.blurImage );
	qglTexImage2D( GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA16, r_DynamicGlowWidth->integer, r_DynamicGlowHeight->integer, 0, GL_RGB, GL_FLOAT, 0 );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	qglTexParameteri( GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	qglDisable( GL_TEXTURE_RECTANGLE_ARB );
#ifdef __3DS__
	}
#endif
	qglEnable( GL_TEXTURE_2D );


	// with overbright bits active, we need an image which is some fraction of full color,
	// for default lightmaps, etc
	for (x=0 ; x<DEFAULT_SIZE ; x++) {
		for (y=0 ; y<DEFAULT_SIZE ; y++) {
			data[y][x][0] =
			data[y][x][1] =
			data[y][x][2] = tr.identityLightByte;
			data[y][x][3] = 255;
		}
	}


	tr.identityLightImage = R_CreateImage("*identityLight", (byte *)data, 8, 8, GL_RGBA, qfalse, qfalse, qtrue, GL_REPEAT);

	// scratchimage is usually used for cinematic drawing
	for(x=0;x<NUM_SCRATCH_IMAGES;x++) {
		// scratchimage is usually used for cinematic drawing
		tr.scratchImage[x] = R_CreateImage(va("*scratch%d",x), (byte *)data, DEFAULT_SIZE, DEFAULT_SIZE, GL_RGBA, qfalse, qfalse, qfalse, GL_CLAMP);
	}

	R_CreateDlightImage();
	R_CreateFogImage();
}


/*
===============
R_SetColorMappings
===============
*/
void R_SetColorMappings( void ) {
	int		i, j;
	float	g;
	int		inf;
	int		shift;

	// setup the overbright lighting
	tr.overbrightBits = r_overBrightBits->integer;
	if ( !glConfig.deviceSupportsGamma ) {
		tr.overbrightBits = 0;		// need hardware gamma for overbright
	}

	// never overbright in windowed mode
	if ( !glConfig.isFullscreen )
	{
		tr.overbrightBits = 0;
	}

	if ( tr.overbrightBits > 1 ) {
		tr.overbrightBits = 1;
	}
	if ( tr.overbrightBits < 0 ) {
		tr.overbrightBits = 0;
	}

	tr.identityLight = 1.0 / ( 1 << tr.overbrightBits );
	tr.identityLightByte = 255 * tr.identityLight;


	if ( r_intensity->value < 1.0f ) {
		ri.Cvar_Set( "r_intensity", "1.0" );
	}

	if ( r_gamma->value < 0.5f ) {
		ri.Cvar_Set( "r_gamma", "0.5" );
	} else if ( r_gamma->value > 3.0f ) {
		ri.Cvar_Set( "r_gamma", "3.0" );
	}

	g = r_gamma->value;

	shift = tr.overbrightBits;

	for ( i = 0; i < 256; i++ ) {
		if ( g == 1 ) {
			inf = i;
		} else {
			inf = 255 * pow ( i/255.0f, 1.0f / g ) + 0.5f;
		}
		inf <<= shift;
		if (inf < 0) {
			inf = 0;
		}
		if (inf > 255) {
			inf = 255;
		}
		s_gammatable[i] = inf;
	}

	for (i=0 ; i<256 ; i++) {
		j = i * r_intensity->value;
		if (j > 255) {
			j = 255;
		}
		s_intensitytable[i] = j;
	}

	if ( glConfig.deviceSupportsGamma )
	{
		ri.WIN_SetGamma( &glConfig, s_gammatable, s_gammatable, s_gammatable );
	}
}

/*
===============
R_InitImages
===============
*/
void	R_InitImages( void ) {
	//memset(hashTable, 0, sizeof(hashTable));	// DO NOT DO THIS NOW (because of image cacheing)	-ste.

	// build brightness translation tables
	R_SetColorMappings();

	// create default texture and white texture
	R_CreateBuiltinImages();
}

/*
===============
R_DeleteTextures
===============
*/
// (only gets called during vid_restart now (and app exit), not during map load)
//
void R_DeleteTextures( void ) {

	R_Images_Clear();
	GL_ResetBinds();
}

