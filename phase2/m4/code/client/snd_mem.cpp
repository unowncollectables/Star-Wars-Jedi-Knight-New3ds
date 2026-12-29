/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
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

// snd_mem.c: sound caching
#include "../server/exe_headers.h"

#include "snd_local.h"
#include "cl_mp3.h"

#include <string>

#ifdef USE_OPENAL
// Open AL
void S_PreProcessLipSync(sfx_t *sfx);
extern int s_UseOpenAL;
#endif
/*
===============================================================================

WAV loading

===============================================================================
*/

byte	*data_p;
byte 	*iff_end;
byte 	*last_chunk;
byte 	*iff_data;
int 	iff_chunk_len;
extern sfx_t		s_knownSfx[];
extern	int			s_numSfx;

extern cvar_t		*s_lip_threshold_1;
extern cvar_t		*s_lip_threshold_2;
extern cvar_t		*s_lip_threshold_3;
extern cvar_t		*s_lip_threshold_4;

short GetLittleShort(void)
{
	short val = 0;
	val = *data_p;
	val = (short)(val + (*(data_p+1)<<8));
	data_p += 2;
	return val;
}

int GetLittleLong(void)
{
	int val = 0;
	val = *data_p;
	val = val + (*(data_p+1)<<8);
	val = val + (*(data_p+2)<<16);
	val = val + (*(data_p+3)<<24);
	data_p += 4;
	return val;
}

void FindNextChunk(const char *name)
{
	while (1)
	{
		data_p=last_chunk;

		if (data_p >= iff_end)
		{	// didn't find the chunk
			data_p = NULL;
			return;
		}

		data_p += 4;
		iff_chunk_len = GetLittleLong();
		if (iff_chunk_len < 0)
		{
			data_p = NULL;
			return;
		}
		data_p -= 8;
		last_chunk = data_p + 8 + ( (iff_chunk_len + 1) & ~1 );
		if (!strncmp((char *)data_p, name, 4))
			return;
	}
}

void FindChunk(const char *name)
{
	last_chunk = iff_data;
	FindNextChunk (name);
}


void DumpChunks(void)
{
	char	str[5];

	str[4] = 0;
	data_p=iff_data;
	do
	{
		memcpy (str, data_p, 4);
		data_p += 4;
		iff_chunk_len = GetLittleLong();
		Com_Printf ("0x%x : %s (%d)\n", (intptr_t)(data_p - 4), str, iff_chunk_len);
		data_p += (iff_chunk_len + 1) & ~1;
	} while (data_p < iff_end);
}

/*
============
GetWavinfo
============
*/
wavinfo_t GetWavinfo (const char *name, byte *wav, int wavlength)
{
	wavinfo_t	info;
	int		samples;

	memset (&info, 0, sizeof(info));

	if (!wav)
		return info;

	iff_data = wav;
	iff_end = wav + wavlength;

// find "RIFF" chunk
	FindChunk("RIFF");
	if (!(data_p && !strncmp((char *)data_p+8, "WAVE", 4)))
	{
		Com_Printf("Missing RIFF/WAVE chunks\n");
		return info;
	}

// get "fmt " chunk
	iff_data = data_p + 12;
// DumpChunks ();

	FindChunk("fmt ");
	if (!data_p)
	{
		Com_Printf("Missing fmt chunk\n");
		return info;
	}
	data_p += 8;
	info.format = GetLittleShort();
	info.channels = GetLittleShort();
	info.rate = GetLittleLong();
	data_p += 4+2;
	info.width = GetLittleShort() / 8;

	if (info.format != 1)
	{
		Com_Printf("Microsoft PCM format only\n");
		return info;
	}


// find data chunk
	FindChunk("data");
	if (!data_p)
	{
		Com_Printf("Missing data chunk\n");
		return info;
	}

	data_p += 4;
	samples = GetLittleLong () / info.width;

	if (info.samples)
	{
		if (samples < info.samples)
			Com_Error (ERR_DROP, "Sound %s has a bad loop length", name);
	}
	else
		info.samples = samples;

	info.dataofs = data_p - wav;


	return info;
}


/*
================
ResampleSfx

resample / decimate to the current source rate
================
*/
void ResampleSfx (sfx_t *sfx, int iInRate, int iInWidth, byte *pData)
{
	int		iOutCount;
	int		iSrcSample;
	float	fStepScale;
	int		i;
	int		iSample;
	unsigned int uiSampleFrac, uiFracStep;	// uiSampleFrac MUST be unsigned, or large samples (eg music tracks) crash

	fStepScale = (float)iInRate / dma.speed;	// this is usually 0.5, 1, or 2

	// When stepscale is > 1 (we're downsampling), we really ought to run a low pass filter on the samples

	iOutCount = (int)(sfx->iSoundLengthInSamples / fStepScale);
	sfx->iSoundLengthInSamples = iOutCount;

	sfx->pSoundData = (short *) SND_malloc( sfx->iSoundLengthInSamples*2 ,sfx );

	sfx->fVolRange	= 0;
	uiSampleFrac	= 0;
	uiFracStep		= (int)(fStepScale*256);

	for (i=0 ; i<sfx->iSoundLengthInSamples ; i++)
	{
		iSrcSample = uiSampleFrac >> 8;
		uiSampleFrac += uiFracStep;
		if (iInWidth == 2) {
			iSample = LittleShort ( ((short *)pData)[iSrcSample] );
		} else {
			iSample = (unsigned int)( (unsigned char)(pData[iSrcSample]) - 128) << 8;
		}

		sfx->pSoundData[i] = (short)iSample;

		// work out max vol for this sample...
		//
		if (iSample < 0)
			iSample = -iSample;
		if (sfx->fVolRange < (iSample >> 8) )
		{
			sfx->fVolRange =  iSample >> 8;
		}
	}
}


//=============================================================================


void S_LoadSound_Finalize(wavinfo_t	*info, sfx_t *sfx, byte *data)
{
	//float	stepscale	= (float)info->rate / dma.speed;
	//int		len			= (int)(info->samples / stepscale);

	//len *= info->width;

	sfx->eSoundCompressionMethod = ct_16;
	sfx->iSoundLengthInSamples	 = info->samples;
	ResampleSfx( sfx, info->rate, info->width, data + info->dataofs );
}





// maybe I'm re-inventing the wheel, here, but I can't see any functions that already do this, so...
//
char *Filename_WithoutPath(const char *psFilename)
{
	static char sString[MAX_QPATH];	// !!
	const char *p = strrchr(psFilename,'\\');

  	if (!p++)
		p=psFilename;

	strcpy(sString,p);

	return sString;

}

// returns (eg) "\dir\name" for "\dir\name.bmp"
//
char *Filename_WithoutExt(const char *psFilename)
{
	static char sString[MAX_QPATH];	// !

	strcpy(sString,psFilename);

	char *p = strrchr(sString,'.');
	char *p2= strrchr(sString,'\\');

	// special check, make sure the first suffix we found from the end wasn't just a directory suffix (eg on a path'd filename with no extension anyway)
	//
	if (p && (p2==0 || (p2 && p>p2)))
		*p=0;

	return sString;

}



int iFilesFound;
int iFilesUpdated;
int iErrors;
qboolean qbForceRescan;
qboolean qbForceStereo;
std::string strErrors;

