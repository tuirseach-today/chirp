/*
 * Oscillator.c
 *
 *  Created on: 02.04.2012
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */


#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/DSPAudio/random.h"
#include "Soundengine/DSPAudio/Samples.h"
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/MIDI/MidiNoteNumbers.h"
#include "Soundengine/Sequencer/sequencer.h"
#include "SampleRom/sampleFlash.h"
#include <string.h>
#include <math.h>

//user samples
#define SMP_ROOT_NOTE	60				//the note that plays a sample at its original pitch
#define SMP_FRAC_BITS	17
#define SMP_FRAC_MASK	((1u << SMP_FRAC_BITS) - 1u)
#define SMP_PENDING		0xFFFFFFFFu		//phase after a trigger: the start isn't applied yet
#define SMP_MIN_LEN		64u				//frames
#define SMP_FADE_IN		32u				//frames, if it doesn't start at the beginning
#define SMP_FADE_OUT	64u				//frames, if it ends before the end
#define SMP_DECLICK		48u				//output frames (1 ms), fade of a sound cut off by a retrigger

static __inline uint32_t freq2PhaseIncr(const float f) //4096
{
	return (((TABLESIZE*f)/REAL_FS))*1048576 ; // 1048576 <-> (<<20)
}
//TODO die phaseInc berechnung kann man doch sicher per LUT machen!
//-----------------------------------------------------------
//OpenElixir-02: 0 = stock wavetable rows, 1 = rows by octave also below 440 Hz (config "wtf", Wavetable Fix)
uint8_t osc_wavetableOctaves = 0;
//-----------------------------------------------------------
//the wavetable row of a frequency: one row per octave of f/440, row 5 = 440-880 Hz (the caller
//limits it to 10). Stock computed log2 of the integer part of f/440 with __CLZ, which is undefined
//for 0 (below 440 Hz); the firmware has always played row 4 there, written out here so it doesn't
//depend on the compiler. By octave, the rows continue downwards: 220-440 Hz row 4, 110-220 Hz row 3, ...
static __inline uint8_t freqToTableIndex(const float f)
{
	const float ratio = f/440.f;
	if(osc_wavetableOctaves)
	{
		//floor(log2(ratio)) is the exponent of the float
		union { float f; uint32_t u; } bits = { ratio };
		const int32_t row = (int32_t)((bits.u >> 23) & 0xff) - 127 + 5;
		return row < 0 ? 0 : (uint8_t)row;
	}
	const uint32_t r = (uint32_t)ratio;
	return r ? (uint8_t)(36 - __CLZ(r)) : 4;
}
//-----------------------------------------------------------

//-----------------------------------------------------------
static __inline uint32_t freq2PhaseIncr1024(const float f)
{
	return (((1024*f)/REAL_FS))*4194304 ; //(<<22)
}
//-----------------------------------------------------------
static __inline uint32_t freq2PhaseIncr32767(const float f)
{
	return (((1024*f)/REAL_FS))*131072 ; //(<<17)
}
//-----------------------------------------------------------
IN_ITCM_RAM void calcSineBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain)
{
	//tablesize 4096 => 0b111111111111 -> 12 bits
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		int16_t oscOut;

		const uint32_t index =  oscPhase;
		uint32_t  itg	= index>>20; // 12 msb as itg index

		#if INTERPOLATE_OSC
			oscOut = sine_table[itg++];

			//const float frac = (index&0x7ffff)*0.0000019073486328125f;  // 1/0x7ffff = 0.0000019073486328125f
			//oscOut += frac*(sine_table[itg] - oscOut);
			//a + t * (b - a);
			uint32_t frac = index&0xFFFFF;
			oscOut = oscOut + (int16_t)(((int64_t)(sine_table[itg] - oscOut) * frac)   >>20);
		#else
			oscOut = sine_table[itg];
		#endif

		osc->phase = oscPhase + osc->phaseInc;

		buf[i] = oscOut * gain;
	}
}
//-----------------------------------------------------------
int16_t calcSine(OscInfo* osc)
{
	const uint32_t oscPhase = osc->phase;
	int16_t oscOut;

	const uint32_t index =  oscPhase;
	uint32_t  itg	= index>>20;

#if INTERPOLATE_OSC
	oscOut = sine_table[itg++];
	//float frac	= (index&0x7ffff)*0.0000019073486328125f;
	//oscOut += frac*(sine_table[itg] - oscOut);
	uint32_t frac = index&0xFFFFF;
	oscOut = oscOut + (int16_t)(((int64_t)(sine_table[itg] - oscOut) * frac)   >>20);
#else
	oscOut = sine_table[itg];
#endif

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;
}

