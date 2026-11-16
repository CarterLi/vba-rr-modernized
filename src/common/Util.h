#ifndef VBA_UTIL_H
#define VBA_UTIL_H

#pragma once

#include "zlib.h"
#include "../Port.h"
#include "ImageWrite.h"

enum IMAGE_TYPE
{
	IMAGE_UNKNOWN = -1,
	IMAGE_GBA	  = 0,
	IMAGE_GB	  = 1
};

// save game

typedef struct
{
	void *address;
	int	  size;
} variable_desc;

// `in` is the first visible pixel and `pitch` its row stride in bytes; the
// result is a bottom-up 24-bit DIB.
extern void utilWriteBMP(u8 *out, int w, int h, int dstDepth, const u8 *in, int pitch);
extern bool utilWriteImageFile(const char *fileName, int w, int h, const u8 *pix);
// Puts up the message for a failed image save; `fileName` is the one that could
// not be written.  Shared by the screenshot path and the viewer dialogs.
extern void utilReportImageSaveFailure(const char *fileName);
extern void utilApplyIPS(const char *ips, u8 * *rom, int *size);
extern bool utilIsGBAImage(const char *);
extern bool utilIsGBABios(const char *file);
extern bool utilIsELF(const char *file);
extern bool utilIsGBImage(const char *);
extern bool utilIsGBBios(const char *file);
extern bool utilIsZipFile(const char *);
extern bool utilIsGzipFile(const char *);
extern bool utilIsRarFile(const char *);
extern void utilGetBaseName(const char *, char *);
extern IMAGE_TYPE utilFindType(const char *);
extern u8 *	 utilLoad(const char *, bool (*)(const char *), u8 *, int &);
extern void	 utilPutDword(u8 *, u32);
extern void	 utilPutWord(u8 *, u16);
extern void	 utilWriteData(gzFile, variable_desc *);
extern void	 utilReadData(gzFile, variable_desc *);
extern void	 utilReadDataSkip(gzFile, variable_desc *);
extern int32 utilReadInt(gzFile);
extern void	 utilWriteInt(gzFile, int32);
extern gzFile utilGzOpen(const char *file, const char *mode);
extern gzFile utilGzReopen(int id, const char *mode);
extern gzFile utilMemGzOpen(char *memory, int available, char *mode);
extern int utilGzWrite(gzFile file, voidp buffer, unsigned int len);
extern int utilGzRead(gzFile file, voidp buffer, unsigned int len);
extern int utilGzClose(gzFile file);
extern z_off_t utilGzSeek(gzFile file, z_off_t offset, int whence);
extern z_off_t utilGzTell(gzFile file);
extern void utilGBAFindSave(const u8 *, const int);
extern void utilUpdateSystemColorMaps();
extern bool utilLoadBIOS(u8 *bios, const char *biosFileName, int systemType);
extern bool utilCheckBIOS(const char *biosFileName, int systemType);
extern u16 utilCalcBIOSChecksum(const u8 *bios, int systemType);
extern u16 utilCalcBIOSFileChecksum(const char *biosFileName, int systemType);

#endif // VBA_UTIL_H
