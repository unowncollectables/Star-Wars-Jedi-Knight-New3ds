//
// Saved game.
//


/* JK M5B14 (vendored file — the common.cpp/hstring.cpp/
 * files.cpp pattern: this TU was an upstream symlink
 * until F3 below made it port-owned, deliberately, per
 * phase2/save-load-test-design.md §6). */

#include "ojk_saved_game.h"
#include <algorithm>
#include <memory>
#include "ojk_saved_game_helper.h"
#include "qcommon/qcommon.h"
#include "server/server.h"
#ifdef __3DS__
#include <3ds.h>
void JK_SgCommentCacheClear(void);	/* M5B66 SAVELIST (sv_savegame.cpp) */
#include <vector>
#include <string>
#include <stdlib.h>

/* JK M5B64 SAVEWRITE: a full save stopped play for 1.5-1.6 s on the
 * console (M5B62 log), while the same save takes ~0.25 s in the emulator:
 * the console's SD card writes ~320 KB/s (M5B45 SDPROBE) and a save is
 * ~260-280 KB, written in 64 KB stdio pieces. The save is now built in
 * memory exactly as before (same bytes, same chunks), and the card write
 * runs on a writer thread one priority step below the game (the M5B60
 * LOGWRITER pattern): current.sav is written in one request, then renamed
 * to the save's name, as SG_WriteSavegame did. Anything that reads or
 * lists files, starts another save, or quits waits for the write first
 * (JK_SaveWriterWait), so nothing can see a half-written save. */
extern "C" {
	int JK_SdWriteParts( const char *path, const void *const *parts, const unsigned *sizes, const unsigned *offsets, int count );
	int JK_SdReplace( const char *from, const char *to );
	void JK_SdDelete( const char *path );
	void HLog( const char *fmt, ... );
	void JK_SaveWriterWait( void );
}
const char *JK_SaveOSPath( const char *qpath );	/* files.cpp */
void JK_LooseInvalidate( void );	/* files.cpp, M5B37 LOOSEGATE */
static std::vector<uint8_t> jkSgMem;		/* the save being built */
static bool jkSgMemOn = false;
static unsigned long long jkSgSumTicks = 0, jkSgRleTicks = 0;	/* M5B65 SAVEBUILD */
static unsigned jkSgRawBytes = 0, jkSgChunks = 0;
static std::vector<uint8_t> jkSgJobBuf;	/* the save being written */
static std::string jkSgJobTmp, jkSgJobDst;	/* archive paths ("/jka/base/saves/x.sav") */
static volatile int jkSgJobState = 0;	/* 0 idle, 1 closed (target may still change), 2 writing */
static volatile int jkSgJobOk = 1;
static volatile unsigned jkSgJobMs = 0;
static Thread jkSgThread = NULL;
static LightEvent jkSgGo, jkSgDone;
static bool jkSgDoneSeen = true;
static std::string jkSgCreatePath;	/* game path of the save being built ("saves/current.sav") */

static std::string JK_SgArchPath( const std::string& game_path )
{
	std::string os = JK_SaveOSPath( game_path.c_str() );
	if ( os.compare( 0, 5, "sdmc:" ) == 0 ) os.erase( 0, 5 );
	return os;
}

static void JK_SgDoJob( void )
{
	{
		const u64 t0 = svcGetSystemTick();
		const void *parts[1] = { jkSgJobBuf.data() };
		const unsigned sizes[1] = { (unsigned)jkSgJobBuf.size() };
		const unsigned offs[1] = { 0 };
		JK_SdDelete( jkSgJobTmp.c_str() );
		int ok = JK_SdWriteParts( jkSgJobTmp.c_str(), parts, sizes, offs, 1 );
		if ( ok && jkSgJobDst != jkSgJobTmp ) ok = JK_SdReplace( jkSgJobTmp.c_str(), jkSgJobDst.c_str() );
		jkSgJobOk = ok;
		jkSgJobMs = (unsigned)( ( svcGetSystemTick() - t0 ) / 268111ULL );
		__sync_synchronize();
		jkSgJobState = 0;
	}
}
static void JK_SgWriterMain( void * )
{
	for ( ;; )
	{
		LightEvent_Wait( &jkSgGo );
		__sync_synchronize();
		JK_SgDoJob();
		LightEvent_Signal( &jkSgDone );
	}
}