//-----------------------------------------------------------
IN_ITCM_RAM void calcFmSineBlock(OscInfo* osc, int16_t* modBuffer, int16_t* buf, uint8_t size,const float gain)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		int16_t oscOut ;

		const uint32_t index =  oscPhase + (((uint32_t)(modBuffer[i]*osc->fmMod))<<17);
		uint32_t  itg	= index>>20;

	#if INTERPOLATE_FM_OSC
		oscOut = sine_table[itg++];
		//const float frac	= (index&0x7ffff)*0.0000019073486328125f;
		//oscOut += frac*(sine_table[itg] - oscOut);
		uint32_t frac = index&0xFFFFF;
		oscOut = oscOut + (int16_t)(((int64_t)(sine_table[itg] - oscOut) * frac)   >>20);
	#else
		oscOut = sine_table[itg];
	#endif

		osc->phase = oscPhase + osc->phaseInc;
		buf[i] =  oscOut * gain;
	}
}
//-----------------------------------------------------------
int16_t calcFmSine(OscInfo* osc, OscInfo* modOsc)
{
	const uint32_t oscPhase 	= osc->phase;
	int16_t oscOut ;

	const uint32_t index =  oscPhase + (((uint32_t)(modOsc->output*osc->fmMod))<<17);
	uint32_t  itg	= index>>20;

#if INTERPOLATE_FM_OSC
	oscOut = sine_table[itg++];
	//const float frac	= (index&0x7ffff)*0.0000019073486328125f;
	//oscOut += frac*(sine_table[itg] - oscOut);
	uint32_t frac = index&0xFFFFF;
	oscOut = oscOut + (int16_t)(((int64_t)(sine_table[itg] - oscOut) * frac)   >>20);
#else
	oscOut = sine_table[itg];
#endif

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;
};
//---------------------------------------------------------------
IN_ITCM_RAM void calcFmBlock(OscInfo* osc, const int16_t table[][1024], int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		int16_t oscOut ;
		const uint32_t index =  oscPhase + (((uint32_t)(modBuffer[i]*osc->fmMod))<<19);

		uint32_t  itg	= index>>22; //10 bit index, 22 bit fractional part

	#if INTERPOLATE_FM_OSC
		oscOut = table[osc->tableOffset][itg];
		/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
		   of the same row, not index 1024 of the next one. */
		itg = (itg + 1u) & 0x3FFu;
		//const float frac	= (index&0x003FFFFF)*2.38418579101562e-07f;
		//oscOut += frac*(table[osc->tableOffset][itg] - oscOut);
		uint32_t frac = index & 0x3FFFFF;
		oscOut = oscOut + (int16_t)(((int64_t)(table[osc->tableOffset][itg] - oscOut) * frac)   >>22);

	#else
		oscOut = table[overtoneIndex][itg];
	#endif

		osc->phase = oscPhase + osc->phaseInc;
		osc->output = oscOut;
		buf[i] = oscOut * gain;
	}
}
//-----------------------------------------------------------
void calcPwmFmBlock(OscInfo* osc, int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain, const float pwm)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		int16_t oscOut ;
		const uint32_t index =  oscPhase + (((uint32_t)(modBuffer[i]*osc->fmMod))<<19);
		const uint32_t index2 = index + pwm * (UINT32_MAX/2);

		 uint32_t  itg	 = index>>22;
		 uint32_t  itg2 = index2>>22;

	#if INTERPOLATE_FM_OSC
		oscOut = sawTable[osc->tableOffset][itg];
		/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
		   of the same row, not index 1024 of the next one. */
		itg = (itg + 1u) & 0x3FFu;
		//const float frac	= (index&0x003FFFFF)*2.38418579101562e-07f;
		//oscOut += frac*(sawTable[osc->tableOffset][itg] - oscOut);
		uint32_t frac = index & 0x3FFFFF;
		oscOut = oscOut + (int16_t)(((int64_t)(sawTable[osc->tableOffset][itg] - oscOut) * frac)   >>22);

		int16_t osc2Out = sawTable[osc->tableOffset][itg2];// * -1;
		/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
		   of the same row, not index 1024 of the next one. */
		itg2 = (itg2 + 1u) & 0x3FFu;
		//const float frac	= (index&0x003FFFFF)*2.38418579101562e-07f;
		frac = index2 & 0x3FFFFF;
		//osc2Out += frac*(sawTable[osc->tableOffset][itg2] * -1 - osc2Out);
		osc2Out = osc2Out + (int16_t)(((int64_t)(sawTable[osc->tableOffset][itg2] - osc2Out) * frac)   >>22);

		oscOut =  __QSUB16(oscOut,osc2Out);


	#else
		oscOut = sawTable[overtoneIndex][itg];
	#endif

		osc->phase = oscPhase + osc->phaseInc;
		osc->output = oscOut;
		buf[i] = oscOut * gain;
	}
}
//-----------------------------------------------------------
int16_t calcFm(OscInfo* osc, OscInfo* modOsc, const int16_t table[][1024])
{

	const uint32_t oscPhase = osc->phase;
	int16_t oscOut ;

	const uint32_t index =  oscPhase + (((uint32_t)(modOsc->output*osc->fmMod))<<19);

	uint32_t  itg	= index>>22;

#if INTERPOLATE_FM_OSC
	oscOut = table[osc->tableOffset][itg];
	/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
	   of the same row, not index 1024 of the next one. */
	itg = (itg + 1u) & 0x3FFu;
	//const float frac	= (index&0x003FFFFF)*2.38418579101562e-07f;
	//oscOut += frac*(table[osc->tableOffset][itg] - oscOut);
	uint32_t frac = index & 0x3FFFFF;
	oscOut = oscOut + (int16_t)(((int64_t)(table[osc->tableOffset][itg] - oscOut) * frac)   >>22);
#else
	oscOut = table[overtoneIndex][itg];
#endif

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;
}
//-----------------------------------------------------------
IN_ITCM_RAM void calcNextOscSampleFmBlock(OscInfo* osc, int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain, const float pwm)
{
	switch(osc->waveform)
		{
		case SINE:
			calcFmSineBlock(osc,modBuffer,buf,size,gain);
			break;

		case SAW:
			calcFmBlock(osc,sawTable,modBuffer,buf,size,gain);
			break;

		case TRI:
			calcFmBlock(osc, triTable, modBuffer,buf,size,gain);
			break;

		case REC:
			calcFmBlock(osc, recTable, modBuffer,buf,size,gain);
			break;

		case NOISE:
			//TODO FM noise - needed since its tuned digi noise!
			calcNoiseBlock(osc,buf,size,gain);
			break;

		case PWM:
			calcPwmFmBlock(osc,modBuffer,buf,size,gain, pwm);//calcSampleOscFmBlock(osc,modBuffer,buf,size,gain);
			break;

		default:
			calcUserSampleOscFmBlock(osc,modBuffer,buf,size,gain, pwm);
			break;

		}
}
//-----------------------------------------------------------
/*
int16_t calcNextOscSampleFm(OscInfo* osc,OscInfo* modOsc)
{
	switch(osc->waveform)
	{
	case SINE:
		return calcFmSine(osc,modOsc);
		break;

	case SAW:
		return calcFm(osc,modOsc,sawTable);
		break;

	case TRI:
		return calcFm(osc,modOsc, triTable);
		break;

	case REC:
		return calcFm(osc,modOsc,recTable);
		break;

	case NOISE:
		return calcNoise(osc);
		break;

	case PWM:
		return calcSampleOscFm(osc,modOsc);
		break;

	default:

		return 0;
		break;

	}
	return 0;
}
*/
//-----------------------------------------------------------
IN_ITCM_RAM void calcNoiseBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain)
{
	int i;
	for(i=0;i<size;i++)
	{
		const uint32_t lastPhase = osc->phase;
		osc->phase += osc->phaseInc;

		if(lastPhase > osc->phase)
		{
			//overflow happened -> phaseWrapped
			osc->output = GetRngValue(); //normal pitched white noise
		}

		buf[i] = osc->output * gain;
	}
}
//-----------------------------------------------------------
int16_t calcNoise(OscInfo* osc)
{
	osc->phase += osc->phaseInc;

	//check overflow flag, ( if osc->phase == osc->phaseInc a reset occured ==> retrigger, too
	APSR_Type apsr;
	apsr.w = __get_APSR();
	if(apsr.b.V ||  (osc->phase == osc->phaseInc))
	{
		//overflow happened -> phaseWrapped

		uint16_t rnd = GetRngValue();
		if( rnd > 0x00ff)
		{
			if( rnd > 0x000f)
			{
				osc->output = 32767;
			}
			else
			{
				osc->output = -32768;
			}

		}
	}
	else
	{
			osc->output = 0;
	}
	return osc->output;
}
//-----------------------------------------------------------
IN_ITCM_RAM void calcNextOscSampleBlock(OscInfo* osc, int16_t* buf, const uint8_t size, const float gain, const float pwm)
{
	switch(osc->waveform)
		{
		case SINE:
			calcSineBlock(osc,buf,size, gain);
			break;

		case SAW:
			calcWavetableOscBlock(osc,sawTable,buf,size, gain);
			break;

		case TRI:
			calcWavetableOscBlock(osc,triTable,buf,size, gain);
			break;

		case REC:
			calcWavetableOscBlock(osc,recTable,buf,size, gain);
			break;

		case NOISE:
			calcNoiseBlock(osc,buf,size, gain);
			break;

		case PWM:
			calcPwmBlock(osc,buf,size, gain, pwm);
			break;

		default://sample playback
			calcUserSampleOscBlock(osc,buf,size, gain, pwm);
			break;
		}
}
//-----------------------------------------------------------
/*
int16_t calcNextOscSample(OscInfo* osc)
{
	switch(osc->waveform)
	{
	case SINE:
		return calcSine(osc);
		break;

	case SAW:
		return calcWavetableOsc(osc,sawTable);
		break;

	case TRI:
		return calcWavetableOsc(osc,triTable);
		break;

	case REC:
		return calcWavetableOsc(osc,recTable);
		break;

	case NOISE:
		return calcNoise(osc);
		break;

	case CRASH:
		return calcSampleOsc(osc);
		break;

	default:

		return 0;
		break;

	}
	return 0;
};
*/
//---------------------------------------------------------------
IN_ITCM_RAM void calcWavetableOscBlock(OscInfo* osc, const int16_t table[][1024], int16_t* buf, const uint8_t size ,const float gain)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
			int16_t oscOut ;
			uint32_t  itg	= oscPhase>>22;
		#if INTERPOLATE_OSC
			//todo use ldm instead of ldr to load multiple values from memory
			oscOut = table[osc->tableOffset][itg];
			//const float frac = (itg&0x003FFFFF)*2.38418579101562e-07f; //2.38... => 1.f/0x3fffff
			//oscOut += frac*(table[osc->tableOffset][itg] - oscOut);
			/* The phase wraps, so the sample after 1023 is 0 of the same row.
			   The post-increment this replaces read index 1024 of a
			   1024-element row: for every row but the last that is the first
			   sample of the *next* waveform, and for the last it is past the
			   table. */
			itg = (itg + 1u) & 0x3FFu;
			uint32_t frac = oscPhase & 0x3FFFFF;
			oscOut = oscOut + (int16_t)(((int64_t)(table[osc->tableOffset][itg] - oscOut) * frac)   >>22);
		#else
			oscOut = table[osc->tableOffset][itg];
		#endif

			osc->phase = oscPhase + osc->phaseInc;
			buf[i] = oscOut * gain;
	}
}

