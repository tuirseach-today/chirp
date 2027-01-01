/*
 * sampleFlash.h
 *
 * User samples: 16 bit WAV files from the folder /SAMPLES of the SD card, stored in the
 * upper 512 KB of the internal flash (sectors 6 and 7) and played by the main oscillators
 * as the waveforms s1..s31 behind the built-in ones.
 *
 * Reduced from github.com/shellbeat-jpg/lxr-desktop-sample (one-shots only: no loops, user
 * waves, wave sets or memory above 1 MB).
 *
 * Modified firmware - not an official Erica Synths release.
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef SAMPLEFLASH_H_
#define SAMPLEFLASH_H_

#include <stdint.h>

//sectors 6 and 7 of the single-bank layout; the linker script keeps the firmware below
#define SF_REGION_START		((uint32_t)0x08080000u)
#define SF_REGION_END		((uint32_t)0x08100000u)		//exclusive
#define SF_HEADER_SIZE		((uint32_t)0x00000400u)
#define SF_DATA_START		(SF_REGION_START + SF_HEADER_SIZE)
#define SF_MAX_SAMPLES		31u

typedef struct
{
	char     name[16];		//8.3 file name, zero terminated
	uint32_t offset;		//flash address of the int16 mono samples
	uint32_t frames;
	uint32_t rate;			//sample rate of the file in Hz
	uint32_t checksum;		//FNV-1a over the data as written
} SampleFlashEntry;			//32 bytes

typedef struct
{
	char     magic[8];		//written last, marks a complete import
	uint32_t count;
	uint32_t signature;		//hash of the file list
	uint32_t totalFrames;
	uint32_t skippedFormat;	//files that are not 16 bit PCM
	uint32_t skippedFull;	//files that did not fit
	uint32_t reserved;
	SampleFlashEntry entry[SF_MAX_SAMPLES];
} SampleFlashHeader;		//32 + 31*32 = 1024 bytes

typedef enum
{
	SF_OK_UNCHANGED,		//the flash matches /SAMPLES, nothing written
	SF_OK_IMPORTED,			//imported and verified
	SF_NO_FOLDER,			//no /SAMPLES or no WAV in it: stored samples stay
	SF_ERR_FORMAT,			//no usable file
	SF_ERR_TOO_BIG,			//not even one file fits
	SF_ERR_READ,			//SD card
	SF_ERR_FLASH,			//erase or program error, or another sector layout
	SF_ERR_VERIFY			//read-back mismatch
} SampleFlashResult;

//Call at boot with the card mounted, before the sound engine starts (the CPU stalls while a
//sector is erased). Shows the progress and errors on the display.
SampleFlashResult sampleFlash_importAtBoot(void);
//Call at boot after that, also without a card: makes the stored samples available and shows
//their number and the memory used (nothing if there are none)
void sampleFlash_init(void);

uint8_t sampleFlash_getCount(void);
//NULL for an empty slot (0 = s1)
const SampleFlashEntry* sampleFlash_entry(uint8_t slot);
//the file name without its extension, "" for an empty slot
void sampleFlash_name(uint8_t slot, char name[9]);

#endif /* SAMPLEFLASH_H_ */