/* Hands the closed save to the writer (main thread). */
static void JK_SgStartJob( void )
{
	if ( jkSgJobState != 1 ) return;
	if ( !jkSgThread )
	{
		s32 prio = 0x30;
		LightEvent_Init( &jkSgGo, RESET_ONESHOT );
		LightEvent_Init( &jkSgDone, RESET_ONESHOT );
		svcGetThreadPriority( &prio, CUR_THREAD_HANDLE );
		jkSgThread = threadCreate( JK_SgWriterMain, NULL, 16 * 1024, (int)prio + 1, -2, false );
		atexit( JK_SaveWriterWait );	/* a save in flight finishes before the game exits */
	}
	jkSgDoneSeen = false;
	jkSgJobState = 2;
	__sync_synchronize();
	if ( jkSgThread ) { LightEvent_Signal( &jkSgGo ); return; }
	JK_SgDoJob();	/* no thread: write here, on the game's own time, as before */
}

extern "C" void JK_SaveWriterWait( void )
{
	if ( jkSgJobState == 1 ) JK_SgStartJob();
	if ( jkSgJobState == 2 && jkSgThread ) LightEvent_Wait( &jkSgDone );
	if ( !jkSgDoneSeen )
	{
		jkSgDoneSeen = true;
		JK_LooseInvalidate();	/* M5B37 LOOSEGATE: a new file exists */
		HLog( "M5B64 SAVEWRITE %s %u bytes written in the background in %u ms%s | M5B65 SAVEBUILD %u chunks, %u KB before packing: checksums %u ms, packing %u ms",
			  jkSgJobDst.c_str(), (unsigned)jkSgJobBuf.size(), jkSgJobMs, jkSgJobOk ? "" : " - FAILED",
			  jkSgChunks, jkSgRawBytes >> 10, (unsigned)( jkSgSumTicks / 268111u ), (unsigned)( jkSgRleTicks / 268111u ) );
		jkSgSumTicks = jkSgRleTicks = 0; jkSgRawBytes = jkSgChunks = 0;
		if ( !jkSgJobOk )
			Com_Printf( S_COLOR_RED "Error writing savegame \"%s\". Check the SD card for write-protect or disk full!\n", jkSgJobDst.c_str() );
		std::vector<uint8_t>().swap( jkSgJobBuf );
	}
}

static int JK_SgWrite( const void *p, int n, fileHandle_t h )
{
	if ( jkSgMemOn )
	{
		if ( n > 0 ) jkSgMem.insert( jkSgMem.end(), (const uint8_t *)p, (const uint8_t *)p + n );
		return n;
	}
	return ::FS_Write( p, n, h );
}
#define JK_SGW(p, n, h) JK_SgWrite( p, n, h )
#else
#define JK_SGW(p, n, h) ::FS_Write( p, n, h )
#endif

/* JK M5B14 F3: FS_SyncFile is the F3 helper in the
 * port's FS layer (qcommon/files.cpp); it is declared
 * here at its one consumer because qcommon.h is an
 * upstream symlink (the JK_FS_ReadNameBegin extern
 * precedent in files.cpp). */
void FS_SyncFile( fileHandle_t f );


