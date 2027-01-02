/*
 * VoiceSlot.c
 *
 * Copyright (C) 2026 tunefish.at
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of OpenElixir-02, based on the LXR firmware. It is
 * licensed under the GNU General Public License version 3, with the
 * additional permission and terms in NOTICE.md. See LICENSE and NOTICE.md in
 * the root of the repository.
 */

#include "Soundengine/DSPAudio/VoiceSlot.h"
#include <string.h>

INDTCMZ VoiceSlot voiceSlots[NUM_VOICE_SLOTS];

//roles:	drum				snare				cymbal / hi-hat
// 0		mod osc wave		-					mod osc 1 wave
// 1		pitch EG decay		pitch EG decay		mod osc 2 wave
// 2		pitch EG amount		pitch EG amount		mod osc 2 freq
// 3		pitch EG slope		pitch EG slope		mod osc 2 gain
// 4		FM amount			tone/noise mix		mod osc 1 gain
// 5		FM freq				noise freq			mod osc 1 freq
// 6		mix/FM mode			repeat				repeat (cymbal) / - (hi-hat)
const uint8_t slot_rolePar[NUM_VOICE_SLOTS][NUM_SLOT_ROLES] =
{
	{ PAR_MOD_WAVE_DRUM1, PAR_MOD_EG1, PAR_MODAMNT1, PAR_PITCH_SLOPE1, PAR_FMAMNT1, PAR_FM_FREQ1, PAR_MIX_MOD_1 },
	{ PAR_MOD_WAVE_DRUM2, PAR_MOD_EG2, PAR_MODAMNT2, PAR_PITCH_SLOPE2, PAR_FMAMNT2, PAR_FM_FREQ2, PAR_MIX_MOD_2 },
	{ PAR_MOD_WAVE_DRUM3, PAR_MOD_EG3, PAR_MODAMNT3, PAR_PITCH_SLOPE3, PAR_FMAMNT3, PAR_FM_FREQ3, PAR_MIX_MOD_3 },
	{ PAR_UNUSED_3, PAR_MOD_EG4, PAR_MODAMNT4, PAR_PITCH_SLOPE4, PAR_MIX1, PAR_NOISE_FREQ1, PAR_REPEAT4 },
	{ PAR_WAVE2_CYM, PAR_WAVE3_CYM, PAR_MOD_OSC_F2_CYM, PAR_MOD_OSC_GAIN2_CYM, PAR_MOD_OSC_GAIN1_CYM, PAR_MOD_OSC_F1_CYM, PAR_REPEAT5 },
	{ PAR_WAVE2_HH, PAR_WAVE3_HH, PAR_MOD_OSC_F2, PAR_MOD_OSC_GAIN2, PAR_MOD_OSC_GAIN1, PAR_MOD_OSC_F1, PAR_UNUSED_4 },
};
//---------------------------------------------------
uint8_t slot_stockEngine(const uint8_t slot)
{
	switch(slot)
	{
	case 3:		return ENGINE_SNARE;
	case 4:		return ENGINE_CYMBAL;
	case 5:		return ENGINE_HIHAT;
	default:	return ENGINE_DRUM;
	}
}
//---------------------------------------------------
static void slot_initEngine(VoiceSlot* s, const uint8_t slot)
{
	switch(s->engine)
	{
	case ENGINE_SNARE:	Snare_init(&s->u.snare, slot);		break;
	case ENGINE_CYMBAL:	Cymbal_init(&s->u.cymbal, slot);	break;
	case ENGINE_HIHAT:	HiHat_init(&s->u.hat, slot);		break;
	case ENGINE_MODAL:	Modal_init(&s->u.modal, slot);		break;
	default:			Drum_init(&s->u.drum, slot);		break;
	}
}
//---------------------------------------------------
void slot_init(void)
{
	for(uint8_t i=0;i<NUM_VOICE_SLOTS;i++)
	{
		voiceSlots[i].engine = slot_stockEngine(i);
		slot_initEngine(&voiceSlots[i], i);
	}
}
//---------------------------------------------------
void slot_setEngine(const uint8_t slot, const uint8_t engine)
{
	if(slot >= NUM_VOICE_SLOTS || engine >= NUM_ENGINES)
		return;

	VoiceSlot* s = &voiceSlots[slot];
	if(s->engine == engine)
		return;

	//the audio block is rendered in an interrupt: don't let it see a half initialized voice
	const uint32_t primask = __get_PRIMASK();
	__disable_irq();

	const Lfo lfo = s->u.c.lfo;
	const double faderVolume = s->u.c.FaderVolumeFilter.b;

	//start from zero like at power-on, so no field keeps bytes of the previous engine
	memset(&s->u, 0, sizeof(s->u));
	s->engine = engine;
	slot_initEngine(s, slot);

	//keep the LFO (settings, target, phase) and the current fader level
	s->u.c.lfo = lfo;
	s->u.c.FaderVolumeFilter.b = faderVolume;

	__set_PRIMASK(primask);
}
//---------------------------------------------------
static uint8_t slot_openHat[OPEN_HAT_SIZE];
static uint8_t slot_openHatHit[OPEN_HAT_SIZE];		//with the changes of the step
static uint8_t slot_openHatLocked = 0;