void R_CheckMP3s( const char *psDir )
{
//	Com_Printf(va("Scanning Dir: %s\n",psDir));
	Com_Printf(".");	// stops useful info scrolling off screen

	char	**sysFiles, **dirFiles;
	int		numSysFiles, i, numdirs;

	dirFiles = FS_ListFiles( psDir, "/", &numdirs);
	if (numdirs > 2)
	{
		for (i=2;i<numdirs;i++)
		{
			char	sDirName[MAX_QPATH];
			sprintf(sDirName, "%s\\%s", psDir, dirFiles[i]);
			R_CheckMP3s(sDirName);
		}
	}

	sysFiles = FS_ListFiles( psDir, ".mp3", &numSysFiles );
	for(i=0; i<numSysFiles; i++)
	{
		char	sFilename[MAX_QPATH];
		sprintf(sFilename,"%s\\%s", psDir, sysFiles[i]);

		Com_Printf("%sFound file: %s",!i?"\n":"",sFilename);

		iFilesFound++;

		// read it in...
		//
		byte *pbData = NULL;
		int iSize = FS_ReadFile( sFilename, (void **)&pbData);

		if (pbData)
		{
			id3v1_1* pTAG;

			// do NOT check 'qbForceRescan' here as an opt, because we need to actually fill in 'pTAG' if there is one...
			//
			qboolean qbTagNeedsUpdating = (/* qbForceRescan || */ !MP3_ReadSpecialTagInfo(pbData, iSize, &pTAG))?qtrue:qfalse;

			if (pTAG == NULL || qbTagNeedsUpdating || qbForceRescan)
			{
				Com_Printf(" ( Updating )\n");

				// I need to scan this file to get the volume...
				//
				// For EF1 I used a temp sfx_t struct, but I can't do that now with this new alloc scheme,
				//	I have to ask for it legally, so I'll keep re-using one, and restoring it's name after use.
				//	(slightly dodgy, but works ok if no-one else changes stuff)
				//
				//sfx_t SFX = {0};
				extern sfx_t *S_FindName( const char *name );
				//
				static sfx_t *pSFX = NULL;
				const char sReservedSFXEntrynameForMP3[] = "reserved_for_mp3";	// ( strlen() < MAX_QPATH )

				if (pSFX == NULL)	// once only
				{
					pSFX = S_FindName(sReservedSFXEntrynameForMP3);	// always returns, else ERR_FATAL
				}

				if (MP3_IsValid(sFilename,pbData, iSize, qbForceStereo))
				{
					wavinfo_t info;

					int iRawPCMDataSize = MP3_GetUnpackedSize(sFilename, pbData, iSize, qtrue, qbForceStereo);

					if (iRawPCMDataSize)	// should always be true, unless file is fucked, in which case, stop this conversion process
					{
						float fMaxVol = 128;	// any old default
						int iActualUnpackedSize = iRawPCMDataSize;	// default, override later if not doing music

						if (!qbForceStereo)	// no point for stereo files, which are for music and therefore no lip-sync
						{
							byte *pbUnpackBuffer = (byte *) Z_Malloc( iRawPCMDataSize+10, TAG_TEMP_WORKSPACE, qfalse );	// won't return if fails

							iActualUnpackedSize = MP3_UnpackRawPCM( sFilename, pbData, iSize, pbUnpackBuffer );
							if (iActualUnpackedSize != iRawPCMDataSize)
							{
								Com_Error(ERR_DROP, "******* Whoah! MP3 %s unpacked to %d bytes, but size calc said %d!\n",sFilename,iActualUnpackedSize,iRawPCMDataSize);
							}

							// fake up a WAV structure so I can use the other post-load sound code such as volume calc for lip-synching
							//
							MP3_FakeUpWAVInfo( sFilename, pbData, iSize, iActualUnpackedSize,
												// these params are all references...
												info.format, info.rate, info.width, info.channels, info.samples, info.dataofs
												);

							S_LoadSound_Finalize(&info, pSFX, pbUnpackBuffer);	// all this just for lipsynch. Oh well.

							fMaxVol = pSFX->fVolRange;

							// free sfx->data...
							//
							{
								#ifndef INT_MIN
								#define INT_MIN     (-2147483647 - 1) /* minimum (signed) int value */
								#endif
								//
								pSFX->iLastTimeUsed = INT_MIN;		// force this to be oldest sound file, therefore disposable...
								pSFX->bInMemory = true;
								SND_FreeOldestSound();		// ... and do the disposal

								// now set our temp SFX struct back to default name so nothing else accidentally uses it...
								//
								strcpy(pSFX->sSoundName, sReservedSFXEntrynameForMP3);
								pSFX->bDefaultSound = false;
							}

//							OutputDebugString(va("File: \"%s\"   MaxVol %f\n",sFilename,pSFX->fVolRange));

							// other stuff...
							//
							Z_Free(pbUnpackBuffer);
						}

						// well, time to update the file now...
						//
						fileHandle_t f = FS_FOpenFileWrite( sFilename );
						if (f)
						{
							// write the file back out, but omitting the tag if there was one...
							//
							int iWritten = FS_Write(pbData, iSize-(pTAG?sizeof(*pTAG):0), f);

							if (iWritten)
							{
								// make up a new tag if we didn't find one in the original file...
								//
								id3v1_1 TAG;
								if (!pTAG)
								{
									pTAG = &TAG;
									memset(&TAG,0,sizeof(TAG));
									strncpy(pTAG->id,"TAG",3);
								}

								strncpy(pTAG->title,	Filename_WithoutPath(Filename_WithoutExt(sFilename)), sizeof(pTAG->title));
								strncpy(pTAG->artist,	"Raven Software",						sizeof(pTAG->artist)	);
								strncpy(pTAG->year,		"2002",									sizeof(pTAG->year)		);
								strncpy(pTAG->comment,	va("%s %g",sKEY_MAXVOL,fMaxVol),		sizeof(pTAG->comment)	);
								strncpy(pTAG->album,	va("%s %d",sKEY_UNCOMP,iActualUnpackedSize),sizeof(pTAG->album)	);

								if (FS_Write( pTAG, sizeof(*pTAG), f ))	// NZ = success
								{
									iFilesUpdated++;
								}
								else
								{
									Com_Printf("*********** Failed write to file \"%s\"!\n",sFilename);
									iErrors++;
									strErrors += va("Failed to write: \"%s\"\n",sFilename);
								}
							}
							else
							{
								Com_Printf("*********** Failed write to file \"%s\"!\n",sFilename);
								iErrors++;
								strErrors += va("Failed to write: \"%s\"\n",sFilename);
							}
							FS_FCloseFile( f );
						}
						else
						{
							Com_Printf("*********** Failed to re-open for write \"%s\"!\n",sFilename);
							iErrors++;
							strErrors += va("Failed to re-open for write: \"%s\"\n",sFilename);
						}
					}
					else
					{
						Com_Error(ERR_DROP, "******* This MP3 should be deleted: \"%s\"\n",sFilename);
					}
				}
				else
				{
					Com_Printf("*********** File was not a valid MP3!: \"%s\"\n",sFilename);
					iErrors++;
					strErrors += va("Not game-legal MP3 format: \"%s\"\n",sFilename);
				}
			}
			else
			{
				Com_Printf(" ( OK )\n");
			}

			FS_FreeFile( pbData );
		}
	}
	FS_FreeFileList( sysFiles );
	FS_FreeFileList( dirFiles );
}

