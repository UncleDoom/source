	#include "DirectDraw Calls.h"
	#include <stdio.h>
	#include "DEBUG.H"
		#include "video.h"													// JA2
	#include "himage.h"
	#include "vobject.h"
	#include "WCheck.h"
	#include "vobject.h"
	#include "vobject_blitters.h"
	#include "shading.h"
	#include "sgp_logger.h"

#include <map>
std::map<UINT32,ClipRectangle> g_SurfaceRectangle;

static UINT8 g_AlphaTimesValueCache[256][256];

static const unsigned short maxChar = 0xff;
unsigned short blendWithAlpha(unsigned int rgb565New, unsigned int rgb565Old, unsigned int alpha)
{
	unsigned short value = 0;
	float alphaF;
	unsigned short oldR, oldG, oldB, newR, newG, newB, outR, outG, outB;
	unsigned short alphaC = (unsigned short)alpha;
#ifdef JA2_INLINE_ASM
	__asm {
		xor		ebx, ebx
		xor		ecx, ecx
		mov		ecx, rgb565Old
		xor		eax, eax
		xor		edx, edx
		mov		ax, cx
		shr		ax, 11
		xor ah, ah
		mov		oldR, ax
		xor		edx, edx
		mov		ax, cx
		and		ax, 0x7e0
		shr		ax, 5
		xor ah, ah
		mov		oldG, ax
		xor		edx, edx
		mov		ax, cx
		and		ax, 0x1f
		xor ah, ah
		mov		oldB, ax
		xor		ebx, ebx
		xor		ecx, ecx
		mov		ecx, rgb565New
		xor		eax, eax
		xor		edx, edx
		mov		ax, cx
		shr		ax, 11
		xor ah, ah
		mov		newR, ax
		xor		edx, edx
		mov		ax, cx
		and		ax, 0x7e0
		shr		ax, 5
		xor ah, ah
		mov		newG, ax
		xor		edx, edx
		mov		ax, cx
		and		ax, 0x1f
		xor ah, ah
		mov		newB, ax
		fld1
		fild	alphaC
		fild	maxChar
		fdiv
		fst		alphaF
		fsub
		fild	oldR
		fmul
		fild	newR
		fld		alphaF
		fmul
		fadd
		fistp	outR
		fld1
		fild	alphaC
		fild	maxChar
		fdiv
		fst		alphaF
		fsub
		fild	oldG
		fmul
		fild	newG
		fld		alphaF
		fmul
		fadd
		fistp	outG
		fld1
		fild	alphaC
		fild	maxChar
		fdiv
		fst		alphaF
		fsub
		fild	oldB
		fmul
		fild	newB
		fld		alphaF
		fmul
		fadd
		fistp	outB
		xor		eax, eax
		xor		ebx, ebx
		mov		ax, outB
		mov		bx, outG
		shl		bx, 5
		add		eax, ebx
		mov		bx, outR
		shl		bx, 11
		add		eax, ebx
		mov		value, ax
	}
#else
	{
		oldR = (unsigned short)((rgb565Old & 0xFFFF) >> 11);
		oldG = (unsigned short)((rgb565Old & 0x7e0) >> 5);
		oldB = (unsigned short)(rgb565Old & 0x1f);
		newR = (unsigned short)((rgb565New & 0xFFFF) >> 11);
		newG = (unsigned short)((rgb565New & 0x7e0) >> 5);
		newB = (unsigned short)(rgb565New & 0x1f);
		double a = (double)alphaC / (double)maxChar;
		alphaF = (float)a;
		double inv = 1.0 - a;
		outR = (unsigned short)(short)nearbyint(inv * oldR + (double)newR * alphaF);
		outG = (unsigned short)(short)nearbyint(inv * oldG + (double)newG * alphaF);
		outB = (unsigned short)(short)nearbyint(inv * oldB + (double)newB * alphaF);
		value = (unsigned short)(outB + (outG << 5) + (outR << 11));
	}
#endif
	return value;
}

class InitAlphaTimesValueCache
{
public:
	InitAlphaTimesValueCache()
	{
		for(unsigned int alpha = 0; alpha < 256; alpha++)
		{
			for(unsigned int val = 0; val < 256; val++)
			{
				// it can't get any simpler than that
				g_AlphaTimesValueCache[alpha][val] = (UINT8)( ((double)alpha/255.0) * val );
			}
		}
	}
};

static InitAlphaTimesValueCache s_InitAlphaCache;

BOOLEAN Blt32BPPTo16BPPTrans(UINT16 *pDest, UINT32 uiDestPitch, UINT32 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight)
{
	UINT32 *pSrcPtr;
	UINT16 *pDestPtr;
	UINT32 uiLineSkipDest, uiLineSkipSrc;

	Assert(pDest!=NULL);
	Assert(pSrc!=NULL);

	pSrcPtr			= (UINT32 *)((UINT8 *)pSrc+(iSrcYPos*uiSrcPitch)+(iSrcXPos*4));
	uiLineSkipSrc	= uiSrcPitch-(uiWidth*4);

	pDestPtr		= (UINT16 *)((UINT8 *)pDest+(iDestYPos*uiDestPitch)+(iDestXPos*2));
	uiLineSkipDest	= uiDestPitch-(uiWidth*2);

	UINT8 alpha, dst_channel, src_channel;
	UINT8 red, green, blue;
	do
	{
		UINT32 w = uiWidth;
		do
		{
			// a
			alpha = (UINT8)((0xFF000000 & *pSrcPtr) >> 24);
			//alpha = 255;
			if(alpha > 0)
			{
				// r
				dst_channel = (UINT8)((0x1F & *pDestPtr) << 3);
				src_channel = (UINT8)((0xFF & *pSrcPtr) );
				red = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );
				//red = (UINT8)( g_AlphaTimesValueCache[alpha][src_channel] );

				// g
				dst_channel = (UINT8)((0x7E0 & *pDestPtr) >> 3);
				src_channel = (UINT8)((0xFF00 & *pSrcPtr) >> 8);
				green = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );
				//green = (UINT8)( g_AlphaTimesValueCache[alpha][src_channel] );

				// b
				dst_channel = (UINT8)((0xF800 & *pDestPtr) >> 8);
				src_channel = (UINT8)((0xFF0000 & *pSrcPtr) >> 16);
				blue = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );
				//blue = (UINT8)( g_AlphaTimesValueCache[alpha][src_channel] );


				UINT32 newcolor = FROMRGB(red,green,blue);
				*pDestPtr = Get16BPPColor(newcolor);
			}
			pSrcPtr++;
			pDestPtr++;
		}
		while (--w != 0);
		pSrcPtr  = (UINT32*)((UINT8*)pSrcPtr  + uiLineSkipSrc);
		pDestPtr = (UINT16*)((UINT8*)pDestPtr + uiLineSkipDest);
	}
	while (--uiHeight != 0);

	return ( TRUE );
}

BOOLEAN Blt32BPPTo16BPPTransShadow(UINT16 *pDst, UINT32 uiDstPitch, UINT32 *pSrc, UINT32 uiSrcPitch, INT32 iDstXPos, INT32 iDstYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight)
{
	UINT32 *pSrcPtr;
	UINT16 *pDstPtr;
	UINT32 uiLineSkipDst, uiLineSkipSrc;

	Assert(pDst!=NULL);
	Assert(pSrc!=NULL);

	pSrcPtr			= (UINT32*)((UINT8*)pSrc + (iSrcYPos * uiSrcPitch) + (iSrcXPos * 4));
	uiLineSkipSrc	= uiSrcPitch-(uiWidth*4);

	pDstPtr			= (UINT16*)((UINT8*)pDst + (iDstYPos * uiDstPitch) + (iDstXPos * 2));
	uiLineSkipDst	= uiDstPitch-(uiWidth*2);

	UINT8 alpha, dst_channel, src_channel;
	UINT8 red, green, blue;
	UINT16 tmpVal;
	UINT32 newcolor;
	do
	{
		UINT32 w = uiWidth;
		do
		{
			// a
			alpha = (UINT8)((0xFF000000 & *pSrcPtr) >> 24);
			//alpha = 255;
			if(alpha > 0)
			{
				// the darker shade
				tmpVal = ShadeTable[*pDstPtr];

				// r
				dst_channel = (UINT8)((0x1F & *pDstPtr) << 3);
				//src_channel = (UINT8)((0xFF & tmpVal) );
				src_channel = (UINT8)((0x1F & tmpVal) << 3);
				red = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );

				// g
				dst_channel = (UINT8)((0x7E0  & *pDstPtr) >> 3);
				//src_channel = (UINT8)((0xFF00 & tmpVal) >> 8);
				src_channel = (UINT8)((0x7E0 & tmpVal) >> 3);
				green = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );

				// b
				dst_channel = (UINT8)((0xF800   & *pDstPtr) >> 8);
				//src_channel = (UINT8)((0xFF0000 & tmpVal) >> 16);
				src_channel = (UINT8)((0xF800 & tmpVal) >> 8);
				blue = (UINT8)( g_AlphaTimesValueCache[255-alpha][dst_channel] + g_AlphaTimesValueCache[alpha][src_channel] );


				newcolor = FROMRGB(red,green,blue);
				*pDstPtr = Get16BPPColor(newcolor);
			}
			pSrcPtr++;
			pDstPtr++;
		}
		while (--w != 0);
		pSrcPtr = (UINT32*)((UINT8*)pSrcPtr + uiLineSkipSrc);
		pDstPtr = (UINT16*)((UINT8*)pDstPtr + uiLineSkipDst);
	}
	while (--uiHeight != 0);

	return ( TRUE );
}


/*	Here are bliting functions. If you dont know what kind of functions they are so :
 *	correct me if im wrong they copy array of bits from src image to dest image
 *	maby we can get ride this includes above? we dont need theme here i thinks so
 *	any questions? joker
 */

/*	ClipingRect was declared here with static initializer
 *	We need to change that and initialize it in run-time
 *	any questions? joker
 */

SGPRect	ClippingRect;

UINT32	guiTranslucentMask=0x3def; //0x7bef;		// mask for halving 5,6,5

// GLOBALS for pre-calculating skip values
INT32		gLeftSkip, gRightSkip, gTopSkip, gBottomSkip;
BOOLEAN	gfUsePreCalcSkips = FALSE;


//*Experimental**********************************************************************

/**********************************************************************************************
 Blt16BPPDataTo16BPPBufferTransZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt16BPPDataTo16BPPBufferTransZClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16		*p16BPPPalette;
UINT32		uiOffset;
UINT32		usHeight, usWidth, Unblitted;
UINT8		*SrcPtr, *DestPtr, *ZPtr;
UINT32		LineSkip;
ETRLEObject *pTrav;
INT32		iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32		ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		ax, [esi]
		mov		[edi], ax

BlitNTL2:
		add		esi, 2
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker

		xor		eax, eax

RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		js		RSLoop1
		jz		RSEnd

		add		esi, eax
		add		esi, eax
		jmp		RSLoop1

RSEnd:
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 c = 0;
		UINT8 cl;
		UINT16 px, zv;

		if (TopSkip != 0)
		{
			for (;;)
			{
				c = *s++;
				if (c & 0x80) continue;
				if (c == 0)
				{
					if (--TopSkip == 0) break;
					continue;
				}
				s += c * 2;
			}
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0) goto BlitLineSetup;

LeftSkipLoop:
		c = *s++;
		if (c & 0x80) goto LSTrans;
		if (c == (UINT32)LSCount)
		{
			s += c * 2;
			goto BlitLineSetup;
		}
		if (c < (UINT32)LSCount)
		{
			s += c * 2;
			LSCount -= c;
			goto LeftSkipLoop;
		}
		s += (UINT32)LSCount * 2;
		c -= (UINT32)LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

LSTrans:
		c &= 0x7F;
		if (c == (UINT32)LSCount) goto BlitLineSetup;
		if (c < (UINT32)LSCount)
		{
			LSCount -= c;
			goto LeftSkipLoop;
		}
		c -= (UINT32)LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitTransparent;

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0) goto RightSkipLoop;
		c = *s++;
		if (c & 0x80) goto BlitTransparent;

BlitNonTransLoop:
		if (c > (UINT32)LSCount)
		{
			Unblitted = c - (UINT32)LSCount;
			c = (UINT32)LSCount;
		}
		LSCount -= c;
		cl = (UINT8)c;
		do
		{
			memcpy(&zv, z, 2);
			if (!(zv > usZValue))
			{
				memcpy(z, &usZValue, 2);
				memcpy(&px, s, 2);
				memcpy(d, &px, 2);
			}
			s += 2;
			d += 2;
			z += 2;
			cl--;
		} while (cl != 0);
		s += (uintptr_t)Unblitted * 2;
		goto BlitDispatch;

BlitTransparent:
		c &= 0x7F;
		if (c > (UINT32)LSCount) c = (UINT32)LSCount;
		LSCount -= c;
		d += (uintptr_t)c * 2;
		z += (uintptr_t)c * 2;
		goto BlitDispatch;

RightSkipLoop:
		for (;;)
		{
			c = *s++;
			if (c & 0x80) continue;
			if (c == 0) break;
			s += c * 2;
		}
		if (--BlitHeight == 0) goto BlitDone;
		d += (INT32)LineSkip;
		z += (INT32)LineSkip;
		goto LeftSkipSetup;

BlitDone:;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt16BPPDataTo16BPPBufferTransparentClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt16BPPDataTo16BPPBufferTransparentClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
//UINT16		*p16BPPPalette;
//UINT32		uiOffset;
UINT32		usHeight, usWidth, Unblitted;
UINT8		*SrcPtr, *DestPtr;
UINT32		LineSkip;
//ETRLEObject *pTrav;
INT32		iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32		ClipX1, ClipY1, ClipX2, ClipY2;
SixteenBPPObjectInfo *	p16BPPObject;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	p16BPPObject=&(hSrcVObject->p16BPPObject[usIndex]);

	// Get Offsets from Index into structure
	usHeight				= p16BPPObject->usHeight;
	usWidth					= p16BPPObject->usWidth;

	// Add to start position of dest buffer
	iTempX = iX + p16BPPObject->sOffsetX;
	iTempY = iY + p16BPPObject->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	if ( gfUsePreCalcSkips )
	{
		LeftSkip= gLeftSkip;
		RightSkip= gRightSkip;
		TopSkip= gTopSkip;
		BottomSkip= gBottomSkip;
		gfUsePreCalcSkips = FALSE;

	}
	else
	{
		// Calculate rows hanging off each side of the screen
		LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
		RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
		TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
		BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);
	}

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)p16BPPObject->p16BPPData;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
//		mov		edx, p16BPPPalette
		xor		eax, eax
//		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

//BlitNTL1:

		rep		movsw

//BlitNTL2:

//BlitLineEnd:
		add		esi, Unblitted
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker

		xor		eax, eax

RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		js		RSLoop1
		jz		RSEnd

		add		esi, eax
		add		esi, eax
		jmp		RSLoop1

RSEnd:
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
{
	const UINT8 *esi = SrcPtr;
	UINT8 *edi = DestPtr;
	UINT32 ecx = 0;

	if (TopSkip != 0)
	{
		for (;;)
		{
			ecx = *esi++;
			if (ecx & 0x80) continue;
			if (ecx == 0)
			{
				if (--TopSkip == 0) break;
				continue;
			}
			esi += ecx * 2;
		}
	}

LeftSkipSetup:
	Unblitted = 0;
	LSCount = LeftSkip;
	if (LeftSkip == 0) goto BlitLineSetup;

LeftSkipLoop:
	ecx = *esi++;
	if (ecx & 0x80)
	{
		ecx &= 0x7f;
		if ((UINT32)ecx == (UINT32)LSCount) goto BlitLineSetup;
		if ((UINT32)ecx < (UINT32)LSCount)
		{
			LSCount -= ecx;
			goto LeftSkipLoop;
		}
		ecx -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitTransparent;
	}
	if (ecx == (UINT32)LSCount)
	{
		esi += ecx * 2;
		goto BlitLineSetup;
	}
	if (ecx < (UINT32)LSCount)
	{
		esi += ecx * 2;
		LSCount -= ecx;
		goto LeftSkipLoop;
	}
	esi += (UINT32)LSCount * 2;
	ecx -= LSCount;
	LSCount = BlitLength;
	Unblitted = 0;
	goto BlitNonTransLoop;

BlitLineSetup:
	LSCount = BlitLength;
	Unblitted = 0;

BlitDispatch:
	if (LSCount == 0) goto RightSkipLoop;
	ecx = *esi++;
	if (ecx & 0x80) goto BlitTransparent;

BlitNonTransLoop:
	if (ecx > (UINT32)LSCount)
	{
		Unblitted = ecx - LSCount;
		ecx = LSCount;
	}
	LSCount -= ecx;
	memcpy(edi, esi, (size_t)ecx * 2);
	esi += (size_t)ecx * 2;
	edi += (size_t)ecx * 2;
	esi += (size_t)Unblitted * 2;
	goto BlitDispatch;

BlitTransparent:
	ecx &= 0x7f;
	if (ecx > (UINT32)LSCount) ecx = LSCount;
	LSCount -= ecx;
	edi += (size_t)ecx * 2;
	goto BlitDispatch;

RightSkipLoop:
	for (;;)
	{
		ecx = *esi++;
		if (ecx & 0x80) continue;
		if (ecx == 0) break;
		esi += ecx * 2;
	}
	if (--BlitHeight == 0) goto BlitDone;
	edi += (INT32)LineSkip;
	goto LeftSkipSetup;

BlitDone:;
}
#endif

	return(TRUE);

}

/***********************************************************************************/

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBClipTranslucent

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	NOT updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("Translucents").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBClipTranslucent( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16 *p16BPPPalette;
UINT32 uiOffset, uiLineFlag;
UINT32 usHeight, usWidth, Unblitted;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 LineSkip;
ETRLEObject *pTrav;
INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		xor		eax, eax
		mov		edx, p16BPPPalette
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		shr		eax, 1
		and		eax, [guiTranslucentMask]

		xor		edx, edx
		mov		dx, [edi]
		shr		edx, 1
		and		edx, [guiTranslucentMask]

		add		eax, edx

		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 c = 0;
		UINT32 Cnt;

		while (TopSkip != 0)
		{
			UINT8 b = *s++;
			if (b & 0x80) continue;
			if (b == 0) { TopSkip--; continue; }
			s += b;
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0) goto BlitLineSetup;

LeftSkipLoop:
		c = *s++;
		if (c & 0x80)
		{
			c &= 0x7F;
			if (c == (UINT32)LSCount) goto BlitLineSetup;
			if (c < (UINT32)LSCount) { LSCount -= c; goto LeftSkipLoop; }
			c -= LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitTransparent;
		}
		if (c == (UINT32)LSCount) { s += c; goto BlitLineSetup; }
		if (c < (UINT32)LSCount) { s += c; LSCount -= c; goto LeftSkipLoop; }
		s += LSCount;
		c -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0) goto RightSkipLoop;
		c = *s++;
		if (c & 0x80) goto BlitTransparent;

BlitNonTransLoop:
		if (c > (UINT32)LSCount)
		{
			Unblitted = c - LSCount;
			c = LSCount;
		}
		LSCount -= c;
		Cnt = c & 0xFF; // original loop counter is 8 bits (0 wraps to 256)
		do
		{
			if (*(UINT16 *)z <= usZValue)
			{
				UINT32 src = (UINT32)p16BPPPalette[*s] >> 1;
				src &= guiTranslucentMask;
				UINT32 dst = (UINT32)(*(UINT16 *)d) >> 1;
				dst &= guiTranslucentMask;
				*(UINT16 *)d = (UINT16)(src + dst);
			}
			s++;
			d += 2;
			z += 2;
			Cnt = (Cnt - 1) & 0xFF;
		} while (Cnt != 0);
		s += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		c &= 0x7F;
		if (c > (UINT32)LSCount) c = LSCount;
		LSCount -= c;
		d += c * 2;
		z += c * 2;
		goto BlitDispatch;

RightSkipLoop:
		while (*s++ != 0) {}
		if (--BlitHeight == 0) goto BlitDone;
		d += LineSkip;
		z += LineSkip;
		goto LeftSkipSetup;

BlitDone:;
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZTranslucent

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("Translucents").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZTranslucent( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
UINT32 usHeight, usWidth, uiOffset, LineSkip;
INT32	iTempX, iTempY;
UINT16 *p16BPPPalette;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 uiLineFlag;
ETRLEObject *pTrav;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx
//		mov		edx, p16BPPPalette

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax
		mov		edx, p16BPPPalette
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		shr		eax, 1
		and		eax, guiTranslucentMask

		xor		edx, edx
		mov		dx, [edi]
		shr		edx, 1
		and		edx, guiTranslucentMask

		add		eax, edx
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 uiRows = usHeight;

		for (;;)
		{
			UINT8 ucRun = *pSrc++;
			if (ucRun == 0)
			{
				if (--uiRows == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
			}
			else if (ucRun & 0x80)
			{
				UINT32 uiSkip = (UINT32)(ucRun & 0x7F) * 2;
				pDst += uiSkip;
				pZ += uiSkip;
			}
			else
			{
				do
				{
					UINT16 usZ = *(UINT16 *)pZ;
					if (!(usZ > usZValue))
					{
						*(UINT16 *)pZ = usZValue;
						UINT32 uiSrcPix = (UINT32)p16BPPPalette[*pSrc];
						UINT32 uiDstPix = (UINT32)*(UINT16 *)pDst;
						*(UINT16 *)pDst = (UINT16)(((uiSrcPix >> 1) & guiTranslucentMask) + ((uiDstPix >> 1) & guiTranslucentMask));
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--ucRun != 0);
			}
		}
		usHeight = uiRows;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZClipTranslucent

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("Translucents").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZClipTranslucent( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16 *p16BPPPalette;
UINT32 uiOffset, uiLineFlag;
UINT32 usHeight, usWidth, Unblitted;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 LineSkip;
ETRLEObject *pTrav;
INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax
		mov		edx, p16BPPPalette
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		xor		edx, edx
		shr		eax, 1
		mov		dx, [edi]
		and		eax, [guiTranslucentMask]
		shr		edx, 1
		and		edx, [guiTranslucentMask]

		add		eax, edx

		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		xor		uiLineFlag, 1
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		// skip clipped top lines
		if (TopSkip != 0)
		{
			do
			{
				UINT8 b = *pSrc++;
				if (b & 0x80) continue;
				if (b == 0) { TopSkip--; continue; }
				pSrc += b;
			} while (TopSkip != 0);
		}

		for (;;)
		{
			UINT32 uiRem;
			UINT32 uiUnblitted = 0;
			UINT32 uiRun = 0;
			int iPending = 0; // 0 none, 1 opaque run pending, 2 transparent run pending

			// skip clipped left columns
			UINT32 uiLS = (UINT32)LeftSkip;
			if (uiLS != 0)
			{
				for (;;)
				{
					UINT8 b = *pSrc++;
					if (b & 0x80)
					{
						UINT32 c = b & 0x7F;
						if (c == uiLS) break;
						if (c < uiLS) { uiLS -= c; continue; }
						iPending = 2;
						uiRun = c - uiLS;
						break;
					}
					else
					{
						UINT32 c = b;
						if (c == uiLS) { pSrc += c; break; }
						if (c < uiLS) { pSrc += c; uiLS -= c; continue; }
						pSrc += uiLS;
						iPending = 1;
						uiRun = c - uiLS;
						break;
					}
				}
			}

			uiRem = (UINT32)BlitLength;

			for (;;)
			{
				bool bTrans;
				if (iPending == 0)
				{
					if (uiRem == 0) break;
					UINT8 b = *pSrc++;
					bTrans = (b & 0x80) != 0;
					uiRun = bTrans ? (UINT32)(b & 0x7F) : (UINT32)b;
				}
				else
				{
					bTrans = (iPending == 2);
					iPending = 0;
				}

				if (!bTrans)
				{
					if (uiRun > uiRem)
					{
						uiUnblitted = uiRun - uiRem;
						uiRun = uiRem;
					}
					uiRem -= uiRun;
					UINT8 cnt = (UINT8)uiRun;
					do
					{
						if (*(UINT16 *)pZ <= usZValue)
						{
							*(UINT16 *)pZ = usZValue;
							UINT32 uiPal = p16BPPPalette[*pSrc];
							UINT32 uiDst = *(UINT16 *)pDst;
							*(UINT16 *)pDst = (UINT16)(((uiPal >> 1) & guiTranslucentMask) + ((uiDst >> 1) & guiTranslucentMask));
						}
						pSrc++;
						pDst += 2;
						pZ += 2;
					} while (--cnt != 0);
					pSrc += uiUnblitted;
				}
				else
				{
					if (uiRun > uiRem) uiRun = uiRem;
					uiRem -= uiRun;
					pDst += uiRun * 2;
					pZ += uiRun * 2;
				}
			}

			// skip to end-of-line marker
			{
				UINT8 b;
				do { b = *pSrc++; } while (b != 0);
			}

			uiLineFlag ^= 1;
			if (--BlitHeight == 0) break;
			pDst += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBTranslucent

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	NOT updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("Translucents").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBTranslucent( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
UINT32 usHeight, usWidth, uiOffset, LineSkip;
INT32	iTempX, iTempY;
UINT16 *p16BPPPalette;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 uiLineFlag;
ETRLEObject *pTrav;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx
		mov		edx, p16BPPPalette

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		xor		edx, edx
		xor		eax, eax
		mov		edx, p16BPPPalette
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		shr		eax, 1
		mov		dx, [edi]
		and		eax, [guiTranslucentMask]

		shr		edx, 1
		and		edx, [guiTranslucentMask]

		add		eax, edx
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
				continue;
			}
			if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			do
			{
				if (*(UINT16 *)pZ <= usZValue)
				{
					UINT32 src = p16BPPPalette[*pSrc];
					UINT32 dst = *(UINT16 *)pDst;
					UINT32 res = ((src >> 1) & guiTranslucentMask) + ((dst >> 1) & guiTranslucentMask);
					*(UINT16 *)pDst = (UINT16)res;
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--b != 0);
		}
	}
#endif

	return(TRUE);

}





/**********************************************************************************************
 InitZBuffer

	Allocates and initializes a Z buffer for use with the Z buffer blitters. Doesn't really do
	much except allocate a chunk of memory, and zero it.

**********************************************************************************************/
UINT16 *InitZBuffer(UINT32 uiPitch, UINT32 uiHeight)
{
UINT16 *pBuffer;
	/*
	*	ClippingRect was declared first with SCREEN_WIDTH and HEIGHT but now they are not
	*	constant so i will initialize it here
	*	any questions? joker
	*/


	ClippingRect.iLeft		= 0;
	ClippingRect.iTop		= 0;
	ClippingRect.iRight		= SCREEN_WIDTH;
	ClippingRect.iBottom	= SCREEN_HEIGHT;

	if((pBuffer = (UINT16 *) MemAlloc(uiPitch*uiHeight))==NULL)
		return(NULL);
	BYTE* data = (BYTE*)pBuffer;
	SurfaceData::SetApplicationData(data);
	g_SurfaceRectangle[SurfaceData::GetSurfaceID(data)].SetRect(ClippingRect);

	memset(pBuffer, 0, (uiPitch*uiHeight));
	return(pBuffer);
}

/**********************************************************************************************
 ShutdownZBuffer

	Frees up the memory allocated for the Z buffer.

**********************************************************************************************/
BOOLEAN ShutdownZBuffer(UINT16 *pBuffer)
{
	SurfaceData::ReleaseApplicationData((BYTE*)pBuffer);
	MemFree(pBuffer);
	return(TRUE);
}


BOOLEAN BlitZRect(UINT16 *pZBuffer, UINT32 uiPitch, INT16 sLeft, INT16 sTop, INT16 sRight, INT16 sBottom, UINT16 usZValue)
{
INT16 sLeftClip, sTopClip, sRightClip, sBottomClip;
UINT8 *pZPtr;
UINT32 uiLineSkip, usWidth, usHeight;

	sLeftClip=__max(ClippingRect.iLeft, sLeft);
	sRightClip=__min(ClippingRect.iRight, sRight);
	sTopClip=__max(ClippingRect.iTop, sTop);
	sBottomClip=__min(ClippingRect.iBottom, sBottom);

	usHeight=sBottomClip-sTopClip;
	usWidth=sRightClip-sLeftClip;
	pZPtr=(UINT8 *)pZBuffer+(sTopClip*uiPitch)+(sLeftClip*2);
	uiLineSkip=(uiPitch-(usWidth*2));

	if((usHeight==0) || (usWidth==0))
		return(FALSE);

#ifdef JA2_INLINE_ASM
	__asm {
		mov		edi, pZPtr
		xor		eax, eax
		mov		ax, usZValue
		mov		ebx, usWidth
		mov		edx, usHeight

BZR1:
		mov		ecx, ebx
		rep		stosw
		add		edi, uiLineSkip

		dec		edx
		jnz		BZR1
	}
#else
{
	UINT8 *pRow = pZPtr;
	for (UINT32 uiRow = 0; uiRow < usHeight; uiRow++)
	{
		UINT16 *pDst = (UINT16 *)pRow;
		for (UINT32 uiCol = 0; uiCol < usWidth; uiCol++)
			pDst[uiCol] = usZValue;
		pRow += usWidth * 2 + uiLineSkip;
	}
}
#endif

	return(TRUE);
}




//*****************************************************************************
//** 16 Bit Blitters
//**
//*****************************************************************************

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferMonoShadowClip

	Uses a bitmap an 8BPP template for blitting. Anywhere a 1 appears in the bitmap, a shadow
	is blitted to the destination (a black pixel). Any other value above zero is considered a
	forground color, and zero is background. If the parameter for the background color is zero,
	transparency is used for the background.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferMonoShadowClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 usForeground, UINT16 usBackground, UINT16 usShadow )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:
		xor		eax, eax
		mov		al, [esi]
		cmp		al, 1
		jne		BlitNTL3

		// write shadow pixel
		mov		ax, usShadow

		// only write if not zero
		cmp		ax, 0
		je		BlitNTL2

		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		or		al, al
		jz		BlitNTL4

		// write foreground pixel
		mov		ax, usForeground
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL4:
		cmp		usBackground, 0
		je		BlitNTL2

		mov		ax, usBackground
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:
		sub		LSCount, ecx

		mov		ax, usBackground
		or		ax, ax
		jz		BTrans2

		rep		stosw
		jmp		BlitDispatch

BTrans2:
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRun = 0;
		UINT8 ubPix;
		UINT16 usPix;

		if (TopSkip != 0)
		{
			for (;;)
			{
				UINT8 b = *pSrc++;
				if (b & 0x80)
					continue;
				if (b == 0)
				{
					if (--TopSkip == 0)
						break;
					continue;
				}
				pSrc += b;
			}
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0)
			goto BlitLineSetup;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b & 0x80)
			{
				uiRun = b & 0x7F;
				if (uiRun == (UINT32)LSCount)
					goto BlitLineSetup;
				if (uiRun < (UINT32)LSCount)
				{
					LSCount -= (INT32)uiRun;
					continue;
				}
				uiRun -= LSCount;
				LSCount = BlitLength;
				Unblitted = 0;
				goto BlitTransparent;
			}
			uiRun = b;
			if (uiRun == (UINT32)LSCount)
			{
				pSrc += uiRun;
				goto BlitLineSetup;
			}
			if (uiRun < (UINT32)LSCount)
			{
				pSrc += uiRun;
				LSCount -= (INT32)uiRun;
				continue;
			}
			pSrc += LSCount;
			uiRun -= LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitNonTransLoop;
		}

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;

		{
			UINT8 b = *pSrc++;
			uiRun = b;
			if (b & 0x80)
				goto BlitTransparent;
		}