//---------------------------------------------------------------
int16_t calcWavetableOsc(OscInfo* osc,  const int16_t table[][1024])
{
	const uint32_t oscPhase = osc->phase;
	int16_t oscOut ;

	uint32_t  itg	= oscPhase>>22;

#if INTERPOLATE_OSC
	//todo use ldm instead of ldr to laod multiple values from memory
	oscOut = table[osc->tableOffset][itg];
	/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
	   of the same row, not index 1024 of the next one. */
	itg = (itg + 1u) & 0x3FFu;
	//const float frac = (itg&0x003FFFFF)*2.38418579101562e-07f; //2.38... => 1.f/0x3fffff
	//oscOut += frac*(table[osc->tableOffset][itg] - oscOut);
	uint32_t frac = oscPhase & 0x3FFFFF;
	oscOut = oscOut + (int16_t)(((int64_t)(table[osc->tableOffset][itg] - oscOut) * frac)   >>22);
#else
	oscOut = table[osc->tableOffset][itg];
#endif

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;

};

//------------------------------------------------------------------
/*
void calcSampleOscFmBlock(OscInfo* osc,int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase 	= osc->phase;
		int16_t oscOut ;

		const uint32_t index =  oscPhase + (((uint32_t)(modBuffer[i]*osc->fmMod))<<14);
		uint32_t  itg	= index>>17;

	#if INTERPOLATE_FM_OSC
		oscOut = crashSample[itg++];
		const float frac	= (index&20000)*0.00000762939453125f;//=> * 1/0x20000
		oscOut += frac*(crashSample[itg] - oscOut);
	#else
		oscOut = crashSample[itg];
	#endif

		oscOut = (oscOut - 127)*256;

		osc->phase = oscPhase + osc->phaseInc;
		osc->output = oscOut;
		buf[i] = oscOut * gain;
	}
}
*/
//------------------------------------------------------------------
/*
int16_t calcSampleOscFm(OscInfo* osc, OscInfo* modOsc)
{

	const uint32_t oscPhase 	= osc->phase;
	int16_t oscOut ;

	const uint32_t index =  oscPhase + (((uint32_t)(modOsc->output*osc->fmMod))<<14);
	uint32_t  itg	= index>>17;

#if INTERPOLATE_FM_OSC
	oscOut = crashSample[itg++];
	const float frac	= (index&20000)*0.00000762939453125f;//=> * 1/0x20000
	oscOut += frac*(crashSample[itg] - oscOut);
#else
	oscOut = crashSample[itg];
#endif

	oscOut = (oscOut - 127)*256;

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;
};
*/
//------------------------------------------------------------------
uint32_t osc_sampleFrames(const uint32_t frames, const float setting)
{
	const float x = setting > 0.f ? (setting < 1.f ? setting : 1.f) : 0.f;		//also NaN
	return (uint32_t)(x * x * (float)frames);
}
//------------------------------------------------------------------
//first block after a trigger: the start comes from the PWM setting (with its modulation)
static void smp_begin(OscInfo* osc, const SampleFlashEntry* e, const float pwm)
{
	const uint32_t n = e->frames;
	uint32_t start = osc_sampleFrames(n, osc->altWave ? osc->altStart/127.f : pwm);
	if(start >= n) start = n - 1u;
	uint32_t end = n;
	if(osc->smpLen)
	{
		uint32_t len = osc_sampleFrames(n, osc->smpLen/127.f);
		if(len < SMP_MIN_LEN) len = SMP_MIN_LEN;
		if(len < n - start) end = start + len;
	}
	const uint8_t back = osc->smpBack != osc->smpFlip;
	if(back && osc->smpGap > 0.f)
	{
		//only what fits before the next hit
		const float fit = osc->smpGap * REAL_FS * (float)osc->phaseInc / (float)(1u << SMP_FRAC_BITS);
		if(fit < (float)(end - start))
			end = start + (fit > (float)SMP_MIN_LEN ? (uint32_t)fit : SMP_MIN_LEN < end - start ? SMP_MIN_LEN : end - start);
	}
	osc->smpStart = start;
	osc->smpEnd   = end;
	osc->smpFrac  = 0;
	osc->smpDone  = 0;
	osc->phase    = back ? end - 1u : start;
}
//------------------------------------------------------------------
//One-shot with linear interpolation. Short fades where the sample is cut avoid clicks. With a
//modBuffer the modulation oscillator shifts the read position by up to +-4096 frames.
static void smp_render(OscInfo* osc, const int16_t* modBuffer, int16_t* buf, const uint8_t size, const float gain, const float pwm)
{
	//the sample is chosen at the trigger: turning the knob doesn't switch in the middle of a hit
	const uint8_t trigger = osc->phase == SMP_PENDING;
	if(trigger)
	{
		//fade out what a retrigger cuts off, as loud as it was
		osc->smpTail = osc->smpWave ? (int16_t)(osc->output * osc->smpLevel) : 0;
		osc->smpTailPos = osc->smpTail ? SMP_DECLICK : 0;
		osc->smpWave = osc->altWave ? osc->altWave : osc->waveform;
	}
	//(smpWave 0: the waveform was changed while a built-in one sounds, silent until the next trigger)
	const SampleFlashEntry* e = osc->smpWave >= NUM_OSC_WAVEFORMS ? sampleFlash_entry((uint8_t)(osc->smpWave - NUM_OSC_WAVEFORMS)) : NULL;
	if(e == NULL)
	{
		memset(buf, 0, size * sizeof(int16_t));
		osc->output = 0;
		osc->smpHold = 0;
		if(trigger) osc->phase = 0;
		return;
	}
	if(trigger)
		smp_begin(osc, e, pwm);

	const int16_t* data  = (const int16_t*)(uintptr_t)e->offset;
	const int32_t last   = (int32_t)e->frames - 1;
	const uint32_t start = osc->smpStart;
	const uint32_t end   = osc->smpEnd;
	const uint8_t fadeOut = end < e->frames;
	const uint8_t back    = osc->smpBack != osc->smpFlip;
	const uint8_t fadeIn  = start || back;
	uint8_t done  = osc->smpDone || osc->phase >= end;
	uint32_t pos  = osc->phase;
	uint32_t frac = osc->smpFrac;
	int32_t s = 0;
	for(uint8_t i=0;i<size;i++)
	{
		s = 0;
		if(!done)
		{
			int32_t rp = (int32_t)pos;
			if(modBuffer)
				rp += ((int32_t)(modBuffer[i]*osc->fmMod)) >> 3;
			if(rp < 0) rp = 0;
			if(rp > last) rp = last;
			const int32_t a = data[rp];
			const int32_t b = rp < last ? data[rp + 1] : 0;
			s = a + (((b - a) * (int32_t)(frac >> 2)) >> 15);
			if(fadeOut && end - pos < SMP_FADE_OUT)
				s = s * (int32_t)(end - pos) / (int32_t)SMP_FADE_OUT;
			if(fadeIn && pos - start < SMP_FADE_IN)
				s = s * (int32_t)(pos - start + 1u) / (int32_t)SMP_FADE_IN;
			if(back)
			{
				uint32_t step = osc->phaseInc >> SMP_FRAC_BITS;
				const uint32_t f = osc->phaseInc & SMP_FRAC_MASK;
				if(frac < f)
				{
					frac += 1u << SMP_FRAC_BITS;
					step++;
				}
				frac -= f;
				if(step > pos - start) done = 1;
				else pos -= step;
			}
			else
			{
				frac += osc->phaseInc;
				pos  += frac >> SMP_FRAC_BITS;
				frac &= SMP_FRAC_MASK;
				done = pos >= end;
			}
		}
		if(osc->smpTailPos)
		{
			s += (int32_t)osc->smpTail * osc->smpTailPos / (int32_t)SMP_DECLICK;
			osc->smpTailPos--;
			s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
		}
		buf[i] = s * gain;
	}
	osc->phase = pos < end ? pos : end;
	osc->smpFrac = frac;
	osc->smpDone = done;
	osc->smpHold = back && !done;
	osc->output = (int16_t)s;
}
//------------------------------------------------------------------
void calcUserSampleOscFmBlock(OscInfo* osc,int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain, const float pwm)
{
	smp_render(osc, modBuffer, buf, size, gain, pwm);
}
//---------------------------------------------------------------
void calcUserSampleOscBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain, const float pwm)
{
	smp_render(osc, NULL, buf, size, gain, pwm);
}
//---------------------------------------------------------------
/*
void calcSampleOscBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain)
{
	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		int16_t oscOut ;
		uint32_t  itg	= oscPhase>>17;


	#if INTERPOLATE_OSC
		//todo use ldm instead of ldr to laod multiple values from memory
		oscOut = crashSample[itg++];
		const float frac = (oscPhase&20000)*0.00000762939453125f;//=> * 1/0x20000
		oscOut += frac*(crashSample[itg] - oscOut);
	#else
		oscOut = crashSample[itg];
	#endif
		oscOut = (oscOut - 127)*256;

		osc->phase = oscPhase + osc->phaseInc;
		buf[i] = oscOut * gain;
	}
}
*/
//-----------------------------------------------------------
IN_ITCM_RAM void calcPwmBlock(OscInfo* osc, int16_t* buf, uint8_t size ,const float gain, const float pwm)
{



	uint8_t i;
	for(i=0;i<size;i++)
	{
		const uint32_t oscPhase = osc->phase;
		const uint32_t oscPhase2 = osc->phase + pwm * (UINT32_MAX/2);
		int16_t oscOut ;
		uint32_t  itg	= oscPhase>>22;
		uint32_t  itg2	= oscPhase2>>22;


		#if INTERPOLATE_FM_OSC
			oscOut = sawTable[osc->tableOffset][itg];
			/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
			   of the same row, not index 1024 of the next one. */
			itg = (itg + 1u) & 0x3FFu;
			//const float frac	= (oscPhase&0x003FFFFF)*2.38418579101562e-07f;
			//const float frac = (itg&0x003FFFFF)*2.38418579101562e-07f;
			//oscOut += frac*(sawTable[osc->tableOffset][itg] - oscOut);
			uint32_t frac = oscPhase & 0x3FFFFF;
			oscOut = oscOut + (int16_t)(((int64_t)(sawTable[osc->tableOffset][itg] - oscOut) * frac)   >>22);

			int16_t osc2Out = sawTable[osc->tableOffset][itg2] ;//* -1;
			/* The row is 1024 long and the phase wraps, so the sample after 1023 is 0
			   of the same row, not index 1024 of the next one. */
			itg2 = (itg2 + 1u) & 0x3FFu;
			//const float frac	= (index&0x003FFFFF)*2.38418579101562e-07f;
			//osc2Out += frac*(sawTable[osc->tableOffset][itg2] * -1 - osc2Out);
			frac = oscPhase2 & 0x3FFFFF;
			osc2Out = osc2Out + (int16_t)(((int64_t)(sawTable[osc->tableOffset][itg2] - osc2Out) * frac)   >>22);

			oscOut =  __QSUB16(oscOut,osc2Out);

		#else
			oscOut = sawTable[overtoneIndex][itg];
		#endif

			osc->phase = oscPhase + osc->phaseInc;
			osc->output = oscOut;
			buf[i] = oscOut * gain;
	}
}
//---------------------------------------------------------------
/*
int16_t calcSampleOsc(OscInfo* osc)
{
	const uint32_t oscPhase = osc->phase;
	int16_t oscOut ;

	uint32_t  itg	= oscPhase>>17;

#if INTERPOLATE_OSC
	//todo use ldm instead of ldr to laod multiple values from memory
	oscOut = crashSample[itg++];
	const float frac = (oscPhase&20000)*0.00000762939453125f;//=> * 1/0x20000
	oscOut += frac*(crashSample[itg] - oscOut);
#else
	oscOut = crashSample[itg];
#endif
	oscOut = (oscOut - 127)*256;

	osc->phase = oscPhase + osc->phaseInc;
	osc->output = oscOut;
	return oscOut;

};
*/
 //-----------------------------------------------------------