// this console-function is for development purposes, and makes sure that sound/*.mp3 /s have tags in them
//	specifying stuff like their max volume (and uncompressed size) etc...
//
void S_MP3_CalcVols_f( void )
{
	char sStartDir[MAX_QPATH] = {"sound"};
	const char sUsage[] = "Usage: mp3_calcvols [-rescan] <startdir>\ne.g. mp3_calcvols sound/chars";

	if (Cmd_Argc() == 1 || Cmd_Argc()>4)	// 3 optional arguments
	{
		Com_Printf(sUsage);
		return;
	}

	S_StopAllSounds();


	qbForceRescan = qfalse;
	qbForceStereo = qfalse;
	iFilesFound		= 0;
	iFilesUpdated	= 0;
	iErrors			= 0;
	strErrors		= "";

	for (int i=1; i<Cmd_Argc(); i++)
	{
		if (Cmd_Argv(i)[0] == '-')
		{
			if (!Q_stricmp(Cmd_Argv(i),"-rescan"))
			{
				qbForceRescan = qtrue;
			}
			else
			if (!Q_stricmp(Cmd_Argv(i),"-stereo"))
			{
				qbForceStereo = qtrue;
			}
			else
			{
				// unknown switch...
				//
				Com_Printf(sUsage);
				return;
			}
			continue;
		}
		strcpy(sStartDir,Cmd_Argv(i));
	}

	Com_Printf(va("Starting Scan for Updates in Dir: %s\n",sStartDir));
	R_CheckMP3s( sStartDir );

	Com_Printf("\n%d files found/scanned, %d files updated      ( %d errors total)\n",iFilesFound,iFilesUpdated,iErrors);

	if (iErrors)
	{
		Com_Printf("\nBad Files:\n%s\n",strErrors.c_str());
	}
}





// adjust filename for foreign languages and WAV/MP3 issues.
//
// returns qfalse if failed to load, else fills in *pData
//
extern	cvar_t	*com_buildScript;
static qboolean S_LoadSound_FileLoadAndNameAdjuster(char *psFilename, byte **pData, int *piSize, int iNameStrlen)
{
	char *psVoice = strstr(psFilename,"chars");
	if (psVoice)
	{
		// cache foreign voices...
		//
		if (com_buildScript->integer)
		{
			fileHandle_t hFile;
			//German
			strncpy(psVoice,"chr_d",5);	// same number of letters as "chars"
			FS_FOpenFileRead(psFilename, &hFile, qfalse);		//cache the wav
			if (!hFile)
			{
				strcpy(&psFilename[iNameStrlen-3],"mp3");		//not there try mp3
				FS_FOpenFileRead(psFilename, &hFile, qfalse);	//cache the mp3
			}
			if (hFile)
			{
				FS_FCloseFile(hFile);
			}
			strcpy(&psFilename[iNameStrlen-3],"wav");	//put it back to wav

			//French
			strncpy(psVoice,"chr_f",5);	// same number of letters as "chars"
			FS_FOpenFileRead(psFilename, &hFile, qfalse);		//cache the wav
			if (!hFile)
			{
				strcpy(&psFilename[iNameStrlen-3],"mp3");		//not there try mp3
				FS_FOpenFileRead(psFilename, &hFile, qfalse);	//cache the mp3
			}
			if (hFile)
			{
				FS_FCloseFile(hFile);
			}
			strcpy(&psFilename[iNameStrlen-3],"wav");	//put it back to wav

			//Spanish
			strncpy(psVoice,"chr_e",5);	// same number of letters as "chars"
			FS_FOpenFileRead(psFilename, &hFile, qfalse);		//cache the wav
			if (!hFile)
			{
				strcpy(&psFilename[iNameStrlen-3],"mp3");		//not there try mp3
				FS_FOpenFileRead(psFilename, &hFile, qfalse);	//cache the mp3
			}
			if (hFile)
			{
				FS_FCloseFile(hFile);
			}
			strcpy(&psFilename[iNameStrlen-3],"wav");	//put it back to wav

			strncpy(psVoice,"chars",5);	//put it back to chars
		}

		// account for foreign voices...
		//
		extern cvar_t* s_language;
		if (s_language && Q_stricmp("DEUTSCH",s_language->string)==0)
		{
			strncpy(psVoice,"chr_d",5);	// same number of letters as "chars"
		}
		else if (s_language && Q_stricmp("FRANCAIS",s_language->string)==0)
		{
			strncpy(psVoice,"chr_f",5);	// same number of letters as "chars"
		}
		else if (s_language && Q_stricmp("ESPANOL",s_language->string)==0)
		{
			strncpy(psVoice,"chr_e",5);	// same number of letters as "chars"
		}
		else
		{
			psVoice = NULL;	// use this ptr as a flag as to whether or not we substituted with a foreign version
		}
	}

	*piSize = FS_ReadFile( psFilename, (void **)pData );	// try WAV
	if ( !*pData ) {
		psFilename[iNameStrlen-3] = 'm';
		psFilename[iNameStrlen-2] = 'p';
		psFilename[iNameStrlen-1] = '3';
		*piSize = FS_ReadFile( psFilename, (void **)pData );	// try MP3

		if ( !*pData )
		{
			//hmmm, not found, ok, maybe we were trying a foreign noise ("arghhhhh.mp3" that doesn't matter?) but it
			// was missing?   Can't tell really, since both types are now in sound/chars. Oh well, fall back to English for now...

			if (psVoice)	// were we trying to load foreign?
			{
				// yep, so fallback to re-try the english...
				//
#ifndef FINAL_BUILD
				Com_Printf(S_COLOR_YELLOW "Foreign file missing: \"%s\"! (using English...)\n",psFilename);
#endif

				strncpy(psVoice,"chars",5);

				psFilename[iNameStrlen-3] = 'w';
				psFilename[iNameStrlen-2] = 'a';
				psFilename[iNameStrlen-1] = 'v';
				*piSize = FS_ReadFile( psFilename, (void **)pData );	// try English WAV
				if ( !*pData )
				{
					psFilename[iNameStrlen-3] = 'm';
					psFilename[iNameStrlen-2] = 'p';
					psFilename[iNameStrlen-1] = '3';
					*piSize = FS_ReadFile( psFilename, (void **)pData );	// try English MP3
				}
			}

			if (!*pData)
			{
				return qfalse;	// sod it, give up...
			}
		}
	}

	return qtrue;
}

// returns qtrue if this dir is allowed to keep loaded MP3s, else qfalse if they should be WAV'd instead...
//
// note that this is passed the original, un-language'd name
//
// (I was going to remove this, but on kejim_post I hit an assert because someone had got an ambient sound when the
//	perimter fence goes online that was an MP3, then it tried to get added as looping. Presumably it sounded ok or
//	they'd have noticed, but we therefore need to stop other levels using those. "sound/ambience" I can check for,
//	but doors etc could be anything. Sigh...)
//
#ifdef __3DS__
#define JK_KEEPMP3_MIN_UNPACKED	(1024 * 1024)	/* JK M5B42 KEEPMP3 */
extern void JK_ZoneSoftBegin(void);
extern void JK_ZoneSoftEnd(void);
#endif
#define SOUND_CHARS_DIR "sound/chars/"
#define SOUND_CHARS_DIR_LENGTH 12 // strlen( SOUND_CHARS_DIR )
static qboolean S_LoadSound_DirIsAllowedToKeepMP3s( const char *psFilename )
{
	if ( Q_stricmpn( psFilename, SOUND_CHARS_DIR, SOUND_CHARS_DIR_LENGTH ) == 0 )
		return qtrue;	// found a dir that's allowed to keep MP3s

	return qfalse;
}

