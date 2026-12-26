#include "Kernel.h"
#define NEWLIB_PORT_AWARE
#include <fileio.h>
#undef NEWLIB_PORT_AWARE
#include <iopcontrol.h>
#include <kernel.h>
#include <libcdvd.h>
#include <loadfile.h>
#include <setjmp.h>
#include <sifrpc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <timer.h>
#include "Jade/Memory.h"

#define EE_TICKS_PER_MILLISECOND 294912

struct sys_hostfile_s
{
	int handle;
	int length;
	char* name;
};

extern void MemFS_Shutdown( void );
extern jmp_buf host_abortserver;

uint32_t sys_lastCount;
uint64_t sys_ticks;
uint64_t sys_milliseconds;
int sys_discMode;
int sys_inerror;

/*
===============
Sys_SetDiscMode
===============
*/
void Sys_SetDiscMode( int mode )
{
	sys_discMode = mode;
}

/*
===============
Sys_GetDiscMode
===============
*/
int Sys_GetDiscMode( void )
{
	if (sys_discMode == 1)
		return SCECdMmodeDvd;

	return SCECdMmodeCd;
}

/*
=================
Sys_LoadIopModule
=================
*/
void Sys_LoadIopModule( const char* path )
{
	while (SifLoadModule(path, 0, "") < 0)
		;
}

/*
============
Sys_InitIOP
============
*/
int Sys_InitIOP( void )
{
	int mode = Sys_GetDiscMode();

	sceCdInit(SCECdINIT);
	SifInitRpc(0);
	sceCdMmode(mode);

	while (!SifIopReboot("cdrom0:\\IOPIMAGE\\IOPRP214.IMG;1"))
		;

	while (!SifIopSync())
		;

	SifInitRpc(0);
	sceCdInit(SCECdINIT);
	sceCdMmode(mode);
	fioExit();

	Sys_LoadIopModule("cdrom0:\\IRX\\SIO2MAN.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\PADMAN.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\USBD.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\USBKEYBD.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\USBMOUSE.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\LIBSD.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\SDRDRV.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\MCMAN.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\MCSERV.IRX;1");
	Sys_LoadIopModule("cdrom0:\\IRX\\GBXCD.IRX;1");
	return 1;
}

/*
============
Sys_Shutdown
============
*/
int Sys_Shutdown( void )
{
	MemFS_Shutdown();
	return 1;
}

/*
==============
Sys_ExitThread
==============
*/
void Sys_ExitThread( void )
{
	ExitThread();
}

/*
================
Sys_OpenHostFile
================
*/
sys_hostfile_t* Sys_OpenHostFile( const char* path, const char* mode )
{
	char hostpath[2048];
	char* p;
	int flags = FIO_O_CREAT;
	int append = 0;
	int handle, length;
	sys_hostfile_t* file;

	length = snprintf(hostpath, sizeof(hostpath), "host0:%s", path);
	if (length < 0 || length >= (int)sizeof(hostpath))
		return NULL;

	for (p = hostpath; *p; p++)
	{
		if (*p == '\\')
			*p = '/';
	}

	for (; *mode; mode++)
	{
		switch (*mode)
		{
		case 'A':
		case 'a':
			flags |= FIO_O_APPEND | FIO_O_WRONLY;
			append = 1;
			break;
		case 'W':
		case 'w':
			flags |= FIO_O_TRUNC | FIO_O_RDWR;
			break;
		case 'R':
		case 'r':
			flags &= ~FIO_O_CREAT;
			flags |= FIO_O_RDONLY;
			break;
		}
	}

	handle = fioOpen(hostpath, flags);
	if (handle < 0)
		return NULL;

	length = fioLseek(handle, 0, SEEK_END);

	if (!append)
		fioLseek(handle, 0, SEEK_SET);

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);

	file = (sys_hostfile_t*)malloc(sizeof(*file));
	if (!file)
	{
		Jade_PopMemoryHint();
		fioClose(handle);
		return NULL;
	}

	file->name = (char*)malloc(strlen(path) + 1);
	Jade_PopMemoryHint();

	if (!file->name)
	{
		free(file);
		fioClose(handle);
		return NULL;
	}

	strcpy(file->name, path);
	file->handle = handle;
	file->length = length;
	return file;
}