static void osc_calcSineFreq(OscInfo* osc, const float currentFreq)
{
	osc->phaseInc = freq2PhaseIncr(currentFreq);
}
//-----------------------------------------------------------
static void osc_calcNoiseFreq(OscInfo* osc, const float currentFreq)
{
	osc_calcSineFreq(osc, currentFreq);
}
//-----------------------------------------------------------
static void osc_calcWavetableFreq(OscInfo* osc, const float currentFreq)
{
	osc->phaseInc = freq2PhaseIncr1024(currentFreq);

	const uint8_t overtoneIndex = freqToTableIndex(currentFreq);
	osc->tableOffset = overtoneIndex>10?10:overtoneIndex;
}
//-----------------------------------------------------------
static void osc_calcUserSampleFreq(OscInfo* osc, const float currentFreq)
{
	//frames per output frame
	const uint8_t wave = osc->smpWave && osc->phase != SMP_PENDING ? osc->smpWave : osc->altWave ? osc->altWave : osc->waveform;
	const SampleFlashEntry* e = sampleFlash_entry((uint8_t)(wave - NUM_OSC_WAVEFORMS));
	const float rate = e ? (float)e->rate : REAL_FS;
	float inc = currentFreq / MidiNoteFrequencies[SMP_ROOT_NOTE] * (rate / REAL_FS);
	if(!(inc > 0.f)) inc = 0.f;
	if(inc > 64.f) inc = 64.f;
	osc->phaseInc = (uint32_t)(inc * (float)(1u << SMP_FRAC_BITS));
}
//-----------------------------------------------------------
 static void osc_applyFreq(OscInfo* osc, const float currentFreq)
 {
		switch(osc->waveform)
		{
		case SINE:
			osc_calcSineFreq(osc, currentFreq);
			break;

		case SAW:
			osc_calcWavetableFreq(osc, currentFreq);
			break;

		case TRI:
			osc_calcWavetableFreq(osc, currentFreq);
			break;

		case REC:
			osc_calcWavetableFreq(osc, currentFreq);
			break;

		case NOISE:
			osc_calcNoiseFreq(osc, currentFreq);
			break;


		case PWM:
			osc_calcWavetableFreq(osc, currentFreq);
			break;

		//samples
		default:
			osc_calcUserSampleFreq(osc, currentFreq);
			break;

		}
 }
 //-----------------------------------------------------------