/*
==============
S_LoadSound

The filename may be different than sfx->name in the case
of a forced fallback of a player specific sound	(or of a wav/mp3 substitution now -Ste)
==============
*/
qboolean gbInsideLoadSound = qfalse;
static qboolean S_LoadSound_Actual( sfx_t *sfx )
{
	byte	*data;
	short	*samples;
	wavinfo_t	info;
	int		size;
	char	*psExt;
	char	sLoadName[MAX_QPATH];

	int		len = strlen(sfx->sSoundName);
	if (len<5)
	{
		return qfalse;
	}

	// player specific sounds are never directly loaded...
	//
	if ( sfx->sSoundName[0] == '*') {
		return qfalse;
	}
	// make up a local filename to try wav/mp3 substitutes...
	//
	Q_strncpyz(sLoadName, sfx->sSoundName, sizeof(sLoadName));
	Q_strlwr( sLoadName );
	//
	// Ensure name has an extension (which it must have, but you never know), and get ptr to it...
	//
	psExt = &sLoadName[strlen(sLoadName)-4];
	if (*psExt != '.')
	{
		//Com_Printf( "WARNING: soundname '%s' does not have 3-letter extension\n",sLoadName);
		COM_DefaultExtension(sLoadName,sizeof(sLoadName),".wav");	// so psExt below is always valid
		psExt = &sLoadName[strlen(sLoadName)-4];
		len = strlen(sLoadName);
	}

	if (!S_LoadSound_FileLoadAndNameAdjuster(sLoadName, &data, &size, len))
	{
		return qfalse;
	}

	SND_TouchSFX(sfx);
//=========
	if (Q_stricmpn(psExt,".mp3",4)==0)
	{
		// load MP3 file instead...
		//
		if (MP3_IsValid(sLoadName,data, size, qfalse))
		{
			int iRawPCMDataSize = MP3_GetUnpackedSize(sLoadName,data,size,qfalse,qfalse);

			if ((S_LoadSound_DirIsAllowedToKeepMP3s(sfx->sSoundName)	// NOT sLoadName, this uses original un-languaged name
#ifdef __3DS__
				/* JK M5B42 KEEPMP3: big MP3s (cinematic music and the like)
				 * stay compressed and decode as they play, as voices already
				 * do. M5B41 quit right after reaching yavin1 when
				 * music/cinematic_1.mp3 (1 MB) asked for a 7.16 MB unpack
				 * buffer. */
				 || iRawPCMDataSize >= JK_KEEPMP3_MIN_UNPACKED
				 || !Q_stricmpn(sfx->sSoundName, "music/", 6)
#endif
				)
				&&
				MP3Stream_InitFromFile(sfx, data, size, sLoadName, iRawPCMDataSize + 2304 /* + 1 MP3 frame size, jic */,qfalse)
				)
			{
//				Com_DPrintf("(Keeping file \"%s\" as MP3)\n",sLoadName);

#ifdef USE_OPENAL
				if (s_UseOpenAL)
				{
					// Create space for lipsync data (4 lip sync values per streaming AL buffer)
					if (strstr(sfx->sSoundName, "chars") )
						sfx->lipSyncData = (char *)Z_Malloc(16, TAG_SND_RAWDATA, qfalse);
					else
						sfx->lipSyncData = NULL;
				}
#endif
			}
			else
			{
				// small file, not worth keeping as MP3 since it would increase in size (with MP3 header etc)...
				//
				Com_DPrintf("S_LoadSound: Unpacking MP3 file \"%s\" to wav.\n",sLoadName);
				//
				// unpack and convert into WAV...
				//
				{
#ifdef __3DS__
					/* JK M5B42: out of memory for the unpack now skips this
					 * one sound instead of quitting the game. */
					JK_ZoneSoftBegin();
					byte *pbUnpackBuffer = (byte *) Z_Malloc( iRawPCMDataSize+10 +2304 /* <g> */, TAG_TEMP_WORKSPACE, qfalse );
					JK_ZoneSoftEnd();
					if (!pbUnpackBuffer)
					{
						Com_Printf(S_COLOR_YELLOW "M5B42 SNDSOFT %s (%d bytes unpacked) - no room, sound skipped\n", sLoadName, iRawPCMDataSize);
						FS_FreeFile (data);
						return qfalse;
					}
#else
					byte *pbUnpackBuffer = (byte *) Z_Malloc( iRawPCMDataSize+10 +2304 /* <g> */, TAG_TEMP_WORKSPACE, qfalse );	// won't return if fails
#endif

					{
						int iResultBytes = MP3_UnpackRawPCM( sLoadName, data, size, pbUnpackBuffer, qfalse );

						if (iResultBytes!= iRawPCMDataSize){
							Com_Printf(S_COLOR_YELLOW"**** MP3 %s final unpack size %d different to previous value %d\n",sLoadName,iResultBytes,iRawPCMDataSize);
							//assert (iResultBytes == iRawPCMDataSize);
						}


						// fake up a WAV structure so I can use the other post-load sound code such as volume calc for lip-synching
						//
						// (this is a bit crap really, but it lets me drop through into existing code)...
						//
						MP3_FakeUpWAVInfo( sLoadName, data, size, iResultBytes,
											// these params are all references...
											info.format, info.rate, info.width, info.channels, info.samples, info.dataofs,
											qfalse
										);

						S_LoadSound_Finalize(&info,sfx,pbUnpackBuffer);

#ifdef Q3_BIG_ENDIAN
						// the MP3 decoder returns the samples in the correct endianness, but ResampleSfx byteswaps them,
						// so we have to swap them again...
						sfx->fVolRange	= 0;

						for (int i = 0; i < sfx->iSoundLengthInSamples; i++)
						{
							sfx->pSoundData[i] = LittleShort(sfx->pSoundData[i]);
							// C++11 defines double abs(short) which is not what we want here,
							// because double >> int is not defined. Force interpretation as int
							if (sfx->fVolRange < (abs(static_cast<int>(sfx->pSoundData[i])) >> 8))
							{
								sfx->fVolRange = abs(static_cast<int>(sfx->pSoundData[i])) >> 8;
							}
						}
#endif

						// Open AL
#ifdef USE_OPENAL
						if (s_UseOpenAL)
						{
							if (strstr(sfx->sSoundName, "chars"))
							{
								sfx->lipSyncData = (char *)Z_Malloc((sfx->iSoundLengthInSamples / 1000) + 1, TAG_SND_RAWDATA, qfalse);
								S_PreProcessLipSync(sfx);
							}
							else
								sfx->lipSyncData = NULL;

							// Clear Open AL Error state
							alGetError();

							// Generate AL Buffer
							ALuint Buffer;
							alGenBuffers(1, &Buffer);
							if (alGetError() == AL_NO_ERROR)
							{
								// Copy audio data to AL Buffer
								alBufferData(Buffer, AL_FORMAT_MONO16, sfx->pSoundData, sfx->iSoundLengthInSamples*2, 22050);
								if (alGetError() == AL_NO_ERROR)
								{
									sfx->Buffer = Buffer;
									Z_Free(sfx->pSoundData);
									sfx->pSoundData = NULL;
								}
							}
						}
#endif

						Z_Free(pbUnpackBuffer);
					}
				}
			}
		}
		else
		{
			// MP3_IsValid() will already have printed any errors via Com_Printf at this point...
			//
			FS_FreeFile (data);
			return qfalse;
		}
	}
	else
	{
		// loading a WAV, presumably...

//=========

		info = GetWavinfo( sLoadName, data, size );
		if ( info.channels != 1 ) {
			Com_Printf ("%s is a stereo wav file\n", sLoadName);
			FS_FreeFile (data);
			return qfalse;
		}

/*		if ( info.width == 1 ) {
			Com_Printf(S_COLOR_YELLOW "WARNING: %s is a 8 bit wav file\n", sLoadName);
		}

		if ( info.rate != 22050 ) {
			Com_Printf(S_COLOR_YELLOW "WARNING: %s is not a 22kHz wav file\n", sLoadName);
		}
*/
#ifdef __3DS__
		/* JK M5B42 WAVNOTEMP: this scratch buffer is never read or
		 * written (ResampleSfx makes its own copy); upstream only frees
		 * it. Skipping it saves 4 bytes per sample of workspace and a
		 * possible out-of-memory quit on a long WAV. */
		samples = NULL;
#else
		samples = (short *)Z_Malloc(info.samples * sizeof(short) * 2, TAG_TEMP_WORKSPACE, qfalse);
#endif

		sfx->eSoundCompressionMethod = ct_16;
		sfx->iSoundLengthInSamples	 = info.samples;
		sfx->pSoundData = NULL;
		ResampleSfx( sfx, info.rate, info.width, data + info.dataofs );

		// Open AL
#ifdef USE_OPENAL
		if (s_UseOpenAL)
		{
			if ((strstr(sfx->sSoundName, "chars")) || (strstr(sfx->sSoundName, "CHARS")))
			{
				sfx->lipSyncData = (char *)Z_Malloc((sfx->iSoundLengthInSamples / 1000) + 1, TAG_SND_RAWDATA, qfalse);
				S_PreProcessLipSync(sfx);
			}
			else
				sfx->lipSyncData = NULL;

			// Clear Open AL Error State
			alGetError();

			// Generate AL Buffer
			ALuint Buffer;
			alGenBuffers(1, &Buffer);
			if (alGetError() == AL_NO_ERROR)
			{
				// Copy audio data to AL Buffer
				alBufferData(Buffer, AL_FORMAT_MONO16, sfx->pSoundData, sfx->iSoundLengthInSamples*2, 22050);
				if (alGetError() == AL_NO_ERROR)
				{
					// Store AL Buffer in sfx struct, and release sample data
					sfx->Buffer = Buffer;
					Z_Free(sfx->pSoundData);
					sfx->pSoundData = NULL;
				}
			}
		}
#endif

		if (samples) Z_Free(samples);
	}

	FS_FreeFile( data );

	return qtrue;
}