namespace ojk
{


SavedGame::SavedGame() :
		error_message_(),
		file_handle_(),
		io_buffer_(),
		saved_io_buffer_(),
		io_buffer_offset_(),
		saved_io_buffer_offset_(),
		rle_buffer_(),
		is_readable_(),
		is_writable_(),
		is_failed_()
{
}

SavedGame::~SavedGame()
{
	close();
}

bool SavedGame::open(
	const std::string& base_file_name)
{
	close();
#ifdef __3DS__
	JK_SaveWriterWait();	/* M5B64 SAVEWRITE */
#endif


	const std::string file_path = generate_path(
		base_file_name);

	bool is_succeed = true;

	static_cast<void>(::FS_FOpenFileRead(
		file_path.c_str(),
		&file_handle_,
		qtrue));

	if (file_handle_ == 0)
	{
		is_succeed = false;

		error_message_ =
			S_COLOR_RED "Failed to open a saved game file: \"" +
			file_path + "\".";

		::Com_DPrintf(
			"%s\n",
			error_message_.c_str());
	}

	if (is_succeed)
	{
		is_readable_ = true;
	}


	if (is_succeed)
	{
		SavedGameHelper saved_game(
			this);

		int sg_version = -1;

		if (saved_game.try_read_chunk<int32_t>(
			INT_ID('_', 'V', 'E', 'R'),
			sg_version))
		{
			if (sg_version != iSAVEGAME_VERSION)
			{
				is_succeed = false;

				::Com_Printf(
					S_COLOR_RED "File \"%s\" has version # %d (expecting %d)\n",
					base_file_name.c_str(),
					sg_version,
					iSAVEGAME_VERSION);
			}
		}
		else
		{
			is_succeed = false;

			::Com_Printf(
				S_COLOR_RED "Failed to read a version.\n");
		}
	}

	if (!is_succeed)
	{
		close();
	}

	return is_succeed;
}

#ifdef __3DS__
extern "C" unsigned long long JK_LogicTick( void );
#endif
bool SavedGame::create(
	const std::string& base_file_name)
{
#ifdef __3DS__
	::JK_SgCommentCacheClear();	/* M5B66 SAVELIST */
	const unsigned long long jkC0 = JK_LogicTick();	/* M5B60 SAVESPLIT test timers */
#endif
	close();
#ifdef __3DS__
	JK_SaveWriterWait();	/* M5B64 SAVEWRITE: one save in flight at a time */
	const unsigned long long jkC1 = JK_LogicTick();
#endif


	remove(
		base_file_name);
#ifdef __3DS__
	const unsigned long long jkC2 = JK_LogicTick();
#endif

	const std::string file_path = generate_path(
		base_file_name);

#ifdef __3DS__
	/* M5B64 SAVEWRITE: build the file in memory; close() hands it to the
	 * writer thread. -1 stands for "open" in the handle checks. */
	jkSgMem.clear();
	jkSgMem.reserve( 384 * 1024 );
	jkSgMemOn = true;
	jkSgCreatePath = file_path;
	file_handle_ = -1;
#else
	file_handle_ = ::FS_FOpenFileWrite(
		file_path.c_str());
#endif
#ifdef __3DS__
	::Com_Printf("M5B60 SAVECREATE close=%.0f remove=%.0f open=%.0f ms\n", (jkC1 - jkC0) / 268111.856, (jkC2 - jkC1) / 268111.856, (JK_LogicTick() - jkC2) / 268111.856);
#endif

	if (file_handle_ == 0)
	{
		const std::string error_message =
			S_COLOR_RED "Failed to create a saved game file: \"" +
			file_path + "\".";

		::Com_Printf(
			"%s\n",
			error_message.c_str());

		return false;
	}


	is_writable_ = true;

	const int sg_version = iSAVEGAME_VERSION;

	SavedGameHelper sgsh(this);

	sgsh.write_chunk<int32_t>(
		INT_ID('_', 'V', 'E', 'R'),
		sg_version);

	if (is_failed())
	{
		close();
		return false;
	}

	return true;
}

void SavedGame::close()
{
#ifdef __3DS__
	if (file_handle_ == -1 && jkSgMemOn)
	{	/* M5B64 SAVEWRITE: the finished file goes to the writer at the
		 * rename that follows (or is dropped if the save is wiped) */
		jkSgMemOn = false;
		jkSgJobBuf.swap( jkSgMem );
		std::vector<uint8_t>().swap( jkSgMem );
		jkSgJobTmp = JK_SgArchPath( jkSgCreatePath );
		jkSgJobDst = jkSgJobTmp;
		jkSgJobState = 1;
		file_handle_ = 0;
	}
#endif
	if (file_handle_ != 0)
	{
		/* JK M5B14 F3 (phase2/save-config-audit.md §§2, 8;
		 * save-load-test-design.md §6): one fsync of the
		 * completed save file, here — the single close()
		 * every write goes through — before
		 * FS_FCloseFile and before SavedGame::rename
		 * runs in SG_WriteSavegame, so the rename never
		 * becomes visible ahead of the data it names.
		 * Writable handles only: this is the create()
		 * path's current.sav, never a read handle, and
		 * never per chunk. On this target fsync is a
		 * real FS-service flush, not a stub (evidence in
		 * files.cpp at FS_SyncFile). */
		if (is_writable_)
		{
			::FS_SyncFile(file_handle_);
		}

		::FS_FCloseFile(file_handle_);
		file_handle_ = 0;
	}

	clear_error();
	reset_buffer();

	saved_io_buffer_.clear();
	saved_io_buffer_offset_ = 0;

	rle_buffer_.clear();

	is_readable_ = false;
	is_writable_ = false;
}

bool SavedGame::read_chunk(
	const uint32_t chunk_id)
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}

	io_buffer_offset_ = 0;

	const std::string chunk_id_string = get_chunk_id_string(
		chunk_id);

	::Com_DPrintf(
		"Attempting read of chunk %s\n",
		chunk_id_string.c_str());

	uint32_t loaded_chunk_id = 0;
	uint32_t loaded_data_size = 0;

	int loaded_chunk_size = ::FS_Read(
		&loaded_chunk_id,
		static_cast<int>(sizeof(loaded_chunk_id)),
		file_handle_);

	loaded_chunk_size += ::FS_Read(
		&loaded_data_size,
		static_cast<int>(sizeof(loaded_data_size)),
		file_handle_);

	const bool is_compressed = (static_cast<int32_t>(loaded_data_size) < 0);

	if (is_compressed)
	{
		loaded_data_size = -static_cast<int32_t>(loaded_data_size);
	}

	// Make sure we are loading the correct chunk...
	//
	if (loaded_chunk_id != chunk_id)
	{
		is_failed_ = true;

		const std::string loaded_chunk_id_string = get_chunk_id_string(
			loaded_chunk_id);

		error_message_ =
			"Loaded chunk ID (" +
				loaded_chunk_id_string +
				") does not match requested chunk ID (" +
				chunk_id_string +
				").";

		return false;
	}

	uint32_t loaded_checksum = 0;