void slot_setOpenHat(const uint8_t values[OPEN_HAT_SIZE])
{
	OscInfo* osc = &voiceSlots[NUM_VOICE_SLOTS-1].u.c.osc;
	const uint32_t primask = __get_PRIMASK();
	__disable_irq();
	memcpy(slot_openHat, values, OPEN_HAT_SIZE);
	slot_openHatLocked = 0;
	//an open hi-hat that sounds follows the tuning at once, like any other voice
	if(osc->altWave && slot_openHat[OPEN_HAT_WAVE])
	{
		osc->altMidiFreq = (uint16_t)(slot_openHat[OPEN_HAT_COARSE]<<8 | slot_openHat[OPEN_HAT_FINE]);
		osc_recalcFreq(osc);
	}
	__set_PRIMASK(primask);
}
const uint8_t* slot_getOpenHat(void)
{
	return slot_openHat;
}
//---------------------------------------------------
void slot_lockOpenHat(const uint8_t par, const uint8_t value)
{
	uint8_t i;
	switch(par)
	{
	case PAR_WAVE1_HH:	i = OPEN_HAT_WAVE;		break;
	case PAR_COARSE6:	i = OPEN_HAT_COARSE;	break;
	case PAR_FINE6:		i = OPEN_HAT_FINE;		break;
	case PAR_PWM_6:		i = OPEN_HAT_START;		break;
	default: return;
	}
	if(!slot_openHat[OPEN_HAT_WAVE])
		return;
	if(!slot_openHatLocked)
		memcpy(slot_openHatHit, slot_openHat, OPEN_HAT_SIZE);
	slot_openHatLocked = 1;
	slot_openHatHit[i] = value;
}
//---------------------------------------------------
//the sample of the next hit of slot 6, before it is triggered
static void slot_chooseHat(VoiceSlot* s, const uint8_t open)
{
	OscInfo* osc = &s->u.c.osc;
	const uint8_t* hat = slot_openHatLocked ? slot_openHatHit : slot_openHat;
	osc->altWave = 0;
	if(open && slot_openHat[OPEN_HAT_WAVE] && s->engine != ENGINE_MODAL && osc->waveform >= NUM_OSC_WAVEFORMS
			&& hat[OPEN_HAT_WAVE] >= NUM_OSC_WAVEFORMS)
	{
		osc->altWave = hat[OPEN_HAT_WAVE];
		osc->altMidiFreq = (uint16_t)(hat[OPEN_HAT_COARSE]<<8 | hat[OPEN_HAT_FINE]);
		osc->altStart = hat[OPEN_HAT_START];
	}
	slot_openHatLocked = 0;
}
//---------------------------------------------------
//reverse: set by the sequencer right before it triggers, for this hit only
static uint8_t slot_nextReverse = 0;
static float slot_nextGap = 0;
static float slot_nextSlide = 0;
static volatile uint8_t slot_flipped = 0;

void slot_setNextSlide(const float seconds)
{
	slot_nextSlide = seconds;
}
//---------------------------------------------------