// wrapper function for above so I can guarantee that we don't attempt any audio-dumping during this call because
//	of a z_malloc() fail recovery...
//
#ifdef __3DS__
#include "../../source/jk_loadprof.h" /* jkProfNow (M5B59) */
#endif
#ifdef __3DS__
/* ===== JK M5B59 SNDPACK ======================================
 * Every level change drops the last level's sounds (M5B47 SNDFLUSH),
 * and every sound then loads again: pk3 inflate, MP3 decode, resample
 * to the mixing rate. 16 s of the yavin1 load in Nate's M5B58 log.
 * Finished 16-bit sounds now go into one data file,
 * sdmc:/jka/cache/snd.jtd, appended in one go when a level finishes
 * loading (and when the next one starts, for sounds first played in
 * game), with a small index, snd.jti. Later loads read each sound
 * straight into its sound memory and check it against the hash saved
 * with it; anything missing, unreadable or changed loads from the pk3
 * as before. Sounds that stay MP3 and play from their MP3 data (voices,
 * music) are not packed. s_sndpack 0 turns it off; deleting
 * sdmc:/jka/cache rebuilds it. Key: the sound's name, the mixing rate
 * and the sound language. */
extern "C" {
void JK_SdMkdir(const char *path);
int  JK_SdWriteParts(const char *path, const void *const *parts, const unsigned *sizes, const unsigned *offsets, int count);
int  JK_SdOpenRead(const char *path, unsigned *handleOut);
int  JK_SdRead(unsigned handle, unsigned offset, void *dst, unsigned size);
void JK_SdClose(unsigned handle);
void JK_SdDelete(const char *path);
int  JK_SdSize(const char *path, unsigned *sizeOut);
int  JK_SdReplace(const char *from, const char *to);
void HLog(const char *fmt, ...);
}
#define JK_SP_MAGIC		0x50534B4Au	/* "JKSP" */
#define JK_SP_VERSION	1
#define JK_SP_PROC		1
#define JK_SP_INDEX		"/jka/cache/snd.jti"
#define JK_SP_DATA		"/jka/cache/snd.jtd"
#define JK_SP_NAMELEN	64
#define JK_SP_MAXDATA	0x20000000u	/* 512 MB */
typedef struct { unsigned magic, version, count, dataBytes, reserved[4]; } jkSpIdxHdr_t;
typedef struct { unsigned keyHash, offset, samples, dataFnv, volRange, settings; } jkSpIdxEnt_t;	/* entry: name[64] then samples*2 bytes */

static cvar_t		*s_sndpack = NULL;
static int			jkSpLoaded = 0, jkSpBroken = 0, jkSpReadOpen = 0;
static unsigned		jkSpReadHandle = 0;
static jkSpIdxEnt_t	*jkSpIdx = NULL;
static unsigned		jkSpCount = 0, jkSpCap = 0, jkSpDataBytes = 0;
static int			*jkSpTable = NULL;
static unsigned		jkSpTableSize = 0;
static sfx_t		**jkSpPend = NULL;
static unsigned		jkSpPendCount = 0, jkSpPendCap = 0;
static unsigned		jkSpHits = 0, jkSpMisses = 0, jkSpBad = 0, jkSpSaved = 0;
static unsigned long long jkSpHitTicks = 0;