#ifdef JK2_MODE
	// Get checksum...
	//
	loaded_chunk_size += ::FS_Read(
		&loaded_checksum,
		static_cast<int>(sizeof(loaded_checksum)),
		file_handle_);
#endif // JK2_MODE

	// Load in data and magic number...
	//
	uint32_t compressed_size = 0;

	if (is_compressed)
	{
		loaded_chunk_size += ::FS_Read(
			&compressed_size,
			static_cast<int>(sizeof(compressed_size)),
			file_handle_);

		rle_buffer_.resize(
			compressed_size);

		loaded_chunk_size += ::FS_Read(
			rle_buffer_.data(),
			compressed_size,
			file_handle_);

		io_buffer_.resize(
			loaded_data_size);

		decompress(
			rle_buffer_,
			io_buffer_);
	}
	else
	{
		io_buffer_.resize(
			loaded_data_size);

		loaded_chunk_size += ::FS_Read(
			io_buffer_.data(),
			loaded_data_size,
			file_handle_);
	}

#ifdef JK2_MODE
	uint32_t loaded_magic_value = 0;

	loaded_chunk_size += ::FS_Read(
		&loaded_magic_value,
		static_cast<int>(sizeof(loaded_magic_value)),
		file_handle_);

	if (loaded_magic_value != get_jo_magic_value())
	{
		is_failed_ = true;

		error_message_ =
			"Bad saved game magic for chunk " + chunk_id_string + ".";

		return false;
	}
