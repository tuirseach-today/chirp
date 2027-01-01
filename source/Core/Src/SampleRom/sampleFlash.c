/*
 * sampleFlash.c
 *
 * Imports the WAV files of /SAMPLES into the internal flash (sampleFlash.h).
 *
 * Safety (the bootloader is in sector 0, the firmware in sectors 1-5):
 *  - only sectors 6 and 7 are ever erased, and only if the flash has the single-bank
 *    layout these numbers belong to (in the dual-bank one they lie in the firmware)
 *  - every program call checks its address
 *  - the header's magic is written last: after a power loss the import is done again
 *  - nothing is erased if the stored signature matches the files
 *
 * Reduced from github.com/shellbeat-jpg/lxr-desktop-sample.
 *
 * Modified firmware - not an official Erica Synths release.
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "SampleRom/sampleFlash.h"
#include "main.h"
#include "ff.h"
#include "lcd.h"
#include <string.h>
#include <stdio.h>

#define SF_MAGIC		"OE2SMP01"
#define SF_FOLDER		"/SAMPLES"
#define SF_CAPACITY		(SF_REGION_END - SF_DATA_START)
#define SF_SECTOR_SIZE	0x40000u
#define SF_READ_FRAMES	256u
#define SF_FNV_INIT		2166136261u

_Static_assert(sizeof(SampleFlashHeader) <= SF_HEADER_SIZE, "header size");

typedef struct
{
	char     name[13];
	uint16_t channels;
	uint32_t fsize;
	uint32_t stamp;			//date and time of the file
	uint32_t rate;
	uint32_t dataOffset;	//of the samples in the file
	uint32_t frames;
} sf_FileInfo;

static sf_FileInfo sf_files[SF_MAX_SAMPLES];
static SampleFlashHeader sf_newHeader;
static int16_t sf_readBuf[SF_READ_FRAMES * 2u] __attribute__((aligned(32)));	//stereo frames
static FIL sf_file;

#define sf_flashHeader	((const SampleFlashHeader*)SF_REGION_START)
//the stored header once it is checked, for the sound engine
static const SampleFlashHeader* volatile sf_cache = NULL;

//---------------------------------------------------
static void sf_lcd(const char* line1, const char* line2)
{
	lcd_clear();
	lcd_home();
	lcd_string(line1);
	lcd_setcursor(0, 2);
	lcd_string(line2);
}
//---------------------------------------------------
static uint32_t sf_fnv(uint32_t h, const void* data, uint32_t n)
{
	const uint8_t* p = data;
	while(n--)
	{
		h ^= *p++;
		h *= 16777619u;
	}
	return h;
}
//---------------------------------------------------
static uint32_t sf_bytes(const uint32_t frames)
{
	return (frames*2u + 3u) & ~3u;
}
//---------------------------------------------------
static uint8_t sf_headerValid(void)
{
	const SampleFlashHeader* h = sf_flashHeader;
	if(memcmp(h->magic, SF_MAGIC, 8) != 0 || h->count == 0 || h->count > SF_MAX_SAMPLES)
		return 0;
	for(uint32_t i=0;i<h->count;i++)
	{
		const SampleFlashEntry* e = &h->entry[i];
		if(e->offset < SF_DATA_START || e->offset >= SF_REGION_END || (e->offset & 3u) || e->frames == 0
				|| e->frames > (SF_REGION_END - e->offset)/2u || e->name[12] != 0)
			return 0;
	}
	return 1;
}
//---------------------------------------------------
uint8_t sampleFlash_getCount(void)
{
	const SampleFlashHeader* h = sf_cache;
	return h ? (uint8_t)h->count : 0;
}
//---------------------------------------------------
const SampleFlashEntry* sampleFlash_entry(const uint8_t slot)
{
	const SampleFlashHeader* h = sf_cache;
	return h && slot < h->count ? &h->entry[slot] : NULL;
}
//---------------------------------------------------
void sampleFlash_name(const uint8_t slot, char name[9])
{
	const SampleFlashEntry* e = sampleFlash_entry(slot);
	uint8_t i = 0;
	if(e)
	{
		while(i < 8 && e->name[i] && e->name[i] != '.')
		{
			name[i] = e->name[i];
			i++;
		}
	}
	name[i] = 0;
}

//################################ flash ################################
#ifndef SF_SINGLE_BANK
#define SF_SINGLE_BANK()	((FLASH->OPTCR & FLASH_OPTCR_nDBANK) != 0u)
#endif
//the flash is read through the data cache: see what was written
#ifndef SF_SYNC_CACHE
#define SF_SYNC_CACHE()		SCB_CleanInvalidateDCache()
#endif
//---------------------------------------------------
static uint8_t sf_eraseSector(const uint32_t sector)
{
	if((sector != FLASH_SECTOR_6 && sector != FLASH_SECTOR_7) || !SF_SINGLE_BANK())
		return 0;
	FLASH_EraseInitTypeDef er = {0};
	uint32_t sectorError = 0;
	er.TypeErase    = FLASH_TYPEERASE_SECTORS;
	er.Sector       = sector;
	er.NbSectors    = 1;
	er.VoltageRange = FLASH_VOLTAGE_RANGE_3;
	return HAL_FLASHEx_Erase(&er, &sectorError) == HAL_OK && sectorError == 0xFFFFFFFFu;
}
//---------------------------------------------------
//bytes: a multiple of 4
static uint8_t sf_program(const uint32_t addr, const void* src, const uint32_t bytes)
{
	const uint8_t* p = src;
	for(uint32_t i=0;i<bytes;i+=4u)
	{
		const uint32_t a = addr + i;
		uint32_t w;
		memcpy(&w, p + i, 4);
		if(a < SF_REGION_START || a > SF_REGION_END - 4u || (a & 3u))
			return 0;
		if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, a, w) != HAL_OK)
			return 0;
	}
	return 1;
}

//################################# WAV #################################
static uint32_t sf_le32(const uint8_t* b) { return b[0] | ((uint32_t)b[1]<<8) | ((uint32_t)b[2]<<16) | ((uint32_t)b[3]<<24); }
static uint16_t sf_le16(const uint8_t* b) { return (uint16_t)(b[0] | (b[1]<<8)); }
//---------------------------------------------------
static FRESULT sf_open(const sf_FileInfo* fi)
{
	char path[32];
	snprintf(path, sizeof(path), SF_FOLDER "/%.12s", fi->name);
	return f_open(&sf_file, path, FA_READ | FA_OPEN_EXISTING);
}
//---------------------------------------------------
static uint8_t sf_read(void* dst, const uint32_t n)
{
	UINT br = 0;
	return f_read(&sf_file, dst, n, &br) == FR_OK && br == n;
}
//---------------------------------------------------
//skip to the next chunk (chunks have an even size); 0 at the end of the file
static uint8_t sf_skip(const sf_FileInfo* fi, const uint32_t len)
{
	const uint32_t pos = f_tell(&sf_file);
	if(len >= fi->fsize - pos)
		return 0;
	return f_lseek(&sf_file, pos + len + (len & 1u)) == FR_OK;
}
//---------------------------------------------------
//the format and place of the samples of the open file; 0 = not 16 bit PCM mono/stereo
static uint8_t sf_parse(sf_FileInfo* fi)
{
	uint8_t b[16];
	uint8_t haveFmt = 0;
	if(!sf_read(b, 12) || memcmp(b, "RIFF", 4) != 0 || memcmp(b+8, "WAVE", 4) != 0)
		return 0;
	while(sf_read(b, 8))
	{
		uint32_t len = sf_le32(b + 4);
		if(memcmp(b, "fmt ", 4) == 0)
		{
			if(len < 16 || !sf_read(b, 16))
				return 0;
			const uint16_t format = sf_le16(b);
			fi->channels = sf_le16(b + 2);
			fi->rate     = sf_le32(b + 4);
			//PCM or WAVE_FORMAT_EXTENSIBLE
			if((format != 1 && format != 0xFFFE) || sf_le16(b + 14) != 16)
				return 0;
			if(fi->channels < 1 || fi->channels > 2 || fi->rate < 1000 || fi->rate > 200000)
				return 0;
			haveFmt = 1;
			if(!sf_skip(fi, len - 16))
				return 0;
		}
		else if(memcmp(b, "data", 4) == 0)
		{
			fi->dataOffset = f_tell(&sf_file);
			//some programs write a wrong length: not more than there is
			if(len > fi->fsize - fi->dataOffset)
				len = fi->fsize - fi->dataOffset;
			fi->frames = len / (2u * (haveFmt ? fi->channels : 1u));
			return haveFmt && fi->frames > 0;
		}
		else if(!sf_skip(fi, len))
			return 0;
	}
	return 0;
}
//---------------------------------------------------
static uint8_t sf_isWav(const FILINFO* fno)
{
	if(fno->fattrib & (AM_DIR | AM_HID | AM_SYS))
		return 0;
	if(fno->fname[0] == '.' || fno->fname[0] == '_')	//"._" files of macOS
		return 0;
	const char* dot = strrchr(fno->fname, '.');
	return dot && (strcmp(dot, ".WAV") == 0 || strcmp(dot, ".wav") == 0);
}
//---------------------------------------------------
//numbers in names by value: 2KICK before 10KICK
static int sf_nameCmp(const char* p, const char* q)
{
	const char* a = p;
	const char* b = q;
	while(*p && *q)
	{
		if(*p >= '0' && *p <= '9' && *q >= '0' && *q <= '9')
		{
			uint32_t x = 0, y = 0;
			while(*p >= '0' && *p <= '9') x = x*10u + (uint32_t)(*p++ - '0');
			while(*q >= '0' && *q <= '9') y = y*10u + (uint32_t)(*q++ - '0');
			if(x != y) return x < y ? -1 : 1;
			continue;
		}
		if(*p != *q) return *p < *q ? -1 : 1;
		p++; q++;
	}
	if(*p || *q) return *p ? 1 : -1;
	return strcmp(a, b);
}
//---------------------------------------------------
//the files of /SAMPLES in order of their names: the first SF_MAX_SAMPLES of them, whatever
//order the card has them in. Returns their number
static uint8_t sf_scan(uint32_t* signature)
{
	DIR dir;
	FILINFO fno;
	uint8_t n = 0;
	if(f_opendir(&dir, SF_FOLDER) != FR_OK)
		return 0;
	while(f_readdir(&dir, &fno) == FR_OK && fno.fname[0])
	{
		if(!sf_isWav(&fno))
			continue;
		uint8_t at = n;
		while(at > 0 && sf_nameCmp(sf_files[at-1].name, fno.fname) > 0) at--;
		if(at >= SF_MAX_SAMPLES)
			continue;
		if(n < SF_MAX_SAMPLES) n++;
		memmove(&sf_files[at+1], &sf_files[at], (size_t)(n - 1 - at) * sizeof(sf_FileInfo));
		sf_FileInfo* fi = &sf_files[at];
		memset(fi, 0, sizeof(*fi));
		memcpy(fi->name, fno.fname, 12);
		fi->fsize = (uint32_t)fno.fsize;
		fi->stamp = ((uint32_t)fno.fdate << 16) | fno.ftime;
	}
	f_closedir(&dir);

	uint32_t h = sf_fnv(SF_FNV_INIT, SF_MAGIC, 8);
	for(uint8_t i=0;i<n;i++)
	{
		h = sf_fnv(h, sf_files[i].name, 13);
		h = sf_fnv(h, &sf_files[i].fsize, 4);
		h = sf_fnv(h, &sf_files[i].stamp, 4);
	}
	*signature = h;
	return n;
}

//############################### import ################################
//copy a file to addr, mixed to mono
static SampleFlashResult sf_writeFile(const sf_FileInfo* fi, uint32_t addr, uint32_t* checksum,
		const uint8_t index, const uint8_t count)
{
	char l1[17], l2[17];
	snprintf(l1, sizeof(l1), "Samples %u/%u", index + 1u, (unsigned)count);
	snprintf(l2, sizeof(l2), "%.12s", fi->name);
	sf_lcd(l1, l2);

	if(sf_open(fi) != FR_OK)
		return SF_ERR_READ;
	SampleFlashResult res = f_lseek(&sf_file, fi->dataOffset) == FR_OK ? SF_OK_IMPORTED : SF_ERR_READ;
	uint32_t h = SF_FNV_INIT;
	uint32_t left = fi->frames;
	while(left && res == SF_OK_IMPORTED)
	{
		const uint32_t n = left > SF_READ_FRAMES ? SF_READ_FRAMES : left;
		if(!sf_read(sf_readBuf, n * 2u * fi->channels))
		{
			res = SF_ERR_READ;
			break;
		}
		if(fi->channels == 2)
		{
			for(uint32_t i=0;i<n;i++)
				sf_readBuf[i] = (int16_t)(((int32_t)sf_readBuf[2*i] + sf_readBuf[2*i+1]) / 2);
		}
		if(n & 1u)
			sf_readBuf[n] = 0;		//only whole words are written
		const uint32_t bytes = sf_bytes(n);
		h = sf_fnv(h, sf_readBuf, bytes);
		if(!sf_program(addr, sf_readBuf, bytes))
			res = SF_ERR_FLASH;
		addr += bytes;
		left -= n;
	}
	f_close(&sf_file);
	*checksum = h;
	return res;
}
//---------------------------------------------------
//"5.4" from 1/10 s
static void sf_seconds(char out[8], const uint32_t frames)
{
	const uint32_t ds = (uint32_t)((uint64_t)frames * 10u / 44100u);
	snprintf(out, 8, "%u.%u", (unsigned)(ds/10u % 1000u), (unsigned)(ds % 10u));
}
//---------------------------------------------------
static void sf_showSkipped(const char* line1, const uint8_t skipped, const char* firstName)
{
	char l2[17];
	if(skipped > 1)
		snprintf(l2, sizeof(l2), "%.12s +%u", firstName, (skipped - 1u) % 100u);
	else
		snprintf(l2, sizeof(l2), "%.12s", firstName);
	sf_lcd(line1, l2);
	HAL_Delay(2500);
}
//---------------------------------------------------
static SampleFlashResult sf_import(uint8_t count, const uint32_t signature, const char** failName)
{
	//--- check all files before the flash is touched. Unusable ones and ones that don't fit are
	//skipped, the others move up and keep their order
	uint32_t needed = 0;
	uint8_t kept = 0, bad = 0, full = 0;
	char badName[13] = "", fullName[13] = "";
	for(uint8_t i=0;i<count;i++)
	{
		sf_FileInfo* fi = &sf_files[i];
		*failName = fi->name;
		if(sf_open(fi) != FR_OK)
			return SF_ERR_READ;
		const uint8_t ok = sf_parse(fi);
		f_close(&sf_file);
		if(!ok)
		{
			if(!bad++) strcpy(badName, fi->name);
			continue;
		}
		//compared as frames: the byte count of a huge file could overflow
		if(fi->frames > SF_CAPACITY/2u || needed + sf_bytes(fi->frames) > SF_CAPACITY)
		{
			if(!full++) strcpy(fullName, fi->name);
			continue;
		}
		needed += sf_bytes(fi->frames);
		if(kept != i) sf_files[kept] = *fi;
		kept++;
	}
	if(bad) sf_showSkipped("Not 16bit, skip:", bad, badName);
	if(full) sf_showSkipped("No room, skip:", full, fullName);
	*failName = "";
	if(kept == 0)
		return full ? SF_ERR_TOO_BIG : SF_ERR_FORMAT;
	if(!SF_SINGLE_BANK())
		return SF_ERR_FLASH;

	//--- erase: the CPU stalls for 1-2 s per sector
	sf_lcd("New samples", "Erasing...");
	HAL_FLASH_Unlock();
	__HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
	SampleFlashResult res = SF_OK_IMPORTED;
	if(!sf_eraseSector(FLASH_SECTOR_6)
			|| (SF_DATA_START + needed > SF_REGION_START + SF_SECTOR_SIZE && !sf_eraseSector(FLASH_SECTOR_7)))
		res = SF_ERR_FLASH;

	//--- write
	SampleFlashHeader* h = &sf_newHeader;
	memset(h, 0, sizeof(*h));
	uint32_t addr = SF_DATA_START;
	for(uint8_t i=0;i<kept && res == SF_OK_IMPORTED;i++)
	{
		SampleFlashEntry* e = &h->entry[i];
		*failName = sf_files[i].name;
		strcpy(e->name, sf_files[i].name);
		e->offset = addr;
		e->frames = sf_files[i].frames;
		e->rate   = sf_files[i].rate;
		res = sf_writeFile(&sf_files[i], addr, &e->checksum, i, kept);
		addr += sf_bytes(e->frames);
		h->totalFrames += e->frames;
	}

	//--- read back
	SF_SYNC_CACHE();
	for(uint8_t i=0;i<kept && res == SF_OK_IMPORTED;i++)
	{
		const SampleFlashEntry* e = &h->entry[i];
		*failName = sf_files[i].name;
		if(sf_fnv(SF_FNV_INIT, (const void*)(uintptr_t)e->offset, sf_bytes(e->frames)) != e->checksum)
			res = SF_ERR_VERIFY;
	}

	//--- header, the magic last
	if(res == SF_OK_IMPORTED)
	{
		h->count         = kept;
		h->signature     = signature;
		h->skippedFormat = bad;
		h->skippedFull   = full;
		if(!sf_program(SF_REGION_START + 8u, (const uint8_t*)h + 8, sizeof(*h) - 8u)
				|| !sf_program(SF_REGION_START, SF_MAGIC, 8u))
			res = SF_ERR_FLASH;
		SF_SYNC_CACHE();
		if(res == SF_OK_IMPORTED && !sf_headerValid())
			res = SF_ERR_VERIFY;
	}
	HAL_FLASH_Lock();
	return res;
}
//---------------------------------------------------
SampleFlashResult sampleFlash_importAtBoot(void)
{
	uint32_t signature = 0;
	const uint8_t count = sf_scan(&signature);
	if(count == 0)
		return SF_NO_FOLDER;
	if(sf_headerValid() && sf_flashHeader->signature == signature)
		return SF_OK_UNCHANGED;

	const char* name = "";
	const SampleFlashResult res = sf_import(count, signature, &name);
	const char* error = NULL;
	switch(res)
	{
	case SF_ERR_TOO_BIG:	error = "Samples too big";	name = "max 5.9 s";	break;
	case SF_ERR_READ:		error = "SD read error:";	break;
	case SF_ERR_FLASH:		error = "Flash error";		name = "no samples";	break;
	case SF_ERR_VERIFY:		error = "Sample error:";	break;
	default:	break;
	}
	if(error)
	{
		sf_lcd(error, name);
		HAL_Delay(3000);
	}
	return res;
}
//---------------------------------------------------
void sampleFlash_init(void)
{
	sf_cache = sf_headerValid() ? sf_flashHeader : NULL;
	const SampleFlashHeader* h = sf_cache;
	if(!h)
		return;
	char l1[17], l2[17], used[8], all[8];
	const uint32_t skipped = h->skippedFormat + h->skippedFull;
	if(skipped)
		snprintf(l1, sizeof(l1), "Samples:%u -%u", (unsigned)(h->count % 100u), (unsigned)(skipped % 100u));
	else
		snprintf(l1, sizeof(l1), "Samples: %u", (unsigned)(h->count % 100u));
	sf_seconds(used, h->totalFrames);
	sf_seconds(all, SF_CAPACITY/2u);
	snprintf(l2, sizeof(l2), "%.5s of %.5s s", used, all);
	sf_lcd(l1, l2);
	HAL_Delay(1200);
}