static unsigned JK_SpFnv(const void *p, unsigned n, unsigned h)
{
	const unsigned char *b = (const unsigned char *)p;
	for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
	return h;
}
static int JK_SpEnabled(void)
{
	if (!s_sndpack) s_sndpack = Cvar_Get("s_sndpack", "1", 0);
	return s_sndpack && s_sndpack->integer;
}
static unsigned JK_SpSettings(void)
{
	const int vals[2] = { JK_SP_PROC, dma.speed };
	unsigned h = JK_SpFnv(vals, sizeof(vals), 2166136261u);
	const char *l1 = Cvar_VariableString("s_language"), *l2 = Cvar_VariableString("se_language");
	h = JK_SpFnv(l1, (unsigned)strlen(l1), h); h ^= 0x2f; h *= 16777619u;
	h = JK_SpFnv(l2, (unsigned)strlen(l2), h);
	return h ? h : 1;
}
static void JK_SpName(const sfx_t *sfx, char out[JK_SP_NAMELEN])
{
	memset(out, 0, JK_SP_NAMELEN);
	Q_strncpyz(out, sfx->sSoundName, JK_SP_NAMELEN);
	Q_strlwr(out);
}
static void JK_SpTableBuild(void)
{
	unsigned want = 64;
	while (want < jkSpCount * 2 + 16) want <<= 1;
	if (want != jkSpTableSize)
	{
		int *nt = (int *)realloc(jkSpTable, want * sizeof(int));
		if (!nt) { free(jkSpTable); jkSpTable = NULL; jkSpTableSize = 0; return; }
		jkSpTable = nt; jkSpTableSize = want;
	}
	for (unsigned i = 0; i < jkSpTableSize; i++) jkSpTable[i] = -1;
	for (unsigned e = 0; e < jkSpCount; e++)
	{
		unsigned slot = jkSpIdx[e].keyHash & (jkSpTableSize - 1);
		while (jkSpTable[slot] >= 0) slot = (slot + 1) & (jkSpTableSize - 1);
		jkSpTable[slot] = (int)e;
	}
}
static int JK_SpIdxGrow(unsigned need)
{
	if (need <= jkSpCap) return 1;
	unsigned nc = jkSpCap ? jkSpCap : 256;
	while (nc < need) nc <<= 1;
	jkSpIdxEnt_t *ni = (jkSpIdxEnt_t *)realloc(jkSpIdx, nc * sizeof(jkSpIdxEnt_t));
	if (!ni) return 0;
	jkSpIdx = ni; jkSpCap = nc;
	return 1;
}
static void JK_SpLoadIndex(void)
{
	if (jkSpLoaded) return;
	jkSpLoaded = 1;
	jkSpCount = 0; jkSpDataBytes = 0;
	unsigned fh = 0, dataSize = 0;
	if (!JK_SdOpenRead(JK_SP_INDEX, &fh)) { JK_SpTableBuild(); return; }
	jkSpIdxHdr_t ih;
	int ok = JK_SdRead(fh, 0, &ih, sizeof(ih)) && ih.magic == JK_SP_MAGIC && ih.version == JK_SP_VERSION
		&& ih.count < 200000 && JK_SpIdxGrow(ih.count)
		&& (ih.count == 0 || JK_SdRead(fh, sizeof(ih), jkSpIdx, ih.count * sizeof(jkSpIdxEnt_t)));
	JK_SdClose(fh);
	if (ok) ok = JK_SdSize(JK_SP_DATA, &dataSize) && dataSize >= ih.dataBytes;
	for (unsigned e = 0; ok && e < ih.count; e++)
		ok = jkSpIdx[e].samples > 0 && jkSpIdx[e].samples < 0x8000000u && jkSpIdx[e].offset <= ih.dataBytes
			&& JK_SP_NAMELEN + jkSpIdx[e].samples * 2u <= ih.dataBytes - jkSpIdx[e].offset;
	if (!ok)
	{
		HLog("M5B59 SNDPACK LOADPROF index unreadable or does not match the data file; starting a new pack");
		JK_SdDelete(JK_SP_INDEX);
		JK_SdDelete(JK_SP_DATA);
		JK_SpTableBuild();
		return;
	}
	jkSpCount = ih.count;
	jkSpDataBytes = ih.dataBytes;
	JK_SpTableBuild();
	HLog("M5B59 SNDPACK LOADPROF index %u sounds, %u KB", jkSpCount, jkSpDataBytes >> 10);
}
extern void JK_ZoneSoftBegin(void);
extern void JK_ZoneSoftEnd(void);
/* qtrue: the sound came from the pack */
static qboolean JK_SpLookup(sfx_t *sfx)
{
	if (strlen(sfx->sSoundName) >= JK_SP_NAMELEN || sfx->sSoundName[0] == '*') return qfalse;
	JK_SpLoadIndex();
	if (!jkSpCount || !jkSpTable) return qfalse;
	char name[JK_SP_NAMELEN], nameBuf[JK_SP_NAMELEN];
	JK_SpName(sfx, name);
	const unsigned settings = JK_SpSettings();
	const unsigned kh = JK_SpFnv(name, (unsigned)strlen(name), 2166136261u) ^ settings;
	for (unsigned slot = kh & (jkSpTableSize - 1); jkSpTable[slot] >= 0; slot = (slot + 1) & (jkSpTableSize - 1))
	{
		const jkSpIdxEnt_t *e = &jkSpIdx[jkSpTable[slot]];
		if (e->keyHash != kh || e->settings != settings) continue;
		if (!jkSpReadOpen)
		{
			if (!JK_SdOpenRead(JK_SP_DATA, &jkSpReadHandle)) return qfalse;
			jkSpReadOpen = 1;
		}
		if (!JK_SdRead(jkSpReadHandle, e->offset, nameBuf, JK_SP_NAMELEN)) { jkSpBad++; return qfalse; }
		nameBuf[JK_SP_NAMELEN - 1] = 0;
		if (strcmp(nameBuf, name)) continue;	/* hash collision */
		JK_ZoneSoftBegin();
		short *pcm = (short *) SND_malloc( (int)e->samples * 2, sfx );
		JK_ZoneSoftEnd();
		if (!pcm) return qfalse;
		if (!JK_SdRead(jkSpReadHandle, e->offset + JK_SP_NAMELEN, pcm, e->samples * 2u)
			|| JK_SpFnv(pcm, e->samples * 2u, 2166136261u) != e->dataFnv)
		{
			Z_Free(pcm);
			jkSpBad++;
			HLog("M5B59 SNDPACK %s: pack bytes unreadable or changed; loading the file instead", name);
			return qfalse;
		}
		SND_TouchSFX(sfx);
		sfx->eSoundCompressionMethod = ct_16;
		sfx->iSoundLengthInSamples = (int)e->samples;
		sfx->pSoundData = pcm;
		sfx->fVolRange = (float)e->volRange;
		return qtrue;
	}
	return qfalse;
}
static void JK_SpNoteMiss(sfx_t *sfx)
{
	if (jkSpBroken || strlen(sfx->sSoundName) >= JK_SP_NAMELEN) return;
	for (unsigned i = 0; i < jkSpPendCount; i++) if (jkSpPend[i] == sfx) return;
	if (jkSpPendCount == jkSpPendCap)
	{
		const unsigned nc = jkSpPendCap ? jkSpPendCap * 2 : 128;
		sfx_t **np = (sfx_t **)realloc(jkSpPend, nc * sizeof(sfx_t *));
		if (!np) return;
		jkSpPend = np; jkSpPendCap = nc;
	}
	jkSpPend[jkSpPendCount++] = sfx;
}
/* JK M5B66 SNDKEEP: the 10 MB sound cap drops the least recently played
 * sounds while a level loads, so most of a level's sounds had left memory
 * before the level-end save and were never packed (M5B65 console: 350 of
 * 623 "notpacked"); each then loaded from the pk3 again when first heard in
 * play, a 20-156 ms frame. While a level loads, a sound the cap is about to
 * drop that is still waiting to be packed is appended to snd.jtd first;
 * the index is rewritten at the next save. Only while loading: in play the
 * sound stays noted and is packed at the next level change, if still held. */