BlitNonTransLoop:
		if (uiRun > (UINT32)LSCount)
		{
			Unblitted = uiRun - LSCount;
			uiRun = LSCount;
		}
		LSCount -= (INT32)uiRun;

		{
			UINT8 cl = (UINT8)uiRun;
			do
			{
				ubPix = *pSrc;
				if (ubPix == 1)
				{
					if (usShadow != 0)
						memcpy(pDst, &usShadow, 2);
				}
				else if (ubPix != 0)
				{
					memcpy(pDst, &usForeground, 2);
				}
				else if (usBackground != 0)
				{
					memcpy(pDst, &usBackground, 2);
				}
				pSrc++;
				pDst += 2;
				cl--;
			} while (cl != 0);
		}
		pSrc += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		uiRun &= 0x7F;
		if (uiRun > (UINT32)LSCount)
			uiRun = LSCount;
		LSCount -= (INT32)uiRun;

		if (usBackground != 0)
		{
			usPix = usBackground;
			for (UINT32 k = 0; k < uiRun; k++)
			{
				memcpy(pDst, &usPix, 2);
				pDst += 2;
			}
		}
		else
		{
			pDst += uiRun * 2;
		}
		goto BlitDispatch;

RightSkipLoop:
		while (*pSrc++ != 0)
			;

		if (--BlitHeight == 0)
			goto BlitDone;
		pDst += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}



extern void WriteMessageToFile( const STR16 pString );

/**********************************************************************************************
	Blt16BPPTo16BPP

	Copies a rect of 16 bit data from a video buffer to a buffer position of the brush
	in the data area, for later blitting. Used to copy background information for mercs
	etc. to their unblit buffer, for later reblitting. Does NOT clip.

**********************************************************************************************/
BOOLEAN Blt16BPPTo16BPP(UINT16 *pDest, UINT32 uiDestPitch, UINT16 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight)
{
UINT16 *pSrcPtr, *pDestPtr;
UINT32 uiLineSkipDest, uiLineSkipSrc;

	Assert(pDest!=NULL);
	Assert(pSrc!=NULL);

	try
	{
		UINT32 surfID = SurfaceData::GetSurfaceID((BYTE*)pDest);
		ClipRectangle::ClipType ct;
		if( (ct=g_SurfaceRectangle[surfID].Clip(iDestXPos, iDestYPos,uiWidth, uiHeight)) != ClipRectangle::NoClip )
		{
#if _DEBUG
			WriteMessageToFile(L"Trying to render to outside of destination surface");
#endif
			if(ct == ClipRectangle::FullClip)
			{
				return false;
			}
		}
		surfID = SurfaceData::GetSurfaceID((BYTE*)pSrc);
		if( surfID && (ct=g_SurfaceRectangle[surfID].Clip(iSrcXPos, iSrcYPos,uiWidth, uiHeight)) != ClipRectangle::NoClip )
		{
#if _DEBUG
			WriteMessageToFile(L"Trying to render from outside of surface surface");
#endif
			if(ct == ClipRectangle::FullClip)
			{
				return false;
			}
		}
	}
	catch(std::exception& ex)
	{
		SGP_ERROR(ex.what());
		return false;
	}

	pSrcPtr=(UINT16 *)((UINT8 *)pSrc+(iSrcYPos*uiSrcPitch)+(iSrcXPos*2));
	pDestPtr=(UINT16 *)((UINT8 *)pDest+(iDestYPos*uiDestPitch)+(iDestXPos*2));
	uiLineSkipDest=uiDestPitch-(uiWidth*2);
	uiLineSkipSrc=uiSrcPitch-(uiWidth*2);

#ifdef JA2_INLINE_ASM
__asm {
	mov		esi, pSrcPtr
	mov		edi, pDestPtr
	mov		ebx, uiHeight
	cld

	mov		ecx, uiWidth
	test	ecx, 1
	jz		BlitDwords

BlitNewLine:

	mov		ecx, uiWidth
	shr		ecx, 1
	movsw

//BlitNL2:

	rep		movsd

	add		edi, uiLineSkipDest
	add		esi, uiLineSkipSrc
	dec		ebx
	jnz		BlitNewLine

	jmp		BlitDone


BlitDwords:
	mov		ecx, uiWidth
	shr		ecx, 1
	rep		movsd

	add		edi, uiLineSkipDest
	add		esi, uiLineSkipSrc
	dec		ebx
	jnz		BlitDwords

BlitDone:

	}
#else
{
	UINT8 *pS = (UINT8 *)pSrcPtr;
	UINT8 *pD = (UINT8 *)pDestPtr;
	for (UINT32 uiRow = 0; uiRow < uiHeight; uiRow++)
	{
		memcpy(pD, pS, (size_t)uiWidth * 2);
		pD += (size_t)uiWidth * 2;
		pS += (size_t)uiWidth * 2;
		pD += (INT32)uiLineSkipDest;
		pS += (INT32)uiLineSkipSrc;
	}
}
#endif

	return(TRUE);
}

/**********************************************************************************************
	Blt16BPPTo16BPPTrans

	Copies a rect of 16 bit data from a video buffer to a buffer position of the brush
	in the data area, for later blitting. Used to copy background information for mercs
	etc. to their unblit buffer, for later reblitting. Does NOT clip. Transparent color is
	not copied.

**********************************************************************************************/
BOOLEAN Blt16BPPTo16BPPTrans(UINT16 *pDest, UINT32 uiDestPitch, UINT16 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight, UINT16 usTrans)
{
	UINT16 *pSrcPtr, *pDestPtr;
	UINT32 uiLineSkipDest, uiLineSkipSrc;

	Assert(pDest!=NULL);
	Assert(pSrc!=NULL);

	pSrcPtr			= (UINT16*)((UINT8 *)pSrc+(iSrcYPos*uiSrcPitch)+(iSrcXPos*2));
	pDestPtr		= (UINT16*)((UINT8 *)pDest+(iDestYPos*uiDestPitch)+(iDestXPos*2));
	uiLineSkipDest	= uiDestPitch - (uiWidth*2);
	uiLineSkipSrc	= uiSrcPitch - (uiWidth*2);
	do
	{
		UINT32 w = uiWidth;
		do
		{
			if (*pSrcPtr != usTrans) *pDestPtr = *pSrcPtr;
			pSrcPtr++;
			pDestPtr++;
		}
		while (--w != 0);
		pSrcPtr  = (UINT16*)((UINT8*)pSrcPtr  + uiLineSkipSrc);
		pDestPtr = (UINT16*)((UINT8*)pDestPtr + uiLineSkipDest);
	}
	while (--uiHeight != 0);
	return(TRUE);
}

BOOLEAN Blt16BPPTo16BPPTransShadow(UINT16 *pDest, UINT32 uiDestPitch, UINT16 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight, UINT16 usTrans)
{
	UINT16 *pSrcPtr, *pDestPtr;
	UINT32 uiLineSkipDest, uiLineSkipSrc;

	Assert(pDest != NULL);
	Assert(pSrc  != NULL);

	pSrcPtr			= (UINT16*)((UINT8 *)pSrc  + (iSrcYPos  * uiSrcPitch)  + (iSrcXPos  * 2));
	pDestPtr		= (UINT16*)((UINT8 *)pDest + (iDestYPos * uiDestPitch) + (iDestXPos * 2));
	uiLineSkipDest	= uiDestPitch - (uiWidth * 2);
	uiLineSkipSrc	= uiSrcPitch  - (uiWidth * 2);
	do
	{
		UINT32 w = uiWidth;
		do
		{
			if (*pSrcPtr != usTrans)
			{
				*pDestPtr = ShadeTable[*pDestPtr];
			}
			pSrcPtr++;
			pDestPtr++;
		}
		while (--w != 0);
		pSrcPtr  = (UINT16*)((UINT8*)pSrcPtr  + uiLineSkipSrc);
		pDestPtr = (UINT16*)((UINT8*)pDestPtr + uiLineSkipDest);
	}
	while (--uiHeight != 0);
	return TRUE;
}

/**********************************************************************************************
	Blt16BPPTo16BPPMirror

	Copies a rect of 16 bit data from a video buffer to a buffer position of the brush
	in the data area, for later blitting. Used to copy background information for mercs
	etc. to their unblit buffer, for later reblitting. Does NOT clip.

**********************************************************************************************/
BOOLEAN Blt16BPPTo16BPPMirror(UINT16 *pDest, UINT32 uiDestPitch, UINT16 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight)
{
UINT16 *pSrcPtr, *pDestPtr;
UINT32 uiLineSkipDest, uiLineSkipSrc;
INT32	RightSkip, LeftSkip, TopSkip, BottomSkip, BlitLength, BlitHeight;
INT32 iTempX, iTempY, ClipX1, ClipY1, ClipX2, ClipY2;
SGPRect *clipregion=NULL;

	Assert(pDest!=NULL);
	Assert(pSrc!=NULL);

	// Add to start position of dest buffer
	iTempX = iDestXPos;
	iTempY = iDestYPos;

	if(clipregion==NULL)
	{
		ClipX1= ClippingRect.iLeft; 	//0; it was changed, why??? joker//;
		ClipY1= ClippingRect.iTop;		//0; //;
		ClipX2= ClippingRect.iRight;	//SCREEN_WIDTH; //;
		ClipY2= ClippingRect.iBottom;	//SCREEN_HEIGHT;	//;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - __min(ClipX1, iTempX), (INT32)uiWidth);
	RightSkip=__min(__max(ClipX2, (iTempX+(INT32)uiWidth)) - ClipX2, (INT32)uiWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)uiHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)uiHeight)) - ClipY2, (INT32)uiHeight);

	iTempX=__max(ClipX1, iDestXPos);
	iTempY=__max(ClipY1, iDestYPos);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)uiWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)uiHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)uiWidth) || (RightSkip >=(INT32)uiWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)uiHeight) || (BottomSkip >=(INT32)uiHeight))
		return(TRUE);

	pSrcPtr=(UINT16 *)((UINT8 *)pSrc+(TopSkip*uiSrcPitch)+(RightSkip*2));
	pDestPtr=(UINT16 *)((UINT8 *)pDest+(iTempY*uiDestPitch)+(iTempX*2)+((BlitLength-1)*2));
	uiLineSkipDest=uiDestPitch;//+((BlitLength-1)*2);
	uiLineSkipSrc=uiSrcPitch-(BlitLength*2);

#ifdef JA2_INLINE_ASM
__asm {
	mov		esi, pSrcPtr
	mov		edi, pDestPtr
	mov		ebx, BlitHeight

BlitNewLine:

	mov		ecx, BlitLength
	//add	edi, ecx
	//add	edi, ecx

BlitNTL2:

	mov		ax, [esi]
	mov		[edi], ax
	inc		esi
	dec		edi
	inc		esi
	dec		edi
	dec		ecx
	jnz		BlitNTL2

	add		edi, BlitLength
	add		esi, uiLineSkipSrc
	add		edi, BlitLength
	add		edi, uiLineSkipDest
	dec		ebx
	jnz		BlitNewLine

	}
#else
{
	UINT8 *pS = (UINT8 *)pSrcPtr;
	UINT8 *pD = (UINT8 *)pDestPtr;
	for (INT32 iRow = BlitHeight; iRow > 0; iRow--)
	{
		for (INT32 iCol = 0; iCol < BlitLength; iCol++)
		{
			*(UINT16 *)(pD - (uintptr_t)iCol * 2) = *(UINT16 *)(pS + (uintptr_t)iCol * 2);
		}
		pS += (ptrdiff_t)BlitLength * 2 + (INT32)uiLineSkipSrc;
		pD += (INT32)uiLineSkipDest;
	}
}
#endif

	return(TRUE);
}

