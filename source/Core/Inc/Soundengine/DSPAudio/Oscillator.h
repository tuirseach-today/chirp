/*
 * Oscillator.h
 *
 *  Created on: 01.04.2012
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */


#ifndef OSCILLATOR_H_
#define OSCILLATOR_H_

#include "stm32f7xx_hal.h"
#include "Soundengine/datatypes.h"
#include "Soundengine/DSPAudio/wavetable.h"
#include "Soundengine/config.h"
//#include "../SampleRom/SampleMemory.h"
//-----------------------------------------------------------

//the available osc waveforms
enum OscWaveforms
{
	SINE,
	TRI,
	SAW,
	REC,
	NOISE,
	PWM,
	NUM_OSC_WAVEFORMS
};


#define phaseShift 1000

//-----------------------------------------------------------

typedef struct OscStruct
{
	int16_t 	output;
	uint32_t	phaseInc;
	uint32_t	phase;		// the current phase of the osc 8bit indexing 24 interpolation
	float	 	freq;		// frequency in [Hz]
	uint8_t		waveform;	// the selected waveform of the osc

	uint8_t		tableOffset;	//overtone table


	float		pitchMod;	// modulation value for frequency
	float 		fmMod;

	float		modNodeValue;

	//for midi
	uint16_t	midiFreq;  //upper 8 bit coarse, lower 8 bit fine -> the sound edit freq offset
	uint8_t baseNote;		// the last played midi note
	uint32_t startPhase;		// the OSC is reset to this phase on retrigger

	//user samples (waveform >= NUM_OSC_WAVEFORMS); phase is the position in frames then
	uint32_t smpFrac;		// fraction of the position (17 bit)
	uint32_t smpStart;		// played range, set at the trigger
	uint32_t smpEnd;
	float	smpLevel;		// envelope before the retrigger: level of the faded tail
	int16_t	smpTail;		// what a retrigger cut off, faded out
	uint8_t	smpTailPos;
	uint8_t	smpWave;		// the sample chosen at the trigger, 0 = built-in waveform
	uint8_t	smpLen;			// length setting, 0 = to the end
	uint8_t	altWave;		// this hit plays another sample (waveform) with its own tuning and start, 0 = no
	uint8_t	altStart;
	uint16_t altMidiFreq;
	uint8_t	smpBack;		// this hit plays backwards (reverse of a step)
	uint8_t	smpFlip;		// the other direction while held (performance page), also in the middle of a hit
	uint8_t	smpDone;		// reached the end: changing the direction doesn't start it again
	uint8_t	smpHold;		// plays backwards: the volume envelope waits
	float	smpGap;			// seconds until the next hit of the voice, 0 = unknown. A hit that plays
							// backwards starts so far into the sample that it gets to its start then

	//slide: the hit starts at the pitch of the last note and glides to its own
	float	slide;			// frequency ratio, only while slideLeft
	float	slideMul;		// its change per audio block
	uint32_t slideLeft;		// blocks
} OscInfo;
//-----------------------------------------------------------

//extern OscInfo osc1;
//extern OscInfo osc2;

void initOsc();
//-----------------------------------------------------------

//-----------------------------------------------------------
void calcSineBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain);
//-----------------------------------------------------------
int16_t calcSine(OscInfo* osc);
//-----------------------------------------------------------
void calcFmSineBlock(OscInfo* osc, int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain);
//-----------------------------------------------------------
int16_t calcFmSine(OscInfo* osc, OscInfo* modOsc);
//-----------------------------------------------------------
void calcFmBlock(OscInfo* osc, const int16_t table[][1024], int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain);
//-----------------------------------------------------------
int16_t calcFm(OscInfo* osc, OscInfo* modOsc,  const int16_t table[][1024]);
//-----------------------------------------------------------
void calcWavetableOscBlock(OscInfo* osc, const int16_t table[][1024], int16_t* buf, const uint8_t size ,const float gain);
//-----------------------------------------------------------
int16_t calcWavetableOsc(OscInfo* osc, const int16_t table[][1024]);
//-----------------------------------------------------------
void calcNoiseBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain);
//-----------------------------------------------------------
int16_t calcNoise(OscInfo* osc);
//-----------------------------------------------------------
//int16_t calcSampleOscFm(OscInfo* osc, OscInfo* modOsc);
//-----------------------------------------------------------
//used to play back the crash cymbal sample
//void calcSampleOscFmBlock(OscInfo* osc,int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain);
//-----------------------------------------------------------
void calcNextOscSampleBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain, const float pwm);
//-----------------------------------------------------------
// calculate an oscillator
//int16_t calcNextOscSample(OscInfo* osc);
 //-----------------------------------------------------------
void osc_setFreq(OscInfo* osc);
/** the same without the pitch of all voices, for oscillators that are no voice (ring modulator) */
void osc_setFreqFixed(OscInfo* osc);
//-----------------------------------------------------------
//pitch of all voices (PAR_PITCH_ALL): semitones around OSC_PITCH_ALL_OFF
#define OSC_PITCH_ALL_OFF	63
#define OSC_PITCH_ALL_RANGE	24
void osc_setPitchAll(const uint8_t value);
/** frequency f with the pitch of all voices */
float osc_pitchAll(const float f);
/** 0 = stock wavetable rows (one row for everything below 440 Hz), 1 = one row per octave */
extern uint8_t osc_wavetableOctaves;
//-----------------------------------------------------------
void calcNextOscSampleFmBlock(OscInfo* osc, int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain, const float pwm);
 //-----------------------------------------------------------
// calculate an fm oscillator
//int16_t calcNextOscSampleFm(OscInfo* osc, OscInfo* modOsc);
void calcPwmBlock(OscInfo* osc, int16_t* buf, uint8_t size ,const float gain, const float pwm);
//-----------------------------------------------------------
//void calcSampleOscBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain);
//-----------------------------------------------------------
void calcUserSampleOscFmBlock(OscInfo* osc,int16_t* modBuffer, int16_t* buf, uint8_t size ,const float gain, const float pwm);
//-----------------------------------------------------------
void calcUserSampleOscBlock(OscInfo* osc, int16_t* buf, const uint8_t size ,const float gain, const float pwm);
//-----------------------------------------------------------
/** frames of a sample start or length setting 0-127 (fine steps at the beginning) */
uint32_t osc_sampleFrames(const uint32_t frames, const float setting);
//-----------------------------------------------------------
//int16_t calcSampleOsc(OscInfo* osc);
//-----------------------------------------------------------
/** set the played midi note.*/
void osc_setBaseNote(OscInfo* osc, uint8_t baseNote);
//the slide time of the osc_setBaseNote() calls that follow, 0 = none
void osc_setNextSlide(const float seconds);
//frequency ratio of the slide, called once per audio block
float osc_calcSlide(OscInfo* osc);
//-----------------------------------------------------------
/** recalculate the frequency if either the base note or the offset note value changed*/
void osc_recalcFreq(OscInfo* osc);

#endif /* OSCILLATOR_H_ */