/*
=================
Sys_CloseHostFile
=================
*/
void Sys_CloseHostFile( sys_hostfile_t* file )
{
	fioClose(file->handle);
	free(file->name);
	file->name = NULL;
	free(file);
}

/*
================
Sys_ReadHostFile
================
*/
int Sys_ReadHostFile( void* buffer, int size, int count, sys_hostfile_t* file )
{
	return fioRead(file->handle, buffer, size * count);
}

/*
===============
Sys_HostFileEOF
===============
*/
int Sys_HostFileEOF( sys_hostfile_t* file )
{
	char byte;

	if (Sys_ReadHostFile(&byte, 1, 1, file) == 1)
	{
		Sys_SeekHostFile(file, -1, SEEK_CUR);
		return 0;
	}

	return 1;
}

/*
================
Sys_SeekHostFile
================
*/
int Sys_SeekHostFile( sys_hostfile_t* file, int offset, int origin )
{
	if (origin != SEEK_CUR && origin != SEEK_END)
		origin = SEEK_SET;

	return fioLseek(file->handle, offset, origin);
}

/*
================
Sys_TellHostFile
================
*/
int Sys_TellHostFile( sys_hostfile_t* file )
{
	return fioLseek(file->handle, 0, SEEK_CUR);
}

/*
==================
Sys_HostFileLength
==================
*/
int Sys_HostFileLength( sys_hostfile_t* file )
{
	return file->length;
}

/*
=================
Sys_InitFloatTime
=================
*/
void Sys_InitFloatTime( void )
{
	sys_lastCount = cpu_ticks();
}

/*
================
Sys_Milliseconds
================
*/
uint64_t Sys_Milliseconds( void )
{
	uint32_t count = cpu_ticks();
	uint64_t elapsed;
	uint64_t millis;

	if (count < sys_lastCount)
		elapsed = (UINT32_MAX - sys_lastCount) + (uint64_t)count;
	else
		elapsed = count - sys_lastCount;

	sys_lastCount = count;
	sys_ticks += elapsed;
	millis = sys_ticks / EE_TICKS_PER_MILLISECOND;
	sys_ticks -= millis * EE_TICKS_PER_MILLISECOND;
	sys_milliseconds += millis;
	return sys_milliseconds;
}

/*
=======================
Sys_ElapsedMilliseconds
=======================
*/
uint64_t Sys_ElapsedMilliseconds( uint64_t start, uint64_t end )
{
	if (end < start)
		return end + UINT32_MAX - start;

	return end - start;
}

/*
============
Sys_Delay
============
*/
void Sys_Delay( uint64_t milliseconds )
{
	uint64_t start = Sys_Milliseconds();

	while (Sys_ElapsedMilliseconds(start, Sys_Milliseconds()) < milliseconds)
		;
}

/*
============
Sys_Error
============
*/
void Sys_Error( const char* fmt, ... )
{
	char text[1024];
	va_list args;

	va_start(args, fmt);
	vsprintf(text, fmt, args);
	va_end(args);

	if (sys_inerror)
		longjmp(host_abortserver, 2);

	sys_inerror = 1;
}

/*
============
Sys_Printf
============
*/
void Sys_Printf( const char* fmt, ... )
{
	char text[1024];
	va_list args;

	va_start(args, fmt);
	vsprintf(text, fmt, args);
	va_end(args);
}

/*
=============
Sys_FloatTime
=============
*/
float Sys_FloatTime( void )
{
	return Sys_Milliseconds() * 0.001f;
}

/*
============
FS_Open
============
*/
void* FS_Open( const char* path, const char* mode )
{
	return (void*)0xDEADBEEF;
}

/*
============
FS_Close
============
*/
void FS_Close( void* file )
{
}

/*
============
FS_FPrintf
============
*/
int FS_FPrintf( void* file, const char* fmt, ... )
{
	return 0;
}