#else
	// Get checksum...
	//
	loaded_chunk_size += ::FS_Read(
		&loaded_checksum,
		static_cast<int>(sizeof(loaded_checksum)),
		file_handle_);
#endif // JK2_MODE

	// Make sure the checksums match...
	//
	const uint32_t checksum = ::Com_BlockChecksum(
		io_buffer_.data(),
		static_cast<int>(io_buffer_.size()));

	if (loaded_checksum != checksum)
	{
		is_failed_ = true;

		error_message_ =
			"Failed checksum check for chunk " + chunk_id_string + ".";

		return false;
	}

	// Make sure we didn't encounter any read errors...
	std::size_t ref_chunk_size =
		sizeof(loaded_chunk_id) +
		sizeof(loaded_data_size) +
		sizeof(loaded_checksum) +
		(is_compressed ? sizeof(compressed_size) : 0) +
		(is_compressed ? compressed_size : io_buffer_.size());

#ifdef JK2_MODE
	ref_chunk_size += sizeof(loaded_magic_value);
#endif

	if (loaded_chunk_size != static_cast<int>(ref_chunk_size))
	{
		is_failed_ = true;

		error_message_ =
			"Error during loading chunk " + chunk_id_string + ".";

		return false;
	}

	return true;
}

bool SavedGame::is_all_data_read() const
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		return false;
	}

	return io_buffer_.size() == io_buffer_offset_;
}

void SavedGame::ensure_all_data_read()
{
	if (!is_all_data_read())
	{
		error_message_ = "Not all expected data read.";

		throw_error();
	}
}

bool SavedGame::write_chunk(
	const uint32_t chunk_id)
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}


	const std::string chunk_id_string = get_chunk_id_string(
		chunk_id);

	::Com_DPrintf(
		"Attempting write of chunk %s\n",
		chunk_id_string.c_str());

	if (::sv_testsave->integer != 0)
	{
		return true;
	}

	const int src_size = static_cast<int>(io_buffer_.size());

#ifdef __3DS__
	const u64 jkSum0 = svcGetSystemTick();
#endif
	const uint32_t checksum = Com_BlockChecksum(
		io_buffer_.data(),
		src_size);
#ifdef __3DS__
	jkSgSumTicks += svcGetSystemTick() - jkSum0;
	jkSgRawBytes += (unsigned)src_size;
	jkSgChunks++;
#endif

	uint32_t saved_chunk_size = JK_SGW(
		&chunk_id,
		static_cast<int>(sizeof(chunk_id)),
		file_handle_);

	int compressed_size = -1;

	if (::sv_compress_saved_games->integer != 0)
	{
#ifdef __3DS__
		const u64 jkRle0 = svcGetSystemTick();
#endif
		compress(
			io_buffer_,
			rle_buffer_);
#ifdef __3DS__
		jkSgRleTicks += svcGetSystemTick() - jkRle0;
#endif

		if (rle_buffer_.size() < io_buffer_.size())
		{
			compressed_size = static_cast<int>(rle_buffer_.size());
		}
	}

#ifdef JK2_MODE
	const uint32_t magic_value = get_jo_magic_value();
