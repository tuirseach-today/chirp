/*
 * The card's /SAMPLES folder (a host folder) and the flash for SampleRom/sampleFlash.c.
 */
#if __has_include("SampleRom/sampleFlash.h")
#include "SampleRom/sampleFlash.h"
#include "main.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#define DIR HostDir
#include <dirent.h>
#undef DIR
#include <time.h>
char samples_root[400];
char samples_lcd[8][64];			//the last messages
int samples_erased, samples_words, samples_bad, samples_failAt = -1;
static int locked = 1, line;
static FILE* file; static struct dirent** list; static int listN, listI;
void samples_init(const char* root)
{
	static void* m;
	if(!m)
	{
		m = mmap((void*)0x08080000, 0x80000, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE, -1, 0);
		if(m != (void*)0x08080000) { perror("mmap flash"); exit(2); }
		memset(m, 0xff, 0x80000);
	}
	snprintf(samples_root, sizeof(samples_root), "%s", root);
	FLASH->OPTCR |= FLASH_OPTCR_nDBANK;
}
static void path(char* out, const char* p) { snprintf(out, 600, "%s%s", samples_root, p); }
FRESULT f_open(FIL* f, const TCHAR* p, BYTE m) { char b[600]; path(b, p); file = fopen(b, "rb"); return file ? FR_OK : FR_NO_FILE; }
FRESULT f_close(FIL* f) { if(file) fclose(file); file = NULL; return FR_OK; }
FRESULT f_read(FIL* f, void* b, UINT n, UINT* br) { *br = (UINT)fread(b, 1, n, file); f->fptr = (FSIZE_t)ftell(file); return FR_OK; }
FRESULT f_lseek(FIL* f, FSIZE_t o) { f->fptr = o; return fseek(file, (long)o, SEEK_SET) ? FR_DISK_ERR : FR_OK; }
static int reverse(const struct dirent** a, const struct dirent** b) { return -strcmp((*a)->d_name, (*b)->d_name); }
FRESULT f_opendir(DIR* d, const TCHAR* p) { char b[600]; path(b, p); listI = 0; listN = scandir(b, &list, NULL, reverse); return listN < 0 ? FR_NO_PATH : FR_OK; }
FRESULT f_readdir(DIR* d, FILINFO* i)
{
	memset(i, 0, sizeof(*i));
	while(listI < listN && strlen(list[listI]->d_name) > 12) listI++;
	if(listI >= listN) return FR_OK;
	char b[900], r[600]; path(r, "/SAMPLES"); snprintf(b, 900, "%s/%s", r, list[listI]->d_name);
	struct stat st; stat(b, &st); struct tm* t = gmtime(&st.st_mtime);
	strcpy(i->fname, list[listI]->d_name); i->fsize = (FSIZE_t)st.st_size; i->fattrib = S_ISDIR(st.st_mode) ? AM_DIR : 0;
	i->fdate = (WORD)(((t->tm_year-80)<<9) | ((t->tm_mon+1)<<5) | t->tm_mday); i->ftime = (WORD)((t->tm_hour<<11)|(t->tm_min<<5)|(t->tm_sec/2));
	listI++;
	return FR_OK;
}
FRESULT f_closedir(DIR* d) { return FR_OK; }
HAL_StatusTypeDef HAL_FLASH_Unlock(void) { locked = 0; return HAL_OK; }
HAL_StatusTypeDef HAL_FLASH_Lock(void) { locked = 1; return HAL_OK; }
HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef* e, uint32_t* err)
{
	samples_erased++;
	if(locked || e->NbSectors != 1 || (e->Sector != 6 && e->Sector != 7)) { samples_bad++; return HAL_ERROR; }
	memset((void*)(uintptr_t)(0x08080000 + (e->Sector-6)*0x40000), 0xff, 0x40000);
	*err = 0xffffffffu; return HAL_OK;
}
HAL_StatusTypeDef HAL_FLASH_Program(uint32_t t, uint32_t a, uint64_t d)
{
	if(locked || a < 0x08080000 || a > 0x080ffffc || (a&3)) { samples_bad++; return HAL_ERROR; }
	if(samples_failAt >= 0 && samples_words >= samples_failAt) return HAL_ERROR;
	uint32_t* p = (uint32_t*)(uintptr_t)a; if(*p != 0xffffffffu) samples_bad++;
	*p &= (uint32_t)d; samples_words++; return HAL_OK;
}
void HAL_Delay(uint32_t ms) { }
void lcd_clear(void) { line = (line+1)%8; samples_lcd[line][0] = 0; }
void lcd_home(void) { }
void lcd_setcursor(uint8_t x, uint8_t y) { strcat(samples_lcd[line], "|"); }
void lcd_string(const char* s) { if(strlen(s) > 16) samples_bad++; strncat(samples_lcd[line], s, 17); if(getenv("LCD") && strchr(samples_lcd[line],'|')) printf("  display: [%s]\n", samples_lcd[line]); }
const char* samples_shown(void) { return samples_lcd[line]; }
#endif