/***********************************************************************************************
	Blt8BPPTo8BPP

	Copies a rect of an 8 bit data from a video buffer to a buffer position of the brush
	in the data area, for later blitting. Used to copy background information for mercs
	etc. to their unblit buffer, for later reblitting. Does NOT clip.

**********************************************************************************************/
BOOLEAN Blt8BPPTo8BPP(UINT8 *pDest, UINT32 uiDestPitch, UINT8 *pSrc, UINT32 uiSrcPitch, INT32 iDestXPos, INT32 iDestYPos, INT32 iSrcXPos, INT32 iSrcYPos, UINT32 uiWidth, UINT32 uiHeight)
{
UINT8 *pSrcPtr, *pDestPtr;
UINT32 uiLineSkipDest, uiLineSkipSrc;

	Assert(pDest!=NULL);
	Assert(pSrc!=NULL);

	pSrcPtr=pSrc+(iSrcYPos*uiSrcPitch)+(iSrcXPos);
	pDestPtr=pDest+(iDestYPos*uiDestPitch)+(iDestXPos);
	uiLineSkipDest=uiDestPitch-(uiWidth);
	uiLineSkipSrc=uiSrcPitch-(uiWidth);

#ifdef JA2_INLINE_ASM
__asm {
	mov		esi, pSrcPtr
	mov		edi, pDestPtr
	mov		ebx, uiHeight
	cld

BlitNewLine:
	mov		ecx, uiWidth

	clc
	rcr		ecx, 1
	jnc		Blit2
	movsb

Blit2:
	clc
	rcr		ecx, 1
	jnc		Blit3

	movsw

Blit3:
	or		ecx, ecx
	jz		BlitLineDone

	rep		movsd

BlitLineDone:

	add		edi, uiLineSkipDest
	add		esi, uiLineSkipSrc
	dec		ebx
	jnz		BlitNewLine

	}
#else
{
	UINT8 *s = pSrcPtr, *d = pDestPtr;
	for (UINT32 row = 0; row < uiHeight; row++)
	{
		memcpy(d, s, uiWidth);
		s += uiWidth + uiLineSkipSrc;
		d += uiWidth + uiLineSkipDest;
	}
}
#endif

	return(TRUE);
}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZPixelate

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZPixelate( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
UINT32 usHeight, usWidth, uiOffset, LineSkip;
INT32	iTempX, iTempY;
UINT16 *p16BPPPalette;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 uiLineFlag;
ETRLEObject *pTrav;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx
		mov		edx, p16BPPPalette

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL5
		jmp		BlitNTL7

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL5

BlitNTL7:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;

		for (;;)
		{
			UINT8 b = *s++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				d += LineSkip;
				z += LineSkip;
				uiLineFlag ^= 1;
			}
			else if (b & 0x80)
			{
				UINT32 n = (UINT32)(b & 0x7F) * 2;
				d += n;
				z += n;
			}
			else
			{
				do
				{
					if ((UINT32)((((uintptr_t)d) >> 1) & 1) == (uiLineFlag & 1))
					{
						if (*(UINT16 *)z <= usZValue)
						{
							*(UINT16 *)z = usZValue;
							*(UINT16 *)d = p16BPPPalette[*s];
						}
					}
					s++;
					d += 2;
					z += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZPixelateObscured

	// OK LIKE NORMAL PIXELATE BUT ONLY PIXELATES STUFF BELOW Z level

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZPixelateObscured( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
UINT32 usHeight, usWidth, uiOffset, LineSkip;
INT32	iTempX, iTempY;
UINT16 *p16BPPPalette;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 uiLineFlag;
ETRLEObject *pTrav;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx
		mov		edx, p16BPPPalette

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		// TEST FOR Z FIRST!
		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL8

		// Write it NOW!
		jmp		BlitNTL7

BlitNTL8:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL5
		jmp		BlitNTL9

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL5

BlitNTL7:

		// Write normal z value
		mov		ax, usZValue
		mov		[ebx], ax
		//jmp	BlitNTL10

BlitNTL9:

		// Write no z
		//mov		ax, 32767
		//mov		[ebx], ax

//BlitNTL10:

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
				continue;
			}
			if (b & 0x80)
			{
				UINT32 skip = (UINT32)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			for (UINT8 n = b; n > 0; n--)
			{
				bool fWriteZ = true;
				bool fWritePix = true;
				if (*(UINT16 *)pZ >= usZValue)
				{
					bool fAddrBit = (((uintptr_t)pDst) & 2) != 0;
					if (uiLineFlag & 1)
					{
						if (!fAddrBit)
							fWritePix = false;
						else
							fWriteZ = false;
					}
					else if (fAddrBit)
						fWritePix = false;
				}
				if (fWritePix)
				{
					if (fWriteZ)
						*(UINT16 *)pZ = usZValue;
					*(UINT16 *)pDst = p16BPPPalette[*pSrc];
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			}
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZClipPixelate

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZClipPixelate( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16 *p16BPPPalette;
UINT32 uiOffset, uiLineFlag;
UINT32 usHeight, usWidth, Unblitted;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 LineSkip;
ETRLEObject *pTrav;
INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL2
		jmp		BlitNTL7

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL2

BlitNTL7:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		xor		uiLineFlag, 1
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 cnt = 0;
		UINT32 b;

		if (TopSkip != 0)
		{
			for (;;)
			{
				b = *pSrc++;
				if (b & 0x80)
					continue;
				if (b == 0)
				{
					if (--TopSkip == 0)
						break;
					continue;
				}
				pSrc += b;
			}
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			LSCount = LeftSkip;
			cnt = 0;
			int state = 0; // 0 = BlitLineSetup, 1 = BlitNonTransLoop, 2 = BlitTransparent

			if (LeftSkip != 0)
			{
				state = 0;
				for (;;)
				{
					b = *pSrc++;
					if (b & 0x80)
					{
						b &= 0x7F;
						if (b == (UINT32)LSCount)
						{
							state = 0;
							break;
						}
						if (b < (UINT32)LSCount)
						{
							LSCount -= (INT32)b;
							continue;
						}
						cnt = b - (UINT32)LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						state = 2;
						break;
					}
					if (b == (UINT32)LSCount)
					{
						pSrc += b;
						state = 0;
						break;
					}
					if (b < (UINT32)LSCount)
					{
						pSrc += b;
						LSCount -= (INT32)b;
						continue;
					}
					pSrc += LSCount;
					cnt = b - (UINT32)LSCount;
					LSCount = BlitLength;
					Unblitted = 0;
					state = 1;
					break;
				}
			}

			if (state == 0)
			{
				LSCount = BlitLength;
				Unblitted = 0;
			}

			// BlitDispatch
			for (;;)
			{
				if (state == 0)
				{
					if (LSCount == 0)
						break;
					b = *pSrc++;
					cnt = b;
					state = (b & 0x80) ? 2 : 1;
				}

				if (state == 1)
				{
					if (cnt > (UINT32)LSCount)
					{
						Unblitted = cnt - (UINT32)LSCount;
						cnt = (UINT32)LSCount;
					}
					LSCount -= (INT32)cnt;

					// cl is 8 bit: a zero count would wrap to 256
					UINT32 n = cnt & 0xFF;
					if (n == 0)
						n = 256;
					do
					{
						uintptr_t addr = (uintptr_t)pDst;
						bool bit = (addr & 2) != 0;
						bool draw = (uiLineFlag & 1) ? bit : !bit;
						if (draw)
						{
							UINT16 z = *(UINT16 *)pZ;
							if (!(z > usZValue))
							{
								*(UINT16 *)pZ = usZValue;
								*(UINT16 *)pDst = p16BPPPalette[*pSrc];
							}
						}
						pSrc++;
						pDst += 2;
						pZ += 2;
					} while (--n != 0);

					pSrc += Unblitted;
					state = 0;
				}
				else
				{
					cnt &= 0x7F;
					if (cnt > (UINT32)LSCount)
						cnt = (UINT32)LSCount;
					LSCount -= (INT32)cnt;
					pDst += cnt * 2;
					pZ += cnt * 2;
					state = 0;
				}
			}

			// RightSkipLoop
			do
			{
				b = *pSrc++;
			} while ((b & 0xFF) != 0);

			uiLineFlag ^= 1;
			if (--BlitHeight == 0)
				break;
			pDst += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBPixelate

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	NOT updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBPixelate( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
UINT32 usHeight, usWidth, uiOffset, LineSkip;
INT32	iTempX, iTempY;
UINT16 *p16BPPPalette;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 uiLineFlag;
ETRLEObject *pTrav;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx
		mov		edx, p16BPPPalette

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL5
		jmp		BlitNTL7

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL5

BlitNTL7:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		// ATE: DONOT WRITE Z VALUE
		//mov		ax, usZValue
		//mov		[ebx], ax

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
			}
			else if (b & 0x80)
			{
				UINT32 skip = (UINT32)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					BOOLEAN fDraw = (uiLineFlag & 1) ? ((((uintptr_t)pDst) & 2) != 0) : ((((uintptr_t)pDst) & 2) == 0);
					if (fDraw && !(*(UINT16 *)pZ > usZValue))
					{
						*(UINT16 *)pDst = p16BPPPalette[*pSrc];
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBClipPixelate

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	NOT updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBClipPixelate( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16 *p16BPPPalette;
UINT32 uiOffset, uiLineFlag;
UINT32 usHeight, usWidth, Unblitted;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 LineSkip;
ETRLEObject *pTrav;
INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL2
		jmp		BlitNTL7

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL2

BlitNTL7:
		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		//mov		ax, usZValue
		//mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		xor		uiLineFlag, 1
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT16 *pPal = p16BPPPalette;

		if (TopSkip != 0)
		{
			for (;;)
			{
				UINT8 b = *pSrc++;
				if (b & 0x80) continue;
				if (b == 0)
				{
					if (--TopSkip == 0) break;
					continue;
				}
				pSrc += b;
			}
		}

		for (;;)
		{
			// mode: 0 = read next byte, 1 = transparent run pending, 2 = opaque run pending
			int mode = 0;
			UINT32 c = 0;
			Unblitted = 0;
			LSCount = LeftSkip;

			while (LSCount != 0)
			{
				UINT8 b = *pSrc++;
				if (b & 0x80)
				{
					c = b & 0x7F;
					if (c == (UINT32)LSCount) break;
					if (c < (UINT32)LSCount) { LSCount -= c; continue; }
					c -= LSCount;
					LSCount = BlitLength;
					mode = 1;
					break;
				}
				c = b;
				if (c == (UINT32)LSCount) { pSrc += c; break; }
				if (c < (UINT32)LSCount) { pSrc += c; LSCount -= c; continue; }
				pSrc += LSCount;
				c -= LSCount;
				LSCount = BlitLength;
				mode = 2;
				break;
			}

			if (mode == 0)
			{
				LSCount = BlitLength;
				Unblitted = 0;
			}

			for (;;)
			{
				if (mode == 0)
				{
					if (LSCount == 0) break;
					UINT8 b = *pSrc++;
					if (b & 0x80) { c = b & 0x7F; mode = 1; }
					else { c = b; mode = 2; }
				}

				if (mode == 1)
				{
					if (c > (UINT32)LSCount) c = LSCount;
					LSCount -= c;
					pDst += c * 2;
					pZ += c * 2;
				}
				else
				{
					if (c > (UINT32)LSCount)
					{
						Unblitted = c - LSCount;
						c = LSCount;
					}
					LSCount -= c;
					for (UINT32 n = c; n > 0; n--)
					{
						if ((((uintptr_t)pDst >> 1) & 1) == (uiLineFlag & 1))
						{
							if (*(UINT16 *)pZ <= usZValue)
								*(UINT16 *)pDst = pPal[*pSrc];
						}
						pSrc++;
						pDst += 2;
						pZ += 2;
					}
					pSrc += Unblitted;
				}
				mode = 0;
			}

			while (*pSrc++ != 0) {}

			uiLineFlag ^= 1;
			if (--BlitHeight == 0) break;
			pDst += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZ

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZ( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		mov		ax, usZValue
		cmp		ax, [ebx]
		jb		BlitNTL5

		mov		[ebx], ax

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx

		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				UINT32 skip = (UINT32)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					if (usZValue >= *(UINT16 *)pZ)
					{
						*(UINT16 *)pZ = usZValue;
						*(UINT16 *)pDst = p16BPPPalette[*pSrc];
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNB

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is
	NOT updated by this version. The Z-buffer is 16 bit, and	must be the same dimensions
	(including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNB( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 h = usHeight;

		for (;;)
		{
			UINT8 b = *s++;
			if (b == 0)
			{
				if (--h == 0)
					break;
				d += LineSkip;
				z += LineSkip;
			}
			else if (b & 0x80)
			{
				UINT32 n = (UINT32)(b & 0x7F) * 2;
				d += n;
				z += n;
			}
			else
			{
				do
				{
					if (*(UINT16 *)z <= usZValue)
						*(UINT16 *)d = p16BPPPalette[*s];
					s++;
					d += 2;
					z += 2;
				} while (--b);
			}
		}
		usHeight = h;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBColor

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is
	NOT updated by this version. The Z-buffer is 16 bit, and	must be the same dimensions
	(including Pitch) as the destination. Any pixels that fail the Z test, are written
	to with the specified color value.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBColor( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 usColor)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax
		jmp		BlitNTL6

BlitNTL5:
		mov		ax, usColor
		mov		[edi], ax

BlitNTL6:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					UINT16 usZ;
					UINT16 usOut;
					memcpy(&usZ, pZ, 2);
					if (usZ > usZValue)
						usOut = usColor;
					else
						usOut = p16BPPPalette[*pSrc];
					memcpy(pDst, &usOut, 2);
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadow

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. If the source pixel is 254,
	it is considered a shadow, and the destination buffer is darkened rather than blitted on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadow(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL5

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL5


BlitNTL6:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
			}
			else if (b & 0x80)
			{
				pDst += (UINT32)(b & 0x7F) * 2;
			}
			else
			{
				do
				{
					UINT8 idx = *pSrc++;
					if (idx != 254)
					{
						*(UINT16 *)pDst = p16BPPPalette[idx];
					}
					else if (!(fIgnoreShadows & 0xFF))
					{
						*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
					}
					pDst += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadow

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. If the source pixel is 254,
	it is considered a shadow, and the destination buffer is darkened rather than blitted on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF(iTempX >= 0);
	CHECKF(iTempY >= 0);


	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	LineSkip = (uiDestPitchBYTES - (usWidth * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

		BlitDispatch :

		mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent
			jz		BlitDoneLine

			//BlitNonTransLoop:

			BlitNTL4 :

		xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL6

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL5

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL5


			BlitNTL6 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL5 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			dec		cl
			jnz		BlitNTL4

			jmp		BlitDispatch


			BlitTransparent :

		and		ecx, 07fH
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			jmp		BlitDispatch


			BlitDoneLine :

		dec		usHeight
			jz		BlitDone
			add		edi, LineSkip
			jmp		BlitDispatch


			BlitDone :
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pAlpha = AlphaPtr;

		for (;;)
		{
			UINT8 ubRun = *pSrc++;
			pAlpha++;

			if (ubRun == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				continue;
			}
			if (ubRun & 0x80)
			{
				pDst += (ubRun & 0x7F) * 2;
				continue;
			}
			do
			{
				UINT32 uiPix = *pSrc;
				if (uiPix == 254)
				{
					if (!fIgnoreShadows)
					{
						*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
					}
				}
				else
				{
					*(UINT16 *)pDst = blendWithAlpha(p16BPPPalette[uiPix], *(UINT16 *)pDst, *pAlpha);
				}
				pSrc++;
				pAlpha++;
				pDst += 2;
			} while (--ubRun != 0);
		}
		AlphaPtr = pAlpha;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZ

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. If the source pixel is 254,
	it is considered a shadow, and the destination buffer is darkened rather than blitted on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF(iTempX >= 0);
	CHECKF(iTempY >= 0);


	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	LineSkip = (uiDestPitchBYTES - (usWidth * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		BlitDispatch :

		mov		cl, [esi]
			inc		esi
			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi
			or cl, cl
			js		BlitTransparent
			jz		BlitDoneLine

			//BlitNonTransLoop:

			BlitNTL4 :

		mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL5

			mov		ax, usZValue
			mov[ebx], ax

			xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL6

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL5

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL5


			BlitNTL6 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL5 :
		inc		esi
			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi
			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL4

			jmp		BlitDispatch


			BlitTransparent :

		and		ecx, 07fH
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			BlitDoneLine :

		dec		usHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip
			jmp		BlitDispatch


			BlitDone :
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		const UINT8 *pAlpha = AlphaPtr;

		for (;;)
		{
			UINT8 ctl = *pSrc++;
			pAlpha++;
			if (ctl & 0x80)
			{
				UINT32 skip = (UINT32)(ctl & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			if (ctl == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				continue;
			}
			for (UINT8 n = ctl; n != 0; n--)
			{
				UINT16 *pZ16 = (UINT16 *)pZ;
				UINT16 *pD16 = (UINT16 *)pDst;
				if (*pZ16 < usZValue)
				{
					*pZ16 = usZValue;
					UINT8 idx = *pSrc;
					if (idx == 254)
					{
						if (!(UINT8)fIgnoreShadows)
							*pD16 = ShadeTable[*pD16];
					}
					else
					{
						*pD16 = blendWithAlpha(p16BPPPalette[idx], *pD16, *pAlpha);
					}
				}
				pSrc++;
				pAlpha++;
				pDst += 2;
				pZ += 2;
			}
		}
		AlphaPtr = (UINT8 *)pAlpha;
		SrcPtr = (UINT8 *)pSrc;
		DestPtr = pDst;
		ZPtr = pZ;
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZ

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. If the source pixel is 254,
	it is considered a shadow, and the destination buffer is darkened rather than blitted on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZ(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL5
		mov		ax, [edi]

		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL5


BlitNTL6:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *src = SrcPtr;
		UINT8 *dst = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 rows = usHeight;

		for (;;)
		{
			UINT8 b = *src++;
			if (b == 0)
			{
				if (--rows == 0)
					break;
				dst += LineSkip;
				z += LineSkip;
				continue;
			}
			if (b & 0x80)
			{
				UINT32 skip = (UINT32)(b & 0x7F) * 2;
				dst += skip;
				z += skip;
				continue;
			}
			do
			{
				UINT16 zv = *(UINT16 *)z;
				if (zv < usZValue)
				{
					*(UINT16 *)z = usZValue;
					UINT8 idx = *src;
					if (idx == 254)
					{
						if (!(UINT8)fIgnoreShadows)
							*(UINT16 *)dst = ShadeTable[*(UINT16 *)dst];
					}
					else
					{
						*(UINT16 *)dst = p16BPPPalette[idx];
					}
				}
				src++;
				dst += 2;
				z += 2;
			} while (--b);
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNB

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated. If the source pixel is 254, it is considered a shadow, and the destination
	buffer is darkened rather than blitted on. The Z-buffer is 16 bit, and must be the same
	dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNB(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL5

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL5

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL5


BlitNTL6:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT32 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				UINT32 skip = (b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					UINT16 usZ = *(UINT16 *)pZ;
					if (usZ <= usZValue)
					{
						UINT8 p = *pSrc;
						if (p != 254)
						{
							*(UINT16 *)pDst = p16BPPPalette[p];
						}
						else if (usZ < usZValue && fIgnoreShadows == 0)
						{
							*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
						}
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNB

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated. If the source pixel is 254, it is considered a shadow, and the destination
	buffer is darkened rather than blitted on. The Z-buffer is 16 bit, and must be the same
	dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF(iTempX >= 0);
	CHECKF(iTempY >= 0);


	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	LineSkip = (uiDestPitchBYTES - (usWidth * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		BlitDispatch :

		mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent
			jz		BlitDoneLine

			//BlitNonTransLoop:

			BlitNTL4 :

		mov		ax, [ebx]
			cmp		ax, usZValue
			ja		BlitNTL5

			xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL6

			mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL5

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL5

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL5


			BlitNTL6 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL5 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL4

			jmp		BlitDispatch


			BlitTransparent :

		and		ecx, 07fH
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			BlitDoneLine :

		dec		usHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip
			jmp		BlitDispatch


			BlitDone :
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		const UINT8 *pAlpha = AlphaPtr;

		for (;;)
		{
			UINT8 ctl = *pSrc++;
			pAlpha++;

			if (ctl & 0x80)
			{
				UINT32 skip = (UINT32)(ctl & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			if (ctl == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				continue;
			}

			for (UINT8 n = ctl; n != 0; n--)
			{
				UINT16 z = *(UINT16 *)pZ;
				if (!(z > usZValue))
				{
					UINT8 px = *pSrc;
					if (px == 254)
					{
						if (!(z >= usZValue) && fIgnoreShadows == 0)
						{
							*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
						}
					}
					else
					{
						*(UINT16 *)pDst = blendWithAlpha(p16BPPPalette[px], *(UINT16 *)pDst, *pAlpha);
					}
				}
				pSrc++;
				pAlpha++;
				pDst += 2;
				pZ += 2;
			}
		}
		AlphaPtr = (UINT8 *)pAlpha;
	}
#endif

	return(TRUE);

}




/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBObscured

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated. If the source pixel is 254, it is considered a shadow, and the destination
	buffer is darkened rather than blitted on. The Z-buffer is 16 bit, and must be the same
	dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBObscured(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT32 uiLineFlag;



	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);


#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:


		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL8

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL5

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL5


BlitNTL8:

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		je		BlitNTL5

		test	uiLineFlag, 1
		jz		BlitNTL9

		test	edi, 2
		jz		BlitNTL5

		jmp		BlitNTL6

BlitNTL9:
		test	edi, 2
		jnz		BlitNTL5


BlitNTL6:

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 cnt = *pSrc++;
			if (cnt == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
				continue;
			}
			if (cnt & 0x80)
			{
				UINT32 skip = (UINT32)(cnt & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			do
			{
				UINT16 usZ = *(UINT16 *)pZ;
				UINT8 pix = *pSrc;
				bool fDraw = false;

				if (usZ > usZValue)
				{
					if (pix != 254)
					{
						bool fOdd = (((uintptr_t)pDst) & 2) != 0;
						fDraw = (uiLineFlag & 1) ? fOdd : !fOdd;
					}
				}
				else if (pix == 254)
				{
					if (usZ < usZValue && !(UINT8)fIgnoreShadows)
					{
						UINT16 *pD = (UINT16 *)pDst;
						*pD = ShadeTable[*pD];
					}
				}
				else
				{
					fDraw = true;
				}

				if (fDraw)
					*(UINT16 *)pDst = p16BPPPalette[pix];

				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--cnt != 0);
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBObscured

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated. If the source pixel is 254, it is considered a shadow, and the destination
	buffer is darkened rather than blitted on. The Z-buffer is 16 bit, and must be the same
	dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBObscuredTest(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT32 uiLineFlag;



	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF(iTempX >= 0);
	CHECKF(iTempY >= 0);


	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	LineSkip = (uiDestPitchBYTES - (usWidth * 2));
	uiLineFlag = (iTempY & 1);


#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		BlitDispatch :

		mov		cl, [esi]
			inc		esi
			or cl, cl
			js		BlitTransparent
			jz		BlitDoneLine

			//BlitNonTransLoop:

			BlitNTL4 :


		mov		ax, [ebx]
			cmp		ax, usZValue
			ja		BlitNTL8

			xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL6

			mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL5

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL5
			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL5


			BlitNTL8 :

		xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			je		BlitNTL5

			test	uiLineFlag, 1
			jz		BlitNTL9

			test	edi, 2
			jz		BlitNTL5

			jmp		BlitNTL6

			BlitNTL9 :
		test	edi, 2
			jnz		BlitNTL5

			BlitNTL6 :

		xor		eax, eax
			mov		al, [esi]
			mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	0x0000007f
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL5 :
		inc		esi
			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL4

			jmp		BlitDispatch


			BlitTransparent :

		and		ecx, 07fH
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			BlitDoneLine :

		dec		usHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip
			xor		uiLineFlag, 1
			jmp		BlitDispatch


			BlitDone :
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT32 cnt = *pSrc++;
			if (cnt == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
				continue;
			}
			if (cnt & 0x80)
			{
				cnt &= 0x7F;
				pDst += cnt * 2;
				pZ += cnt * 2;
				continue;
			}
			do
			{
				UINT16 usZ = *(UINT16 *)pZ;
				UINT8 src = *pSrc;
				bool fBlend = false;

				if (usZ > usZValue)
				{
					if (src != 254)
					{
						bool fOdd = (((uintptr_t)pDst) & 2) != 0;
						fBlend = uiLineFlag ? fOdd : !fOdd;
					}
				}
				else if (src != 254)
				{
					fBlend = true;
				}
				else if (usZ < usZValue && !fIgnoreShadows)
				{
					*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
				}

				if (fBlend)
				{
					*(UINT16 *)pDst = blendWithAlpha(p16BPPPalette[src], *(UINT16 *)pDst, 0x7f);
				}

				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--cnt);
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBObscured

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated. If the source pixel is 254, it is considered a shadow, and the destination
	buffer is darkened rather than blitted on. The Z-buffer is 16 bit, and must be the same
	dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBObscuredAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT32 uiLineFlag;

	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF(iTempX >= 0);
	CHECKF(iTempY >= 0);

	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX * 2);
	LineSkip = (uiDestPitchBYTES - (usWidth * 2));
	uiLineFlag = (iTempY & 1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		BlitDispatch :

		mov		cl, [esi]
			inc		esi
			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi
			or cl, cl
			js		BlitTransparent
			jz		BlitDoneLine

			//BlitNonTransLoop:

			BlitNTL4 :


		mov		ax, [ebx]
			cmp		ax, usZValue
			ja		BlitNTL8

			xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL6

			mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL5

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL5
			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL5


			BlitNTL8 :

		xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			je		BlitNTL5

			test	uiLineFlag, 1
			jz		BlitNTL9

			test	edi, 2
			jz		BlitNTL5

			jmp		BlitNTL6

			BlitNTL9 :
		test	edi, 2
			jnz		BlitNTL5

			BlitNTL6 :

		xor		eax, eax
			mov		al, [esi]
			mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL5 :
		inc		esi
			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi
			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL4

			jmp		BlitDispatch


			BlitTransparent :

		and		ecx, 07fH
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			BlitDoneLine :

		dec		usHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip
			xor		uiLineFlag, 1
			jmp		BlitDispatch


			BlitDone :
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT8 *pAlpha = AlphaPtr;

		for (;;)
		{
			UINT8 ctrl = *pSrc++;
			pAlpha++;
			if (ctrl & 0x80)
			{
				UINT32 skip = (ctrl & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			if (ctrl == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				uiLineFlag ^= 1;
				continue;
			}

			for (UINT8 n = ctrl; n > 0; n--)
			{
				UINT16 usZ = *(UINT16 *)pZ;
				UINT8 src = *pSrc;
				bool fDraw = false;

				if (usZ > usZValue)
				{
					if (src != 254)
					{
						if (uiLineFlag & 1)
							fDraw = (((uintptr_t)pDst & 2) != 0);
						else
							fDraw = (((uintptr_t)pDst & 2) == 0);
					}
				}
				else if (src == 254)
				{
					if (usZ < usZValue && !fIgnoreShadows)
						*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
				}
				else
				{
					fDraw = true;
				}

				if (fDraw)
				{
					*(UINT16 *)pDst = blendWithAlpha(p16BPPPalette[src], *(UINT16 *)pDst, *pAlpha);
				}

				pSrc++;
				pAlpha++;
				pDst += 2;
				pZ += 2;
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination. Pixels with a value of
	254 are shaded instead of blitted.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZClip(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL2

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		while (TopSkip > 0)
		{
			UINT8 b = *pSrc++;
			if (b & 0x80)
				continue;
			if (b == 0)
				TopSkip--;
			else
				pSrc += b;
		}

		for (;;)
		{
			Unblitted = 0;
			INT32 lsc = LeftSkip;
			INT32 pendCount = 0;
			bool pendTrans = false;

			while (lsc != 0)
			{
				UINT8 b = *pSrc++;
				INT32 c = (b & 0x80) ? (b & 0x7F) : b;
				if (b & 0x80)
				{
					if (c == lsc)
						break;
					if (c < lsc)
					{
						lsc -= c;
						continue;
					}
					pendCount = c - lsc;
					pendTrans = true;
					break;
				}
				if (c == lsc)
				{
					pSrc += c;
					break;
				}
				if (c < lsc)
				{
					pSrc += c;
					lsc -= c;
					continue;
				}
				pSrc += lsc;
				pendCount = c - lsc;
				pendTrans = false;
				break;
			}

			LSCount = BlitLength;
			Unblitted = 0;

			for (;;)
			{
				INT32 c;
				bool trans;
				if (pendCount != 0 || pendTrans)
				{
					c = pendCount;
					trans = pendTrans;
					pendCount = 0;
					pendTrans = false;
				}
				else
				{
					if (LSCount == 0)
						break;
					UINT8 b = *pSrc++;
					trans = (b & 0x80) != 0;
					c = trans ? (b & 0x7F) : b;
				}

				if (trans)
				{
					if (c > LSCount)
						c = LSCount;
					LSCount -= c;
					pDst += c * 2;
					pZ += c * 2;
				}
				else
				{
					Unblitted = 0;
					if (c > LSCount)
					{
						Unblitted = c - LSCount;
						c = LSCount;
					}
					LSCount -= c;
					for (INT32 i = 0; i < c; i++)
					{
						UINT16 z = *(UINT16 *)pZ;
						if (z < usZValue)
						{
							*(UINT16 *)pZ = usZValue;
							UINT8 px = *pSrc;
							if (px != 254)
								*(UINT16 *)pDst = p16BPPPalette[px];
							else if (!fIgnoreShadows)
								*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
						}
						pSrc++;
						pDst += 2;
						pZ += 2;
					}
					pSrc += Unblitted;
				}
			}

			while (*pSrc++ != 0)
				;

			if (--BlitHeight == 0)
				break;
			pDst += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination. Pixels with a value of
	254 are shaded instead of blitted.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZClipAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if (clipregion == NULL)
	{
		ClipX1 = ClippingRect.iLeft;
		ClipY1 = ClippingRect.iTop;
		ClipX2 = ClippingRect.iRight;
		ClipY2 = ClippingRect.iBottom;
	}
	else
	{
		ClipX1 = clipregion->iLeft;
		ClipY1 = clipregion->iTop;
		ClipX2 = clipregion->iRight;
		ClipY2 = clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip = __min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip = __min(max(ClipX2, (iTempX + (INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip = __min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip = __min(__max(ClipY2, (iTempY + (INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength = ((INT32)usWidth - LeftSkip - RightSkip);
	BlitHeight = ((INT32)usHeight - TopSkip - BottomSkip);

	// check if whole thing is clipped
	if ((LeftSkip >= (INT32)usWidth) || (RightSkip >= (INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if ((TopSkip >= (INT32)usHeight) || (BottomSkip >= (INT32)usHeight))
		return(TRUE);

	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	LineSkip = (uiDestPitchBYTES - (BlitLength * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

		TopSkipLoop :										// Skips the number of lines clipped at the top

		mov		cl, [esi]
			inc		esi
			or cl, cl
			js		TopSkipLoop
			jz		TSEndLine

			add		esi, ecx

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		TopSkipLoop

			TSEndLine :
		dec		TopSkip
			jnz		TopSkipLoop

			LeftSkipSetup :

		mov		Unblitted, 0
			mov		eax, LeftSkip
			mov		LSCount, eax
			or eax, eax
			jz		BlitLineSetup

			LeftSkipLoop :

		mov		cl, [esi]
			inc		esi

			or cl, cl
			js		LSTrans

			cmp		ecx, LSCount
			je		LSSkip2								// if equal, skip whole, and start blit with new run
			jb		LSSkip1								// if less, skip whole thing

			add		esi, LSCount							// skip partial run, jump into normal loop for rest

			push	esi
			mov		esi, AlphaPtr
			add		esi, LSCount
			mov		AlphaPtr, esi
			pop		esi

			sub		ecx, LSCount
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitNonTransLoop

			LSSkip2 :
		add		esi, ecx							// skip whole run, and start blit with new run

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitLineSetup


			LSSkip1 :
		add		esi, ecx							// skip whole run, continue skipping

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			sub		LSCount, ecx
			jmp		LeftSkipLoop


			LSTrans :
		and		ecx, 07fH
			cmp		ecx, LSCount
			je		BlitLineSetup					// if equal, skip whole, and start blit with new run
			jb		LSTrans1							// if less, skip whole thing

			sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitTransparent


			LSTrans1 :
		sub		LSCount, ecx							// skip whole run, continue skipping
			jmp		LeftSkipLoop


			BlitLineSetup :									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0

			BlitDispatch :

			cmp		LSCount, 0							// Check to see if we're done blitting
			je		RightSkipLoop

			mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent

			BlitNonTransLoop :								// blit non-transparent pixels

		cmp		ecx, LSCount
			jbe		BNTrans1

			sub		ecx, LSCount
			mov		Unblitted, ecx
			mov		ecx, LSCount

			BNTrans1 :
		sub		LSCount, ecx

			BlitNTL1 :

		mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL2

			mov		ax, usZValue
			mov[ebx], ax

			xor		eax, eax

			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL3

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL2

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL2

			BlitNTL3 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL2 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL1

			//BlitLineEnd:
			add		esi, Unblitted

			push	esi
			mov		esi, AlphaPtr
			add		esi, Unblitted
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitDispatch

			BlitTransparent :											// skip transparent pixels

		and		ecx, 07fH
			cmp		ecx, LSCount
			jbe		BTrans1

			mov		ecx, LSCount

			BTrans1 :

		sub		LSCount, ecx
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			RightSkipLoop :												// skip along until we hit and end-of-line marker


	RSLoop1:
		mov		al, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or al, al
			jnz		RSLoop1

			dec		BlitHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip

			jmp		LeftSkipSetup


			BlitDone :
	}
#else
	{
		UINT8 *pS = SrcPtr;
		UINT8 *pD = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT8 *pA = AlphaPtr;
		UINT32 cnt;
		UINT32 b;

		if (TopSkip != 0)
		{
			for (;;)
			{
				b = *pS++;
				if (b & 0x80)
					continue;
				if (b == 0)
				{
					if (--TopSkip == 0)
						break;
					continue;
				}
				pS += b;
				pA += b;
			}
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			LSCount = LeftSkip;
			bool fGotoNonTrans = false;
			bool fGotoTrans = false;
			cnt = 0;

			if (LSCount != 0)
			{
				for (;;)
				{
					b = *pS++;
					if (b & 0x80)
					{
						cnt = b & 0x7F;
						if (cnt == (UINT32)LSCount)
							break; // BlitLineSetup
						if (cnt < (UINT32)LSCount)
						{
							LSCount -= cnt;
							continue;
						}
						cnt -= LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						fGotoTrans = true;
						break;
					}
					cnt = b;
					if (cnt == (UINT32)LSCount)
					{
						pS += cnt;
						pA += cnt;
						break; // BlitLineSetup
					}
					if (cnt < (UINT32)LSCount)
					{
						pS += cnt;
						pA += cnt;
						LSCount -= cnt;
						continue;
					}
					pS += LSCount;
					pA += LSCount;
					cnt -= LSCount;
					LSCount = BlitLength;
					Unblitted = 0;
					fGotoNonTrans = true;
					break;
				}
			}

			if (!fGotoNonTrans && !fGotoTrans)
			{
				LSCount = BlitLength;
				Unblitted = 0;
			}

			// BlitDispatch
			for (;;)
			{
				if (!fGotoNonTrans && !fGotoTrans)
				{
					if (LSCount == 0)
						break;
					b = *pS++;
					pA++;
					cnt = b & 0xFF;
					if (b & 0x80)
						fGotoTrans = true;
					else
						fGotoNonTrans = true;
				}

				if (fGotoNonTrans)
				{
					fGotoNonTrans = false;
					if (cnt > (UINT32)LSCount)
					{
						Unblitted = cnt - LSCount;
						cnt = LSCount;
					}
					LSCount -= cnt;

					UINT8 cl = (UINT8)cnt;
					do
					{
						UINT16 usZ = *(UINT16 *)pZ;
						if (usZ < usZValue)
						{
							*(UINT16 *)pZ = usZValue;
							UINT32 idx = *pS;
							if (idx == 254)
							{
								if (!fIgnoreShadows)
									*(UINT16 *)pD = ShadeTable[*(UINT16 *)pD];
							}
							else
							{
								UINT16 col = p16BPPPalette[idx];
								*(UINT16 *)pD = blendWithAlpha(col, *(UINT16 *)pD, *pA);
							}
						}
						pS++;
						pA++;
						pD += 2;
						pZ += 2;
					} while (--cl != 0);

					pS += Unblitted;
					pA += Unblitted;
				}
				else
				{
					fGotoTrans = false;
					cnt &= 0x7F;
					if (cnt > (UINT32)LSCount)
						cnt = LSCount;
					LSCount -= cnt;
					pD += cnt * 2;
					pZ += cnt * 2;
				}
			}

			// RightSkipLoop
			do
			{
				b = *pS++;
				pA++;
			} while ((b & 0xFF) != 0);

			if (--BlitHeight == 0)
				break;
			pD += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination. Pixels with a value of
	254 are shaded instead of blitted.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowClip(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:
		xor		eax, eax

		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL2

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
{
	const UINT8 *pSrc = SrcPtr;
	UINT16 *pDst = (UINT16 *)DestPtr;
	UINT32 uiRun;
	UINT8 ubCount;

	while (TopSkip != 0)
	{
		UINT8 b = *pSrc++;
		if (b & 0x80)
			continue;
		if (b == 0)
		{
			TopSkip--;
			continue;
		}
		pSrc += b;
	}

LeftSkipSetup:
	Unblitted = 0;
	LSCount = LeftSkip;
	if (LeftSkip == 0)
		goto BlitLineSetup;

LeftSkipLoop:
	uiRun = *pSrc++;
	if (uiRun & 0x80)
	{
		uiRun &= 0x7F;
		if (uiRun == (UINT32)LSCount)
			goto BlitLineSetup;
		if (uiRun < (UINT32)LSCount)
		{
			LSCount -= (INT32)uiRun;
			goto LeftSkipLoop;
		}
		uiRun -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitTransparent;
	}
	if (uiRun == (UINT32)LSCount)
	{
		pSrc += uiRun;
		goto BlitLineSetup;
	}
	if (uiRun < (UINT32)LSCount)
	{
		pSrc += uiRun;
		LSCount -= (INT32)uiRun;
		goto LeftSkipLoop;
	}
	pSrc += LSCount;
	uiRun -= LSCount;
	LSCount = BlitLength;
	Unblitted = 0;
	goto BlitNonTransLoop;

BlitLineSetup:
	LSCount = BlitLength;
	Unblitted = 0;

BlitDispatch:
	if (LSCount == 0)
		goto RightSkipLoop;
	uiRun = *pSrc++;
	if (uiRun & 0x80)
		goto BlitTransparent;

BlitNonTransLoop:
	if (uiRun > (UINT32)LSCount)
	{
		Unblitted = uiRun - LSCount;
		uiRun = LSCount;
	}
	LSCount -= (INT32)uiRun;
	ubCount = (UINT8)uiRun;
	do
	{
		UINT8 ubPix = *pSrc;
		if (ubPix != 254)
		{
			*pDst = p16BPPPalette[ubPix];
		}
		else if (!(UINT8)fIgnoreShadows)
		{
			*pDst = ShadeTable[*pDst];
		}
		pSrc++;
		pDst++;
	} while (--ubCount != 0);
	pSrc += Unblitted;
	goto BlitDispatch;

BlitTransparent:
	uiRun &= 0x7F;
	if (uiRun > (UINT32)LSCount)
		uiRun = LSCount;
	LSCount -= (INT32)uiRun;
	pDst += uiRun;
	goto BlitDispatch;

RightSkipLoop:
	while (*pSrc++ != 0)
		;
	BlitHeight--;
	if (BlitHeight == 0)
		goto BlitDone;
	pDst = (UINT16 *)((UINT8 *)pDst + LineSkip);
	goto LeftSkipSetup;

BlitDone:
	;
}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination. Pixels with a value of
	254 are shaded instead of blitted.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowClipAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if (clipregion == NULL)
	{
		ClipX1 = ClippingRect.iLeft;
		ClipY1 = ClippingRect.iTop;
		ClipX2 = ClippingRect.iRight;
		ClipY2 = ClippingRect.iBottom;
	}
	else
	{
		ClipX1 = clipregion->iLeft;
		ClipY1 = clipregion->iTop;
		ClipX2 = clipregion->iRight;
		ClipY2 = clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip = __min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip = __min(max(ClipX2, (iTempX + (INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip = __min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip = __min(__max(ClipY2, (iTempY + (INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength = ((INT32)usWidth - LeftSkip - RightSkip);
	BlitHeight = ((INT32)usHeight - TopSkip - BottomSkip);

	// check if whole thing is clipped
	if ((LeftSkip >= (INT32)usWidth) || (RightSkip >= (INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if ((TopSkip >= (INT32)usHeight) || (BottomSkip >= (INT32)usHeight))
		return(TRUE);

	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	LineSkip = (uiDestPitchBYTES - (BlitLength * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

		TopSkipLoop :										// Skips the number of lines clipped at the top

		mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		TopSkipLoop
			jz		TSEndLine

			add		esi, ecx

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		TopSkipLoop

			TSEndLine :
		dec		TopSkip
			jnz		TopSkipLoop

			LeftSkipSetup :

		mov		Unblitted, 0
			mov		eax, LeftSkip
			mov		LSCount, eax
			or eax, eax
			jz		BlitLineSetup

			LeftSkipLoop :

		mov		cl, [esi]
			inc		esi

			or cl, cl
			js		LSTrans

			cmp		ecx, LSCount
			je		LSSkip2								// if equal, skip whole, and start blit with new run
			jb		LSSkip1								// if less, skip whole thing

			add		esi, LSCount							// skip partial run, jump into normal loop for rest

			push	esi
			mov		esi, AlphaPtr
			add		esi, LSCount
			mov		AlphaPtr, esi
			pop		esi

			sub		ecx, LSCount
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitNonTransLoop

			LSSkip2 :
		add		esi, ecx							// skip whole run, and start blit with new run

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitLineSetup


			LSSkip1 :
		add		esi, ecx							// skip whole run, continue skipping

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			sub		LSCount, ecx
			jmp		LeftSkipLoop


			LSTrans :
		and		ecx, 07fH
			cmp		ecx, LSCount
			je		BlitLineSetup					// if equal, skip whole, and start blit with new run
			jb		LSTrans1							// if less, skip whole thing

			sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitTransparent


			LSTrans1 :
		sub		LSCount, ecx							// skip whole run, continue skipping
			jmp		LeftSkipLoop


			BlitLineSetup :									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0

			BlitDispatch :

			cmp		LSCount, 0							// Check to see if we're done blitting
			je		RightSkipLoop

			mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent

			BlitNonTransLoop :								// blit non-transparent pixels

		cmp		ecx, LSCount
			jbe		BNTrans1

			sub		ecx, LSCount
			mov		Unblitted, ecx
			mov		ecx, LSCount

			BNTrans1 :
		sub		LSCount, ecx

			BlitNTL1 :
		xor		eax, eax

			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL3

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL2

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL2

			BlitNTL3 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL2 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			dec		cl
			jnz		BlitNTL1

			//BlitLineEnd:
			add		esi, Unblitted

			push	esi
			mov		esi, AlphaPtr
			add		esi, Unblitted
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitDispatch

			BlitTransparent :											// skip transparent pixels

		and		ecx, 07fH
			cmp		ecx, LSCount
			jbe		BTrans1

			mov		ecx, LSCount

			BTrans1 :

		sub		LSCount, ecx
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			jmp		BlitDispatch


			RightSkipLoop :												// skip along until we hit and end-of-line marker


	RSLoop1:
		mov		al, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or al, al
			jnz		RSLoop1

			dec		BlitHeight
			jz		BlitDone
			add		edi, LineSkip

			jmp		LeftSkipSetup


			BlitDone :
	}
#else
	{
		UINT8 *esi = SrcPtr;
		UINT8 *edi = DestPtr;
		UINT8 *alp = AlphaPtr;
		UINT32 ecx = 0;

		if (TopSkip != 0)
		{
			for (;;)
			{
				ecx = *esi++;
				alp++;
				if (ecx & 0x80) continue;
				if (ecx == 0)
				{
					if (--TopSkip == 0) break;
					continue;
				}
				esi += ecx;
				alp += ecx;
			}
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			LSCount = LeftSkip;
			bool fNonTrans = false;
			bool fTrans = false;
			bool fLineSetup = (LeftSkip == 0);

			while (!fLineSetup)
			{
				ecx = *esi++;
				if (ecx & 0x80)
				{
					ecx &= 0x7F;
					if ((INT32)ecx == LSCount) { fLineSetup = true; }
					else if ((UINT32)ecx < (UINT32)LSCount) { LSCount -= ecx; }
					else
					{
						ecx -= LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						fTrans = true;
						break;
					}
				}
				else
				{
					if ((INT32)ecx == LSCount)
					{
						esi += ecx;
						alp += ecx;
						fLineSetup = true;
					}
					else if ((UINT32)ecx < (UINT32)LSCount)
					{
						esi += ecx;
						alp += ecx;
						LSCount -= ecx;
					}
					else
					{
						esi += LSCount;
						alp += LSCount;
						ecx -= LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						fNonTrans = true;
						break;
					}
				}
			}

			if (fLineSetup)
			{
				LSCount = BlitLength;
				Unblitted = 0;
			}

			// BlitDispatch
			for (;;)
			{
				if (!fNonTrans && !fTrans)
				{
					if (LSCount == 0) break;
					ecx = *esi++;
					alp++;
					if (ecx & 0x80) fTrans = true;
					else fNonTrans = true;
				}

				if (fNonTrans)
				{
					fNonTrans = false;
					if ((UINT32)ecx > (UINT32)LSCount)
					{
						Unblitted = ecx - LSCount;
						ecx = LSCount;
					}
					LSCount -= ecx;
					UINT8 cl = (UINT8)ecx;
					do
					{
						UINT32 px = *esi;
						if (px == 254)
						{
							if (!fIgnoreShadows)
							{
								UINT16 old = *(UINT16 *)edi;
								*(UINT16 *)edi = ShadeTable[old];
							}
						}
						else
						{
							UINT16 newpx = p16BPPPalette[px];
							*(UINT16 *)edi = blendWithAlpha(newpx, *(UINT16 *)edi, *alp);
						}
						esi++;
						alp++;
						edi += 2;
					} while (--cl != 0);
					esi += Unblitted;
					alp += Unblitted;
				}
				else
				{
					fTrans = false;
					ecx &= 0x7F;
					if ((UINT32)ecx > (UINT32)LSCount) ecx = LSCount;
					LSCount -= ecx;
					edi += ecx * 2;
				}
			}

			// RightSkipLoop
			UINT8 b;
			do
			{
				b = *esi++;
				alp++;
			} while (b != 0);

			if (--BlitHeight == 0) break;
			edi += LineSkip;
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the
	destination. Pixels with a value of	254 are shaded instead of blitted. The Z buffer is
	NOT updated.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBClip(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows) 
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		xor		eax, eax

		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL2

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *src = SrcPtr;
		UINT8 *dst = DestPtr;
		UINT8 *zp = ZPtr;
		INT32 topSkip = TopSkip;

		while (topSkip != 0)
		{
			UINT8 b = *src++;
			if (b & 0x80) continue;
			if (b == 0) { topSkip--; continue; }
			src += b;
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			LSCount = LeftSkip;
			bool inBlit = true;		// false: handled by left skip jumping into a run
			UINT32 runLen = 0;
			int jump = 0;			// 0 = BlitLineSetup, 1 = non-trans run pending, 2 = trans run pending

			if (LeftSkip != 0)
			{
				for (;;)
				{
					UINT32 c = *src++;
					if (c & 0x80)
					{
						c &= 0x7f;
						if (c == (UINT32)LSCount) { jump = 0; break; }
						if (c < (UINT32)LSCount) { LSCount -= c; continue; }
						runLen = c - LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						jump = 2;
						break;
					}
					if (c == (UINT32)LSCount) { src += c; jump = 0; break; }
					if (c < (UINT32)LSCount) { src += c; LSCount -= c; continue; }
					src += LSCount;
					runLen = c - LSCount;
					LSCount = BlitLength;
					Unblitted = 0;
					jump = 1;
					break;
				}
			}
			(void)inBlit;

			if (jump == 0)
			{
				LSCount = BlitLength;
				Unblitted = 0;
			}

			for (;;)
			{
				if (jump == 0)
				{
					if (LSCount == 0) break;
					UINT32 c = *src++;
					if (c & 0x80) { runLen = c; jump = 2; }
					else { runLen = c; jump = 1; }
				}

				if (jump == 2)
				{
					UINT32 c = runLen & 0x7f;
					if (c > (UINT32)LSCount) c = LSCount;
					LSCount -= c;
					dst += c * 2;
					zp += c * 2;
					jump = 0;
					continue;
				}

				// non-transparent run
				UINT32 c = runLen;
				if (c > (UINT32)LSCount)
				{
					Unblitted = c - LSCount;
					c = LSCount;
				}
				LSCount -= c;
				for (; c != 0; c--)
				{
					UINT16 z = *(UINT16 *)zp;
					if (z <= usZValue)
					{
						UINT32 idx = *src;
						if (idx != 254)
						{
							*(UINT16 *)dst = p16BPPPalette[idx];
						}
						else if (z < usZValue && fIgnoreShadows == 0)
						{
							UINT16 *d = (UINT16 *)dst;
							*d = ShadeTable[*d];
						}
					}
					src++;
					dst += 2;
					zp += 2;
				}
				src += Unblitted;
				jump = 0;
			}

			// RightSkipLoop
			while (*src++ != 0) {}

			if (--BlitHeight == 0) break;
			dst += LineSkip;
			zp += LineSkip;
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the
	destination. Pixels with a value of	254 are shaded instead of blitted. The Z buffer is
	NOT updated.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBClipAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if (clipregion == NULL)
	{
		ClipX1 = ClippingRect.iLeft;
		ClipY1 = ClippingRect.iTop;
		ClipX2 = ClippingRect.iRight;
		ClipY2 = ClippingRect.iBottom;
	}
	else
	{
		ClipX1 = clipregion->iLeft;
		ClipY1 = clipregion->iTop;
		ClipX2 = clipregion->iRight;
		ClipY2 = clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip = __min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip = __min(max(ClipX2, (iTempX + (INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip = __min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip = __min(__max(ClipY2, (iTempY + (INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength = ((INT32)usWidth - LeftSkip - RightSkip);
	BlitHeight = ((INT32)usHeight - TopSkip - BottomSkip);

	// check if whole thing is clipped
	if ((LeftSkip >= (INT32)usWidth) || (RightSkip >= (INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if ((TopSkip >= (INT32)usHeight) || (BottomSkip >= (INT32)usHeight))
		return(TRUE);

	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	LineSkip = (uiDestPitchBYTES - (BlitLength * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

		TopSkipLoop :										// Skips the number of lines clipped at the top

		mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		TopSkipLoop
			jz		TSEndLine

			add		esi, ecx

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		TopSkipLoop

			TSEndLine :
		dec		TopSkip
			jnz		TopSkipLoop

			LeftSkipSetup :

		mov		Unblitted, 0
			mov		eax, LeftSkip
			mov		LSCount, eax
			or eax, eax
			jz		BlitLineSetup

			LeftSkipLoop :

		mov		cl, [esi]

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			inc		esi

			or cl, cl
			js		LSTrans

			cmp		ecx, LSCount
			je		LSSkip2								// if equal, skip whole, and start blit with new run
			jb		LSSkip1								// if less, skip whole thing

			add		esi, LSCount							// skip partial run, jump into normal loop for rest

			push	esi
			mov		esi, AlphaPtr
			add		esi, LSCount
			mov		AlphaPtr, esi
			pop		esi

			sub		ecx, LSCount
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitNonTransLoop

			LSSkip2 :
		add		esi, ecx							// skip whole run, and start blit with new run

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitLineSetup


			LSSkip1 :
		add		esi, ecx							// skip whole run, continue skipping

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			sub		LSCount, ecx
			jmp		LeftSkipLoop


			LSTrans :
		and		ecx, 07fH
			cmp		ecx, LSCount
			je		BlitLineSetup					// if equal, skip whole, and start blit with new run
			jb		LSTrans1							// if less, skip whole thing

			sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitTransparent


			LSTrans1 :
		sub		LSCount, ecx							// skip whole run, continue skipping
			jmp		LeftSkipLoop


			BlitLineSetup :									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0

			BlitDispatch :

			cmp		LSCount, 0							// Check to see if we're done blitting
			je		RightSkipLoop

			mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent

			BlitNonTransLoop :								// blit non-transparent pixels

		cmp		ecx, LSCount
			jbe		BNTrans1

			sub		ecx, LSCount
			mov		Unblitted, ecx
			mov		ecx, LSCount

			BNTrans1 :
		sub		LSCount, ecx

			BlitNTL1 :

		mov		ax, [ebx]
			cmp		ax, usZValue
			ja		BlitNTL2

			xor		eax, eax

			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL3

			mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL2

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL2

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL2

			BlitNTL3 :
		mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL2 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL1

			//BlitLineEnd:
			add		esi, Unblitted

			push	esi
			mov		esi, AlphaPtr
			add		esi, Unblitted
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitDispatch

			BlitTransparent :											// skip transparent pixels

		and		ecx, 07fH
			cmp		ecx, LSCount
			jbe		BTrans1

			mov		ecx, LSCount

			BTrans1 :

		sub		LSCount, ecx
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			RightSkipLoop :												// skip along until we hit and end-of-line marker


	RSLoop1:
		mov		al, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or al, al
			jnz		RSLoop1

			dec		BlitHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip

			jmp		LeftSkipSetup


			BlitDone :
	}
#else
	{
		const UINT8 *s = SrcPtr;
		const UINT8 *al = AlphaPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 c = 0;

		if (TopSkip != 0)
		{
			for (;;)
			{
				c = *s++;
				al++;
				if (c & 0x80)
					continue;
				if (c == 0)
				{
					if (--TopSkip != 0)
						continue;
					break;
				}
				s += c;
				al += c;
			}
		}

	LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LSCount == 0)
			goto BlitLineSetup;

	LeftSkipLoop:
		c = *s++;
		al++;
		if (c & 0x80)
		{
			c &= 0x7f;
			if ((UINT32)LSCount == c)
				goto BlitLineSetup;
			if (c < (UINT32)LSCount)
			{
				LSCount -= c;
				goto LeftSkipLoop;
			}
			c -= LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitTransparent;
		}
		if (c == (UINT32)LSCount)
		{
			s += c;
			al += c;
			goto BlitLineSetup;
		}
		if (c < (UINT32)LSCount)
		{
			s += c;
			al += c;
			LSCount -= c;
			goto LeftSkipLoop;
		}
		s += LSCount;
		al += LSCount;
		c -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

	BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

	BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;
		c = *s++;
		al++;
		if (c & 0x80)
			goto BlitTransparent;

	BlitNonTransLoop:
		if (c > (UINT32)LSCount)
		{
			Unblitted = c - LSCount;
			c = LSCount;
		}
		LSCount -= c;
		for (UINT8 cnt = (UINT8)c; cnt != 0; cnt--)
		{
			UINT16 zv = *(UINT16 *)z;
			if (zv <= usZValue)
			{
				UINT8 pix = *s;
				if (pix == 254)
				{
					if (zv < usZValue && !fIgnoreShadows)
						*(UINT16 *)d = ShadeTable[*(UINT16 *)d];
				}
				else
				{
					*(UINT16 *)d = blendWithAlpha(p16BPPPalette[pix], *(UINT16 *)d, *al);
				}
			}
			s++;
			al++;
			d += 2;
			z += 2;
		}
		s += Unblitted;
		al += Unblitted;
		goto BlitDispatch;

	BlitTransparent:
		c &= 0x7f;
		if (c > (UINT32)LSCount)
			c = LSCount;
		LSCount -= c;
		d += c * 2;
		z += c * 2;
		goto BlitDispatch;

	RightSkipLoop:
		{
			UINT8 b;
			do
			{
				b = *s++;
				al++;
			} while (b != 0);
		}
		if (--BlitHeight == 0)
			goto BlitDone;
		d += LineSkip;
		z += LineSkip;
		goto LeftSkipSetup;

	BlitDone:;
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the
	destination. Pixels with a value of	254 are shaded instead of blitted. The Z buffer is
	NOT updated.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBObscuredClip(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted, uiLineFlag;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:

		xor		uiLineFlag, 1
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitPixellate

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		al, fIgnoreShadows
		cmp		al, 0
		jne		BlitNTL2

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL2

BlitPixellate:

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		je		BlitNTL2

		test	uiLineFlag, 1
		jz		BlitNTL9

		test	edi, 2
		jz		BlitNTL2
		jmp		BlitNTL3

BlitNTL9:
		test	edi, 2
		jnz		BlitNTL2


BlitNTL3:

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		xor		uiLineFlag, 1
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 uiRun = 0;
		UINT8 ubCnt;

		if (TopSkip != 0)
		{
			for (;;)
			{
				UINT8 b = *pSrc++;
				if (b & 0x80)
					continue;
				if (b == 0)
				{
					uiLineFlag ^= 1;
					if (--TopSkip == 0)
						break;
					continue;
				}
				pSrc += b;
			}
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0)
			goto BlitLineSetup;

LeftSkipLoop:
		{
			UINT8 b = *pSrc++;
			uiRun = b;
			if (b & 0x80)
			{
				uiRun = b & 0x7F;
				if (uiRun == (UINT32)LSCount)
					goto BlitLineSetup;
				if (uiRun < (UINT32)LSCount)
				{
					LSCount -= (INT32)uiRun;
					goto LeftSkipLoop;
				}
				uiRun -= (UINT32)LSCount;
				LSCount = BlitLength;
				Unblitted = 0;
				goto BlitTransparent;
			}
			if (uiRun == (UINT32)LSCount)
			{
				pSrc += uiRun;
				goto BlitLineSetup;
			}
			if (uiRun < (UINT32)LSCount)
			{
				pSrc += uiRun;
				LSCount -= (INT32)uiRun;
				goto LeftSkipLoop;
			}
			pSrc += LSCount;
			uiRun -= (UINT32)LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitNonTransLoop;
		}

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;
		{
			UINT8 b = *pSrc++;
			uiRun = b;
			if (b & 0x80)
				goto BlitTransparent;
		}

BlitNonTransLoop:
		if (uiRun > (UINT32)LSCount)
		{
			Unblitted = uiRun - (UINT32)LSCount;
			uiRun = (UINT32)LSCount;
		}
		LSCount -= (INT32)uiRun;
		ubCnt = (UINT8)uiRun;

		do
		{
			UINT16 usZ = *(UINT16 *)pZ;
			UINT8 ubSrc = *pSrc;
			bool fDraw = false;

			if (usZ > usZValue)
			{
				if (ubSrc != 254)
				{
					if (uiLineFlag & 1)
						fDraw = (((uintptr_t)pDst & 2) != 0);
					else
						fDraw = (((uintptr_t)pDst & 2) == 0);
				}
			}
			else if (ubSrc != 254)
			{
				fDraw = true;
			}
			else if (usZ < usZValue && !fIgnoreShadows)
			{
				*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
			}

			if (fDraw)
				*(UINT16 *)pDst = p16BPPPalette[ubSrc];

			pSrc++;
			pDst += 2;
			pZ += 2;
		} while (--ubCnt != 0);

		pSrc += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		uiRun &= 0x7F;
		if (uiRun > (UINT32)LSCount)
			uiRun = (UINT32)LSCount;
		LSCount -= (INT32)uiRun;
		pDst += uiRun * 2;
		pZ += uiRun * 2;
		goto BlitDispatch;

RightSkipLoop:
		while (*pSrc++ != 0)
			;
		uiLineFlag ^= 1;
		if (--BlitHeight == 0)
			goto BlitDone;
		pDst += LineSkip;
		pZ += LineSkip;
		goto LeftSkipSetup;

BlitDone:;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the
	destination. Pixels with a value of	254 are shaded instead of blitted. The Z buffer is
	NOT updated.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowZNBObscuredClipAlpha(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, HVOBJECT hAlphaVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette, BOOLEAN fIgnoreShadows)
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted, uiLineFlag;
	UINT8	*SrcPtr, *DestPtr, *ZPtr, *AlphaPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert(hSrcVObject != NULL);
	Assert(hAlphaVObject != NULL);
	Assert(pBuffer != NULL);

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight = (UINT32)pTrav->usHeight;
	usWidth = (UINT32)pTrav->usWidth;
	uiOffset = pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if (clipregion == NULL)
	{
		ClipX1 = ClippingRect.iLeft;
		ClipY1 = ClippingRect.iTop;
		ClipX2 = ClippingRect.iRight;
		ClipY2 = ClippingRect.iBottom;
	}
	else
	{
		ClipX1 = clipregion->iLeft;
		ClipY1 = clipregion->iTop;
		ClipX2 = clipregion->iRight;
		ClipY2 = clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip = __min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip = __min(max(ClipX2, (iTempX + (INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip = __min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip = __min(__max(ClipY2, (iTempY + (INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength = ((INT32)usWidth - LeftSkip - RightSkip);
	BlitHeight = ((INT32)usHeight - TopSkip - BottomSkip);

	// check if whole thing is clipped
	if ((LeftSkip >= (INT32)usWidth) || (RightSkip >= (INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if ((TopSkip >= (INT32)usHeight) || (BottomSkip >= (INT32)usHeight))
		return(TRUE);

	SrcPtr = (UINT8 *)hSrcVObject->pPixData + uiOffset;
	AlphaPtr = (UINT8 *)hAlphaVObject->pPixData + (hAlphaVObject->pETRLEObject[usIndex]).uiDataOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY + TopSkip)) + ((iTempX + LeftSkip) * 2);
	LineSkip = (uiDestPitchBYTES - (BlitLength * 2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

		TopSkipLoop :										// Skips the number of lines clipped at the top

		mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		TopSkipLoop
			jz		TSEndLine

			add		esi, ecx

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		TopSkipLoop

			TSEndLine :

		xor		uiLineFlag, 1
			dec		TopSkip
			jnz		TopSkipLoop

			LeftSkipSetup :

		mov		Unblitted, 0
			mov		eax, LeftSkip
			mov		LSCount, eax
			or eax, eax
			jz		BlitLineSetup

			LeftSkipLoop :

		mov		cl, [esi]
			inc		esi

			or cl, cl
			js		LSTrans

			cmp		ecx, LSCount
			je		LSSkip2								// if equal, skip whole, and start blit with new run
			jb		LSSkip1								// if less, skip whole thing

			add		esi, LSCount							// skip partial run, jump into normal loop for rest

			push	esi
			mov		esi, AlphaPtr
			add		esi, LSCount
			mov		AlphaPtr, esi
			pop		esi

			sub		ecx, LSCount
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitNonTransLoop

			LSSkip2 :
		add		esi, ecx							// skip whole run, and start blit with new run

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitLineSetup


			LSSkip1 :
		add		esi, ecx							// skip whole run, continue skipping

			push	esi
			mov		esi, AlphaPtr
			add		esi, ecx
			mov		AlphaPtr, esi
			pop		esi

			sub		LSCount, ecx
			jmp		LeftSkipLoop


			LSTrans :
		and		ecx, 07fH
			cmp		ecx, LSCount
			je		BlitLineSetup					// if equal, skip whole, and start blit with new run
			jb		LSTrans1							// if less, skip whole thing

			sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
			mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0
			jmp		BlitTransparent


			LSTrans1 :
		sub		LSCount, ecx							// skip whole run, continue skipping
			jmp		LeftSkipLoop


			BlitLineSetup :									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
			mov		LSCount, eax
			mov		Unblitted, 0

			BlitDispatch :

			cmp		LSCount, 0							// Check to see if we're done blitting
			je		RightSkipLoop

			mov		cl, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or cl, cl
			js		BlitTransparent

			BlitNonTransLoop :								// blit non-transparent pixels

		cmp		ecx, LSCount
			jbe		BNTrans1

			sub		ecx, LSCount
			mov		Unblitted, ecx
			mov		ecx, LSCount

			BNTrans1 :
		sub		LSCount, ecx

			BlitNTL1 :

		mov		ax, [ebx]
			cmp		ax, usZValue
			ja		BlitPixellate

			xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			jne		BlitNTL3

			mov		ax, [ebx]
			cmp		ax, usZValue
			jae		BlitNTL2

			mov		al, fIgnoreShadows
			cmp		al, 0
			jne		BlitNTL2

			mov		ax, [edi]
			mov		ax, ShadeTable[eax * 2]
			mov[edi], ax
			jmp		BlitNTL2

			BlitPixellate :

		xor		eax, eax
			mov		al, [esi]
			cmp		al, 254
			je		BlitNTL2

			test	uiLineFlag, 1
			jz		BlitNTL9

			test	edi, 2
			jz		BlitNTL2
			jmp		BlitNTL3

			BlitNTL9 :
		test	edi, 2
			jnz		BlitNTL2


			BlitNTL3 :

		xor		eax, eax
			mov		al, [esi]
			mov		ax, [edx + eax * 2]

			push	edx
			push	ecx
			push	ebx
			push	esi
			mov		esi, AlphaPtr
			xor		ebx, ebx
			mov		bl, [esi]
			pop		esi
			push	ebx
			push[edi]
			push	eax
			call    blendWithAlpha
			add     esp, 12
			pop		ebx
			pop		ecx
			pop		edx

			mov[edi], ax

			BlitNTL2 :
		inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			add		edi, 2
			add		ebx, 2
			dec		cl
			jnz		BlitNTL1

			//BlitLineEnd:
			add		esi, Unblitted

			push	esi
			mov		esi, AlphaPtr
			add		esi, Unblitted
			mov		AlphaPtr, esi
			pop		esi

			jmp		BlitDispatch

			BlitTransparent :											// skip transparent pixels

		and		ecx, 07fH
			cmp		ecx, LSCount
			jbe		BTrans1

			mov		ecx, LSCount

			BTrans1 :

		sub		LSCount, ecx
			//		shl		ecx, 1
			add	ecx, ecx
			add		edi, ecx
			add		ebx, ecx
			jmp		BlitDispatch


			RightSkipLoop :												// skip along until we hit and end-of-line marker


	RSLoop1:
		mov		al, [esi]
			inc		esi

			push	esi
			mov		esi, AlphaPtr
			inc		esi
			mov		AlphaPtr, esi
			pop		esi

			or al, al
			jnz		RSLoop1

			xor		uiLineFlag, 1
			dec		BlitHeight
			jz		BlitDone
			add		edi, LineSkip
			add		ebx, LineSkip

			jmp		LeftSkipSetup


			BlitDone :
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT8 *pAlpha = AlphaPtr;
		UINT32 uiCnt = 0;
		UINT32 uiByte;
		UINT32 uiPix;
		UINT16 usZ;

		if (TopSkip != 0)
		{
			for (;;)
			{
				uiByte = *pSrc++;
				pAlpha++;
				if (uiByte & 0x80)
					continue;
				if (uiByte == 0)
				{
					uiLineFlag ^= 1;
					if (--TopSkip == 0)
						break;
					continue;
				}
				pSrc += uiByte;
				pAlpha += uiByte;
			}
		}

	LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LSCount == 0)
			goto BlitLineSetup;

	LeftSkipLoop:
		uiByte = *pSrc++;
		if (uiByte & 0x80)
		{
			uiCnt = uiByte & 0x7f;
			if (uiCnt == (UINT32)LSCount)
				goto BlitLineSetup;
			if (uiCnt < (UINT32)LSCount)
			{
				LSCount -= uiCnt;
				goto LeftSkipLoop;
			}
			uiCnt -= LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitTransparent;
		}
		uiCnt = uiByte;
		if (uiCnt == (UINT32)LSCount)
		{
			pSrc += uiCnt;
			pAlpha += uiCnt;
			goto BlitLineSetup;
		}
		if (uiCnt < (UINT32)LSCount)
		{
			pSrc += uiCnt;
			pAlpha += uiCnt;
			LSCount -= uiCnt;
			goto LeftSkipLoop;
		}
		pSrc += LSCount;
		pAlpha += LSCount;
		uiCnt -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

	BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

	BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;

		uiByte = *pSrc++;
		pAlpha++;
		if (uiByte & 0x80)
		{
			uiCnt = uiByte;
			goto BlitTransparent;
		}
		uiCnt = uiByte;

	BlitNonTransLoop:
		if (uiCnt > (UINT32)LSCount)
		{
			Unblitted = uiCnt - LSCount;
			uiCnt = LSCount;
		}
		LSCount -= uiCnt;

		{
			UINT8 ucLeft = (UINT8)uiCnt;
			do
			{
				usZ = *(UINT16 *)pZ;
				uiPix = *pSrc;
				bool fDraw = false;

				if (usZ > usZValue)
				{
					if (uiPix != 254)
					{
						if (uiLineFlag & 1)
							fDraw = (((uintptr_t)pDst & 2) != 0);
						else
							fDraw = (((uintptr_t)pDst & 2) == 0);
					}
				}
				else if (uiPix != 254)
				{
					fDraw = true;
				}
				else if (usZ < usZValue && !fIgnoreShadows)
				{
					*(UINT16 *)pDst = ShadeTable[*(UINT16 *)pDst];
				}

				if (fDraw)
				{
					*(UINT16 *)pDst = blendWithAlpha(p16BPPPalette[uiPix], *(UINT16 *)pDst, *pAlpha);
				}

				pSrc++;
				pAlpha++;
				pDst += 2;
				pZ += 2;
			} while (--ucLeft != 0);
		}

		pSrc += Unblitted;
		pAlpha += Unblitted;
		goto BlitDispatch;

	BlitTransparent:
		uiCnt &= 0x7f;
		if (uiCnt > (UINT32)LSCount)
			uiCnt = LSCount;
		LSCount -= uiCnt;
		pDst += uiCnt * 2;
		pZ += uiCnt * 2;
		goto BlitDispatch;

	RightSkipLoop:
		do
		{
			uiByte = *pSrc++;
			pAlpha++;
		} while (uiByte != 0);

		uiLineFlag ^= 1;
		if (--BlitHeight == 0)
			goto BlitDone;
		pDst += LineSkip;
		pZ += LineSkip;
		goto LeftSkipSetup;

	BlitDone:;
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below OR EQUAL! that of the current pixel, it is written on.
	The Z-buffer is 16 bit, and	must be the same dimensions (including Pitch) as the
	destination. Pixels with a value of	254 are shaded instead of blitted. The Z buffer is
	NOT updated.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransShadowBelowOrEqualZNBClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 *p16BPPPalette )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		xor		eax, eax

		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
{
	const UINT8 *s = SrcPtr;
	UINT8 *d = DestPtr;
	UINT8 *z = ZPtr;
	UINT32 uiSkipRows = (UINT32)TopSkip;

	// skip clipped top lines
	while (uiSkipRows != 0)
	{
		UINT8 b = *s++;
		if (b & 0x80) continue;
		if (b == 0) { uiSkipRows--; continue; }
		s += b;
	}

	for (;;)
	{
		UINT32 uiLS = (UINT32)LeftSkip;
		UINT32 uiBL = (UINT32)BlitLength;
		UINT32 uiUnblit = 0;
		int pendType = 0; // 0 none, 1 transparent run, 2 opaque run
		UINT32 pendN = 0;

		if (uiLS != 0)
		{
			for (;;)
			{
				UINT8 b = *s++;
				if (b & 0x80)
				{
					UINT32 n = b & 0x7f;
					if (n == uiLS) break;
					if (n < uiLS) { uiLS -= n; continue; }
					pendType = 1; pendN = n - uiLS; break;
				}
				else
				{
					UINT32 n = b;
					if (n == uiLS) { s += n; break; }
					if (n < uiLS) { s += n; uiLS -= n; continue; }
					s += uiLS;
					pendType = 2; pendN = n - uiLS; break;
				}
			}
		}
		uiLS = uiBL;

		for (;;)
		{
			UINT32 n;
			int type;
			if (pendType != 0)
			{
				type = pendType; n = pendN; pendType = 0;
			}
			else
			{
				if (uiLS == 0) break;
				UINT8 b = *s++;
				if (b & 0x80) { type = 1; n = b & 0x7f; }
				else { type = 2; n = b; }
			}

			if (type == 1)
			{
				if (n > uiLS) n = uiLS;
				uiLS -= n;
				d += n * 2;
				z += n * 2;
			}
			else
			{
				if (n > uiLS) { uiUnblit = n - uiLS; n = uiLS; }
				uiLS -= n;
				for (; n != 0; n--)
				{
					UINT16 usZ = *(UINT16 *)z;
					if (usZ <= usZValue)
					{
						UINT8 px = *s;
						if (px == 254)
						{
							if (usZ < usZValue)
								*(UINT16 *)d = ShadeTable[*(UINT16 *)d];
						}
						else
						{
							*(UINT16 *)d = p16BPPPalette[px];
						}
					}
					s++;
					d += 2;
					z += 2;
				}
				s += uiUnblit;
			}
		}

		// skip to end-of-line marker
		while (*s++ != 0) {}

		if (--BlitHeight == 0) break;
		d += LineSkip;
		z += LineSkip;
	}
}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadowZ

	Creates a shadow using a brush, but modifies the destination buffer only if the current
	Z level is equal to higher than what's in the Z buffer at that pixel location. It
	updates the Z buffer with the new Z level.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadowZ( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		xor		eax, eax
		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax
		mov		ax, usZValue
		mov		[ebx], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;

		for (;;)
		{
			UINT8 b = *s++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				d += LineSkip;
				z += LineSkip;
			}
			else if (b & 0x80)
			{
				UINT32 skip = (UINT32)(b & 0x7F) * 2;
				d += skip;
				z += skip;
			}
			else
			{
				do
				{
					if (*(UINT16 *)z < usZValue)
					{
						*(UINT16 *)d = ShadeTable[*(UINT16 *)d];
						*(UINT16 *)z = usZValue;
					}
					s++;
					d += 2;
					z += 2;
				} while (--b);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadowZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadowZClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT16 *pDst = (UINT16 *)DestPtr;
		UINT16 *pZ = (UINT16 *)ZPtr;
		UINT32 ecx = 0;
		UINT32 uiLS;
		UINT32 uiUnblitted;

		if (TopSkip != 0)
		{
			for (;;)
			{
				UINT8 b = *pSrc++;
				if (b & 0x80) continue;
				if (b == 0)
				{
					if (--TopSkip == 0) break;
					continue;
				}
				pSrc += b;
			}
		}

LeftSkipSetup:
		uiUnblitted = 0;
		uiLS = (UINT32)LeftSkip;
		if (uiLS == 0) goto BlitLineSetup;

LeftSkipLoop:
		ecx = *pSrc++;
		if (ecx & 0x80)
		{
			ecx &= 0x7F;
			if (ecx == uiLS) goto BlitLineSetup;
			if (ecx < uiLS)
			{
				uiLS -= ecx;
				goto LeftSkipLoop;
			}
			ecx -= uiLS;
			uiLS = (UINT32)BlitLength;
			uiUnblitted = 0;
			goto BlitTransparent;
		}
		if (ecx == uiLS)
		{
			pSrc += ecx;
			goto BlitLineSetup;
		}
		if (ecx < uiLS)
		{
			pSrc += ecx;
			uiLS -= ecx;
			goto LeftSkipLoop;
		}
		pSrc += uiLS;
		ecx -= uiLS;
		uiLS = (UINT32)BlitLength;
		uiUnblitted = 0;
		goto BlitNonTransLoop;

BlitLineSetup:
		uiLS = (UINT32)BlitLength;
		uiUnblitted = 0;

BlitDispatch:
		if (uiLS == 0) goto RightSkipLoop;
		ecx = *pSrc++;
		if (ecx & 0x80) goto BlitTransparent;

BlitNonTransLoop:
		if (ecx > uiLS)
		{
			uiUnblitted = ecx - uiLS;
			ecx = uiLS;
		}
		uiLS -= ecx;
		{
			UINT8 cnt = (UINT8)ecx;
			do
			{
				if (*pZ < usZValue)
				{
					*pZ = usZValue;
					*pDst = ShadeTable[*pDst];
				}
				pSrc++;
				pDst++;
				pZ++;
			} while (--cnt != 0);
		}
		pSrc += uiUnblitted;
		goto BlitDispatch;

BlitTransparent:
		ecx &= 0x7F;
		if (ecx > uiLS) ecx = uiLS;
		uiLS -= ecx;
		pDst += ecx;
		pZ += ecx;
		goto BlitDispatch;

RightSkipLoop:
		while (*pSrc++ != 0) {}
		if (--BlitHeight == 0) goto BlitDone;
		pDst = (UINT16 *)((UINT8 *)pDst + LineSkip);
		pZ = (UINT16 *)((UINT8 *)pZ + LineSkip);
		goto LeftSkipSetup;

BlitDone:;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadowZNB

	Creates a shadow using a brush, but modifies the destination buffer only if the current
	Z level is equal to higher than what's in the Z buffer at that pixel location. It does
	NOT update the Z buffer with the new Z value.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadowZNB( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		xor		eax, eax
		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					if (*(UINT16 *)pZ < usZValue)
					{
						UINT16 d = *(UINT16 *)pDst;
						*(UINT16 *)pDst = ShadeTable[d];
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadowZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, the Z value is
	not updated,	for any non-transparent pixels. The Z-buffer is 16 bit, and	must be the
	same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadowZNBClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		xor		eax, eax

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 n = 0;
		UINT8 b;

		if (TopSkip != 0)
		{
			do
			{
				for (;;)
				{
					b = *pSrc++;
					if (b == 0) break;
					if (b & 0x80) continue;
					pSrc += b;
				}
			} while (--TopSkip != 0);
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0) goto BlitLineSetup;

		for (;;)
		{
			b = *pSrc++;
			n = b;
			if (b & 0x80)
			{
				n = b & 0x7F;
				if (n == (UINT32)LSCount) goto BlitLineSetup;
				if (n < (UINT32)LSCount)
				{
					LSCount -= (INT32)n;
					continue;
				}
				n -= (UINT32)LSCount;
				LSCount = BlitLength;
				Unblitted = 0;
				goto BlitTransparent;
			}
			if (n == (UINT32)LSCount)
			{
				pSrc += n;
				goto BlitLineSetup;
			}
			if (n < (UINT32)LSCount)
			{
				pSrc += n;
				LSCount -= (INT32)n;
				continue;
			}
			pSrc += LSCount;
			n -= (UINT32)LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto BlitNonTransLoop;
		}

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0) goto RightSkipLoop;

		b = *pSrc++;
		n = b;
		if (b & 0x80)
		{
			n = b & 0x7F;
			goto BlitTransparent;
		}

BlitNonTransLoop:
		if (n > (UINT32)LSCount)
		{
			n -= (UINT32)LSCount;
			Unblitted = n;
			n = (UINT32)LSCount;
		}
		LSCount -= (INT32)n;
		{
			UINT8 cnt = (UINT8)n;
			do
			{
				if (*(UINT16 *)pZ < usZValue)
				{
					UINT16 d = *(UINT16 *)pDst;
					*(UINT16 *)pDst = ShadeTable[d];
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--cnt != 0);
		}
		pSrc += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		if (n > (UINT32)LSCount) n = (UINT32)LSCount;
		LSCount -= (INT32)n;
		pDst += n * 2;
		pZ += n * 2;
		goto BlitDispatch;

RightSkipLoop:
		do
		{
			b = *pSrc++;
		} while (b != 0);

		if (--BlitHeight == 0) goto BlitDone;
		pDst += LineSkip;
		pZ += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 uiRun = 0;
		UINT8 ubCl;

		if (TopSkip != 0)
		{
			for (;;)
			{
				ubCl = *pSrc++;
				if (ubCl & 0x80)
					continue;
				if (ubCl == 0)
				{
					if (--TopSkip == 0)
						break;
					continue;
				}
				pSrc += ubCl;
			}
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			LSCount = LeftSkip;
			if (LeftSkip != 0)
			{
				for (;;)
				{
					ubCl = *pSrc++;
					uiRun = ubCl;
					if (ubCl & 0x80)
					{
						uiRun &= 0x7F;
						if (uiRun == (UINT32)LSCount)
							goto BlitLineSetup;
						if (uiRun < (UINT32)LSCount)
						{
							LSCount -= (INT32)uiRun;
							continue;
						}
						uiRun -= (UINT32)LSCount;
						LSCount = BlitLength;
						Unblitted = 0;
						goto BlitTransparent;
					}

					if (uiRun == (UINT32)LSCount)
					{
						pSrc += uiRun;
						goto BlitLineSetup;
					}
					if (uiRun < (UINT32)LSCount)
					{
						pSrc += uiRun;
						LSCount -= (INT32)uiRun;
						continue;
					}
					pSrc += LSCount;
					uiRun -= (UINT32)LSCount;
					LSCount = BlitLength;
					Unblitted = 0;
					goto BlitNonTransLoop;
				}
			}

		BlitLineSetup:
			LSCount = BlitLength;
			Unblitted = 0;

		BlitDispatch:
			if (LSCount == 0)
				goto RightSkipLoop;

			ubCl = *pSrc++;
			uiRun = ubCl;
			if (ubCl & 0x80)
				goto BlitTransparent;

		BlitNonTransLoop:
			if (uiRun > (UINT32)LSCount)
			{
				Unblitted = uiRun - (UINT32)LSCount;
				uiRun = (UINT32)LSCount;
			}
			LSCount -= (INT32)uiRun;

			ubCl = (UINT8)uiRun;
			do
			{
				if (*(UINT16 *)pZ <= usZValue)
				{
					*(UINT16 *)pZ = usZValue;
					*(UINT16 *)pDst = p16BPPPalette[*pSrc];
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--ubCl != 0);

			pSrc += Unblitted;
			goto BlitDispatch;

		BlitTransparent:
			uiRun &= 0x7F;
			if (uiRun > (UINT32)LSCount)
				uiRun = (UINT32)LSCount;
			LSCount -= (INT32)uiRun;
			pDst += uiRun * 2;
			pZ += uiRun * 2;
			goto BlitDispatch;

		RightSkipLoop:
			do
			{
				ubCl = *pSrc++;
			} while (ubCl != 0);

			if (--BlitHeight == 0)
				break;
			pDst += (INT32)LineSkip;
			pZ += (INT32)LineSkip;
		}
	}
#endif

	return(TRUE); 

}

// One pixel of the land gradient: bilinear blend of the four patch cells (iDX,iDY), (iDX+1,iDY),
// (iDX,iDY+1), (iDX+1,iDY+1) that surround the destination pixel. iDx/iDy are its screen offset
// from the blit anchor; the cell lattice is diagonal on screen, so cell-space coords are
// A = dx + 2*dy - 40 (east/+X cell axis) and B = 2*dy - dx (south/+Y cell axis), in 1/40-cell units.
// The -40 puts the lattice origin at the own tile's diamond center (anchor + 20,10) instead of at
// the blit anchor, so each tile's shade samples where its land image is actually drawn.
static INT32 GradShadeLevel(const INT16* pGradPatch, INT32 iDx, INT32 iDy)
{
    const INT32 iLatticeA = iDx + 2 * iDy - 40;
    const INT32 iLatticeB = 2 * iDy - iDx;

    // whole cell the pixel falls in (floor division by 40), clamped to the 4x4 patch
    INT32 iDX = (iLatticeA >= 0) ? (iLatticeA / 40) : ((iLatticeA - 39) / 40);
    INT32 iDY = (iLatticeB >= 0) ? (iLatticeB / 40) : ((iLatticeB - 39) / 40);
    if ( iDX < -1 ) iDX = -1;
    if ( iDX > 2 ) iDX = 2;
    if ( iDY < -1 ) iDY = -1;
    if ( iDY > 2 ) iDY = 2;

    // where inside that cell, 0..40, drives the corner weights (which sum to 1600)
    const INT32 iU = __min(__max(iLatticeA - 40 * iDX, 0), 40);
    const INT32 iV = __min(__max(iLatticeB - 40 * iDY, 0), 40);

    // patch layout is pGradPatch[(iDX+1)*4 + (iDY+1)], own cell at index 5
    const INT32 iCorner = (iDX + 1) * 4 + (iDY + 1);
    const INT32 iBlend = (40 - iU) * (40 - iV) * pGradPatch[iCorner] +
                         iU * (40 - iV) * pGradPatch[iCorner + 4] +
                         (40 - iU) * iV * pGradPatch[iCorner + 1] +
                         iU * iV * pGradPatch[iCorner + 5];

    INT32 iShade = (iBlend + 800) / 1600;
    if ( iShade < 0 ) iShade = 0;
    if ( iShade > 15 ) iShade = 15;
    return iShade;
}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZClipLandGrad

	Sub-tile land gradient (Tier A of lightingsystem.md). Same ETRLE/Z semantics as TransZClip
	(pZBuffer==NULL means no Z test; fWriteZ toggles the Z write), but the shade bank is chosen
	per destination pixel: bilinear over the 4 corner-tile shade levels (own, east, south,
	southeast) on the tile's nominal 40x20 rect (1/40-cell units u=dx, v=2*dy, corners 0..40). Pure C++ decoder.
**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZClipLandGrad(UINT16* pBuffer, UINT32 uiDestPitchBYTES, UINT16* pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, const INT16* pGradPatch, UINT16 usGradTint, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect* clipregion, BOOLEAN fWriteZ)
{
    // Get Offsets from Index into structure
    ETRLEObject* pTrav = &(hSrcVObject->pETRLEObject[usIndex]);
    const INT32 iWidth = pTrav->usWidth;
    const INT32 iHeight = pTrav->usHeight;

    // Top-left corner of the unclipped blit; also the anchor the gradient is measured from
    const INT32 iDestX = iX + pTrav->sOffsetX;
    const INT32 iDestY = iY + pTrav->sOffsetY;

    // Determine Clipping Points
    INT32 ClipX1, ClipY1, ClipX2, ClipY2;
    if ( clipregion == NULL )
    {
        ClipX1 = ClippingRect.iLeft;
        ClipY1 = ClippingRect.iTop;
        ClipX2 = ClippingRect.iRight;
        ClipY2 = ClippingRect.iBottom;
    }
    else
    {
        ClipX1 = clipregion->iLeft;
        ClipY1 = clipregion->iTop;
        ClipX2 = clipregion->iRight;
        ClipY2 = clipregion->iBottom;
    }

    // columns / rows of the image that hang outside the clip window on each side
    const INT32 LeftSkip = __min(ClipX1 - min(ClipX1, iDestX), iWidth);
    const INT32 RightSkip = __min(max(ClipX2, (iDestX + iWidth)) - ClipX2, iWidth);
    const INT32 TopSkip = __min(ClipY1 - __min(ClipY1, iDestY), iHeight);
    const INT32 BottomSkip = __min(__max(ClipY2, (iDestY + iHeight)) - ClipY2, iHeight);

    // sub-rectangle of the image that survives clipping
    const INT32 BlitLength = iWidth - LeftSkip - RightSkip;
    const INT32 BlitHeight = iHeight - TopSkip - BottomSkip;

    // check if whole thing is clipped
    if ( (LeftSkip >= iWidth) || (RightSkip >= iWidth) )
        return(TRUE);

    // check if whole thing is clipped
    if ( (TopSkip >= iHeight) || (BottomSkip >= iHeight) )
        return(TRUE);

    // a uniform 4x4 shade patch means one flat shade for the whole image: take the own cell's
    // bank (index 5) up front instead of resolving the gradient per pixel
    BOOLEAN fFlat = TRUE;
    for ( INT32 iPatch = 1; iPatch < 16; iPatch++ )
    {
        if ( pGradPatch[iPatch] != pGradPatch[0] )
        {
            fFlat = FALSE;
            break;
        }
    }
    UINT16* p16BPPPalette = hSrcVObject->pShades[pGradPatch[5] | (INT32)usGradTint];

    UINT8* SrcPtr = (UINT8*)hSrcVObject->pPixData + pTrav->uiDataOffset;

    // Decode the whole ETRLE stream: a transparent run (high bit set) has no color bytes, an
    // opaque run is followed by one color byte per pixel, and a 0 byte ends the source row. Every
    // byte has to be consumed even outside the clip window, or the stream falls out of sync.
    for ( INT32 row = 0; row < iHeight; row++ )
    {
        const BOOLEAN fRowInClip = (row >= TopSkip) && (row < (TopSkip + BlitHeight));
        INT32 col = 0;

        for ( ;;)
        {
            const INT32 run = *SrcPtr++;
            if ( run == 0 )
                break; // end of this source row

            if ( run & 0x80 )
            {
                col += (run & 0x7f); // transparent run: nothing to plot
                continue;
            }

            for ( INT32 len = 0; len < run; len++ )
            {
                const UINT8 ubColor = *SrcPtr++;
                BOOLEAN fPlot = fRowInClip && (col >= LeftSkip) && (col < (LeftSkip + BlitLength));

                // destination pixel, shared by the buffer and the Z-buffer (same pitch/size)
                const UINT32 uiPixelOffset = uiDestPitchBYTES * (iDestY + row) + ((iDestX + col) * 2);

                if ( fPlot && pZBuffer != NULL )
                {
                    UINT16* pZPixel = (UINT16*)((UINT8*)pZBuffer + uiPixelOffset);
                    if ( *pZPixel > usZValue )
                        fPlot = FALSE;                        // a nearer pixel owns this one
                    else if ( fWriteZ )
                        *pZPixel = usZValue;                  // claim this depth
                }

                if ( fPlot )
                {
                    if ( !fFlat )
                    {
                        // shade bank follows where the pixel falls in the tile's cell lattice;
                        // its offset from the blit anchor (iX,iY) is what the gradient needs
                        const INT32 iGradCell = GradShadeLevel(pGradPatch, col + pTrav->sOffsetX, row + pTrav->sOffsetY);
                        p16BPPPalette = hSrcVObject->pShades[iGradCell | (INT32)usGradTint];
                    }

                    *(UINT16*)((UINT8*)pBuffer + uiPixelOffset) = p16BPPPalette[ubColor];
                }

                col++;
            }
        }
    }

    return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBClip
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated in this version. The Z-buffer is 16 bit, and must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		// skip clipped top lines
		for ( ; TopSkip > 0; TopSkip-- )
		{
			UINT8 b;
			while ( (b = *pSrc++) != 0 )
			{
				if ( !(b & 0x80) )
					pSrc += b;
			}
		}

		for ( ; BlitHeight > 0; BlitHeight-- )
		{
			INT32 col = 0;
			UINT8 b;
			while ( (b = *pSrc++) != 0 )
			{
				if ( b & 0x80 )
				{
					col += (b & 0x7F);
					continue;
				}
				for ( UINT8 i = 0; i < b; i++ )
				{
					const UINT8 ubColor = *pSrc++;
					if ( col >= LeftSkip && col < LeftSkip + BlitLength )
					{
						const INT32 iOff = (col - LeftSkip) * 2;
						if ( !(*(UINT16*)(pZ + iOff) > usZValue) )
							*(UINT16*)(pDst + iOff) = p16BPPPalette[ubColor];
					}
					col++;
				}
			}
			pDst += uiDestPitchBYTES;
			pZ += uiDestPitchBYTES;
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZNBClipColor

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on. The Z value is NOT
	updated in this version. The Z-buffer is 16 bit, and must be the same dimensions (including
	Pitch) as the destination. Any pixels that fail the Z test are written to with the
	specified pixel value.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZNBClipColor( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion, UINT16 usColor)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx
		xor		eax, eax

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		ja		BlitNTL2

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax
		jmp		BlitNTL3

BlitNTL2:

		mov		ax, usColor
		mov		[edi], ax

BlitNTL3:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 c = 0;

		if (TopSkip != 0)
		{
			for (;;)
			{
				c = *s++;
				if (c & 0x80) continue;
				if (c == 0)
				{
					if (--TopSkip == 0) break;
					continue;
				}
				s += c;
			}
		}

	a45_LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0) goto a45_BlitLineSetup;

	a45_LeftSkipLoop:
		c = *s++;
		if (c & 0x80)
		{
			c &= 0x7f;
			if (c == (UINT32)LSCount) goto a45_BlitLineSetup;
			if (c < (UINT32)LSCount)
			{
				LSCount -= c;
				goto a45_LeftSkipLoop;
			}
			c -= LSCount;
			LSCount = BlitLength;
			Unblitted = 0;
			goto a45_BlitTransparent;
		}

		if (c == (UINT32)LSCount)
		{
			s += c;
			goto a45_BlitLineSetup;
		}
		if (c < (UINT32)LSCount)
		{
			s += c;
			LSCount -= c;
			goto a45_LeftSkipLoop;
		}
		s += LSCount;
		c -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto a45_BlitNonTransLoop;

	a45_BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

	a45_BlitDispatch:
		if (LSCount == 0) goto a45_RightSkipLoop;
		c = *s++;
		if (c & 0x80) goto a45_BlitTransparent;

	a45_BlitNonTransLoop:
		if (c > (UINT32)LSCount)
		{
			Unblitted = c - LSCount;
			c = LSCount;
		}
		LSCount -= c;
		{
			UINT8 n = (UINT8)c;
			do
			{
				if (*(UINT16 *)z > usZValue)
					*(UINT16 *)d = usColor;
				else
					*(UINT16 *)d = p16BPPPalette[*s];
				s++;
				d += 2;
				z += 2;
			} while (--n != 0);
		}
		s += Unblitted;
		goto a45_BlitDispatch;

	a45_BlitTransparent:
		c &= 0x7f;
		if (c > (UINT32)LSCount) c = LSCount;
		LSCount -= c;
		d += c * 2;
		z += c * 2;
		goto a45_BlitDispatch;

	a45_RightSkipLoop:
		while (*s++ != 0) {}
		if (--BlitHeight == 0) goto a45_BlitDone;
		d += LineSkip;
		z += LineSkip;
		goto a45_LeftSkipSetup;

	a45_BlitDone:;
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataSubTo16BPPBuffer

	Blits a subrect from a flat 8 bit surface to a 16-bit buffer.

**********************************************************************************************/
BOOLEAN Blt8BPPDataSubTo16BPPBuffer( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVSURFACE hSrcVSurface, UINT8 *pSrcBuffer, UINT32 uiSrcPitch, INT32 iX, INT32 iY, SGPRect *pRect)
{
	UINT16 *p16BPPPalette;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip, LeftSkip, RightSkip, TopSkip, BlitLength, SrcSkip, BlitHeight;
	INT32	iTempX, iTempY;

	// Assertions
	Assert( hSrcVSurface != NULL );
	Assert( pSrcBuffer != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	usHeight				= (UINT32)hSrcVSurface->usHeight;
	usWidth					= (UINT32)hSrcVSurface->usWidth;

	// Add to start position of dest buffer
	iTempX = iX;
	iTempY = iY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );

	LeftSkip=pRect->iLeft;
	RightSkip=usWidth-pRect->iRight;
	TopSkip=pRect->iTop*uiSrcPitch;
	BlitLength=pRect->iRight-pRect->iLeft;
	BlitHeight=pRect->iBottom-pRect->iTop;
	SrcSkip=uiSrcPitch-BlitLength;

	SrcPtr= (UINT8 *)(pSrcBuffer+TopSkip+LeftSkip);
	DestPtr = ((UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2));
	p16BPPPalette = hSrcVSurface->p16BPPPalette;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr					// pointer to current line start address in source
		mov		edi, DestPtr				// pointer to current line start address in destination
		mov		ebx, BlitHeight			// line counter (goes top to bottom)
		mov		edx, p16BPPPalette	// conversion table

		sub		eax, eax
		sub		ecx, ecx

NewRow:
		mov		ecx, BlitLength			// pixels to blit count

BlitLoop:
		mov		al, [esi]
		xor		ah, ah

		shl		eax, 1							// make it into a word index
		mov		ax, [edx+eax]				// get 16-bit version of 8-bit pixel
		mov		[edi], ax						// store it in destination buffer

		inc		edi
		inc		esi
		inc		edi
		dec		ecx
		jnz		BlitLoop

		add		esi, SrcSkip				// move line pointers down one line
		add		edi, LineSkip

		dec		ebx									// check line counter
		jnz		NewRow							// done blitting, exit

//DoneBlit:											// finished blit
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 rowsLeft = BlitHeight;

		// do-while semantics preserved: asm always runs at least one row/pixel
		do
		{
			UINT32 count = BlitLength;
			do
			{
				UINT16 pix = p16BPPPalette[*pSrc++];
				memcpy( pDst, &pix, sizeof(pix) );
				pDst += 2;
			} while ( --count != 0 );

			pSrc += SrcSkip;
			pDst += (INT32)LineSkip;
		} while ( --rowsLeft != 0 );
	}
#endif

	return( TRUE );

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBuffer

	Blits from a flat surface to a 16-bit buffer.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBuffer( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVSURFACE hSrcVSurface, UINT8 *pSrcBuffer, INT32 iX, INT32 iY)
{
	UINT16 *p16BPPPalette;
//	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
//	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT32 rows;

	// Assertions
	Assert( hSrcVSurface != NULL );
	Assert( pSrcBuffer != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	usHeight				= (UINT32)hSrcVSurface->usHeight;
	usWidth					= (UINT32)hSrcVSurface->usWidth;

	// Add to start position of dest buffer
	iTempX = iX;
	iTempY = iY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)pSrcBuffer;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVSurface->p16BPPPalette;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr					// pointer to current line start address in source
		mov		edi, DestPtr				// pointer to current line start address in destination
		mov		ecx, usHeight				// line counter (goes top to bottom)
		mov		rows, ecx
		mov		edx, p16BPPPalette

		sub		eax, eax
		sub		ecx, ecx

		mov		ebx, usWidth				// column counter (goes right to left)
		dec		ebx

ReadMask:
		test	usWidth, 1
		jz		BlitWord

		xor		eax, eax						// clear out the top 24 bits
		mov		al, [esi+ebx]

		shl		eax, 1							// make it into a word index
		mov		ax, [edx+eax]				// get 16-bit version of 8-bit pixel
		mov		[edi+ebx*2], ax			// store it in destination buffer

		dec		ebx
		js		DoneRow

BlitWord:

		test	usWidth, 2
		jz		SetupDwords


		mov		ax, [esi+ebx-1]
		mov		cl, ah
		sub		ah, ah
		and		ecx, 0ffH
		shl		eax, 1
		shl		ecx, 1
		mov		ax, [edx+eax]
		mov		cx, [edx+ecx]
		shl		ecx, 16
		mov		cx, ax
		mov		[edi+ebx*2-2], ecx

		sub		ebx, 2
		js		DoneRow

SetupDwords:


BlitDwords:

		mov		ax, [esi+ebx-1]
		mov		cl, ah
		sub		ah, ah
		and		ecx, 0ffH
		shl		eax, 1
		shl		ecx, 1
		mov		ax, [edx+eax]
		mov		cx, [edx+ecx]
		shl		ecx, 16
		mov		cx, ax
		mov		[edi+ebx*2-2], ecx

		mov		ax, [esi+ebx-3]
		mov		cl, ah
		sub		ah, ah
		and		ecx, 0ffH
		shl		eax, 1
		shl		ecx, 1
		mov		ax, [edx+eax]
		mov		cx, [edx+ecx]
		shl		ecx, 16
		mov		cx, ax
		mov		[edi+ebx*2-6], ecx

		sub		ebx, 4							// decrement column counter
		jns		BlitDwords					// loop until one line is done

DoneRow:
		dec		rows									// check line counter
		jz		DoneBlit						// done blitting, exit

		add		esi, usWidth			// move line pointers down one line
		add		edi, uiDestPitchBYTES
		mov		ebx, usWidth			// column counter (goes right to left)
		dec		ebx
		jmp		ReadMask

DoneBlit:											// finished blit
	}
#else
	{
		const UINT8 *pSrcRow = SrcPtr;
		UINT8 *pDstRow = DestPtr;
		rows = usHeight;
		while ( rows > 0 )
		{
			UINT16 *pDst16 = (UINT16 *)pDstRow;
			for ( UINT32 x = 0; x < usWidth; x++ )
			{
				pDst16[x] = p16BPPPalette[ pSrcRow[x] ];
			}
			rows--;
			pSrcRow += usWidth;
			pDstRow += uiDestPitchBYTES;
		}
	}
#endif

	return( TRUE );

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferHalf

	Blits from a flat surface to a 16-bit buffer, dividing the source image into
exactly half the size.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferHalf( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVSURFACE hSrcVSurface, UINT8 *pSrcBuffer, UINT32 uiSrcPitch, INT32 iX, INT32 iY)
{
	UINT16 *p16BPPPalette;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	INT32	iTempX, iTempY;
	UINT32 uiSrcSkip;

	// Assertions
	Assert( hSrcVSurface != NULL );
	Assert( pSrcBuffer != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	usHeight				= (UINT32)hSrcVSurface->usHeight;
	usWidth					= (UINT32)hSrcVSurface->usWidth;

	// Add to start position of dest buffer
	iTempX = iX;
	iTempY = iY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );

	SrcPtr= (UINT8 *)pSrcBuffer;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVSurface->p16BPPPalette;
	LineSkip=(uiDestPitchBYTES-(usWidth&0xfffffffe));
	uiSrcSkip=(uiSrcPitch*2)-(usWidth&0xfffffffe);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr					// pointer to current line start address in source
		mov		edi, DestPtr				// pointer to current line start address in destination
		mov		ebx, usHeight				// line counter (goes top to bottom)
		shr		ebx, 1							// half the rows
		mov		edx, p16BPPPalette

		xor		eax, eax

BlitSetup:
		mov		ecx, usWidth
		shr		ecx, 1							// divide the width by 2

ReadMask:
		mov		al, [esi]
		xor		ah, ah
		inc		esi									// skip one source byte
		inc		esi

		shl		eax, 1							// make it into a word index
		mov		ax, [edx+eax]				// get 16-bit version of 8-bit pixel
		mov		[edi], ax						// store it in destination buffer
		inc		edi									// next pixel
		inc		edi

		dec		ecx
		jnz		ReadMask


//DoneRow:

		add		esi, uiSrcSkip			// move source pointer down one line
		add		edi, LineSkip

		dec		ebx									// check line counter
		jnz		BlitSetup						// done blitting, exit

//DoneBlit:											// finished blit
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRows = usHeight >> 1;
		UINT32 uiCols;

		// asm loops are do/while; zero counts are guarded instead of wrapping
		while (uiRows != 0)
		{
			for (uiCols = usWidth >> 1; uiCols != 0; uiCols--)
			{
				*(UINT16 *)pDst = p16BPPPalette[*pSrc];
				pSrc += 2;
				pDst += 2;
			}
			pSrc += (INT32)uiSrcSkip;
			pDst += (INT32)LineSkip;
			uiRows--;
		}
	}
#endif

	return( TRUE );

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferHalfRect

	Blits from a flat surface to a 16-bit buffer, dividing the source image into
exactly half the size, from a sub-region.
	- Source rect is in source units.
	- In order to make sure the same pixels are skipped, always align the top and
		left coordinates to the same factor of two.
	- A rect specifying an odd number of pixels will divide out to an even
		number of pixels blitted to the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferHalfRect( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVSURFACE hSrcVSurface, UINT8 *pSrcBuffer, UINT32 uiSrcPitch, INT32 iX, INT32 iY, SGPRect *pRect)
{
	UINT16 *p16BPPPalette;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	INT32	iTempX, iTempY;
	UINT32 uiSrcSkip;

	// Assertions
	Assert( hSrcVSurface != NULL );
	Assert( pSrcBuffer != NULL );
	Assert( pBuffer != NULL );
	Assert( pRect != NULL );

	// Get Offsets from Index into structure
	usWidth		= (UINT32)(pRect->iRight-pRect->iLeft);
	usHeight	= (UINT32)(pRect->iBottom-pRect->iTop);

	// Add to start position of dest buffer
	iTempX = iX;
	iTempY = iY;

	// Validations
	CHECKF( iTempX	>= 0 );
	CHECKF( iTempY	>= 0 );
	CHECKF(	usWidth	>	0 );
	CHECKF(	usHeight >	0 );
	CHECKF( usHeight <= hSrcVSurface->usHeight);
	CHECKF( usWidth <= hSrcVSurface->usWidth);

	SrcPtr				= (UINT8 *)pSrcBuffer + (uiSrcPitch*pRect->iTop) + (pRect->iLeft);
	DestPtr				= (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVSurface->p16BPPPalette;
	LineSkip			= (uiDestPitchBYTES-(usWidth&0xfffffffe));
	uiSrcSkip			= (uiSrcPitch*2)-(usWidth&0xfffffffe);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr					// pointer to current line start address in source
		mov		edi, DestPtr				// pointer to current line start address in destination
		mov		ebx, usHeight				// line counter (goes top to bottom)
		shr		ebx, 1							// half the rows
		mov		edx, p16BPPPalette

		xor		eax, eax

BlitSetup:
		mov		ecx, usWidth
		shr		ecx, 1							// divide the width by 2

ReadMask:
		mov		al, [esi]
		xor		ah, ah
		inc		esi									// skip one source byte
		inc		esi

		shl		eax, 1							// make it into a word index
		mov		ax, [edx+eax]				// get 16-bit version of 8-bit pixel
		mov		[edi], ax						// store it in destination buffer
		inc		edi									// next pixel
		inc		edi

		dec		ecx
		jnz		ReadMask


//DoneRow:

		add		esi, uiSrcSkip			// move source pointer down one line
		add		edi, LineSkip

		dec		ebx									// check line counter
		jnz		BlitSetup						// done blitting, exit

//DoneBlit:											// finished blit
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRows = usHeight >> 1;
		do
		{
			UINT32 uiCols = usWidth >> 1;
			do
			{
				*(UINT16 *)pDst = p16BPPPalette[*pSrc];
				pSrc += 2;
				pDst += 2;
			} while (--uiCols != 0);

			pSrc += uiSrcSkip;
			pDst += LineSkip;
		} while (--uiRows != 0);
	}
#endif

	return( TRUE );

}

/****************************INCOMPLETE***********************************************/

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferMask

	Blits an image into the destination buffer, using an ETRLE brush as a source, another ETRLE
	for a mask, and a 16-bit buffer as a destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferMask(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, HVOBJECT hMaskObject, INT32 iMOX, INT32 iMOY, UINT16 usMask)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 uiMOffset;
	UINT32 usHeight, usWidth;
	UINT32 usMHeight, usMWidth;
	UINT8	*SrcPtr, *DestPtr, *MaskPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav						= &(hSrcVObject->pETRLEObject[usIndex]);
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Get Offsets from Index into structure for mask
	pTrav						=	&(hMaskObject->pETRLEObject[usMask]);
	usMHeight				= (UINT32)pTrav->usHeight;
	usMWidth				= (UINT32)pTrav->usWidth;
	uiMOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	MaskPtr= (UINT8 *)hMaskObject->pPixData + uiMOffset + (iMOY*usMWidth) + iMOX;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ebx, ebx
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitDispatch

		xor		ebx, ebx

BlitNTL4:

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi+2], ax

		mov		bl, [esi+2]
		mov		ax, [edx+ebx*2]
		mov		[edi+4], ax

		mov		bl, [esi+3]
		mov		ax, [edx+ebx*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
			}
			else if (b & 0x80)
			{
				pDst += (b & 0x7F) * 2;
			}
			else
			{
				while (b--)
				{
					*(UINT16 *)pDst = p16BPPPalette[*pSrc++];
					pDst += 2;
				}
			}
		}
	}
#endif

	return(TRUE);

}

void SetClippingRect(SGPRect *clip)
{
	Assert(clip!=NULL);
	Assert(clip->iLeft < clip->iRight);
	Assert(clip->iTop < clip->iBottom);

	memcpy(&ClippingRect, clip, sizeof(SGPRect));

}

void GetClippingRect(SGPRect *clip)
{
	Assert(clip!=NULL);

	memcpy(clip, &ClippingRect, sizeof(SGPRect));
}

/**********************************************************************************************
	Blt16BPPBufferPixelateRectWithColor

		Given an 8x8 pattern and a color, pixelates an area by repeatedly "applying the color" to pixels whereever there
		is a non-zero value in the pattern.

		KM:	Added Nov. 23, 1998
		This is all the code that I moved from Blt16BPPBufferPixelateRect().
		This function now takes a color field (which previously was
		always black.	The 3rd assembler line in this function:

				mov		ax, usColor				// color of pixel

		used to be:

				xor	eax, eax					// color of pixel (black or 0)

	This was the only internal modification I made other than adding the usColor argument.

*********************************************************************************************/
BOOLEAN Blt16BPPBufferPixelateRectWithColor(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area, UINT8 Pattern[8][8], UINT16 usColor )
{
	INT32	width, height;
	UINT32 LineSkip;
	UINT16 *DestPtr;
	INT32	iLeft, iTop, iRight, iBottom;

	// Assertions
	Assert( pBuffer != NULL );
	Assert( Pattern != NULL );

	iLeft=__max(ClippingRect.iLeft, area->iLeft);
	iTop=__max(ClippingRect.iTop, area->iTop);
	iRight=__min(ClippingRect.iRight-1, area->iRight);
	iBottom=__min(ClippingRect.iBottom-1, area->iBottom);

	DestPtr=(pBuffer+(iTop*(uiDestPitchBYTES/2))+iLeft);
	width=iRight-iLeft+1;
	height=iBottom-iTop+1;
	LineSkip=(uiDestPitchBYTES-(width*2));

	CHECKF(width >=1);
	CHECKF(height >=1);

#ifdef JA2_INLINE_ASM
	__asm {
		mov		esi, Pattern				// Pointer to pixel pattern
		mov		edi, DestPtr				// Pointer to top left of rect area
		mov		ax, usColor				// color of pixel
		xor		ebx, ebx						// pattern column index
		xor		edx, edx						// pattern row index


BlitNewLine:
		mov		ecx, width

BlitLine:
		cmp	byte ptr [esi+ebx], 0		// Pattern is UINT8[8][8]
		je	BlitLine2

		mov		[edi], ax

BlitLine2:
		add		edi, 2
		inc		ebx
		and		ebx, 07H
		or		ebx, edx
		dec		ecx
		jnz		BlitLine

		add		edi, LineSkip
		xor		ebx, ebx
		add		edx, 08H
		and		edx, 38H
		dec		height
		jnz		BlitNewLine
	}
#else
	{
		const UINT8 *pPattern = (const UINT8 *)Pattern;
		UINT8 *pDst = (UINT8 *)DestPtr;
		UINT32 uiRow = 0;
		INT32 iRows = height;

		do
		{
			// The original asm uses index 0 for the first pixel of every row, then (col | rowOffset)
			UINT32 uiIdx = 0;
			for (INT32 x = width; x > 0; x--)
			{
				if (pPattern[uiIdx] != 0)
					*(UINT16 *)pDst = usColor;
				pDst += 2;
				uiIdx = ((uiIdx + 1) & 0x07) | uiRow;
			}
			pDst += LineSkip;
			uiRow = (uiRow + 8) & 0x38;
			iRows--;
		} while (iRows != 0);
	}
#endif

	return(TRUE);
}

//KM:	Modified Nov. 23, 1998
//Original prototype (this function) didn't have a color field.	I've added the color field to
//Blt16BPPBufferPixelateRectWithColor(), moved the previous implementation of this function there, and added
//the modification to allow a specific color.
BOOLEAN Blt16BPPBufferPixelateRect(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area, UINT8 Pattern[8][8] )
{
	return Blt16BPPBufferPixelateRectWithColor( pBuffer, uiDestPitchBYTES, area, Pattern, 0 );
}

/**********************************************************************************************
	Blt16BPPBufferHatchRect

		A wrapper for Blt16BPPBufferPixelateRect(), it automatically sends a hatch pattern to it
		of the specified color

*********************************************************************************************/
BOOLEAN Blt16BPPBufferHatchRectWithColor(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area, UINT16 usColor )
{
	UINT8 Pattern[8][8] =
	{
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1
	};
	return Blt16BPPBufferPixelateRectWithColor( pBuffer, uiDestPitchBYTES, area, Pattern, usColor );
}

//Uses black hatch color
BOOLEAN Blt16BPPBufferHatchRect(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area )
{
	UINT8 Pattern[8][8] =
	{
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1,
		1,0,1,0,1,0,1,0,
		0,1,0,1,0,1,0,1
	};
	return Blt16BPPBufferPixelateRectWithColor( pBuffer, uiDestPitchBYTES, area, Pattern, 0 );
}

BOOLEAN Blt16BPPBufferLooseHatchRectWithColor(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area, UINT16 usColor )
{
	UINT8 Pattern[8][8] =
	{
		1,0,0,0,1,0,0,0,
		0,0,0,0,0,0,0,0,
		0,0,1,0,0,0,1,0,
		0,0,0,0,0,0,0,0,
		1,0,0,0,1,0,0,0,
		0,0,0,0,0,0,0,0,
		0,0,1,0,0,0,1,0,
		0,0,0,0,0,0,0,0,
	};
	return Blt16BPPBufferPixelateRectWithColor( pBuffer, uiDestPitchBYTES, area, Pattern, usColor );
}

BOOLEAN Blt16BPPBufferLooseHatchRect(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area )
{
	UINT8 Pattern[8][8] =
	{
		1,0,0,0,1,0,0,0,
		0,0,0,0,0,0,0,0,
		0,0,1,0,0,0,1,0,
		0,0,0,0,0,0,0,0,
		1,0,0,0,1,0,0,0,
		0,0,0,0,0,0,0,0,
		0,0,1,0,0,0,1,0,
		0,0,0,0,0,0,0,0,
	};
	return Blt16BPPBufferPixelateRectWithColor( pBuffer, uiDestPitchBYTES, area, Pattern, 0 );
}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadow

	Modifies the destination buffer. Darkens the destination pixels by 25%, using the source
	image as a mask. Any Non-zero index pixels are used to darken destination pixels.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadow( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, usHeight
		xor		ecx, ecx
		mov		edx, OFFSET ShadeTable

BlitDispatch:


		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

		add		esi, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitDispatch

BlitNTL4:

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		mov		ax, [edi+4]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		mov		ax, [edi+6]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		edi, 8
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		ebx
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRows = usHeight;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--uiRows == 0)
					break;
				pDst += LineSkip;
			}
			else if (b & 0x80)
			{
				pDst += (UINT32)(b & 0x7F) * 2;
			}
			else
			{
				pSrc += b;
				for (UINT32 i = 0; i < b; i++)
				{
					UINT16 *p = (UINT16 *)pDst;
					*p = ShadeTable[*p];
					pDst += 2;
				}
			}
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransparent

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination.

**********************************************************************************************/

BOOLEAN Blt8BPPDataTo16BPPBufferTransparent( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ebx, ebx
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitDispatch

		xor		ebx, ebx

BlitNTL4:

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi+2], ax

		mov		bl, [esi+2]
		mov		ax, [edx+ebx*2]
		mov		[edi+4], ax

		mov		bl, [esi+3]
		mov		ax, [edx+ebx*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *src = SrcPtr;
		UINT8 *dst = DestPtr;

		for (;;)
		{
			UINT8 b = *src++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				dst += LineSkip;
			}
			else if (b & 0x80)
			{
				dst += (UINT32)(b & 0x7F) * 2;
			}
			else
			{
				while (b--)
				{
					UINT16 px = p16BPPPalette[*src++];
					memcpy(dst, &px, sizeof(px));
					dst += 2;
				}
			}
		}
	}
#endif

	return(TRUE);

}



//*****************************************************************************************
// Blt8BPPDataTo16BPPBufferTransMirror
//
// Blits an 8bpp ETRLE to a 16-bit buffer, mirroring the image, with transparency.
//
// Returns BOOLEAN			- TRUE if successful
//
//	UINT16 *pBuffer			- 16bpp Destination buffer
// UINT32 uiDestPitchBYTES	- Destination pitch in bytes
// HVOBJECT hSrcVObject		- Source VOBJECT handle
// INT32 iX					- X-location of blit
// INT32 iY					- Y-location of blit
// UINT16 usIndex			 - VOBJECT image index to blit from
//
// Created:	7/28/99 Derek Beland
//*****************************************************************************************
BOOLEAN Blt8BPPDataTo16BPPBufferTransMirror( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 uiDestSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
//	iTempX = iX + pTrav->sOffsetX;
	iTempX = iX + usWidth - pTrav->sOffsetX-1;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	uiDestSkip=(uiDestPitchBYTES+(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {
// esi = pointer to source data
// edi = pointer to destination buffer
// eax = 16bpp pixel
// ebx = 8bpp pixel
// ecx = repeat count
// edx = pointer to 8->16bpp conversion table

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ebx, ebx
		xor		ecx, ecx

BlitDispatch:

// pick up a new byte
		mov		cl, [esi]
		inc		esi
		or		cl, cl
// if bit 7 is set, the run is transparent
		js		BlitTransparent
// if the byte is zero, it marks the end of current line
		jz		BlitDoneLine

//BlitNonTransLoop:

// else we have a normal run of non-transparent bytes
// blit one byte of the count
		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		inc		esi
		sub		edi, 2

// blit one word of the count
BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi-2], ax

		add		esi, 2
		sub		edi, 4

// blit the rest four at a time (unrolled loop)
BlitNTL3:

		or		cl, cl
		jz		BlitDispatch

		xor		ebx, ebx

BlitNTL4:

		mov		bl, [esi]
		mov		ax, [edx+ebx*2]
		mov		[edi], ax

		mov		bl, [esi+1]
		mov		ax, [edx+ebx*2]
		mov		[edi-2], ax

		mov		bl, [esi+2]
		mov		ax, [edx+ebx*2]
		mov		[edi-4], ax

		mov		bl, [esi+3]
		mov		ax, [edx+ebx*2]
		mov		[edi-6], ax

		add		esi, 4
		sub		edi, 8
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		sub		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, uiDestSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *src = SrcPtr;
		UINT8 *dst = DestPtr;
		for (;;)
		{
			UINT8 b = *src++;
			if (b & 0x80)
			{
				dst -= (b & 0x7F) * 2;
			}
			else if (b == 0)
			{
				if (--usHeight == 0)
					break;
				dst += uiDestSkip;
			}
			else
			{
				while (b--)
				{
					*(UINT16 *)dst = p16BPPPalette[*src++];
					dst -= 2;
				}
			}
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransparentClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. Clips the brush.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransparentClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, TopSkip
		xor		ecx, ecx

		or		ebx, ebx							// check for nothing clipped on top
		jz		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		ebx
		jnz		TopSkipLoop




LeftSkipSetup:

		mov		Unblitted, 0
		mov		ebx, LeftSkip					// check for nothing clipped on the left
		or		ebx, ebx
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, ebx
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, ebx							// skip partial run, jump into normal loop for rest
		sub		ecx, ebx
		mov		ebx, BlitLength
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		ebx, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, ebx
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, ebx							// skip partial run, jump into normal loop for rest
		mov		ebx, BlitLength
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		ebx, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop




BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		ebx, BlitLength
		mov		Unblitted, 0

BlitDispatch:

		or		ebx, ebx							// Check to see if we're done blitting
		jz		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, ebx
		jbe		BNTrans1

		sub		ecx, ebx
		mov		Unblitted, ecx
		mov		ecx, ebx

BNTrans1:
		sub		ebx, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		xor		eax, eax
		mov		al, [esi+1]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitLineEnd

BlitNTL4:

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		xor		eax, eax
		mov		al, [esi+1]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		xor		eax, eax
		mov		al, [esi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		xor		eax, eax
		mov		al, [esi+3]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, ebx
		jbe		BTrans1

		mov		ecx, ebx

BTrans1:

		sub		ebx, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		const UINT16 *pal = p16BPPPalette;
		UINT32 rem, run = 0, c;
		INT32 mode;
		INT32 top = TopSkip;

		// skip lines clipped at the top
		while (top)
		{
			c = *s++;
			if (c & 0x80)
				continue;
			if (c == 0)
			{
				top--;
				continue;
			}
			s += c;
		}

		for (;;)
		{
			Unblitted = 0;
			mode = 0; // 0 = read next run, 1 = opaque run pending, 2 = transparent run pending
			rem = (UINT32)LeftSkip;
			if (rem)
			{
				for (;;)
				{
					c = *s++;
					if (c & 0x80)
					{
						UINT32 n = c & 0x7F;
						if (n == rem) { rem = (UINT32)BlitLength; break; }
						if (n < rem) { rem -= n; continue; }
						run = n - rem;
						rem = (UINT32)BlitLength;
						mode = 2;
						break;
					}
					else
					{
						if (c == rem) { s += c; rem = (UINT32)BlitLength; break; }
						if (c < rem) { s += c; rem -= c; continue; }
						s += rem;
						run = c - rem;
						rem = (UINT32)BlitLength;
						mode = 1;
						break;
					}
				}
			}
			else
			{
				rem = (UINT32)BlitLength;
			}

			for (;;)
			{
				if (mode == 0)
				{
					if (rem == 0)
						break;
					c = *s++;
					if (c & 0x80) { run = c & 0x7F; mode = 2; }
					else { run = c; mode = 1; }
				}
				if (mode == 2)
				{
					if (run > rem) run = rem;
					rem -= run;
					d += (uintptr_t)run * 2;
				}
				else
				{
					if (run > rem)
					{
						Unblitted = run - rem;
						run = rem;
					}
					rem -= run;
					for (UINT32 i = 0; i < run; i++)
					{
						*(UINT16 *)d = pal[*s++];
						d += 2;
					}
					s += Unblitted;
				}
				mode = 0;
			}

			// skip to the end-of-line marker
			do { c = *s++; } while (c != 0);

			if (--BlitHeight == 0)
				break;
			d += (INT32)LineSkip;
		}
	}
#endif

	return(TRUE);

}




/**********************************************************************************************
 BltIsClipped

	Determines whether a given blit will need clipping or not. Returns TRUE/FALSE.

**********************************************************************************************/
BOOLEAN BltIsClipped(HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion )
{
	UINT32 usHeight, usWidth;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}


	// Calculate rows hanging off each side of the screen
	if(__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth))
		return(TRUE);

	if(__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth))
		return(TRUE);

	if(__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight))
		return(TRUE);

	if(__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight))
		return(TRUE);

	return(FALSE);
}



/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferShadowClip

	Modifies the destination buffer. Darkens the destination pixels by 25%, using the source
	image as a mask. Any Non-zero index pixels are used to darken destination pixels. Blitter
	clips brush if it doesn't fit on the viewport.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferShadowClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, TopSkip
		xor		ecx, ecx

		or		ebx, ebx							// check for nothing clipped on top
		jz		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		ebx
		jnz		TopSkipLoop




LeftSkipSetup:

		mov		Unblitted, 0
		mov		ebx, LeftSkip					// check for nothing clipped on the left
		or		ebx, ebx
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, ebx
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, ebx							// skip partial run, jump into normal loop for rest
		sub		ecx, ebx
		mov		ebx, BlitLength
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		ebx, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, ebx
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, ebx							// skip partial run, jump into normal loop for rest
		mov		ebx, BlitLength
		jmp		BlitTransparent


LSTrans1:
		sub		ebx, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop




BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		ebx, BlitLength
		mov		Unblitted, 0

BlitDispatch:

		or		ebx, ebx							// Check to see if we're done blitting
		jz		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:

		cmp		ecx, ebx
		jbe		BNTrans1

		sub		ecx, ebx
		mov		Unblitted, ecx
		mov		ecx, ebx

BNTrans1:
		sub		ebx, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitLineEnd

BlitNTL4:

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		mov		ax, [edi+4]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		mov		ax, [edi+6]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
		cmp		ecx, ebx
		jbe		BTrans1

		mov		ecx, ebx

BTrans1:

		sub		ebx, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		INT32 top = TopSkip;
		UINT32 ebx, ecx;
		UINT32 blitHeight = (UINT32)BlitHeight;

		while (top != 0)
		{
			UINT8 b = *s++;
			if (b & 0x80) continue;
			if (b == 0) { top--; continue; }
			s += b;
		}

LeftSkipSetup:
		Unblitted = 0;
		ebx = (UINT32)LeftSkip;
		if (ebx == 0) goto BlitLineSetup;

LeftSkipLoop:
		ecx = *s++;
		if (ecx & 0x80)
		{
			ecx &= 0x7f;
			if (ecx == ebx) goto BlitLineSetup;
			if (ecx < ebx) { ebx -= ecx; goto LeftSkipLoop; }
			ecx -= ebx;
			ebx = (UINT32)BlitLength;
			goto BlitTransparent;
		}
		if (ecx == ebx)
		{
			s += ecx;
			goto BlitLineSetup;
		}
		if (ecx < ebx)
		{
			s += ecx;
			ebx -= ecx;
			goto LeftSkipLoop;
		}
		s += ebx;
		ecx -= ebx;
		ebx = (UINT32)BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

BlitLineSetup:
		ebx = (UINT32)BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (ebx == 0) goto RightSkipLoop;
		ecx = *s++;
		if (ecx & 0x80) goto BlitTransparent;

BlitNonTransLoop:
		if (ecx > ebx)
		{
			Unblitted = ecx - ebx;
			ecx = ebx;
		}
		ebx -= ecx;
		for (UINT32 n = 0; n < ecx; n++)
		{
			UINT16 *p = (UINT16 *)d;
			*p = ShadeTable[*p];
			d += 2;
		}
		s += ecx;
		s += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		ecx &= 0x7f;
		if (ecx > ebx) ecx = ebx;
		ebx -= ecx;
		d += ecx * 2;
		goto BlitDispatch;

RightSkipLoop:
		while (*s++ != 0) {}
		if (--blitHeight == 0) goto BlitDone;
		d += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}



/**********************************************************************************************
	Blt16BPPBufferShadowRect

		Darkens a rectangular area by 25%. This blitter is used by ShadowVideoObjectRect.

	pBuffer						Pointer to a 16BPP buffer
	uiDestPitchBytes	Pitch of the destination surface
	area							An SGPRect, the area to darken

*********************************************************************************************/
BOOLEAN Blt16BPPBufferShadowRect(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area)
{
INT32	width, height;
UINT32 LineSkip;
UINT16 *DestPtr;

	// Assertions
	Assert( pBuffer != NULL );

	// Clipping
	if( area->iLeft < ClippingRect.iLeft )
		area->iLeft = ClippingRect.iLeft;
	if( area->iTop < ClippingRect.iTop )
		area->iTop = ClippingRect.iTop;
	if( area->iRight >= ClippingRect.iRight )
		area->iRight = ClippingRect.iRight - 1;
	if( area->iBottom >= ClippingRect.iBottom )
		area->iBottom = ClippingRect.iBottom - 1;
	//CHECKF(area->iLeft >= ClippingRect.iLeft );
	//CHECKF(area->iTop >= ClippingRect.iTop );
	//CHECKF(area->iRight <= ClippingRect.iRight );
	//CHECKF(area->iBottom <= ClippingRect.iBottom );

	DestPtr=(pBuffer+(area->iTop*(uiDestPitchBYTES/2))+area->iLeft);
	width=area->iRight-area->iLeft+1;
	height=area->iBottom-area->iTop+1;
	LineSkip=(uiDestPitchBYTES-(width*2));

	CHECKF(width >=1);
	CHECKF(height >=1);

#ifdef JA2_INLINE_ASM
	__asm {
		mov		esi, OFFSET ShadeTable
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, LineSkip
		mov		edx, height

BlitNewLine:
		mov		ecx, width

BlitLine:
		mov		ax, [edi]
		mov		ax, [esi+eax*2]
		mov		[edi], ax
		add		edi, 2
		dec		ecx
		jnz		BlitLine

		add		edi, ebx
		dec		edx
		jnz		BlitNewLine
}
#else
	{
		UINT16 *pDst = DestPtr;
		for (INT32 y = 0; y < height; y++)
		{
			for (INT32 x = 0; x < width; x++)
			{
				*pDst = ShadeTable[*pDst];
				pDst++;
			}
			pDst = (UINT16 *)((UINT8 *)pDst + LineSkip);
		}
	}
#endif

	return(TRUE);
}


/**********************************************************************************************
	Blt16BPPBufferShadowRect

		Darkens a rectangular area by 25%. This blitter is used by ShadowVideoObjectRect.

	pBuffer						Pointer to a 16BPP buffer
	uiDestPitchBytes	Pitch of the destination surface
	area							An SGPRect, the area to darken

*********************************************************************************************/
BOOLEAN Blt16BPPBufferShadowRectAlternateTable(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, SGPRect *area)
{
INT32	width, height;
UINT32 LineSkip;
UINT16 *DestPtr;

	// Assertions
	Assert( pBuffer != NULL );

	// Clipping
	if( area->iLeft < ClippingRect.iLeft )
		area->iLeft = ClippingRect.iLeft;
	if( area->iTop < ClippingRect.iTop )
		area->iTop = ClippingRect.iTop;
	if( area->iRight >= ClippingRect.iRight )
		area->iRight = ClippingRect.iRight - 1;
	if( area->iBottom >= ClippingRect.iBottom )
		area->iBottom = ClippingRect.iBottom - 1;
	//CHECKF(area->iLeft >= ClippingRect.iLeft );
	//CHECKF(area->iTop >= ClippingRect.iTop );
	//CHECKF(area->iRight <= ClippingRect.iRight );
	//CHECKF(area->iBottom <= ClippingRect.iBottom );

	DestPtr=(pBuffer+(area->iTop*(uiDestPitchBYTES/2))+area->iLeft);
	width=area->iRight-area->iLeft+1;
	height=area->iBottom-area->iTop+1;
	LineSkip=(uiDestPitchBYTES-(width*2));

	CHECKF(width >=1);
	CHECKF(height >=1);

#ifdef JA2_INLINE_ASM
	__asm {
		mov		esi, OFFSET IntensityTable
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, LineSkip
		mov		edx, height

BlitNewLine:
		mov		ecx, width

BlitLine:
		mov		ax, [edi]
		mov		ax, [esi+eax*2]
		mov		[edi], ax
		add		edi, 2
		dec		ecx
		jnz		BlitLine

		add		edi, ebx
		dec		edx
		jnz		BlitNewLine
}
#else
	{
		UINT16 *pDst = DestPtr;
		INT32 h = height;
		do
		{
			INT32 w = width;
			do
			{
				*pDst = IntensityTable[*pDst];
				pDst++;
			} while (--w != 0);
			pDst = (UINT16 *)((UINT8 *)pDst + LineSkip);
		} while (--h != 0);
	}
#endif

	return(TRUE);
}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferMonoShadow

	Uses a bitmap an 8BPP template for blitting. Anywhere a 1 appears in the bitmap, a shadow
	is blitted to the destination (a black pixel). Any other value above zero is considered a
	forground color, and zero is background. If the parameter for the background color is zero,
	transparency is used for the background.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferMonoShadow( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, UINT16 usForeground, UINT16 usBackground)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ebx, ebx
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		ebx, ebx

BlitNTL4:

		mov		bl, [esi]
		cmp		bl, 1
		jb		BlitNTL5

		// write a black shadow
		xor		ax, ax
		mov		[edi], ax

		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitNTL5:
		or		bl, bl
		jz		BlitNTL6

		mov		ax, usForeground
		mov		[edi], ax

		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitNTL6:
		cmp		usBackground, 0
		je		BlitNTL7

		mov		ax, usBackground
		mov		[edi], ax

BlitNTL7:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:
		and		ecx, 07fH

		mov		ax, usBackground
		or		ax, ax
		jz		BTrans1

		rep		stosw
		jmp		BlitDispatch

BTrans1:
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
			}
			else if (b & 0x80)
			{
				UINT32 n = b & 0x7F;
				if (usBackground != 0)
				{
					for (UINT32 i = 0; i < n; i++)
					{
						*(UINT16 *)pDst = usBackground;
						pDst += 2;
					}
				}
				else
					pDst += n * 2;
			}
			else
			{
				do
				{
					if (*pSrc != 0)
						*(UINT16 *)pDst = 0;
					else if (usBackground != 0)
						*(UINT16 *)pDst = usBackground;
					pSrc++;
					pDst += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/*
BOOLEAN Blt8BPPDataTo16BPPBufferFullTransparent( HVOBJECT hDestVObject, HVOBJECT hSrcVObject, UINT16 usX, UINT16 usY, SGPRect *srcRect )
{
	UINT32 uiSrcStart, uiDestStart, uiNumLines, uiLineSize;
//	UINT32 rows, cols;
	UINT8 *pSrc; //, *pSrcTemp;
	UINT16 *pDest; //*pDestTemp,
	UINT32	uiSrcPitch, uiDestPitch;
	UINT16 *p16BPPPalette;
	UINT16 usEffectiveSrcWidth;
	UINT16 usEffectiveDestWidth;
	UINT16 us16BPPSrcTransColor;
	UINT16 us16BPPDestTransColor;
//	UINT16 us16BPPValue;
	UINT32 count;
	UINT8	maskcolor;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( hDestVObject != NULL );

	// Validations
	CHECKF( usX >= 0 );
	CHECKF( usY >= 0 );
	CHECKF( srcRect->iRight > srcRect->iLeft );
	CHECKF( srcRect->iBottom > srcRect->iTop );

	p16BPPPalette = hSrcVObject->p16BPPPalette;
	CHECKF( p16BPPPalette != NULL );

	// Lock Data
	pSrc = LockVideoObjectBuffer( hSrcVObject, &uiSrcPitch );

	// Effective width ( in PIXELS ) is Pitch ( in bytes ) converted to pitch ( IN PIXELS )
	usEffectiveSrcWidth = (UINT16)( uiSrcPitch / ( hSrcVObject->ubBitDepth / 8 ) );

	pDest = (UINT16*)LockVideoObjectBuffer( hDestVObject, &uiDestPitch );

	// Effective width ( in PIXELS ) is Pitch ( in bytes ) converted to pitch ( IN PIXELS )
	usEffectiveDestWidth = (UINT16)( uiDestPitch / ( hDestVObject->ubBitDepth / 8 ) );

	// Determine memcopy coordinates
	uiSrcStart = srcRect->iTop * usEffectiveSrcWidth + srcRect->iLeft;
	uiDestStart = usY * usEffectiveDestWidth + usX;
	uiNumLines = ( srcRect->iBottom - srcRect->iTop );
	uiLineSize = ( srcRect->iRight - srcRect->iLeft );

	CHECKF( hDestVObject->usWidth >= uiLineSize );
	CHECKF( hDestVObject->usHeight >= uiNumLines );

	// Find 16 BPP transparent color
	us16BPPSrcTransColor = Get16BPPColor( hSrcVObject->TransparentColor );
	for(count=0; (count < 256) && (p16BPPPalette[count]!=us16BPPSrcTransColor); count++);

	if(count==256)
	{
		DebugMsg(TOPIC_VIDEOOBJECT, DBG_LEVEL_2, String( "Transparency color does not exist in palette table for source object" ));
		maskcolor=0;
	}
	else
			maskcolor=(UINT8)count;

	us16BPPDestTransColor = Get16BPPColor( hDestVObject->TransparentColor );

	// Convert to Pixel specification
	pDest = pDest + uiDestStart;
	pSrc =	pSrc + uiSrcStart;

	__asm {
		mov		esi, pSrc						// pointer to current line start address in source
		mov		edi, pDest					// pointer to current line start address in destination
		mov		ecx, uiNumLines			// line counter (goes top to bottom)
		mov		edx, p16BPPPalette

		mov		ebx, uiLineSize			// column counter (goes right to left)
		dec		ebx

ReadMask:
		mov		ax, [edi+ebx*2]
		cmp		ax, us16BPPDestTransColor
		je		NextColumn
		xor		eax, eax						// clear out the top 24 bits
		mov		al, [esi+ebx]
		cmp		al, maskcolor
		je		NextColumn

		shl		eax, 1							// make it into a word index
		mov		ax, [edx+eax]				// get 16-bit version of 8-bit pixel
		mov		[edi+ebx*2], ax

NextColumn:
		dec		ebx									// decrement column counter
		jns		ReadMask						// loop until one line is done

		dec		ecx									// check line counter
		jz		DoneBlit						// done blitting, exit

		add		esi, uiSrcPitch			// move line pointers down one line
		add		edi, uiDestPitch
		mov		ebx, uiLineSize			// column counter (goes right to left)
		dec		ebx
		jmp		ReadMask						// back into blitting on next line

DoneBlit:											// finished blit
		}

	ReleaseVideoObjectBuffer( hSrcVObject );
	ReleaseVideoObjectBuffer( hDestVObject );

	return( TRUE );

}	*/




// UTILITY FUNCTIONS FOR BLITTING
/*
BOOLEAN ClipReleatedSrcAndDestRectangles( HVOBJECT hDestVObject, HVOBJECT hSrcVObject, RECT *DestRect, RECT *SrcRect )
{

	Assert( hDestVObject != NULL );
	Assert( hSrcVObject != NULL );

	// Check for invalid start positions and clip by ignoring blit
	if ( DestRect->iLeft >= hDestVObject->usWidth || DestRect->iTop >= hDestVObject->usHeight )
	{
		return( FALSE );
	}

	if ( SrcRect->iLeft >= hSrcVObject->usWidth || SrcRect->iTop >= hSrcVObject->usHeight )
	{
		return( FALSE );
	}

	// For overruns
	// Clip destination rectangles
	if ( DestRect->iRight > hDestVObject->usWidth )
	{
		// Both have to be modified or by default streching occurs
		DestRect->iRight = hDestVObject->usWidth;
		SrcRect->iRight = SrcRect->iLeft + ( DestRect->iRight - DestRect->iLeft );
	}
	if ( DestRect->iBottom > hDestVObject->usHeight )
	{
		// Both have to be modified or by default streching occurs
		DestRect->iBottom = hDestVObject->usHeight;
		SrcRect->iBottom = SrcRect->iTop + ( DestRect->iBottom - DestRect->iTop );
	}

	// Clip src rectangles
	if ( SrcRect->iRight > hSrcVObject->usWidth )
	{
		// Both have to be modified or by default streching occurs
		SrcRect->iRight = hSrcVObject->usWidth;
		DestRect->iRight = DestRect->iLeft	+ ( SrcRect->iRight - SrcRect->iLeft );
	}
	if ( SrcRect->iBottom > hSrcVObject->usHeight )
	{
		// Both have to be modified or by default streching occurs
		SrcRect->iBottom = hSrcVObject->usHeight;
		DestRect->iBottom = DestRect->iTop + ( SrcRect->iBottom - SrcRect->iTop );
	}

	// For underruns
	// Clip destination rectangles
	if ( DestRect->iLeft < 0 )
	{
		// Both have to be modified or by default streching occurs
		DestRect->iLeft = 0;
		SrcRect->iLeft = SrcRect->iRight - ( DestRect->iRight - DestRect->iLeft );
	}
	if ( DestRect->iTop < 0 )
	{
		// Both have to be modified or by default streching occurs
		DestRect->iTop = 0;
		SrcRect->iTop = SrcRect->iBottom - ( DestRect->iBottom - DestRect->iTop );
	}

	// Clip src rectangles
	if ( SrcRect->iLeft < 0 )
	{
		// Both have to be modified or by default streching occurs
		SrcRect->iLeft = 0;
		DestRect->iLeft = DestRect->iRight	- ( SrcRect->iRight - SrcRect->iLeft );
	}
	if ( SrcRect->iTop < 0 )
	{
		// Both have to be modified or by default streching occurs
		SrcRect->iTop = 0;
		DestRect->iTop = DestRect->iBottom - ( SrcRect->iBottom - SrcRect->iTop );
	}

	return( TRUE );
}


BOOLEAN FillSurface( HVOBJECT hDestVObject, blt_fx *pBltFx )
{
	DDBLTFX				BlitterFX;

	Assert( hDestVObject != NULL );
	CHECKF( pBltFx != NULL );

	BlitterFX.dwSize = sizeof( DDBLTFX );
	BlitterFX.dwFillColor = pBltFx->ColorFill;

	DDBltSurface( (LPDIRECTDRAWSURFACE2)hDestVObject->pSurfaceData, NULL, NULL, NULL, DDBLT_COLORFILL, &BlitterFX );

	if ( hDestVObject->fFlags & VOBJECT_VIDEO_MEM_USAGE && !hDestVObject->fFlags & VOBJECT_RESERVED_SURFACE )
	{
		UpdateBackupSurface( hDestVObject );
	}

	return( TRUE );
}

BOOLEAN FillSurfaceRect( HVOBJECT hDestVObject, blt_fx *pBltFx )
{
	DDBLTFX				BlitterFX;

	Assert( hDestVObject != NULL );
	CHECKF( pBltFx != NULL );

	BlitterFX.dwSize = sizeof( DDBLTFX );
	BlitterFX.dwFillColor = pBltFx->ColorFill;

	DDBltSurface( (LPDIRECTDRAWSURFACE2)hDestVObject->pSurfaceData, (LPRECT)&(pBltFx->FillRect), NULL, NULL, DDBLT_COLORFILL, &BlitterFX );

	if ( hDestVObject->fFlags & VOBJECT_VIDEO_MEM_USAGE && !hDestVObject->fFlags & VOBJECT_RESERVED_SURFACE )
	{
		UpdateBackupSurface( hDestVObject );
	}

	return( TRUE );
}


BOOLEAN BltVObjectUsingDD( HVOBJECT hDestVObject, HVOBJECT hSrcVObject, UINT32 fBltFlags, INT32 iDestX, INT32 iDestY, RECT *SrcRect )
{
	UINT32		uiDDFlags;
	RECT			DestRect;

	// Blit using the correct blitter
	if ( fBltFlags & VO_BLT_FAST )
	{

		// Validations
		CHECKF( iDestX >= 0 );
		CHECKF( iDestY >= 0 );

		// Default flags
		uiDDFlags = 0;

		// Convert flags into DD flags, ( for transparency use, etc )
		if ( fBltFlags & VO_BLT_USECOLORKEY )
		{
			uiDDFlags != DDBLTFAST_SRCCOLORKEY;
		}

		// Convert flags into DD flags, ( for transparency use, etc )
		if ( fBltFlags & VO_BLT_USEDESTCOLORKEY )
		{
			uiDDFlags != DDBLTFAST_DESTCOLORKEY;
		}

		if ( uiDDFlags == 0 )
		{
			// Default here is no colorkey
			uiDDFlags = DDBLTFAST_NOCOLORKEY;
		}

		DDBltFastSurface( (LPDIRECTDRAWSURFACE2)hDestVObject->pSurfaceData, iDestX, iDestY, (LPDIRECTDRAWSURFACE2)hSrcVObject->pSurfaceData, SrcRect, uiDDFlags );

	}
	else
	{
		// Normal, specialized blit for clipping, etc

		// Default flags
		uiDDFlags = DDBLT_WAIT;

		// Convert flags into DD flags, ( for transparency use, etc )
		if ( fBltFlags & VO_BLT_USECOLORKEY )
		{
			uiDDFlags |= DDBLT_KEYSRC;
		}

		// Setup dest rectangle
		DestRect.top =	(int)iDestY;
		DestRect.left = (int)iDestX;
		DestRect.bottom = (int)iDestY + ( SrcRect->iBottom - SrcRect->iTop );
		DestRect.right = (int)iDestX + ( SrcRect->iRight - SrcRect->iLeft );

		// Do Clipping of rectangles
		if ( !ClipReleatedSrcAndDestRectangles( hDestVObject, hSrcVObject, &DestRect, SrcRect ) )
		{
			// Returns false because dest start is > dest size
			return( TRUE );
		}

		DDBltSurface( (LPDIRECTDRAWSURFACE2)hDestVObject->pSurfaceData, &DestRect, (LPDIRECTDRAWSURFACE2)hSrcVObject->pSurfaceData,
							SrcRect, uiDDFlags, NULL );

	}

	// Update backup surface with new data
	if ( hDestVObject->fFlags & VOBJECT_VIDEO_MEM_USAGE && !hDestVObject->fFlags & VOBJECT_RESERVED_SURFACE )
	{
		UpdateBackupSurface( hDestVObject );
	}

	return( TRUE );
}


// Blt to backup buffer
BOOLEAN UpdateBackupSurface( HVOBJECT hVObject )
{
	RECT		aRect;

	// Assertions
	Assert( hVObject != NULL );

	// Validations
	CHECKF( hVObject->pSavedSurfaceData != NULL );

	aRect.top = (int)0;
	aRect.left = (int)0;
	aRect.bottom = (int)hVObject->usHeight;
	aRect.right = (int)hVObject->usWidth;

	// Copy all contents into backup buffer
	DDBltFastSurface( (LPDIRECTDRAWSURFACE2)hVObject->pSurfaceData, 0, 0, (LPDIRECTDRAWSURFACE2)hVObject->pSavedSurfaceData, &aRect, DDBLTFAST_NOCOLORKEY );

	return( TRUE );

}

*/


BOOLEAN FillRect16BPP(UINT16 *pBuffer, UINT32 uiDestPitchBYTES, INT32 x1, INT32 y1, INT32 x2, INT32 y2, UINT16 color)
{
INT32		x1real, y1real, x2real, y2real;
UINT32	linelength, lines, lineskip;
UINT16		*startoffset;

	// check parameters
	Assert(pBuffer!=NULL);
	Assert(uiDestPitchBYTES > 0);
	Assert(x2 > x1);
	Assert(y2 > y1);

	// clip edges of rect if hanging off screen

	x1real=__max(0, x1);
	x2real=__min(639, x2);
	y1real=__max(0, y1);
	y2real=__min(479, y2);

	startoffset=pBuffer+(y1real*uiDestPitchBYTES/2)+x1real;
	lines=y2real-y1real+1;
	linelength=x2real-x1real+1;
	lineskip=uiDestPitchBYTES-(linelength*2);

#ifdef JA2_INLINE_ASM
	__asm {
		mov		edi, startoffset
		mov		ax, color
		shl		eax, 16
		mov		ax, color
		mov		edx, lines
		mov		ebx, linelength

// edi = destination pointer
// eax = dword of color value
// ebx = line length
// ecx = column counter
// edx = row counter

LineLoop:
		mov		ecx, ebx

		clc
		rcr		ecx, 1
		jnc		FL2

		mov		[edi], ax
		add		edi, 2

FL2:
		or		ecx, ecx
		jz		FillLineEnd

		rep		stosd

FillLineEnd:
		add		edi, lineskip
		dec		edx
		jnz		LineLoop

	}
#else
{
	UINT8 *pDst = (UINT8 *)startoffset;
	UINT32 row, col;
	for (row = 0; row < lines; row++)
	{
		UINT16 *p = (UINT16 *)pDst;
		for (col = 0; col < linelength; col++)
			*p++ = color;
		pDst = (UINT8 *)p + lineskip;
	}
}
#endif
	return(TRUE);
}


/**********************************************************************************************
 BltIsClippedOrOffScreen

	Determines whether a given blit will need clipping or not. Returns TRUE/FALSE.

**********************************************************************************************/
CHAR8 BltIsClippedOrOffScreen( HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion )
{
	UINT32 usHeight, usWidth;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}


	// Calculate rows hanging off each side of the screen
	gLeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	gRightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	gTopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	gBottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	gfUsePreCalcSkips = TRUE;

	// check if whole thing is clipped
	if((gLeftSkip >=(INT32)usWidth) || (gRightSkip >=(INT32)usWidth))
		return(-1 );

	// check if whole thing is clipped
	if((gTopSkip >=(INT32)usHeight) || (gBottomSkip >=(INT32)usHeight))
		return(-1 );


	if ( gLeftSkip )
		return( TRUE );

	if ( gRightSkip )
		return( TRUE );

	if ( gTopSkip )
		return( TRUE );

	if ( gBottomSkip )
		return( TRUE );


	return(FALSE);
}




// Blt8BPPDataTo16BPPBufferOutline
// ATE New blitter for rendering a differrent color for value 254. Can be transparent if fDoOutline is FALSE
BOOLEAN Blt8BPPDataTo16BPPBufferOutline( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT16 *p16BPPPalette;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	p16BPPPalette = hSrcVObject->pShadeCurrent;

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL5

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL5


BlitNTL6:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRows = usHeight;

		for (;;)
		{
			UINT8 ubCount = *pSrc++;
			if (ubCount & 0x80)
			{
				pDst += (ubCount & 0x7F) * 2;
			}
			else if (ubCount == 0)
			{
				if (--uiRows == 0)
					break;
				pDst += (INT32)LineSkip;
			}
			else
			{
				do
				{
					UINT8 ubIndex = *pSrc++;
					if (ubIndex != 254)
						*(UINT16 *)pDst = p16BPPPalette[ubIndex];
					else if ((UINT8)fDoOutline == 1)
						*(UINT16 *)pDst = (UINT16)s16BPPColor;
					pDst += 2;
				} while (--ubCount);
			}
		}
		usHeight = uiRows;
	}
#endif

	return(TRUE);

}


// ATE New blitter for rendering a differrent color for value 254. Can be transparent if fDoOutline is FALSE
BOOLEAN Blt8BPPDataTo16BPPBufferOutlineClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline, SGPRect *clipregion )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;
	UINT16 *p16BPPPalette;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	p16BPPPalette = hSrcVObject->pShadeCurrent;

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:
		xor		eax, eax

		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL2

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *esi = SrcPtr;
		UINT8 *edi = DestPtr;
		UINT32 ecx = 0;
		UINT8 b;

		if (TopSkip != 0)
		{
			do
			{
				b = *esi++;
				if (b == 0)
				{
					TopSkip--;
				}
				else if (!(b & 0x80))
				{
					esi += b;
				}
			} while (TopSkip != 0);
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0)
			goto BlitLineSetup;

LeftSkipLoop:
		b = *esi++;
		ecx = b;
		if (b & 0x80)
			goto LSTrans;

		if (ecx == (UINT32)LSCount)
		{
			esi += ecx;
			goto BlitLineSetup;
		}
		if (ecx < (UINT32)LSCount)
		{
			esi += ecx;
			LSCount -= (INT32)ecx;
			goto LeftSkipLoop;
		}
		esi += LSCount;
		ecx -= (UINT32)LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

LSTrans:
		ecx &= 0x7f;
		if (ecx == (UINT32)LSCount)
			goto BlitLineSetup;
		if (ecx < (UINT32)LSCount)
		{
			LSCount -= (INT32)ecx;
			goto LeftSkipLoop;
		}
		ecx -= (UINT32)LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitTransparent;

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;

		b = *esi++;
		ecx = b;
		if (b & 0x80)
			goto BlitTransparent;

BlitNonTransLoop:
		if (ecx > (UINT32)LSCount)
		{
			Unblitted = ecx - (UINT32)LSCount;
			ecx = (UINT32)LSCount;
		}
		LSCount -= (INT32)ecx;

		{
			UINT8 cl = (UINT8)ecx;
			do
			{
				UINT8 px = *esi;
				if (px == 254)
				{
					if (fDoOutline == 1)
						*(UINT16 *)edi = (UINT16)s16BPPColor;
				}
				else
				{
					*(UINT16 *)edi = p16BPPPalette[px];
				}
				esi++;
				edi += 2;
				cl--;
			} while (cl != 0);
		}
		esi += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		ecx &= 0x7f;
		if (ecx > (UINT32)LSCount)
			ecx = (UINT32)LSCount;
		LSCount -= (INT32)ecx;
		edi += ecx * 2;
		goto BlitDispatch;

RightSkipLoop:
		do
		{
			b = *esi++;
		} while (b != 0);

		BlitHeight--;
		if (BlitHeight == 0)
			goto BlitDone;
		edi += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}


BOOLEAN Blt8BPPDataTo16BPPBufferOutlineZClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline, SGPRect *clipregion )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;
	UINT16 *p16BPPPalette;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);

	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	p16BPPPalette = hSrcVObject->pShadeCurrent;

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, usZValue
		cmp		ax, [ebx]
		jb		BlitNTL2

		// CHECK FOR OUTLINE...
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL2

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:

		//Write to z-buffer
		mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		inc		ebx
		inc		ebx
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
{
	const UINT8 *s = (const UINT8 *)SrcPtr;
	UINT8 *d = (UINT8 *)DestPtr;
	UINT8 *z = (UINT8 *)ZPtr;
	const UINT16 *pal = (const UINT16 *)p16BPPPalette;
	UINT32 c = 0;
	UINT32 ls;
	UINT32 unb = 0;

	if (TopSkip != 0)
	{
		for (;;)
		{
			c = *s++;
			if (c & 0x80) continue;
			if (c == 0)
			{
				if (--TopSkip == 0) break;
				continue;
			}
			s += c;
		}
	}

a64_LeftSkipSetup:
	unb = 0;
	ls = (UINT32)LeftSkip;
	if (ls == 0) goto a64_BlitLineSetup;

a64_LeftSkipLoop:
	c = *s++;
	if (c & 0x80) goto a64_LSTrans;
	if (c == ls)
	{
		s += c;
		goto a64_BlitLineSetup;
	}
	if (c < ls)
	{
		s += c;
		ls -= c;
		goto a64_LeftSkipLoop;
	}
	s += ls;
	c -= ls;
	ls = (UINT32)BlitLength;
	unb = 0;
	goto a64_BlitNonTransLoop;

a64_LSTrans:
	c &= 0x7F;
	if (c == ls) goto a64_BlitLineSetup;
	if (c < ls)
	{
		ls -= c;
		goto a64_LeftSkipLoop;
	}
	c -= ls;
	ls = (UINT32)BlitLength;
	unb = 0;
	goto a64_BlitTransparent;

a64_BlitLineSetup:
	ls = (UINT32)BlitLength;
	unb = 0;

a64_BlitDispatch:
	if (ls == 0) goto a64_RightSkipLoop;
	c = *s++;
	if (c & 0x80) goto a64_BlitTransparent;

a64_BlitNonTransLoop:
	if (c > ls)
	{
		unb = c - ls;
		c = ls;
	}
	ls -= c;
	{
		UINT8 cnt = (UINT8)c;
		do
		{
			UINT16 zv = *(UINT16 *)z;
			if (usZValue >= zv)
			{
				if (*s == 254)
				{
					if (fDoOutline == 1)
						*(UINT16 *)d = (UINT16)s16BPPColor;
				}
				else
				{
					*(UINT16 *)z = usZValue;
					*(UINT16 *)d = pal[*s];
				}
			}
			s++;
			d += 2;
			z += 2;
			cnt--;
		} while (cnt != 0);
	}
	s += unb;
	goto a64_BlitDispatch;

a64_BlitTransparent:
	c &= 0x7F;
	if (c > ls) c = ls;
	ls -= c;
	d += c * 2;
	z += c * 2;
	goto a64_BlitDispatch;

a64_RightSkipLoop:
	while (*s++ != 0) {}
	if (--BlitHeight == 0) goto a64_BlitDone;
	d += LineSkip;
	z += LineSkip;
	goto a64_LeftSkipSetup;

a64_BlitDone:
	;
}
#endif

	return(TRUE);

}


BOOLEAN Blt8BPPDataTo16BPPBufferOutlineZPixelateObscuredClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline, SGPRect *clipregion )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;
	UINT16 *p16BPPPalette;
	UINT32 uiLineFlag;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);

	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	uiLineFlag=(iTempY&1);


#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, usZValue
		cmp		ax, [ebx]
		jb		BlitNTL8

		// Write it now!
		jmp BlitNTL7

BlitNTL8:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL2
		jmp		BlitNTL9


BlitNTL6:

		test	edi, 2
		jnz		BlitNTL2

BlitNTL7:

		mov		[ebx], ax

BlitNTL9:

		// CHECK FOR OUTLINE...
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL3

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL2

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL2

BlitNTL3:

		//Write to z-buffer
		mov		[ebx], ax

		xor		eax, eax

		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		inc		ebx
		inc		ebx
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1

		jmp		LeftSkipSetup


BlitDone:
	}
#else
{
	UINT8 *esi = SrcPtr;
	UINT8 *edi = DestPtr;
	UINT8 *ebx = ZPtr;
	UINT32 ecx = 0;
	UINT16 ax = 0;

	if (TopSkip != 0)
	{
TopSkipLoop:
		ecx = *esi++;
		if (ecx & 0x80) goto TopSkipLoop;
		if (ecx == 0)
		{
			if (--TopSkip != 0) goto TopSkipLoop;
		}
		else
		{
			esi += ecx;
			goto TopSkipLoop;
		}
	}

LeftSkipSetup:
	Unblitted = 0;
	LSCount = LeftSkip;
	if (LeftSkip == 0) goto BlitLineSetup;

LeftSkipLoop:
	ecx = *esi++;
	if (ecx & 0x80) goto LSTrans;

	if (ecx == (UINT32)LSCount) goto LSSkip2;
	if (ecx < (UINT32)LSCount) goto LSSkip1;

	esi += LSCount;
	ecx -= LSCount;
	LSCount = BlitLength;
	Unblitted = 0;
	goto BlitNonTransLoop;

LSSkip2:
	esi += ecx;
	goto BlitLineSetup;

LSSkip1:
	esi += ecx;
	LSCount -= ecx;
	goto LeftSkipLoop;

LSTrans:
	ecx &= 0x7f;
	if (ecx == (UINT32)LSCount) goto BlitLineSetup;
	if (ecx < (UINT32)LSCount) goto LSTrans1;

	ecx -= LSCount;
	LSCount = BlitLength;
	Unblitted = 0;
	goto BlitTransparent;

LSTrans1:
	LSCount -= ecx;
	goto LeftSkipLoop;

BlitLineSetup:
	LSCount = BlitLength;
	Unblitted = 0;

BlitDispatch:
	if (LSCount == 0) goto RightSkipLoop;

	ecx = *esi++;
	if (ecx & 0x80) goto BlitTransparent;

BlitNonTransLoop:
	if (ecx > (UINT32)LSCount)
	{
		ecx -= LSCount;
		Unblitted = ecx;
		ecx = LSCount;
	}
	LSCount -= ecx;
	ecx &= 0xff;

	do
	{
		ax = usZValue;
		if (!(ax < *(UINT16 *)ebx))
		{
			*(UINT16 *)ebx = ax;
		}
		else if (uiLineFlag & 1)
		{
			if (!((uintptr_t)edi & 2)) goto BlitNTL2;
		}
		else
		{
			if ((uintptr_t)edi & 2) goto BlitNTL2;
			*(UINT16 *)ebx = ax;
		}

		// al is clobbered by the palette index read; the Z value keeps only its high byte
		if (*esi == 254)
		{
			if (fDoOutline == 1)
			{
				*(UINT16 *)edi = (UINT16)s16BPPColor;
			}
			goto BlitNTL2;
		}

		ax = (UINT16)((ax & 0xff00) | *esi);
		*(UINT16 *)ebx = ax;
		*(UINT16 *)edi = p16BPPPalette[*esi];

BlitNTL2:
		esi++;
		edi += 2;
		ebx += 2;
		ecx = (ecx - 1) & 0xff;
	} while (ecx != 0);

	esi += Unblitted;
	goto BlitDispatch;

BlitTransparent:
	ecx &= 0x7f;
	if (ecx > (UINT32)LSCount) ecx = LSCount;
	LSCount -= ecx;
	ecx += ecx;
	edi += ecx;
	ebx += ecx;
	goto BlitDispatch;

RightSkipLoop:
	while (*esi++ != 0) {}

	if (--BlitHeight == 0) goto BlitDone;
	edi += LineSkip;
	ebx += LineSkip;
	uiLineFlag ^= 1;
	goto LeftSkipSetup;

BlitDone:;
}
#endif

	return(TRUE);

}



BOOLEAN Blt8BPPDataTo16BPPBufferOutlineShadow( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT16 *p16BPPPalette;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	p16BPPPalette = hSrcVObject->pShadeCurrent;

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		xor		eax, eax
		mov		al, [esi]
		cmp		al, 254
		je		BlitNTL5

		mov		ax, [edi]
		mov		ax, ShadeTable[eax*2]
		mov		[edi], ax


BlitNTL5:
		inc		esi
		add		edi, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		for (;;)
		{
			UINT8 c = *pSrc++;
			if (c == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
			}
			else if (c & 0x80)
			{
				pDst += (c & 0x7F) * 2;
			}
			else
			{
				do
				{
					UINT8 idx = *pSrc++;
					if (idx != 254)
					{
						UINT16 *pPix = (UINT16 *)pDst;
						*pPix = ShadeTable[*pPix];
					}
					pDst += 2;
				} while (--c);
			}
		}
	}
#endif

	return(TRUE);

}



BOOLEAN Blt8BPPDataTo16BPPBufferOutlineShadowClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET ShadeTable
		xor		eax, eax
		mov		ebx, TopSkip
		xor		ecx, ecx

		or		ebx, ebx							// check for nothing clipped on top
		jz		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine


// Check for outline as well
		mov		cl, [esi]
		cmp		cl, 254
		je		TopSkipLoop
//

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		ebx
		jnz		TopSkipLoop




LeftSkipSetup:

		mov		Unblitted, 0
		mov		ebx, LeftSkip					// check for nothing clipped on the left
		or		ebx, ebx
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, ebx
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, ebx							// skip partial run, jump into normal loop for rest
		sub		ecx, ebx
		mov		ebx, BlitLength
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		ebx, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, ebx
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, ebx							// skip partial run, jump into normal loop for rest
		mov		ebx, BlitLength
		jmp		BlitTransparent


LSTrans1:
		sub		ebx, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop




BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		ebx, BlitLength
		mov		Unblitted, 0

BlitDispatch:

		or		ebx, ebx							// Check to see if we're done blitting
		jz		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:

		cmp		ecx, ebx
		jbe		BNTrans1

		sub		ecx, ebx
		mov		Unblitted, ecx
		mov		ecx, ebx

BNTrans1:
		sub		ebx, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitLineEnd

BlitNTL4:

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		mov		ax, [edi+4]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		mov		ax, [edi+6]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
		cmp		ecx, ebx
		jbe		BTrans1

		mov		ecx, ebx

BTrans1:

		sub		ebx, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *esi = SrcPtr;
		UINT8 *edi = DestPtr;
		UINT32 ebx = (UINT32)TopSkip;
		UINT32 ecx = 0;
		UINT32 uiBlitHeight = (UINT32)BlitHeight;

		if (ebx != 0)
		{
TopSkipLoop:
			ecx = *esi++;
			if (ecx & 0x80)
				goto TopSkipLoop;
			if (ecx == 0)
			{
				ebx--;
				if (ebx != 0)
					goto TopSkipLoop;
				goto LeftSkipSetup;
			}
			// outline marker: don't skip the data
			if (*esi == 254)
				goto TopSkipLoop;
			esi += ecx;
			goto TopSkipLoop;
		}

LeftSkipSetup:
		Unblitted = 0;
		ebx = (UINT32)LeftSkip;
		if (ebx == 0)
			goto BlitLineSetup;

LeftSkipLoop:
		ecx = *esi++;
		if (ecx & 0x80)
		{
			ecx &= 0x7F;
			if (ecx == ebx)
				goto BlitLineSetup;
			if (ecx < ebx)
			{
				ebx -= ecx;
				goto LeftSkipLoop;
			}
			ecx -= ebx;
			ebx = (UINT32)BlitLength;
			goto BlitTransparent;
		}

		if (ecx == ebx)
		{
			esi += ecx;
			goto BlitLineSetup;
		}
		if (ecx < ebx)
		{
			esi += ecx;
			ebx -= ecx;
			goto LeftSkipLoop;
		}
		esi += ebx;
		ecx -= ebx;
		ebx = (UINT32)BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

BlitLineSetup:
		ebx = (UINT32)BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (ebx == 0)
			goto RightSkipLoop;

		ecx = *esi++;
		if (ecx & 0x80)
			goto BlitTransparent;

BlitNonTransLoop:
		if (ecx > ebx)
		{
			Unblitted = ecx - ebx;
			ecx = ebx;
		}
		ebx -= ecx;

		// shade the destination pixels in place; source bytes are only skipped
		for (UINT32 i = 0; i < ecx; i++)
		{
			UINT16 pix;
			memcpy(&pix, edi, 2);
			pix = ShadeTable[pix];
			memcpy(edi, &pix, 2);
			edi += 2;
		}
		esi += ecx;
		esi += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		ecx &= 0x7F;
		if (ecx > ebx)
			ecx = ebx;
		ebx -= ecx;
		edi += ecx * 2;
		goto BlitDispatch;

RightSkipLoop:
		while (*esi++ != 0)
			;

		uiBlitHeight--;
		if (uiBlitHeight == 0)
			goto BlitDone;
		edi += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}


BOOLEAN Blt8BPPDataTo16BPPBufferOutlineZ( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));


	// Compressed sequence consist of multiple subsequences of transparent and non - transparent bytes(SirTech have transparent color as zero).
	// Every subsequence on transparent bytes is replaced by one byte with highest bit set to 1. Lower 7 bits hold number of transparent bytes.
	// If sequence of transparent bytes is longer than 127, then new byte for transparent bytes encoding used and so on.

	// One service byte used before subsequence of non - transparent bytes. Its highest bit is set to 0. 
	// Lower 7 bits hold number of non - transparent byte in subsequence. 
	// If non - transparent bytes subsequence exceeds 127, new service byte is used and so on.
	// Every row has zero byte on its end.


#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr // Load source pixel data to ESI, starting at the place SrcPtr is pointing to.
		mov		edi, DestPtr // Load destination buffer to EDI, starting at the place DestPtr is pointing to.
		mov		edx, p16BPPPalette // Load 16 bit palette to EDX
		xor		eax, eax // Zero EAX
		mov		ebx, ZPtr // Load zbuffer to EBX
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi] // Read a byte from source and load it to CL. CL is the least signifigant byte of CX, which is the least significant word of ECX
		inc		esi // Go forward one byte in source data
		or		cl, cl
		js		BlitTransparent // if highest bit is 1 -> we have transparent pixels
		jz		BlitDoneLine // Zero means end of a row

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		// Do not draw pixel if its z value is less than Z-buffer
		mov		ax, usZValue // Move Z value we want to compare to, to EAX
		cmp		ax, [ebx] // Compare against the Z-buffer
		jb		BlitNTL5

		// CHECK FOR OUTLINE, BLIT DIFFERENTLY IF WE WANT IT TO!
		mov		al, [esi] // Load byte from source into AL
		cmp		al, 254
		jne		BlitNTL6

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline; // Load BOOLEAN fDoOutline to AL
		cmp		al,	1 // Check if it's TRUE
		jne		BlitNTL5 // Jump if FALSE

		mov		ax, s16BPPColor // Load s16BPPColor value to AX
		mov		[edi], ax // Load color to destination
		jmp		BlitNTL5

BlitNTL6:

		//Donot write to z-buffer
		mov		[ebx], ax // Original comment says to not write to zBuffer. This writes gibberish there so is most likely wrong.

		xor		ah, ah
		mov		al, [esi] // Load byte from source into AL
		mov		ax, [edx+eax*2] // Load value from address EDX+EAX*2. EDX holds the 16 bit palette.
		mov		[edi], ax // Load AX value into destination buffer, ie. color the destination pixel

BlitNTL5:
		inc		esi // Move a byte forward in source data
		inc		edi // Move a byte forward in destination data. This is duplicated below so we move two bytes forward in destination data due to it being 16 bit.
		inc		ebx // Same thing with Z-buffer.
		inc		edi
		inc		ebx

		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch // Jump to the next blit operation


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add		ecx, ecx
		add		edi, ecx // Add value in ECX to destination buffer
		add		ebx, ecx // Add value in ECX to Z-buffer
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight // Decrement Height by 1. We're going through the blitting source data from the top, one row at a time
		jz		BlitDone // If Height is 0, we're done blitting.
		add		edi, LineSkip // Skip the rest of the current destination line, so we start at the correct spot for the next line blit.
		add		ebx, LineSkip // Same for Z-buffer.
		jmp		BlitDispatch // Jump to the next blit operation


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 cl = *pSrc++;
			if (cl & 0x80)
			{
				UINT32 skip = (UINT32)(cl & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			if (cl == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				continue;
			}
			do
			{
				UINT16 zbuf;
				memcpy(&zbuf, pZ, 2);
				if (!(usZValue < zbuf))
				{
					UINT8 src = *pSrc;
					if (src == 254)
					{
						if ((UINT8)fDoOutline == 1)
						{
							UINT16 c = (UINT16)s16BPPColor;
							memcpy(pDst, &c, 2);
						}
					}
					else
					{
						// original writes (high byte of Z | source byte) into the Z-buffer
						UINT16 zw = (UINT16)((usZValue & 0xFF00) | src);
						memcpy(pZ, &zw, 2);
						UINT16 c = p16BPPPalette[src];
						memcpy(pDst, &c, 2);
					}
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--cl != 0);
		}
	}
#endif

	return(TRUE);

}


BOOLEAN Blt8BPPDataTo16BPPBufferOutlineZPixelateObscured( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;
	UINT32 uiLineFlag;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		mov		ax, usZValue
		cmp		ax, [ebx]
		jbe		BlitNTL8

		// Write it now!
		jmp BlitNTL7

BlitNTL8:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL5
		jmp		BlitNTL9


BlitNTL6:

		test	edi, 2
		jnz		BlitNTL5

BlitNTL7:

		mov		[ebx], ax

BlitNTL9:

		// CHECK FOR OUTLINE, BLIT DIFFERENTLY IF WE WANT IT TO!
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL12

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL5

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL5

BlitNTL12:

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx

		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		xor		uiLineFlag, 1
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 ucCount = *pSrc++;
			if (ucCount == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += (INT32)LineSkip;
				pZ += (INT32)LineSkip;
				uiLineFlag ^= 1;
				continue;
			}
			if (ucCount & 0x80)
			{
				UINT32 uiSkip = (UINT32)(ucCount & 0x7F) * 2;
				pDst += uiSkip;
				pZ += uiSkip;
				continue;
			}

			do
			{
				bool fWriteZ = false;
				bool fDraw = true;

				if (usZValue > *(UINT16 *)pZ)
				{
					fWriteZ = true;
				}
				else if (uiLineFlag & 1)
				{
					fDraw = ((uintptr_t)pDst & 2) != 0;
				}
				else
				{
					fDraw = ((uintptr_t)pDst & 2) == 0;
					fWriteZ = fDraw;
				}

				if (fDraw)
				{
					if (fWriteZ)
						*(UINT16 *)pZ = usZValue;

					if (*pSrc == 254)
					{
						if (fDoOutline == 1)
							*(UINT16 *)pDst = (UINT16)s16BPPColor;
					}
					else
					{
						*(UINT16 *)pDst = p16BPPPalette[*pSrc];
					}
				}

				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--ucCount != 0);
		}
	}
#endif

	return(TRUE);

}


// This is the same as above, but DONOT WRITE to Z!
BOOLEAN Blt8BPPDataTo16BPPBufferOutlineZNB( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, INT16 s16BPPColor, BOOLEAN fDoOutline )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

BlitNTL4:

		mov		ax, usZValue
		cmp		ax, [ebx]
		jb		BlitNTL5

		// CHECK FOR OUTLINE, BLIT DIFFERENTLY IF WE WANT IT TO!
		mov		al, [esi]
		cmp		al, 254
		jne		BlitNTL6

		//		DO OUTLINE
		//		ONLY IF WE WANT IT!
		mov		al, fDoOutline;
		cmp		al,	1
		jne		BlitNTL5

		mov		ax, s16BPPColor
		mov		[edi], ax
		jmp		BlitNTL5

BlitNTL6:

		//Donot write to z-buffer
		//mov		[ebx], ax

		xor		ah, ah
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		inc		edi
		inc		ebx
		inc		edi
		inc		ebx

		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
				continue;
			}
			if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
				continue;
			}
			do
			{
				if (!(usZValue < *(UINT16 *)pZ))
				{
					UINT8 px = *pSrc;
					if (px == 254)
					{
						if (fDoOutline == 1)
							*(UINT16 *)pDst = (UINT16)s16BPPColor;
					}
					else
					{
						*(UINT16 *)pDst = p16BPPPalette[px];
					}
				}
				pSrc++;
				pDst += 2;
				pZ += 2;
			} while (--b != 0);
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensityZ

	Creates a shadow using a brush, but modifies the destination buffer only if the current
	Z level is equal to higher than what's in the Z buffer at that pixel location. It
	updates the Z buffer with the new Z level.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensityZ( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET IntensityTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		xor		eax, eax
		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax
		mov		ax, usZValue
		mov		[ebx], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--usHeight == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					UINT16 z, d;
					memcpy(&z, pZ, 2);
					if (z < usZValue)
					{
						memcpy(&d, pDst, 2);
						d = IntensityTable[d];
						memcpy(pDst, &d, 2);
						memcpy(pZ, &usZValue, 2);
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b != 0);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensityZClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensityZClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET IntensityTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		mov		ax, usZValue
		mov		[ebx], ax

		xor		eax, eax

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT8 *z = ZPtr;
		UINT32 c = 0;
		UINT32 lsc;

		while (TopSkip != 0)
		{
			UINT8 b = *s++;
			if (b & 0x80) continue;
			if (b == 0) { TopSkip--; continue; }
			s += b;
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			lsc = (UINT32)LeftSkip;
			if (lsc == 0) goto BlitLineSetup;

			for (;;)
			{
				UINT8 b = *s++;
				c = b;
				if (b & 0x80)
				{
					c = b & 0x7F;
					if (c == lsc) goto BlitLineSetup;
					if (c < lsc) { lsc -= c; continue; }
					c -= lsc;
					lsc = (UINT32)BlitLength;
					Unblitted = 0;
					goto BlitTransparent;
				}
				if (c == lsc) { s += c; goto BlitLineSetup; }
				if (c < lsc) { s += c; lsc -= c; continue; }
				s += lsc;
				c -= lsc;
				lsc = (UINT32)BlitLength;
				Unblitted = 0;
				goto BlitNonTransLoop;
			}

		BlitLineSetup:
			lsc = (UINT32)BlitLength;
			Unblitted = 0;

		BlitDispatch:
			if (lsc == 0) goto RightSkipLoop;
			c = *s++;
			if (c & 0x80) goto BlitTransparent;

		BlitNonTransLoop:
			if (c > lsc)
			{
				Unblitted = c - lsc;
				c = lsc;
			}
			lsc -= c;
			{
				UINT8 cl = (UINT8)c;
				do
				{
					if (*(UINT16 *)z < usZValue)
					{
						*(UINT16 *)z = usZValue;
						*(UINT16 *)d = IntensityTable[*(UINT16 *)d];
					}
					s++;
					d += 2;
					z += 2;
					cl--;
				} while (cl != 0);
			}
			s += Unblitted;
			goto BlitDispatch;

		BlitTransparent:
			c &= 0x7F;
			if (c > lsc) c = lsc;
			lsc -= c;
			c += c;
			d += c;
			z += c;
			goto BlitDispatch;

		RightSkipLoop:
			while (*s++ != 0) {}

			if (--BlitHeight == 0) break;
			d += LineSkip;
			z += LineSkip;
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensityZNB

	Creates a shadow using a brush, but modifies the destination buffer only if the current
	Z level is equal to higher than what's in the Z buffer at that pixel location. It does
	NOT update the Z buffer with the new Z value.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensityZNB( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex )
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;


	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET IntensityTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

BlitDispatch:

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

BlitNTL4:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL5

		xor		eax, eax
		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL5:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch


BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		usHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 uiRows = usHeight;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--uiRows == 0)
					break;
				pDst += LineSkip;
				pZ += LineSkip;
			}
			else if (b & 0x80)
			{
				uintptr_t skip = (uintptr_t)(b & 0x7F) * 2;
				pDst += skip;
				pZ += skip;
			}
			else
			{
				do
				{
					if (*(UINT16 *)pZ < usZValue)
					{
						UINT16 *pd = (UINT16 *)pDst;
						*pd = IntensityTable[*pd];
					}
					pSrc++;
					pDst += 2;
					pZ += 2;
				} while (--b);
			}
		}
	}
#endif

	return(TRUE);

}

/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensityZNBClip

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, the Z value is
	not updated,	for any non-transparent pixels. The Z-buffer is 16 bit, and	must be the
	same dimensions (including Pitch) as the destination.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensityZNBClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr, *ZPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET IntensityTable
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL2

		xor		eax, eax

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT8 *pZ = ZPtr;
		UINT32 uiCnt = 0;
		UINT32 uiLS = 0;
		UINT32 uiTop = (UINT32)TopSkip;

		while (uiTop != 0)
		{
			UINT8 b = *pSrc++;
			if (b & 0x80) continue;
			if (b == 0) { uiTop--; continue; }
			pSrc += b;
		}

		for (;;)
		{
			// LeftSkipSetup
			Unblitted = 0;
			uiLS = (UINT32)LeftSkip;
			bool fHaveRun = false;
			bool fTransRun = false;

			if (uiLS != 0)
			{
				bool fDone = false;
				while (!fDone)
				{
					UINT8 b = *pSrc++;
					uiCnt = b;
					if (b & 0x80)
					{
						uiCnt &= 0x7F;
						if (uiCnt == uiLS) { fDone = true; }
						else if (uiCnt < uiLS) { uiLS -= uiCnt; }
						else
						{
							uiCnt -= uiLS;
							uiLS = (UINT32)BlitLength;
							Unblitted = 0;
							fHaveRun = true;
							fTransRun = true;
							fDone = true;
						}
					}
					else
					{
						if (uiCnt == uiLS) { pSrc += uiCnt; fDone = true; }
						else if (uiCnt < uiLS) { pSrc += uiCnt; uiLS -= uiCnt; }
						else
						{
							pSrc += uiLS;
							uiCnt -= uiLS;
							uiLS = (UINT32)BlitLength;
							Unblitted = 0;
							fHaveRun = true;
							fTransRun = false;
							fDone = true;
						}
					}
				}
			}

			if (!fHaveRun)
			{
				uiLS = (UINT32)BlitLength;
				Unblitted = 0;
			}

			// BlitDispatch
			for (;;)
			{
				if (!fHaveRun)
				{
					if (uiLS == 0) break;
					UINT8 b = *pSrc++;
					uiCnt = b;
					fTransRun = (b & 0x80) != 0;
				}
				fHaveRun = false;

				if (fTransRun)
				{
					uiCnt &= 0x7F;
					if (uiCnt > uiLS) uiCnt = uiLS;
					uiLS -= uiCnt;
					pDst += uiCnt * 2;
					pZ += uiCnt * 2;
				}
				else
				{
					if (uiCnt > uiLS)
					{
						Unblitted = uiCnt - uiLS;
						uiCnt = uiLS;
					}
					uiLS -= uiCnt;
					UINT8 n = (UINT8)uiCnt;
					do
					{
						if (*(UINT16 *)pZ < usZValue)
							*(UINT16 *)pDst = IntensityTable[*(UINT16 *)pDst];
						pSrc++;
						pDst += 2;
						pZ += 2;
						n--;
					} while (n != 0);
					pSrc += Unblitted;
				}
			}

			// RightSkipLoop
			while (*pSrc++ != 0) {}

			if (--BlitHeight == 0) break;
			pDst += LineSkip;
			pZ += LineSkip;
		}
	}
#endif

	return(TRUE);

}



/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensityClip

	Modifies the destination buffer. Darkens the destination pixels by 25%, using the source
	image as a mask. Any Non-zero index pixels are used to darken destination pixels. Blitter
	clips brush if it doesn't fit on the viewport.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensityClip( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth, Unblitted;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight;
	INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, OFFSET IntensityTable
		xor		eax, eax
		mov		ebx, TopSkip
		xor		ecx, ecx

		or		ebx, ebx							// check for nothing clipped on top
		jz		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		dec		ebx
		jnz		TopSkipLoop




LeftSkipSetup:

		mov		Unblitted, 0
		mov		ebx, LeftSkip					// check for nothing clipped on the left
		or		ebx, ebx
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, ebx
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, ebx							// skip partial run, jump into normal loop for rest
		sub		ecx, ebx
		mov		ebx, BlitLength
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		ebx, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, ebx
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, ebx							// skip partial run, jump into normal loop for rest
		mov		ebx, BlitLength
		jmp		BlitTransparent


LSTrans1:
		sub		ebx, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop




BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		ebx, BlitLength
		mov		Unblitted, 0

BlitDispatch:

		or		ebx, ebx							// Check to see if we're done blitting
		jz		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:

		cmp		ecx, ebx
		jbe		BNTrans1

		sub		ecx, ebx
		mov		Unblitted, ecx
		mov		ecx, ebx

BNTrans1:
		sub		ebx, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		inc		esi
		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		esi, 2
		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitLineEnd

BlitNTL4:

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		mov		ax, [edi+4]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		mov		ax, [edi+6]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		esi, 4
		add		edi, 8
		dec		cl
		jnz		BlitNTL4

BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
		cmp		ecx, ebx
		jbe		BTrans1

		mov		ecx, ebx

BTrans1:

		sub		ebx, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


RightSkipLoop:


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		const UINT8 *s = SrcPtr;
		UINT8 *d = DestPtr;
		UINT32 ebx = TopSkip;
		UINT32 ecx = 0;
		UINT32 unblit = 0;
		INT32 height = BlitHeight;

		while (ebx != 0)
		{
			UINT8 b = *s++;
			if (b & 0x80)
				continue;
			if (b == 0)
			{
				ebx--;
				continue;
			}
			s += b;
		}

		for (;;)
		{
			// LeftSkipSetup
			unblit = 0;
			ebx = LeftSkip;
			enum { ST_SETUP, ST_DISPATCH, ST_NONTRANS, ST_TRANS, ST_RIGHT } st = ST_DISPATCH;
			if (ebx != 0)
			{
				for (;;)
				{
					UINT8 b = *s++;
					ecx = b;
					if (b & 0x80)
					{
						ecx &= 0x7F;
						if (ecx == ebx)
						{
							st = ST_SETUP;
							break;
						}
						if (ecx < ebx)
						{
							ebx -= ecx;
							continue;
						}
						ecx -= ebx;
						ebx = BlitLength;
						st = ST_TRANS;
						break;
					}
					if (ecx == ebx)
					{
						s += ecx;
						st = ST_SETUP;
						break;
					}
					if (ecx < ebx)
					{
						s += ecx;
						ebx -= ecx;
						continue;
					}
					s += ebx;
					ecx -= ebx;
					ebx = BlitLength;
					unblit = 0;
					st = ST_NONTRANS;
					break;
				}
			}
			else
				st = ST_SETUP;

			if (st == ST_SETUP)
			{
				ebx = BlitLength;
				unblit = 0;
				st = ST_DISPATCH;
			}

			for (;;)
			{
				if (st == ST_DISPATCH)
				{
					if (ebx == 0)
						break;
					UINT8 b = *s++;
					ecx = b;
					st = (b & 0x80) ? ST_TRANS : ST_NONTRANS;
				}
				if (st == ST_NONTRANS)
				{
					if (ecx > ebx)
					{
						unblit = ecx - ebx;
						ecx = ebx;
					}
					ebx -= ecx;
					for (UINT32 i = 0; i < ecx; i++)
					{
						UINT16 *p = (UINT16 *)d;
						*p = IntensityTable[*p];
						d += 2;
					}
					s += ecx;
					s += unblit;
					st = ST_DISPATCH;
				}
				else
				{
					ecx &= 0x7F;
					if (ecx > ebx)
						ecx = ebx;
					ebx -= ecx;
					d += ecx * 2;
					st = ST_DISPATCH;
				}
			}

			// RightSkipLoop
			while (*s++ != 0)
				;

			if (--height == 0)
				break;
			d += LineSkip;
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferIntensity

	Modifies the destination buffer. Darkens the destination pixels by 25%, using the source
	image as a mask. Any Non-zero index pixels are used to darken destination pixels.

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferIntensity( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex)
{
	UINT16 *p16BPPPalette;
	UINT32 uiOffset;
	UINT32 usHeight, usWidth;
	UINT8	*SrcPtr, *DestPtr;
	UINT32 LineSkip;
	ETRLEObject *pTrav;
	INT32	iTempX, iTempY;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	// Validations
	CHECKF( iTempX >= 0 );
	CHECKF( iTempY >= 0 );


	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*iTempY) + (iTempX*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(usWidth*2));

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		xor		eax, eax
		mov		ebx, usHeight
		xor		ecx, ecx
		mov		edx, OFFSET IntensityTable

BlitDispatch:


		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent
		jz		BlitDoneLine

//BlitNonTransLoop:

		xor		eax, eax

		add		esi, ecx

		clc
		rcr		cl, 1
		jnc		BlitNTL2

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		add		edi, 2

BlitNTL2:
		clc
		rcr		cl, 1
		jnc		BlitNTL3

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		add		edi, 4

BlitNTL3:

		or		cl, cl
		jz		BlitDispatch

BlitNTL4:

		mov		ax, [edi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

		mov		ax, [edi+2]
		mov		ax, [edx+eax*2]
		mov		[edi+2], ax

		mov		ax, [edi+4]
		mov		ax, [edx+eax*2]
		mov		[edi+4], ax

		mov		ax, [edi+6]
		mov		ax, [edx+eax*2]
		mov		[edi+6], ax

		add		edi, 8
		dec		cl
		jnz		BlitNTL4

		jmp		BlitDispatch

BlitTransparent:

		and		ecx, 07fH
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		jmp		BlitDispatch


BlitDoneLine:

		dec		ebx
		jz		BlitDone
		add		edi, LineSkip
		jmp		BlitDispatch


BlitDone:
	}
#else
	{
		UINT8 *pSrc = SrcPtr;
		UINT8 *pDst = DestPtr;
		UINT32 uiRows = usHeight;

		for (;;)
		{
			UINT8 b = *pSrc++;
			if (b == 0)
			{
				if (--uiRows == 0)
					break;
				pDst += LineSkip;
			}
			else if (b & 0x80)
			{
				pDst += (b & 0x7F) * 2;
			}
			else
			{
				pSrc += b;
				UINT16 *pPix = (UINT16 *)pDst;
				for (UINT8 i = 0; i < b; i++)
				{
					pPix[i] = IntensityTable[pPix[i]];
				}
				pDst += (UINT32)b * 2;
			}
		}
	}
#endif

	return(TRUE);

}


/**********************************************************************************************
 Blt8BPPDataTo16BPPBufferTransZClipPixelateObscured

	Blits an image into the destination buffer, using an ETRLE brush as a source, and a 16-bit
	buffer as a destination. As it is blitting, it checks the Z value of the ZBuffer, and if the
	pixel's Z level is below that of the current pixel, it is written on, and the Z value is
	NOT updated to the current value,	for any non-transparent pixels. The Z-buffer is 16 bit, and
	must be the same dimensions (including Pitch) as the destination.

	Blits every second pixel ("pixelates").

**********************************************************************************************/
BOOLEAN Blt8BPPDataTo16BPPBufferTransZClipPixelateObscured( UINT16 *pBuffer, UINT32 uiDestPitchBYTES, UINT16 *pZBuffer, UINT16 usZValue, HVOBJECT hSrcVObject, INT32 iX, INT32 iY, UINT16 usIndex, SGPRect *clipregion)
{
UINT16 *p16BPPPalette;
UINT32 uiOffset, uiLineFlag;
UINT32 usHeight, usWidth, Unblitted;
UINT8	*SrcPtr, *DestPtr, *ZPtr;
UINT32 LineSkip;
ETRLEObject *pTrav;
INT32	iTempX, iTempY, LeftSkip, RightSkip, TopSkip, BottomSkip, BlitLength, BlitHeight, LSCount;
INT32	ClipX1, ClipY1, ClipX2, ClipY2;

	// Assertions
	Assert( hSrcVObject != NULL );
	Assert( pBuffer != NULL );

	// Get Offsets from Index into structure
	pTrav = &(hSrcVObject->pETRLEObject[ usIndex ] );
	usHeight				= (UINT32)pTrav->usHeight;
	usWidth					= (UINT32)pTrav->usWidth;
	uiOffset				= pTrav->uiDataOffset;

	// Add to start position of dest buffer
	iTempX = iX + pTrav->sOffsetX;
	iTempY = iY + pTrav->sOffsetY;

	if(clipregion==NULL)
	{
		ClipX1=ClippingRect.iLeft;
		ClipY1=ClippingRect.iTop;
		ClipX2=ClippingRect.iRight;
		ClipY2=ClippingRect.iBottom;
	}
	else
	{
		ClipX1=clipregion->iLeft;
		ClipY1=clipregion->iTop;
		ClipX2=clipregion->iRight;
		ClipY2=clipregion->iBottom;
	}

	// Calculate rows hanging off each side of the screen
	LeftSkip=__min(ClipX1 - min(ClipX1, iTempX), (INT32)usWidth);
	RightSkip=__min(max(ClipX2, (iTempX+(INT32)usWidth)) - ClipX2, (INT32)usWidth);
	TopSkip=__min(ClipY1 - __min(ClipY1, iTempY), (INT32)usHeight);
	BottomSkip=__min(__max(ClipY2, (iTempY+(INT32)usHeight)) - ClipY2, (INT32)usHeight);

	// calculate the remaining rows and columns to blit
	BlitLength=((INT32)usWidth-LeftSkip-RightSkip);
	BlitHeight=((INT32)usHeight-TopSkip-BottomSkip);

	// check if whole thing is clipped
	if((LeftSkip >=(INT32)usWidth) || (RightSkip >=(INT32)usWidth))
		return(TRUE);

	// check if whole thing is clipped
	if((TopSkip >=(INT32)usHeight) || (BottomSkip >=(INT32)usHeight))
		return(TRUE);

	SrcPtr= (UINT8 *)hSrcVObject->pPixData + uiOffset;
	DestPtr = (UINT8 *)pBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	ZPtr = (UINT8 *)pZBuffer + (uiDestPitchBYTES*(iTempY+TopSkip)) + ((iTempX+LeftSkip)*2);
	p16BPPPalette = hSrcVObject->pShadeCurrent;
	LineSkip=(uiDestPitchBYTES-(BlitLength*2));
	uiLineFlag=(iTempY&1);

#ifdef JA2_INLINE_ASM
	__asm {

		mov		esi, SrcPtr
		mov		edi, DestPtr
		mov		edx, p16BPPPalette
		xor		eax, eax
		mov		ebx, ZPtr
		xor		ecx, ecx

		cmp		TopSkip, 0							// check for nothing clipped on top
		je		LeftSkipSetup

TopSkipLoop:										// Skips the number of lines clipped at the top

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		TopSkipLoop
		jz		TSEndLine

		add		esi, ecx
		jmp		TopSkipLoop

TSEndLine:
		xor		uiLineFlag, 1
		dec		TopSkip
		jnz		TopSkipLoop

LeftSkipSetup:

		mov		Unblitted, 0
		mov		eax, LeftSkip
		mov		LSCount, eax
		or		eax, eax
		jz		BlitLineSetup

LeftSkipLoop:

		mov		cl, [esi]
		inc		esi

		or		cl, cl
		js		LSTrans

		cmp		ecx, LSCount
		je		LSSkip2								// if equal, skip whole, and start blit with new run
		jb		LSSkip1								// if less, skip whole thing

		add		esi, LSCount							// skip partial run, jump into normal loop for rest
		sub		ecx, LSCount
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitNonTransLoop

LSSkip2:
		add		esi, ecx							// skip whole run, and start blit with new run
		jmp		BlitLineSetup


LSSkip1:
		add		esi, ecx							// skip whole run, continue skipping
		sub		LSCount, ecx
		jmp		LeftSkipLoop


LSTrans:
		and		ecx, 07fH
		cmp		ecx, LSCount
		je		BlitLineSetup					// if equal, skip whole, and start blit with new run
		jb		LSTrans1							// if less, skip whole thing

		sub		ecx, LSCount							// skip partial run, jump into normal loop for rest
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0
		jmp		BlitTransparent


LSTrans1:
		sub		LSCount, ecx							// skip whole run, continue skipping
		jmp		LeftSkipLoop


BlitLineSetup:									// Does any actual blitting (trans/non) for the line
		mov		eax, BlitLength
		mov		LSCount, eax
		mov		Unblitted, 0

BlitDispatch:

		cmp		LSCount, 0							// Check to see if we're done blitting
		je		RightSkipLoop

		mov		cl, [esi]
		inc		esi
		or		cl, cl
		js		BlitTransparent

BlitNonTransLoop:								// blit non-transparent pixels

		cmp		ecx, LSCount
		jbe		BNTrans1

		sub		ecx, LSCount
		mov		Unblitted, ecx
		mov		ecx, LSCount

BNTrans1:
		sub		LSCount, ecx

BlitNTL1:

		// OK, DO CHECK FOR Z FIRST!
		mov		ax, [ebx]
		cmp		ax, usZValue
		jae		BlitNTL8

		// ONLY WRITE DATA IF WE REALLY SHOULD
		mov		ax, usZValue
		mov		[ebx], ax
		jmp	BlitNTL7

BlitNTL8:

		test	uiLineFlag, 1
		jz		BlitNTL6

		test	edi, 2
		jz		BlitNTL2
		jmp		BlitNTL7

BlitNTL6:
		test	edi, 2
		jnz		BlitNTL2

BlitNTL7:

		xor		eax, eax
		mov		al, [esi]
		mov		ax, [edx+eax*2]
		mov		[edi], ax

BlitNTL2:
		inc		esi
		add		edi, 2
		add		ebx, 2
		dec		cl
		jnz		BlitNTL1

//BlitLineEnd:
		add		esi, Unblitted
		jmp		BlitDispatch

BlitTransparent:											// skip transparent pixels

		and		ecx, 07fH
		cmp		ecx, LSCount
		jbe		BTrans1

		mov		ecx, LSCount

BTrans1:

		sub		LSCount, ecx
//		shl		ecx, 1
		add	ecx, ecx
		add		edi, ecx
		add		ebx, ecx
		jmp		BlitDispatch


RightSkipLoop:												// skip along until we hit and end-of-line marker


RSLoop1:
		mov		al, [esi]
		inc		esi
		or		al, al
		jnz		RSLoop1

		xor		uiLineFlag, 1
		dec		BlitHeight
		jz		BlitDone
		add		edi, LineSkip
		add		ebx, LineSkip

		jmp		LeftSkipSetup


BlitDone:
	}
#else
	{
		UINT8 *esi = SrcPtr;
		UINT8 *edi = DestPtr;
		UINT8 *ebx = ZPtr;
		UINT16 *edx = p16BPPPalette;
		UINT32 ecx = 0;

		if (TopSkip != 0)
		{
			for (;;)
			{
				ecx = *esi++;
				if (ecx & 0x80)
					continue;
				if (ecx == 0)
				{
					uiLineFlag ^= 1;
					if (--TopSkip == 0)
						break;
					continue;
				}
				esi += ecx;
			}
		}

LeftSkipSetup:
		Unblitted = 0;
		LSCount = LeftSkip;
		if (LeftSkip == 0)
			goto BlitLineSetup;

LeftSkipLoop:
		ecx = *esi++;
		if (ecx & 0x80)
			goto LSTrans;

		if (ecx == (UINT32)LSCount)
		{
			esi += ecx;
			goto BlitLineSetup;
		}
		if (ecx < (UINT32)LSCount)
		{
			esi += ecx;
			LSCount -= (INT32)ecx;
			goto LeftSkipLoop;
		}
		esi += LSCount;
		ecx -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitNonTransLoop;

LSTrans:
		ecx &= 0x7F;
		if (ecx == (UINT32)LSCount)
			goto BlitLineSetup;
		if (ecx < (UINT32)LSCount)
		{
			LSCount -= (INT32)ecx;
			goto LeftSkipLoop;
		}
		ecx -= LSCount;
		LSCount = BlitLength;
		Unblitted = 0;
		goto BlitTransparent;

BlitLineSetup:
		LSCount = BlitLength;
		Unblitted = 0;

BlitDispatch:
		if (LSCount == 0)
			goto RightSkipLoop;

		ecx = *esi++;
		if (ecx & 0x80)
			goto BlitTransparent;

BlitNonTransLoop:
		if (ecx > (UINT32)LSCount)
		{
			Unblitted = ecx - LSCount;
			ecx = LSCount;
		}
		LSCount -= (INT32)ecx;

		{
			UINT8 cl = (UINT8)ecx;	// emulates 8-bit dec/jnz loop counter
			do
			{
				bool bDraw;
				UINT16 *pz = (UINT16 *)ebx;
				if (*pz < usZValue)
				{
					*pz = usZValue;
					bDraw = true;
				}
				else if (uiLineFlag & 1)
					bDraw = (((uintptr_t)edi & 2) != 0);
				else
					bDraw = (((uintptr_t)edi & 2) == 0);

				if (bDraw)
					*(UINT16 *)edi = edx[*esi];

				esi++;
				edi += 2;
				ebx += 2;
			} while (--cl != 0);
		}
		esi += Unblitted;
		goto BlitDispatch;

BlitTransparent:
		ecx &= 0x7F;
		if (ecx > (UINT32)LSCount)
			ecx = LSCount;
		LSCount -= (INT32)ecx;
		edi += ecx * 2;
		ebx += ecx * 2;
		goto BlitDispatch;

RightSkipLoop:
		while (*esi++ != 0)
			;

		uiLineFlag ^= 1;
		if (--BlitHeight == 0)
			goto BlitDone;
		edi += LineSkip;
		ebx += LineSkip;
		goto LeftSkipSetup;

BlitDone:
		;
	}
#endif

	return(TRUE);

}