#endif // JK2_MODE

	if (compressed_size > 0)
	{
		const int size = -static_cast<int>(io_buffer_.size());

		saved_chunk_size += JK_SGW(
			&size,
			static_cast<int>(sizeof(size)),
			file_handle_);

#ifdef JK2_MODE
		saved_chunk_size += JK_SGW(
			&checksum,
			static_cast<int>(sizeof(checksum)),
			file_handle_);
#endif // JK2_MODE

		saved_chunk_size += JK_SGW(
			&compressed_size,
			static_cast<int>(sizeof(compressed_size)),
			file_handle_);

		saved_chunk_size += JK_SGW(
			rle_buffer_.data(),
			compressed_size,
			file_handle_);

#ifdef JK2_MODE
		saved_chunk_size += JK_SGW(
			&magic_value,
			static_cast<int>(sizeof(magic_value)),
			file_handle_);
#else
		saved_chunk_size += JK_SGW(
			&checksum,
			static_cast<int>(sizeof(checksum)),
			file_handle_);
#endif // JK2_MODE

		std::size_t ref_chunk_size =
			sizeof(chunk_id) +
			sizeof(size) +
			sizeof(checksum) +
			sizeof(compressed_size) +
			compressed_size;

#ifdef JK2_MODE
		ref_chunk_size += sizeof(magic_value);
#endif // JK2_MODE

		if (saved_chunk_size != ref_chunk_size)
		{
			is_failed_ = true;

			error_message_ = "Failed to write " + chunk_id_string + " chunk.";

			::Com_Printf(
				"%s%s\n",
				S_COLOR_RED,
				error_message_.c_str());

			return false;
		}
	}
	else
	{
		const uint32_t size = static_cast<uint32_t>(io_buffer_.size());

		saved_chunk_size += JK_SGW(
			&size,
			static_cast<int>(sizeof(size)),
			file_handle_);

#ifdef JK2_MODE
		saved_chunk_size += JK_SGW(
			&checksum,
			static_cast<int>(sizeof(checksum)),
			file_handle_);
#endif // JK2_MODE

		saved_chunk_size += JK_SGW(
			io_buffer_.data(),
			size,
			file_handle_);

#ifdef JK2_MODE
		saved_chunk_size += JK_SGW(
			&magic_value,
			static_cast<int>(sizeof(magic_value)),
			file_handle_);
#else
		saved_chunk_size += JK_SGW(
			&checksum,
			static_cast<int>(sizeof(checksum)),
			file_handle_);
#endif // JK2_MODE

		std::size_t ref_chunk_size =
			sizeof(chunk_id) +
			sizeof(size) +
			sizeof(checksum) +
			size;

#ifdef JK2_MODE
		ref_chunk_size += sizeof(magic_value);
#endif // JK2_MODE

		if (saved_chunk_size != ref_chunk_size)
		{
			is_failed_ = true;

			error_message_ = "Failed to write " + chunk_id_string + " chunk.";

			::Com_Printf(
				"%s%s\n",
				S_COLOR_RED,
				error_message_.c_str());

			return false;
		}
	}

	return true;
}

bool SavedGame::read(
	void* dst_data,
	int dst_size)
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}

	if (!dst_data)
	{
		is_failed_ = true;
		error_message_ = "Null pointer.";
		return false;
	}

	if (dst_size < 0)
	{
		is_failed_ = true;
		error_message_ = "Negative size.";
		return false;
	}

	if (!is_readable_)
	{
		is_failed_ = true;
		error_message_ = "Not readable.";
		return false;
	}

	if (dst_size == 0)
	{
		return true;
	}

	if ((io_buffer_offset_ + dst_size) > io_buffer_.size())
	{
		is_failed_ = true;
		error_message_ = "Not enough data.";
		return false;
	}

	std::uninitialized_copy_n(
		&io_buffer_[io_buffer_offset_],
		dst_size,
		static_cast<uint8_t*>(dst_data));

	io_buffer_offset_ += dst_size;

	return true;
}