void slot_setNextHit(const uint8_t track, const uint8_t reverse, const float secondsToNext)
{
	(void)track;
	slot_nextReverse = reverse != 0;
	slot_nextGap = secondsToNext;
}
//---------------------------------------------------
void slot_setFlipped(const uint8_t slots)
{
	slot_flipped = slots;
	for(uint8_t i=0;i<NUM_VOICE_SLOTS;i++)
		voiceSlots[i].u.c.osc.smpFlip = (slots >> i) & 1;
}
//---------------------------------------------------
uint8_t slot_isFlipped(const uint8_t track)
{
	return (slot_flipped >> (track < NUM_VOICE_SLOTS ? track : NUM_VOICE_SLOTS-1)) & 1;
}
//---------------------------------------------------
void slot_trigger(const uint8_t track, const uint8_t vel, const uint8_t note)
{
	const uint8_t slot = track < NUM_VOICE_SLOTS ? track : NUM_VOICE_SLOTS-1;
	const uint8_t second = track >= NUM_VOICE_SLOTS;	//track 7
	VoiceSlot* s = &voiceSlots[slot];

	//the level at which a playing sample is cut off (Oscillator.c)
	s->u.c.osc.smpLevel = s->engine == ENGINE_DRUM ? s->u.drum.volEgValueBlock[OUTPUT_DMA_SIZE-1] : s->u.c.egValueOscVol;

	if(slot == NUM_VOICE_SLOTS-1)
		slot_chooseHat(s, second);

	osc_setNextSlide(slot_nextSlide);
	slot_nextSlide = 0;
	switch(s->engine)
	{
	case ENGINE_SNARE:	Snare_trigger(&s->u.snare, vel, note);				break;
	case ENGINE_CYMBAL:	Cymbal_trigger(&s->u.cymbal, vel, note);			break;
	case ENGINE_HIHAT:	HiHat_trigger(&s->u.hat, vel, second, note);		break;
	case ENGINE_MODAL:	Modal_trigger(&s->u.modal, vel, note);				break;
	default:			Drum_trigger(&s->u.drum, vel, note);				break;
	}

	s->u.c.osc.smpBack = slot_nextReverse;
	s->u.c.osc.smpGap = slot_nextGap;
	s->u.c.osc.smpFlip = (slot_flipped >> slot) & 1;	//(the engine may have been changed)
	slot_nextReverse = 0;
	slot_nextGap = 0;

	//tracks 6 and 7 share slot 6 but each has its own amp decay. Set after the
	//trigger, which applies the velocity modulation (it may target the decay).
	if(slot == NUM_VOICE_SLOTS-1)
	{
		s->u.c.oscVolEg.decay = s->decay[second];
	}
}
//---------------------------------------------------
static inline float slot_calcPitchModAmount(const uint8_t data2)
{
	const float val = data2/127.f;
	return val*val*PITCH_AMOUNT_FACTOR;
}
//---------------------------------------------------
//A role can be a 0-127 setting for one engine and a waveform for another, so
//clamp: the oscillators write nothing for waveforms >= NUM_OSC_WAVEFORMS.
static uint8_t slot_waveform(const uint8_t itg, const float flt, const uint8_t isFloatModulator)
{
	const uint8_t wave = isFloatModulator ? NUM_OSC_WAVEFORMS * flt : itg;
	return wave >= NUM_OSC_WAVEFORMS ? NUM_OSC_WAVEFORMS-1 : wave;
}
//---------------------------------------------------
//set the coarse tuning (upper byte of midiFreq) of an oscillator
static void slot_setCoarse(OscInfo* osc, const uint8_t itg)
{
	osc->midiFreq &= 0x00ff;
	osc->midiFreq |= itg << 8;
	osc_recalcFreq(osc);
}
//---------------------------------------------------
static void slot_setDrumRole(DrumVoice* v, const uint8_t role, const uint8_t itg, const float flt, const uint8_t isFloatModulator)
{
	switch(role)
	{
	case 0:	v->modOsc.waveform = slot_waveform(itg, flt, isFloatModulator);	break;
	case 1:	DecayEg_setDecay(&v->oscPitchEg, itg);							break;
	case 2:	v->egPitchModAmount = slot_calcPitchModAmount(itg);				break;
	case 3:	DecayEg_setSlope(&v->oscPitchEg, itg);							break;
	case 4:	v->fmModAmount = flt;											break;
	case 5:	slot_setCoarse(&v->modOsc, itg);								break;
	default: v->mixOscs = itg != 0;											break;
	}
}
//---------------------------------------------------
static void slot_setSnareRole(SnareVoice* v, const uint8_t role, const uint8_t itg, const float flt)
{
	switch(role)
	{
	case 0:																	break;
	case 1:	DecayEg_setDecay(&v->oscPitchEg, itg);							break;
	case 2:	v->egPitchModAmount = slot_calcPitchModAmount(itg);				break;
	case 3:	DecayEg_setSlope(&v->oscPitchEg, itg);							break;
	case 4:	v->mix = flt;													break;
	case 5:	v->noiseOsc.freq = flt*22000;									break;
	default: v->oscVolEg.repeat = itg;										break;
	}
}
//---------------------------------------------------
//cymbal and hi-hat: 2 modulator oscillators
static void slot_setFmRole(OscInfo* modOsc, OscInfo* modOsc2, float* modAmount1, float* modAmount2,
		const uint8_t role, const uint8_t itg, const float flt, const uint8_t isFloatModulator)
{
	switch(role)
	{
	case 0:	modOsc->waveform = slot_waveform(itg, flt, isFloatModulator);	break;
	case 1:	modOsc2->waveform = slot_waveform(itg, flt, isFloatModulator);	break;
	case 2:	slot_setCoarse(modOsc2, itg);									break;
	case 3:	*modAmount2 = flt;												break;
	case 4:	*modAmount1 = flt;												break;
	default: slot_setCoarse(modOsc, itg);									break;
	}
}
//---------------------------------------------------
//Modal: exciter, damping, structure, brightness, position, hardness, partials
static void slot_setModalRole(ModalVoice* v, const uint8_t role, const uint8_t itg, const float flt)
{
	static const uint8_t partials[MODAL_NUM_PARTIAL_SETTINGS] = { 8, 12, 16, 24 };
	switch(role)
	{
	case 0:	modal_setExciter(&v->res, itg);		break;
	case 1:	modal_setDamping(&v->res, flt);		break;
	case 2:	modal_setStructure(&v->res, flt);	break;
	case 3:	modal_setBrightness(&v->res, flt);	break;
	case 4:	modal_setPosition(&v->res, flt);	break;
	case 5:	modal_setHardness(&v->res, flt);	break;
	default:
		modal_setPartials(&v->res, partials[itg < MODAL_NUM_PARTIAL_SETTINGS ? itg : MODAL_NUM_PARTIAL_SETTINGS-1]);
		break;
	}
}
//---------------------------------------------------
//which parameters are in slot_rolePar: most are not, and this is asked for every change
static uint8_t slot_isRolePar(const uint16_t par)
{
	static uint32_t bits[8];
	static uint8_t ready = 0;
	if(!ready)
	{
		for(uint8_t slot=0;slot<NUM_VOICE_SLOTS;slot++)
		{
			for(uint8_t role=0;role<NUM_SLOT_ROLES;role++)
				bits[slot_rolePar[slot][role]>>5] |= 1UL<<(slot_rolePar[slot][role]&31);
		}
		ready = 1;
	}
	return par < 256 && (bits[par>>5] & (1UL<<(par&31)));
}
uint8_t slot_setRoleParameter(const uint16_t par, const uint8_t itg, const float flt, const uint8_t isFloatModulator)
{
	if(!slot_isRolePar(par))
		return 0;
	for(uint8_t slot=0;slot<NUM_VOICE_SLOTS;slot++)
	{
		for(uint8_t role=0;role<NUM_SLOT_ROLES;role++)
		{
			if(slot_rolePar[slot][role] != par)
				continue;

			VoiceSlot* s = &voiceSlots[slot];
			switch(s->engine)
			{
			case ENGINE_SNARE:
				slot_setSnareRole(&s->u.snare, role, itg, flt);
				break;
			case ENGINE_CYMBAL:
				if(role == 6)
					s->u.cymbal.oscVolEg.repeat = itg;
				else
					slot_setFmRole(&s->u.cymbal.modOsc, &s->u.cymbal.modOsc2, &s->u.cymbal.fmModAmount1,
							&s->u.cymbal.fmModAmount2, role, itg, flt, isFloatModulator);
				break;
			case ENGINE_MODAL:
				slot_setModalRole(&s->u.modal, role, itg, flt);
				break;
			case ENGINE_HIHAT:
				if(role != 6)
					slot_setFmRole(&s->u.hat.modOsc, &s->u.hat.modOsc2, &s->u.hat.fmModAmount1,
							&s->u.hat.fmModAmount2, role, itg, flt, isFloatModulator);
				break;
			default:
				slot_setDrumRole(&s->u.drum, role, itg, flt, isFloatModulator);
				break;
			}
			return 1;
		}
	}
	return 0;
}
