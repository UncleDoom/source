#ifndef __TYPES_
#define __TYPES_

// JA2_INLINE_ASM selects the original hand-written x86 inline assembly (blitters, renderworld, shading, LOS,
// Interactive Tiles). MSVC-style __asm blocks only compile for 32-bit x86 with MSVC / clang-cl; every other
// target uses the C++ ports next to them. CMake option JA2_PORTABLE_BLITTERS=ON forces the C++ path on x86 too.
#if defined(_MSC_VER) && defined(_M_IX86) && !defined(JA2_NO_INLINE_ASM)
#define JA2_INLINE_ASM 1
#endif

#ifndef _SIRTECH_TYPES_
#define _SIRTECH_TYPES_

	#ifdef	RELEASE_WITH_DEBUG_INFO

		//For JA2 Release with debug info build, disable these warnigs messages
		#pragma warning( disable : 4201 4214 4057 4100 4514 4115 4711 4244 )

	#endif




// build defines header....
	



#include <wchar.h>			// for wide-character strings
#include <stdint.h>

#ifdef JA2_MACOS
// Must precede everything else: MSVC keywords and Win32 names used throughout the tree
#include "compat/win_compat.h"
#endif

// *** SIR-TECH TYPE DEFINITIONS ***

// These two types are defined by VC6 and were causing redefinition
// problems, but JA2 is compiled with VC5

// HEY WIZARDRY DUDES, JA2 ISN'T THE ONLY PROGRAM WE COMPILE! :-)

typedef unsigned int		UINT32;
typedef int64_t				INT64;		// WANNE - BMP: Used for Big Maps
typedef signed int			INT32;
typedef uint64_t			UINT64;
//typedef unsigned long long	UINT128;  //Madd:  Doing away with this redundant type

// integers
typedef unsigned char	UINT8;
typedef signed char		INT8;
typedef unsigned short	UINT16;
typedef signed short	INT16;
// floats
typedef float			FLOAT;
typedef double			DOUBLE;
// strings
typedef char			CHAR8;
#ifdef JA2_MACOS
typedef wchar_t		CHAR16;		// 2 bytes: macOS build uses -fshort-wchar (see compat/wchar_compat.h)
#else
typedef wchar_t			CHAR16;
#endif
typedef CHAR8 * 		STR;
typedef CHAR8 *			STR8;
typedef CHAR16 *		STR16;
// flags (individual bits used)
typedef unsigned char	FLAGS8;
typedef unsigned short	FLAGS16;
#ifdef JA2_MACOS
typedef uint32_t		FLAGS32;		// unsigned long is 8 bytes on LP64
#else
typedef unsigned long	FLAGS32;
#endif
typedef UINT64			FLAGS64;
// other
typedef unsigned char	BOOLEAN;
typedef void *			PTR;
typedef unsigned short	HNDL;
typedef UINT8			BYTE;
typedef CHAR8			STRING512[512];
#ifdef JA2_MACOS
// FileOpen() hands out a pointer disguised as a handle, so it must be pointer sized on LP64
typedef uintptr_t		HWFILE;
#else
typedef UINT32			HWFILE;
#endif

#define SGPFILENAME_LEN 100
typedef CHAR8 SGPFILENAME[SGPFILENAME_LEN];	

// *** SIR-TECH TYPE DEFINITIONS ***

#endif

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#define BAD_INDEX -1

#define NULL_HANDLE 65535

#define PI 3.1415926

#define ST_EPSILON 0.00001	// define a sir-tech epsilon value

#ifndef NULL
#define NULL 0
#endif

typedef struct
{
	INT32 x;
	INT32 y;
	INT32 width;
	INT32 height;

} SGPRectangle;

typedef struct
{ 
	INT32 iLeft;
	INT32 iTop;
	INT32 iRight;
	INT32 iBottom;

} SGPRect;

typedef struct
{
	INT32 	iX;
	INT32	iY;

} SGPPoint;

typedef struct
{
	INT32 Min;
	INT32 Max;

} SGPRange;


typedef FLOAT	 VECTOR2[2];		// 2d vector (2x1 matrix)
typedef FLOAT	 VECTOR3[3];		// 3d vector (3x1 matrix)
typedef FLOAT	 VECTOR4[4];		// 4d vector (4x1 matrix)

typedef INT32		IVECTOR2[2];		// 2d vector (2x1 matrix)
typedef INT32		IVECTOR3[3];		// 3d vector (3x1 matrix)
typedef INT32		IVECTOR4[4];		// 4d vector (4x1 matrix)

typedef VECTOR3	MATRIX3[3];		// 3x3 matrix
typedef VECTOR4	MATRIX4[4];		// 4x4 matrix

//typedef VECTOR3	ANGLE;			// angle return array //lal removed
typedef	VECTOR4	COLOR;			// rgba color array


#include <vfs/Aspects/vfs_settings.h>
#include <vfs/Core/vfs_string.h>

inline void convert_string(std::wstring const& str_in, std::string &str_out)
{
	if(vfs::Settings::getUseUnicode())
	{
		str_out = vfs::String::as_utf8(str_in);
	}
	else
	{
		vfs::String::narrow(str_in, str_out);
	}
}

inline void convert_string(std::string const& str_in, std::wstring &str_out)
{
	if(vfs::Settings::getUseUnicode())
	{
		vfs::String::as_utf16(str_in, str_out);
	}
	else
	{
		vfs::String::widen(str_in, str_out);
	}
}


#endif