bool SavedGame::write(
	const void* src_data,
	int src_size)
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}

	if (!src_data)
	{
		is_failed_ = true;
		error_message_ = "Null pointer.";
		return false;
	}

	if (src_size < 0)
	{
		is_failed_ = true;
		error_message_ = "Negative size.";
		return false;
	}

	if (!is_writable_)
	{
		is_failed_ = true;
		error_message_ = "Not writable.";
		return false;
	}

	if (src_size == 0)
	{
		return true;
	}

	const std::size_t new_buffer_size = io_buffer_offset_ + src_size;

	io_buffer_.resize(
		new_buffer_size);

	std::uninitialized_copy_n(
		static_cast<const uint8_t*>(src_data),
		src_size,
		&io_buffer_[io_buffer_offset_]);

	io_buffer_offset_ = new_buffer_size;

	return true;
}

bool SavedGame::is_failed() const
{
	return is_failed_;
}

bool SavedGame::skip(
	int count)
{
	if (is_failed_)
	{
		return false;
	}

	if (file_handle_ == 0)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}

	if (!is_readable_ && !is_writable_)
	{
		is_failed_ = true;
		error_message_ = "Not open or created.";
		return false;
	}

	if (count < 0)
	{
		is_failed_ = true;
		error_message_ = "Negative count.";
		return false;
	}

	if (count == 0)
	{
		return true;
	}

	const std::size_t new_offset = io_buffer_offset_ + count;
	const std::size_t buffer_size = io_buffer_.size();

	if (new_offset > buffer_size)
	{
		if (is_readable_)
		{
			is_failed_ = true;
			error_message_ = "Not enough data.";
			return false;
		}
		else if (is_writable_)
		{
			if (new_offset > buffer_size)
			{
				io_buffer_.resize(
					new_offset);
			}
		}
	}

	io_buffer_offset_ = new_offset;

	return true;
}

void SavedGame::save_buffer()
{
	saved_io_buffer_ = io_buffer_;
	saved_io_buffer_offset_ = io_buffer_offset_;
}

void SavedGame::load_buffer()
{
	io_buffer_ = saved_io_buffer_;
	io_buffer_offset_ = saved_io_buffer_offset_;
}

const void* SavedGame::get_buffer_data() const
{
	return io_buffer_.data();
}

int SavedGame::get_buffer_size() const
{
	return static_cast<int>(io_buffer_.size());
}

void SavedGame::rename(
	const std::string& old_base_file_name,
	const std::string& new_base_file_name)
{
#ifdef __3DS__
	::JK_SgCommentCacheClear();	/* M5B66 SAVELIST */
#endif
	const std::string old_path = generate_path(
		old_base_file_name);

	const std::string new_path = generate_path(
		new_base_file_name);

#ifdef __3DS__
	if ( jkSgJobState == 1 && jkSgJobTmp == JK_SgArchPath( old_path ) )
	{	/* M5B64 SAVEWRITE: the save just built: the writer writes it as
		 * the old name and renames it, while the game plays on */
		jkSgJobDst = JK_SgArchPath( new_path );
		JK_SgStartJob();
		return;
	}
	JK_SaveWriterWait();
#endif
	const int rename_result = ::FS_MoveUserGenFile(
		old_path.c_str(),
		new_path.c_str());

	if (rename_result == 0)
	{
		::Com_Printf(
			S_COLOR_RED "Error during savegame-rename."
				" Check \"%s\" for write-protect or disk full!\n",
			new_path.c_str());
	}
}

void SavedGame::remove(
	const std::string& base_file_name)
{
#ifdef __3DS__
	::JK_SgCommentCacheClear();	/* M5B66 SAVELIST */
#endif
	const std::string path = generate_path(
		base_file_name);

#ifdef __3DS__
	if ( jkSgJobState == 1 && jkSgJobTmp == JK_SgArchPath( path ) )
	{	/* M5B64 SAVEWRITE: a save that failed is wiped before it was written */
		jkSgJobState = 0;
		std::vector<uint8_t>().swap( jkSgJobBuf );
	}
	JK_SaveWriterWait();
#endif
	::FS_DeleteUserGenFile(
		path.c_str());
}