static int jkSpIndexDirty = 0;
static unsigned jkSpEvictSaved = 0, jkSpEvictBytes = 0;
static unsigned long long jkSpEvictTicks = 0;
void JK_SndPackEvict(sfx_t *sfx)
{
	if (jkSpBroken || !jkSpPendCount || !JK_SpEnabled()) return;
	unsigned i = 0;
	while (i < jkSpPendCount && jkSpPend[i] != sfx) i++;
	if (i == jkSpPendCount) return;
	jkSpPend[i] = jkSpPend[--jkSpPendCount];
	if (!sfx->bInMemory || sfx->bDefaultSound || !sfx->pSoundData || sfx->pMP3StreamHeader
		|| sfx->eSoundCompressionMethod != ct_16 || sfx->iSoundLengthInSamples <= 0) return;
	const unsigned long long t0 = jkProfNow();
	JK_SpLoadIndex();
	const unsigned settings = JK_SpSettings();
	char nm[JK_SP_NAMELEN];
	JK_SpName(sfx, nm);
	const unsigned kh = JK_SpFnv(nm, (unsigned)strlen(nm), 2166136261u) ^ settings;
	if (jkSpTable)
		for (unsigned slot = kh & (jkSpTableSize - 1); jkSpTable[slot] >= 0; slot = (slot + 1) & (jkSpTableSize - 1))
			if (jkSpIdx[jkSpTable[slot]].keyHash == kh && jkSpIdx[jkSpTable[slot]].settings == settings) return;
	const unsigned bytes = (unsigned)sfx->iSoundLengthInSamples * 2u;
	unsigned fofs = jkSpDataBytes;
	static const unsigned char kZero[512] = { 0 };
	const void *parts[4]; unsigned sizes[4], offs[4]; int np = 0;
	if (fofs & 511u) { parts[np] = kZero; sizes[np] = 512u - (fofs & 511u); offs[np] = fofs; np++; fofs += 512u - (fofs & 511u); }
	const unsigned entOfs = fofs;
	if (entOfs + JK_SP_NAMELEN + bytes > JK_SP_MAXDATA || !JK_SpIdxGrow(jkSpCount + 1)) return;
	parts[np] = nm; sizes[np] = JK_SP_NAMELEN; offs[np] = fofs; np++;
	parts[np] = sfx->pSoundData; sizes[np] = bytes; offs[np] = fofs + JK_SP_NAMELEN; np++;
	fofs += JK_SP_NAMELEN + bytes;
	if (fofs & 511u) { parts[np] = kZero; sizes[np] = 512u - (fofs & 511u); offs[np] = fofs; np++; fofs += 512u - (fofs & 511u); }
	if (jkSpReadOpen) { JK_SdClose(jkSpReadHandle); jkSpReadOpen = 0; }
	JK_SdMkdir("/jka");
	JK_SdMkdir("/jka/cache");
	if (!JK_SdWriteParts(JK_SP_DATA, parts, sizes, offs, np))
	{
		jkSpBroken = 1;
		HLog("M5B66 SNDKEEP %s: saving failed; the pack keeps what it had and saving stops this session", nm);
		return;
	}
	jkSpIdxEnt_t *e = &jkSpIdx[jkSpCount];
	e->keyHash = kh; e->offset = entOfs; e->samples = (unsigned)sfx->iSoundLengthInSamples;
	e->dataFnv = JK_SpFnv(sfx->pSoundData, bytes, 2166136261u); e->volRange = (unsigned)sfx->fVolRange; e->settings = settings;
	jkSpCount++;
	jkSpDataBytes = fofs;
	JK_SpTableBuild();
	jkSpIndexDirty = 1;
	jkSpSaved++;
	jkSpEvictSaved++; jkSpEvictBytes += bytes; jkSpEvictTicks += jkProfNow() - t0;
}
/* Appends every noted sound still in memory as 16-bit samples to snd.jtd
 * in one write, then rewrites snd.jti. */