//frequency ratio of the pitch of all voices
static volatile float osc_pitchAllRatio = 1.f;

void osc_setPitchAll(const uint8_t value)
{
	int16_t semitones = (int16_t)value - OSC_PITCH_ALL_OFF;
	if(semitones > OSC_PITCH_ALL_RANGE) semitones = OSC_PITCH_ALL_RANGE;
	if(semitones < -OSC_PITCH_ALL_RANGE) semitones = -OSC_PITCH_ALL_RANGE;
	osc_pitchAllRatio = semitones ? powf(2.f, semitones/12.f) : 1.f;
}
//-----------------------------------------------------------
float osc_pitchAll(const float f)
{
	const float ratio = osc_pitchAllRatio;
	if(ratio <= 1.f)
		return f*ratio;
	//not higher than the audible range, except what was there before
	const float top = f > 20000.f ? f : 20000.f;
	return f*ratio < top ? f*ratio : top;
}
//-----------------------------------------------------------
static float osc_nextSlide = 0;
void osc_setNextSlide(const float seconds)
{
	osc_nextSlide = seconds;
}
//-----------------------------------------------------------
//a new note: where the slide starts. Before baseNote is changed
static void osc_startSlide(OscInfo* osc, const uint8_t note)
{
	//the pitch it has now, maybe still on the way to the last note
	const float now = osc->slideLeft ? osc->slide : 1.f;
	//the same note again (a flam): the slide goes on
	if(osc_nextSlide > 0 && osc->slideLeft && osc->baseNote == note)
		return;
	osc->slideLeft = 0;
	if(osc_nextSlide <= 0 || osc->baseNote == 0)
		return;	//(0: nothing was played yet)
	const float ratio = now * powf(2.f, (osc->baseNote - note)/12.f);
	if(ratio > 0.999f && ratio < 1.001f)
		return;
	const float blocks = osc_nextSlide * (REAL_FS/OUTPUT_DMA_SIZE);
	osc->slideLeft = blocks < 1 ? 1 : (uint32_t)blocks;
	osc->slide = ratio;
	osc->slideMul = powf(ratio, -1.f/osc->slideLeft);
}
//-----------------------------------------------------------
float osc_calcSlide(OscInfo* osc)
{
	if(!osc->slideLeft)
		return 1.f;
	const float ratio = osc->slide;
	osc->slide *= osc->slideMul;
	osc->slideLeft--;
	return ratio;
}
//-----------------------------------------------------------
void osc_setFreq(OscInfo* osc)
{
	//The pitch envelope and the snap belong to the attack. A sample that plays backwards ends with
	//its attack, and they would move the point where that happens
	float pitchMod = osc->pitchMod * osc_calcSlide(osc);	//(nor does it slide)
	if(osc->waveform >= NUM_OSC_WAVEFORMS && osc->smpBack != osc->smpFlip)
		pitchMod = 1.f;
	osc_applyFreq(osc, osc_pitchAll(osc->freq*pitchMod*osc->modNodeValue));
}
//-----------------------------------------------------------
void osc_setFreqFixed(OscInfo* osc)
{
	osc_applyFreq(osc, osc->freq*osc->pitchMod*osc->modNodeValue);
}
 //-----------------------------------------------------------
 void osc_setBaseNote(OscInfo* osc, uint8_t baseNote)
 {
	 const uint16_t midiFreq = osc->altWave ? osc->altMidiFreq : osc->midiFreq;

	 //get fine tune
	 const float cent = midiParser_calcDetune(midiFreq&0xff);
	 //calc coarse tune
	 int16_t note =  (midiFreq>>8) + (baseNote-SEQ_DEFAULT_NOTE);
	 if(note>127)note=127;
	 if(note<0)note=0;

	 osc->freq = MidiNoteFrequencies[note]*cent;
	 osc_startSlide(osc, baseNote);
	 osc->baseNote = baseNote;

	 //called at every trigger: a sample starts again with the next block
	 if(osc->waveform >= NUM_OSC_WAVEFORMS)
		 osc->phase = SMP_PENDING;
	 else
	 {
		 osc->smpWave = 0;
		 osc->smpHold = 0;
	 }
 };

 //-----------------------------------------------------------
 IN_ITCM_RAM void osc_recalcFreq(OscInfo* osc)
 {
	 const uint16_t midiFreq = osc->altWave ? osc->altMidiFreq : osc->midiFreq;
	 //get fine tune
	 const float cent = midiParser_calcDetune(midiFreq&0xff);
	 //calc coarse tune
	 int16_t note =  (midiFreq>>8) + (osc->baseNote-SEQ_DEFAULT_NOTE);

	 if(note>127)note=127;
 	 if(note<0)note=0;

	 osc->freq = MidiNoteFrequencies[note]*cent;
 }
 //-----------------------------------------------------------