SavedGame& SavedGame::get_instance()
{
	static SavedGame result;
	return result;
}

void SavedGame::clear_error()
{
	is_failed_ = false;
	error_message_.clear();
}

void SavedGame::throw_error()
{
	if (error_message_.empty())
	{
		error_message_ = "Generic error.";
	}

	error_message_ = "SG: " + error_message_;

	::Com_Error(
		ERR_DROP,
		"%s",
		error_message_.c_str());
}

void SavedGame::compress(
	const Buffer& src_buffer,
	Buffer& dst_buffer)
{
	const int src_size = static_cast<int>(src_buffer.size());

	dst_buffer.resize(2 * src_size);

	int src_count = 0;
	int dst_index = 0;

	while (src_count < src_size)
	{
		int src_index = src_count;
		uint8_t b = src_buffer[src_index++];

		while (src_index < src_size &&
			(src_index - src_count) < 127 &&
			src_buffer[src_index] == b)
		{
			src_index += 1;
		}

		if ((src_index - src_count) == 1)
		{
			while (src_index < src_size &&
				(src_index - src_count) < 127 && (
					src_buffer[src_index] != src_buffer[src_index - 1] || (
						src_index > 1 &&
						src_buffer[src_index] != src_buffer[src_index - 2])))
			{
				src_index += 1;
			}

			while (src_index < src_size &&
				src_buffer[src_index] == src_buffer[src_index - 1])
			{
				src_index -= 1;
			}

			dst_buffer[dst_index++] =
				static_cast<uint8_t>(src_count - src_index);

			for (int i = src_count; i < src_index; ++i)
			{
				dst_buffer[dst_index++] = src_buffer[i];
			}
		}
		else
		{
			dst_buffer[dst_index++] =
				static_cast<uint8_t>(src_index - src_count);

			dst_buffer[dst_index++] = b;
		}

		src_count = src_index;
	}

	dst_buffer.resize(
		dst_index);
}

void SavedGame::decompress(
	const Buffer& src_buffer,
	Buffer& dst_buffer)
{
	int src_index = 0;
	int dst_index = 0;

	int remain_size = static_cast<int>(dst_buffer.size());

	while (remain_size > 0)
	{
		int8_t count = static_cast<int8_t>(src_buffer[src_index++]);

		if (count > 0)
		{
			std::uninitialized_fill_n(
				&dst_buffer[dst_index],
				count,
				src_buffer[src_index++]);
		}
		else
		{
			if (count < 0)
			{
				count = -count;

				std::uninitialized_copy_n(
					&src_buffer[src_index],
					count,
					&dst_buffer[dst_index]);

				src_index += count;
			}
		}

		dst_index += count;
		remain_size -= count;
	}
}

std::string SavedGame::generate_path(
	const std::string& base_file_name)
{
	std::string normalized_file_name = base_file_name;

	std::replace(
		normalized_file_name.begin(),
		normalized_file_name.end(),
		'/',
		'_');

	return "saves/" + normalized_file_name + ".sav";
}

std::string SavedGame::get_chunk_id_string(
	uint32_t chunk_id)
{
	std::string result(4, '\0');

	result[0] = static_cast<char>((chunk_id >> 24) & 0xFF);
	result[1] = static_cast<char>((chunk_id >> 16) & 0xFF);
	result[2] = static_cast<char>((chunk_id >> 8) & 0xFF);
	result[3] = static_cast<char>((chunk_id >> 0) & 0xFF);

	return result;
}

void SavedGame::reset_buffer()
{
	io_buffer_.clear();
	reset_buffer_offset();
}

void SavedGame::reset_buffer_offset()
{
	io_buffer_offset_ = 0;
}

const uint32_t SavedGame::get_jo_magic_value()
{
	return 0x1234ABCD;
}


} // ojk