void JK_SndPackSave(const char *why)
{
	if (!JK_SpEnabled() || (!jkSpPendCount && !jkSpIndexDirty) || jkSpBroken) { jkSpPendCount = 0; return; }
	const unsigned long long t0 = jkProfNow();
	JK_SpLoadIndex();
	if (jkSpReadOpen) { JK_SdClose(jkSpReadHandle); jkSpReadOpen = 0; }
	const unsigned settings = JK_SpSettings();
	char *names = (char *)malloc(jkSpPendCount * JK_SP_NAMELEN);
	const void **parts = (const void **)malloc((jkSpPendCount * 3 + 1) * sizeof(void *));
	unsigned *sizes = (unsigned *)malloc((jkSpPendCount * 3 + 1) * sizeof(unsigned));
	unsigned *offs = (unsigned *)malloc((jkSpPendCount * 3 + 1) * sizeof(unsigned));
	jkSpIdxEnt_t *ents = (jkSpIdxEnt_t *)malloc(jkSpPendCount * sizeof(jkSpIdxEnt_t));
	if (!names || !parts || !sizes || !offs || !ents || !JK_SpIdxGrow(jkSpCount + jkSpPendCount))
	{
		free(names); free(parts); free(sizes); free(offs); free(ents);
		HLog("M5B59 SNDPACK LOADPROF %s: no memory to save %u sounds; they load from the files next time", why, jkSpPendCount);
		jkSpPendCount = 0;
		return;
	}
	/* JK M5B64 SNDALIGN: every entry starts on a 512-byte boundary of the
	 * file. Sounds are any number of samples long, so before this most
	 * entries (and so most writes) started at an offset that was not even a
	 * multiple of 4. On the console the sound pack saved at 46-95 KB/s
	 * (yavin1: 7.4 MB in 100 s) while the texture pack, whose entries are
	 * 4-byte aligned, saved at about 2 MB/s through the same writer; the
	 * emulator writes the same 9.4 MB in 0.56 s, so the time is the card's.
	 * The gaps are zeros nothing reads (each entry has its own offset), and
	 * packs saved by earlier builds stay valid. */
	static const unsigned char kSpZero[512] = { 0 };
	const unsigned oldData = jkSpDataBytes;
	unsigned n = 0, np = 0, fofs = jkSpDataBytes, skipped = 0;
	if (fofs & 511u)
	{
		parts[np] = kSpZero; sizes[np] = 512u - (fofs & 511u); offs[np] = fofs; np++;
		fofs += 512u - (fofs & 511u);
	}
	for (unsigned i = 0; i < jkSpPendCount; i++)
	{
		sfx_t *sfx = jkSpPend[i];
		if (!sfx->bInMemory || sfx->bDefaultSound || !sfx->pSoundData || sfx->pMP3StreamHeader
			|| sfx->eSoundCompressionMethod != ct_16 || sfx->iSoundLengthInSamples <= 0) { skipped++; continue; }
		char *nm = names + n * JK_SP_NAMELEN;
		JK_SpName(sfx, nm);
		const unsigned kh = JK_SpFnv(nm, (unsigned)strlen(nm), 2166136261u) ^ settings;
		int dup = 0;
		for (unsigned k = 0; k < n && !dup; k++) dup = ents[k].keyHash == kh;
		if (!dup && jkSpTable)
			for (unsigned slot = kh & (jkSpTableSize - 1); jkSpTable[slot] >= 0 && !dup; slot = (slot + 1) & (jkSpTableSize - 1))
				dup = jkSpIdx[jkSpTable[slot]].keyHash == kh && jkSpIdx[jkSpTable[slot]].settings == settings;
		if (dup) continue;
		const unsigned bytes = (unsigned)sfx->iSoundLengthInSamples * 2u;
		if (fofs + JK_SP_NAMELEN + bytes > JK_SP_MAXDATA) break;
		parts[np] = nm; sizes[np] = JK_SP_NAMELEN; offs[np] = fofs; np++;
		parts[np] = sfx->pSoundData; sizes[np] = bytes; offs[np] = fofs + JK_SP_NAMELEN; np++;
		ents[n].keyHash = kh;
		ents[n].offset = fofs;
		ents[n].samples = (unsigned)sfx->iSoundLengthInSamples;
		ents[n].dataFnv = JK_SpFnv(sfx->pSoundData, bytes, 2166136261u);
		ents[n].volRange = (unsigned)sfx->fVolRange;
		ents[n].settings = settings;
		n++;
		fofs += JK_SP_NAMELEN + bytes;
		if (fofs & 511u)
		{
			parts[np] = kSpZero; sizes[np] = 512u - (fofs & 511u); offs[np] = fofs; np++;
			fofs += 512u - (fofs & 511u);
		}
	}
	jkSpPendCount = 0;
	int ok = 1;
	if (n || jkSpIndexDirty)
	{
		JK_SdMkdir("/jka");
		JK_SdMkdir("/jka/cache");
		ok = n ? JK_SdWriteParts(JK_SP_DATA, parts, sizes, offs, (int)np) : 1;
		if (ok)
		{
			memcpy(jkSpIdx + jkSpCount, ents, n * sizeof(jkSpIdxEnt_t));
			jkSpIdxHdr_t ih;
			memset(&ih, 0, sizeof(ih));
			ih.magic = JK_SP_MAGIC; ih.version = JK_SP_VERSION;
			ih.count = jkSpCount + n; ih.dataBytes = fofs;
			const void *ip[2] = { &ih, jkSpIdx };
			const unsigned is[2] = { sizeof(ih), ih.count * (unsigned)sizeof(jkSpIdxEnt_t) };
			const unsigned io[2] = { 0, sizeof(ih) };
			JK_SdDelete(JK_SP_INDEX ".tmp");
			ok = JK_SdWriteParts(JK_SP_INDEX ".tmp", ip, is, io, 2) && JK_SdReplace(JK_SP_INDEX ".tmp", JK_SP_INDEX);
			if (ok) { jkSpCount = ih.count; jkSpDataBytes = fofs; JK_SpTableBuild(); jkSpSaved += n; jkSpIndexDirty = 0; }
		}
		if (!ok)
		{
			jkSpBroken = 1;
			HLog("M5B59 SNDPACK LOADPROF %s: saving failed; the pack keeps what it had and saving stops this session", why);
		}
	}
	free(names); free(parts); free(sizes); free(offs); free(ents);
	HLog("M5B59 SNDPACK LOADPROF %s saved=%u (%u KB) notpacked=%u in %u ms; pack now %u sounds %u KB; hits=%u (%u ms) misses=%u bad=%u | M5B66 SNDKEEP saved as they left memory: %u (%u KB in %u ms)",
		why, ok ? n : 0, ok && n ? (fofs - oldData) >> 10 : 0, skipped, (unsigned)((jkProfNow() - t0) / 268111u),
		jkSpCount, jkSpDataBytes >> 10, jkSpHits, (unsigned)(jkSpHitTicks / 268111u), jkSpMisses, jkSpBad,
		jkSpEvictSaved, jkSpEvictBytes >> 10, (unsigned)(jkSpEvictTicks / 268111u));
	jkSpEvictSaved = jkSpEvictBytes = 0; jkSpEvictTicks = 0;
}
#endif

qboolean S_LoadSound( sfx_t *sfx )
{
	gbInsideLoadSound = qtrue;	// !!!!!!!!!!!!!

#ifdef __3DS__
		/* JK M5B59 SNDPACK */
		const int jkSpOn = JK_SpEnabled();
		if (jkSpOn)
		{
			const unsigned long long jkSpT0 = jkProfNow();
			const qboolean jkHit = JK_SpLookup(sfx);
			jkSpHitTicks += jkProfNow() - jkSpT0;
			if (jkHit)
			{
				jkSpHits++;
				gbInsideLoadSound = qfalse;
				return qtrue;
			}
		}
		qboolean bReturn = S_LoadSound_Actual( sfx );
		if (jkSpOn && bReturn)
		{
			jkSpMisses++;
			JK_SpNoteMiss(sfx);
		}
#else
		qboolean bReturn = S_LoadSound_Actual( sfx );
#endif

	gbInsideLoadSound = qfalse;	// !!!!!!!!!!!!!

	return bReturn;
}

#ifdef USE_OPENAL
/*
	Precalculate the lipsync values for the whole sample
*/
void S_PreProcessLipSync(sfx_t *sfx)
{
	int i, j;
	int sample;
	int sampleTotal = 0;

	j = 0;
	for (i = 0; i < sfx->iSoundLengthInSamples; i += 100)
	{
		sample = LittleShort(sfx->pSoundData[i]);

		sample = sample >> 8;
		sampleTotal += sample * sample;
		if (((i + 100) % 1000) == 0)
		{
			sampleTotal /= 10;

			if (sampleTotal < sfx->fVolRange *  s_lip_threshold_1->value)
			{
				// tell the scripts that are relying on this that we are still going, but actually silent right now.
				sample = -1;
			}
			else if (sampleTotal < sfx->fVolRange * s_lip_threshold_2->value)
				sample = 1;
			else if (sampleTotal < sfx->fVolRange * s_lip_threshold_3->value)
				sample = 2;
			else if (sampleTotal < sfx->fVolRange * s_lip_threshold_4->value)
				sample = 3;
			else
				sample = 4;

			sfx->lipSyncData[j] = sample;
			j++;

			sampleTotal = 0;
		}
	}

	if ((i % 1000) == 0)
		return;

	i -= 100;
	i = i % 1000;
	i = i / 100;
	// Process last < 1000 samples
	if (i != 0)
		sampleTotal /= i;
	else
		sampleTotal = 0;

	if (sampleTotal < sfx->fVolRange * s_lip_threshold_1->value)
	{
		// tell the scripts that are relying on this that we are still going, but actually silent right now.
		sample = -1;
	}
	else if (sampleTotal < sfx->fVolRange * s_lip_threshold_2->value)
		sample = 1;
	else if (sampleTotal < sfx->fVolRange * s_lip_threshold_3->value)
		sample = 2;
	else if (sampleTotal < sfx->fVolRange * s_lip_threshold_4->value)
		sample = 3;
	else
		sample = 4;

	sfx->lipSyncData[j] = sample;
}
#endif
