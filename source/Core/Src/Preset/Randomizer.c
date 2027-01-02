/*
 * Randomizer.c
 *
 * Random kits and pattern variations.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#include "Preset/Randomizer.h"
#include "Preset/KitEngines.h"
#include "Preset/SeqStep.h"
#include "Soundengine/Sequencer/sequencer.h"
#include "Soundengine/MIDI/MidiMessages.h"
#include "Parameters.h"
#include "menu/menu.h"
#include "SampleRom/sampleFlash.h"
#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/DSPAudio/modulationNode.h"
#include <string.h>

//own generator: the hardware RNG is also read by the audio interrupt
static uint32_t rnd_state = 0x1234567;
//---------------------------------------------------
void randomizer_seed(const uint32_t seed)
{
	rnd_state ^= seed;
	if(rnd_state == 0)
		rnd_state = 0x1234567;
}
//---------------------------------------------------
static uint32_t rnd_next(void)
{
	rnd_state ^= rnd_state << 13;
	rnd_state ^= rnd_state >> 17;
	rnd_state ^= rnd_state << 5;
	return rnd_state;
}
//---------------------------------------------------
//lo-hi, both included
static uint8_t rnd_range(const uint8_t lo, const uint8_t hi)
{
	return (uint8_t)(lo + (rnd_next()>>8) % (uint32_t)(hi - lo + 1));
}
//---------------------------------------------------
static uint8_t rnd_percent(const uint32_t percent)
{
	return (rnd_next()>>8) % 100 < percent;
}
//---------------------------------------------------
uint8_t randomizer_range(const uint8_t lo, const uint8_t hi)
{
	return rnd_range(lo, hi);
}
uint8_t randomizer_percent(const uint32_t percent)
{
	return rnd_percent(percent);
}
//---------------------------------------------------
#define RANGE_POINTS	5
//a value between the outer points; each of the 4 sections is equally likely, so
//points close together make their values more likely
static uint8_t rnd_points(const uint8_t p[RANGE_POINTS])
{
	const uint8_t section = rnd_range(0, RANGE_POINTS-2);
	return rnd_range(p[section], p[section+1]);
}
//---------------------------------------------------
#define LIST_LEN	8
static uint8_t rnd_list(const uint8_t list[LIST_LEN])
{
	return list[rnd_range(0, LIST_LEN-1)];
}

//################################ kit ################################
//what a voice is for. The ranges follow the values that are common in finished kits
typedef struct
{
	uint8_t coarse[RANGE_POINTS];
	uint8_t decay[RANGE_POINTS];
	uint8_t slope[RANGE_POINTS];
	uint8_t drive[RANGE_POINTS];
	uint8_t filterDrive[RANGE_POINTS];
	uint8_t reso[RANGE_POINTS];
	uint8_t freqLp[RANGE_POINTS];		//cutoff of low pass filters
	uint8_t freqOther[RANGE_POINTS];	//cutoff of the other types
	uint8_t transFreq[RANGE_POINTS];
	uint8_t role[5][RANGE_POINTS];		//engine specific parameters 1-5
	uint8_t osc[LIST_LEN];
	uint8_t role0[LIST_LEN];
	uint8_t role6[LIST_LEN];
	uint8_t filterType[LIST_LEN];
	uint8_t transWave[LIST_LEN];
	uint8_t transPercent;				//chance of a transient
	uint8_t attackPercent, attackMax;	//chance of an attack above 0
	uint8_t panWidth;
	uint8_t volume;
} RandomVoice;

//filter types
#define F_LP	0
#define F_HP	1
#define F_BP	2
#define F_LP2	6

static const RandomVoice randomVoices[] =
{
	{	//kick
		.coarse = {25,28,31,33,42}, .decay = {13,19,25,32,60}, .slope = {17,46,61,85,115}, .drive = {0,25,50,74,105},
		.filterDrive = {0,27,44,61,95}, .reso = {0,0,0,20,70}, .freqLp = {38,54,72,102,127}, .freqOther = {38,54,72,102,127},
		.transFreq = {0,4,11,25,60},
		//pitch decay, pitch amount, pitch slope, FM amount, FM frequency
		.role = { {18,33,38,62,92}, {15,35,57,73,110}, {1,5,8,17,30}, {0,0,7,35,80}, {15,35,50,61,90} },
		.osc = {0,0,0,0,0,0,1,1}, .role0 = {0,0,0,0,0,4,3,2}, .role6 = {0,0,0,0,0,1,1,1},
		.filterType = {F_LP,F_LP,F_LP,F_LP,F_LP,F_LP,F_LP,F_LP2}, .transWave = {5,5,6,6,3,0,7,10},
		.transPercent = 75, .attackPercent = 0, .attackMax = 0, .panWidth = 0, .volume = 127,
	},
	{	//tom, bass, percussion
		.coarse = {26,32,38,47,72}, .decay = {9,14,21,36,66}, .slope = {3,8,17,32,95}, .drive = {0,17,44,64,105},
		.filterDrive = {0,26,49,74,110}, .reso = {0,15,29,60,100}, .freqLp = {48,80,90,105,127}, .freqOther = {28,40,60,80,100},
		.transFreq = {0,20,33,45,80},
		.role = { {5,40,80,110,125}, {0,0,10,30,95}, {1,2,8,28,40}, {0,6,40,67,115}, {25,38,49,74,115} },
		.osc = {0,0,0,0,1,1,2,5}, .role0 = {0,0,0,1,1,2,3,4}, .role6 = {0,0,0,0,0,1,1,1},
		.filterType = {F_LP,F_LP,F_LP,F_LP,F_LP2,F_LP2,F_HP,F_BP}, .transWave = {3,3,0,2,2,12,7,8},
		.transPercent = 60, .attackPercent = 8, .attackMax = 10, .panWidth = 20, .volume = 120,
	},
	{	//percussion, blips
		.coarse = {28,35,43,56,95}, .decay = {7,13,21,30,68}, .slope = {3,7,17,36,95}, .drive = {0,5,28,58,95},
		.filterDrive = {0,28,51,90,120}, .reso = {0,0,15,56,105}, .freqLp = {45,64,90,119,127}, .freqOther = {20,32,45,68,95},
		.transFreq = {0,0,10,28,65},
		.role = { {3,12,49,98,118}, {0,0,14,32,105}, {1,5,9,12,55}, {0,5,27,54,110}, {5,15,34,50,105} },
		.osc = {0,0,0,1,1,2,5,4}, .role0 = {0,0,0,0,1,2,4,5}, .role6 = {0,0,0,0,0,1,1,1},
		.filterType = {F_LP,F_LP,F_LP,F_LP,F_LP,F_LP2,F_HP,F_BP}, .transWave = {0,2,2,12,5,7,4,6},
		.transPercent = 45, .attackPercent = 8, .attackMax = 10, .panWidth = 26, .volume = 118,
	},
	{	//snare: noise and one oscillator
		.coarse = {29,38,43,52,72}, .decay = {9,13,18,25,52}, .slope = {2,6,12,24,70}, .drive = {0,36,59,86,115},
		.filterDrive = {0,37,56,82,115}, .reso = {0,20,60,90,110}, .freqLp = {58,78,96,108,127}, .freqOther = {45,73,85,96,108},
		.transFreq = {0,2,10,31,55},
		//pitch decay, pitch amount, pitch slope, noise amount, noise frequency
		.role = { {20,52,56,72,101}, {0,5,25,36,75}, {4,13,20,23,30}, {35,61,81,104,123}, {60,89,110,127,127} },
		.osc = {0,0,0,0,0,1,1,2}, .role0 = {0,0,0,0,0,0,0,0}, .role6 = {0,0,0,0,0,0,3,4},
		.filterType = {F_LP,F_LP,F_LP,F_LP,F_LP,F_LP2,F_HP,F_BP}, .transWave = {6,6,0,7,9,9,11,8},
		.transPercent = 50, .attackPercent = 5, .attackMax = 6, .panWidth = 6, .volume = 122,
	},
	{	//cymbal, clap
		.coarse = {50,75,98,120,127}, .decay = {8,13,23,40,74}, .slope = {2,4,8,16,70}, .drive = {0,3,17,35,85},
		.filterDrive = {0,0,15,39,90}, .reso = {0,5,45,75,110}, .freqLp = {58,85,100,109,127}, .freqOther = {45,75,92,105,118},
		.transFreq = {0,0,3,10,50},
		//2nd modulator wave, frequency 2, gain 2, gain 1, frequency 1
		.role = { {0,0,0,1,4}, {35,55,69,107,125}, {0,20,71,115,127}, {0,30,81,115,127}, {25,43,61,78,122} },
		.osc = {4,4,4,4,0,0,2,1}, .role0 = {0,0,0,0,2,2,4,4}, .role6 = {0,0,0,0,0,2,3,4},
		.filterType = {F_HP,F_HP,F_HP,F_HP,F_BP,F_BP,F_LP,F_LP}, .transWave = {0,1,9,9,4,3,8,13},
		.transPercent = 40, .attackPercent = 15, .attackMax = 12, .panWidth = 24, .volume = 105,
	},
	{	//hi-hat
		.coarse = {48,62,80,112,127}, .decay = {4,6,8,12,24}, .slope = {3,7,13,26,75}, .drive = {0,0,9,33,85},
		.filterDrive = {0,8,24,41,100}, .reso = {0,4,24,48,95}, .freqLp = {80,88,100,112,127}, .freqOther = {80,99,109,115,122},
		.transFreq = {3,30,90,108,114},
		.role = { {0,0,0,1,3}, {30,80,104,108,125}, {0,66,98,112,127}, {0,66,88,108,127}, {30,72,80,97,120} },
		.osc = {0,0,0,4,4,4,1,3}, .role0 = {0,0,0,0,1,1,2,2}, .role6 = {0,0,0,0,0,0,0,0},
		.filterType = {F_HP,F_HP,F_HP,F_HP,F_HP,F_HP,F_BP,F_LP}, .transWave = {8,8,8,4,1,3,9,13},
		.transPercent = 50, .attackPercent = 15, .attackMax = 8, .panWidth = 18, .volume = 105,
	},
};
#define RV_SNARE	3
#define RV_CYMBAL	4
#define RV_HIHAT	5
static const uint8_t randomOpenDecay[RANGE_POINTS] = {20,27,36,52,88};
//---------------------------------------------------
//the drum engine (and every engine without its own entry) has the character of the slot:
//kick, tom, percussion
static const RandomVoice* randomizer_voice(const uint8_t slot)
{
	switch(kitEngines[slot])
	{
	case ENGINE_SNARE:	return &randomVoices[RV_SNARE];
	case ENGINE_CYMBAL:	return &randomVoices[RV_CYMBAL];
	case ENGINE_HIHAT:	return &randomVoices[RV_HIHAT];
	default:			return &randomVoices[slot < 2 ? slot : 2];
	}
}
//---------------------------------------------------
static void randomizer_modalRoles(uint8_t* v)
{
	static const uint8_t exciter[LIST_LEN]			= {0,0,0,0,0,1,1,2};
	static const uint8_t damping[RANGE_POINTS]		= {20,42,58,75,105};
	static const uint8_t any[RANGE_POINTS]			= {0,32,64,96,127};
	static const uint8_t brightness[RANGE_POINTS]	= {30,50,64,85,112};
	static const uint8_t hardness[RANGE_POINTS]		= {20,45,64,85,112};
	static const uint8_t decay[RANGE_POINTS]		= {28,38,48,62,92};
	uint8_t* role = &v[SLOT_FN_ROLE0];
	role[0] = rnd_list(exciter);
	role[1] = rnd_points(damping);
	role[2] = rnd_points(any);			//structure
	role[3] = rnd_points(brightness);
	role[4] = rnd_points(any);			//position
	role[5] = rnd_points(hardness);
	role[6] = rnd_range(0, 2);			//partials: not the maximum, for the CPU load
	//the amp envelope gates the resonator
	v[SLOT_FN_DECAY] = rnd_points(decay);
}
//---------------------------------------------------
//one of the stored user samples as the waveform, with settings that let it be heard: most of
//the ranges of the drum sounds would close the filter or bury it in FM and noise
#define RANDOM_SAMPLE_PERCENT	40
static void randomizer_sample(const uint8_t engine, uint8_t* v)
{
	static const uint8_t coarse[RANGE_POINTS]	= {36,48,60,67,79};
	static const uint8_t decay[RANGE_POINTS]	= {24,38,52,70,100};
	static const uint8_t start[RANGE_POINTS]	= {0,15,30,45,65};
	uint8_t* role = &v[SLOT_FN_ROLE0];

	v[SLOT_FN_OSC]		= (uint8_t)(NUM_OSC_WAVEFORMS + rnd_range(0, (uint8_t)(sampleFlash_getCount() - 1)));
	v[SLOT_FN_COARSE]	= rnd_percent(45) ? 60 : rnd_points(coarse);	//60: the original pitch
	v[SLOT_FN_FINE]		= 63;
	v[SLOT_FN_PWM]		= rnd_percent(70) ? 0 : rnd_points(start);		//the start
	v[SLOT_FN_DECAY]	= rnd_points(decay);
	v[SLOT_FN_FILTER_TYPE]	= rnd_percent(75) ? F_LP : F_HP;
	v[SLOT_FN_FILTER_FREQ]	= v[SLOT_FN_FILTER_TYPE] == F_LP ? rnd_range(100, 127) : rnd_range(15, 60);
	v[SLOT_FN_RESO]			= rnd_range(0, 35);
	if(v[SLOT_FN_DRIVE] > 80) v[SLOT_FN_DRIVE] = 80;
	if(rnd_percent(60)) v[SLOT_FN_TRANS_VOLUME] = 0;

	switch(engine)
	{
	case ENGINE_CYMBAL:
	case ENGINE_HIHAT:
		//amounts of the two modulators
		role[3] = rnd_percent(60) ? 0 : rnd_range(1, 20);
		role[4] = rnd_percent(60) ? 0 : rnd_range(1, 20);
		break;
	case ENGINE_SNARE:
		if(rnd_percent(65)) role[2] = rnd_range(0, 12);		//pitch envelope
		role[4] = rnd_percent(50) ? 0 : rnd_range(1, 50);	//noise
		break;
	default:
		if(rnd_percent(65)) role[2] = rnd_range(0, 12);
		role[4] = rnd_percent(65) ? 0 : rnd_range(1, 25);	//FM
		break;
	}
}
//---------------------------------------------------
//a sound without its LFO. v: the values that stay come from the caller
static void randomizer_sound(const uint8_t slot, const RandomVoice* rv, const uint8_t samplePercent, uint8_t v[NUM_SLOT_PARAMS])
{
	v[SLOT_FN_OSC]		= rnd_list(rv->osc);
	v[SLOT_FN_COARSE]	= rnd_points(rv->coarse);
	v[SLOT_FN_FINE]		= rnd_range(45, 81);
	v[SLOT_FN_ATTACK]	= rnd_percent(rv->attackPercent) ? rnd_range(1, rv->attackMax) : 0;
	v[SLOT_FN_DECAY]	= rnd_points(rv->decay);
	v[SLOT_FN_PAN]		= rnd_range(63 - rv->panWidth, 63 + rv->panWidth);

	const uint8_t type = rnd_list(rv->filterType);
	v[SLOT_FN_FILTER_TYPE]	= type;
	v[SLOT_FN_FILTER_FREQ]	= rnd_points(type == F_LP || type == F_LP2 ? rv->freqLp : rv->freqOther);
	v[SLOT_FN_RESO]			= rnd_points(rv->reso);
	v[SLOT_FN_FILTER_DRIVE]	= rnd_points(rv->filterDrive);
	v[SLOT_FN_SLOPE]		= rnd_points(rv->slope);
	v[SLOT_FN_VOLUME]		= rv->volume;
	v[SLOT_FN_DRIVE]		= rnd_points(rv->drive);
	v[SLOT_FN_VOLUME_MOD]	= 1;		//velocity changes the volume

	//filters that take away the fundamental need some gain
	if(type != F_LP && v[SLOT_FN_DRIVE] < 40)
		v[SLOT_FN_DRIVE] = rnd_range(40, 75);
	else if(v[SLOT_FN_DRIVE] < 15)
		v[SLOT_FN_DRIVE] = rnd_range(15, 35);

	v[SLOT_FN_TRANS_VOLUME]	= rnd_percent(rv->transPercent) ? rnd_range(35, 127) : 0;
	v[SLOT_FN_TRANS_WAVE]	= rnd_list(rv->transWave);
	v[SLOT_FN_TRANS_FREQ]	= rnd_points(rv->transFreq);
	v[SLOT_FN_PWM]			= rnd_range(0, 60);
	v[SLOT_FN_DECIMATION]	= rnd_percent(15) ? rnd_range(75, 120) : 127;
	v[SLOT_FN_VELO_AMOUNT]	= 0;

	v[SLOT_FN_ROLE0] = rnd_list(rv->role0);
	for(uint8_t i=0;i<5;i++)
	{
		v[SLOT_FN_ROLE0+1+i] = rnd_points(rv->role[i]);
	}
	v[SLOT_FN_ROLE0+6] = rnd_list(rv->role6);
	if(kitEngines[slot] >= ENGINE_MODAL)
		randomizer_modalRoles(v);
	else if(sampleFlash_getCount() && rnd_percent(samplePercent))
		randomizer_sample(kitEngines[slot], v);
}
//---------------------------------------------------
static void randomizer_slot(const uint8_t slot)
{
	const RandomVoice* rv = randomizer_voice(slot);
	uint8_t v[NUM_SLOT_PARAMS];
	kitEngines_getSlot(slot, v);		//the outputs stay
	randomizer_sound(slot, rv, RANDOM_SAMPLE_PERCENT, v);

	//LFO: on its own voice's cutoff or pitch, or off
	uint16_t lfoTarget = PAR_NONE;
	const uint8_t freq = v[SLOT_FN_FILTER_FREQ];
	uint8_t maxFreq = freq;
	v[SLOT_FN_LFO_AMOUNT] = 0;
	if(rnd_percent(33))
	{
		static const uint8_t sync[LIST_LEN] = {0,0,0,0,4,6,8,10};
		const uint8_t onPitch = rv != &randomVoices[0] && rnd_percent(30);
		lfoTarget = onPitch ? PAR_COARSE1 + 2*slot : PAR_FILTER_FREQ_1 + slot;
		v[SLOT_FN_LFO_AMOUNT]	= onPitch ? rnd_range(5, 25) : rnd_range(12, 60);
		v[SLOT_FN_LFO_FREQ]		= rnd_range(8, 60);
		v[SLOT_FN_LFO_WAVE]		= rnd_range(0, 7);
		v[SLOT_FN_LFO_RETRIGGER]= rnd_percent(50) ? slot+1 : 0;
		v[SLOT_FN_LFO_SYNC]		= rnd_list(sync);
		v[SLOT_FN_LFO_OFFSET]	= 0;
		if(!onPitch)
		{
			//the LFO must not close the filter or open it beyond its range
			const uint8_t down = freq/2, up = 127 - freq;
			const uint8_t room = down < up ? down : up;
			if(v[SLOT_FN_LFO_AMOUNT] > room) v[SLOT_FN_LFO_AMOUNT] = room;
			maxFreq += v[SLOT_FN_LFO_AMOUNT];
		}
	}

	//a very high cutoff with a lot of resonance and drive makes the filter unstable
	if(maxFreq > 95)
	{
		if(v[SLOT_FN_RESO] > 60) v[SLOT_FN_RESO] = rnd_range(20, 60);
		if(v[SLOT_FN_FILTER_DRIVE] > 60) v[SLOT_FN_FILTER_DRIVE] = rnd_range(20, 60);
	}

	const uint8_t decayB = kitEngines[slot] >= ENGINE_MODAL ? v[SLOT_FN_DECAY] :
			kitEngines[slot] == ENGINE_HIHAT ? rnd_points(randomOpenDecay) : rnd_points(rv->decay);
	kitEngines_setSlot(slot, v, decayB, lfoTarget);
}
//---------------------------------------------------
void randomizer_kit(const uint8_t slotMask)
{
	for(uint8_t slot=0;slot<NUM_VOICE_SLOTS;slot++)
	{
		if(slotMask & (1<<slot))
			randomizer_slot(slot);
	}
}

//############################ random hits ############################
static volatile uint8_t randomHits_slots = 0;
static volatile uint8_t randomHits_amount = 50;
static uint8_t randomHits_changed = 0;		//slots whose sound isn't the kit's

//what stays: the mix and the LFO
static uint8_t randomHits_isFixed(const uint8_t fn)
{
	switch(fn)
	{
	case SLOT_FN_PAN: case SLOT_FN_VOLUME: case SLOT_FN_VOLUME_MOD: case SLOT_FN_AUDIO_OUT: case SLOT_FN_VELO_AMOUNT:
		return 1;
	default:
		return fn >= SLOT_FN_LFO_FREQ && fn < SLOT_FN_ROLE0;
	}
}
//a choice from a list: there is nothing between two entries
static uint8_t randomHits_isChoice(const uint8_t engine, const uint8_t fn)
{
	return fn == SLOT_FN_OSC || fn == SLOT_FN_FILTER_TYPE || fn == SLOT_FN_TRANS_WAVE || fn == SLOT_FN_ROLE0 || fn == SLOT_FN_ROLE0+6
		|| (fn == SLOT_FN_ROLE0+1 && (engine == ENGINE_CYMBAL || engine == ENGINE_HIHAT));
}
//the value the kit (or the morph) has set, whatever a step or a random hit made of it
static uint8_t randomHits_kitValue(const uint8_t par)
{
	return midiParser_originalCcValues[par < 128 ? (par+1) & 0x7f : par];
}
//only the sound: neither the kit nor the value above change
static void randomHits_send(const uint8_t par, const uint8_t value)
{
	MidiMsg msg;
	msg.status = par < 128 ? MIDI_CC : MIDI_CC2;
	msg.data1 = par < 128 ? (par+1) & 0x7f : par - 128;
	msg.data2 = value;
	midiParser_ccHandler(msg, 0, 0, 0.f);
}
//---------------------------------------------------
void randomHits_set(const uint8_t slotMask, const uint8_t amount)
{
	randomHits_amount = amount;
	randomHits_slots = slotMask;
}
//---------------------------------------------------
void randomHits_restore(const uint8_t track)
{
	const uint8_t slot = track < NUM_VOICE_SLOTS ? track : NUM_VOICE_SLOTS-1;
	if(!(randomHits_changed & (1<<slot)) || (randomHits_slots & (1<<slot)))
		return;
	randomHits_changed &= (uint8_t)~(1<<slot);

	uint8_t list[NUM_SLOT_PARAMS];
	kitEngines_slotParams(slot, list);
	modNode_beginChanges();
	for(uint8_t i=0;i<NUM_SLOT_PARAMS;i++)
	{
		if(!randomHits_isFixed(i))
			randomHits_send(list[i], randomHits_kitValue(list[i]));
	}
	if(slot == NUM_VOICE_SLOTS-1)
		randomHits_send(PAR_VELOD6_OPEN, randomHits_kitValue(PAR_VELOD6_OPEN));
	modNode_endChanges();
}
//---------------------------------------------------
void randomHits_beforeHit(const uint8_t track)
{
	const uint8_t slot = track < NUM_VOICE_SLOTS ? track : NUM_VOICE_SLOTS-1;
	if(!(randomHits_slots & (1<<slot)))
	{
		randomHits_restore(track);
		return;
	}

	const uint8_t amount = randomHits_amount;
	const uint8_t engine = kitEngines[slot];
	const uint8_t open = track >= NUM_VOICE_SLOTS;
	const RandomVoice* rv = randomizer_voice(slot);
	uint8_t list[NUM_SLOT_PARAMS], kit[NUM_SLOT_PARAMS], v[NUM_SLOT_PARAMS];
	kitEngines_slotParams(slot, list);
	if(open)
		list[SLOT_FN_DECAY] = PAR_VELOD6_OPEN;
	for(uint8_t i=0;i<NUM_SLOT_PARAMS;i++)
	{
		kit[i] = randomHits_kitValue(list[i]);
	}
	//the open hi-hat may have a sample of its own
	const uint8_t* hat = slot_getOpenHat();
	const uint8_t ownHat = open && hat[OPEN_HAT_WAVE] && engine != ENGINE_MODAL && kit[SLOT_FN_OSC] >= NUM_OSC_WAVEFORMS;
	if(ownHat)
	{
		kit[SLOT_FN_OSC]	= hat[OPEN_HAT_WAVE];
		kit[SLOT_FN_COARSE]	= hat[OPEN_HAT_COARSE];
		kit[SLOT_FN_FINE]	= hat[OPEN_HAT_FINE];
		kit[SLOT_FN_PWM]	= hat[OPEN_HAT_START];
	}
	const uint8_t isSample = engine != ENGINE_MODAL && kit[SLOT_FN_OSC] >= NUM_OSC_WAVEFORMS;
	memcpy(v, kit, NUM_SLOT_PARAMS);

	//now and then a completely new sound: 1% of the hits at 10, 25% at 50, all at 100
	const uint8_t isNew = rnd_percent((uint32_t)amount*amount/100);
	randomizer_sound(slot, rv, isNew ? (isSample ? 75 : RANDOM_SAMPLE_PERCENT) : isSample ? 100 : 0, v);
	if(open && v[SLOT_FN_OSC] < NUM_OSC_WAVEFORMS && engine == ENGINE_HIHAT)
		v[SLOT_FN_DECAY] = rnd_points(randomOpenDecay);
	if(!isNew)
	{
		//otherwise part of the way from the kit's sound to a random one of the same kind
		const uint8_t otherSample = isSample && v[SLOT_FN_OSC] >= NUM_OSC_WAVEFORMS && rnd_percent(amount);
		for(uint8_t i=0;i<NUM_SLOT_PARAMS;i++)
		{
			if(randomHits_isChoice(engine, i))
			{
				if(i != SLOT_FN_OSC || !otherSample)
					v[i] = kit[i];
			}
			else
				v[i] = (uint8_t)(kit[i] + ((int32_t)v[i] - kit[i]) * amount / 100);
		}
	}
	//a very high cutoff with a lot of resonance makes the filter unstable
	if(v[SLOT_FN_FILTER_FREQ] > 95)
	{
		if(v[SLOT_FN_RESO] > 60 && v[SLOT_FN_RESO] > kit[SLOT_FN_RESO]) v[SLOT_FN_RESO] = 60;
		if(v[SLOT_FN_FILTER_DRIVE] > 60 && v[SLOT_FN_FILTER_DRIVE] > kit[SLOT_FN_FILTER_DRIVE]) v[SLOT_FN_FILTER_DRIVE] = 60;
	}

	randomHits_changed |= (uint8_t)(1<<slot);
	modNode_beginChanges();
	for(uint8_t i=0;i<NUM_SLOT_PARAMS;i++)
	{
		if(!randomHits_isFixed(i))
			randomHits_send(list[i], v[i]);
	}
	modNode_endChanges();
	if(ownHat && v[SLOT_FN_OSC] >= NUM_OSC_WAVEFORMS)
	{
		slot_lockOpenHat(PAR_WAVE1_HH, v[SLOT_FN_OSC]);
		slot_lockOpenHat(PAR_COARSE6, v[SLOT_FN_COARSE]);
		slot_lockOpenHat(PAR_FINE6, v[SLOT_FN_FINE]);
		slot_lockOpenHat(PAR_PWM_6, v[SLOT_FN_PWM]);
	}
}

//############################## pattern ##############################
static uint8_t clampRange(const int16_t value, const uint8_t lo, const uint8_t hi)
{
	return (uint8_t)(value < lo ? lo : value > hi ? hi : value);
}
//---------------------------------------------------
static void randomizer_flam(const uint8_t pattern, const uint8_t track, const uint8_t step)
{
	static const uint8_t flams[LIST_LEN] = {1,1,1,2,2,3,3,4};	//x2, x3, x4, x6
	seq_patternSet.seq_stepTiming[pattern][track][step].flam = rnd_list(flams) & 0xf;
	uint8_t* arp = &seq_patternSet.arp[pattern][track][step];
	*arp &= ARP_SLIDE_MASK;
	*arp |= rnd_percent(50) ? ARP_REPEAT :
			(uint8_t)(rnd_range(ARP_MAJ, ARP_NUM_CHORDS-1) | (rnd_percent(50) ? ARP_DIR_DOWN : 0));
}
//---------------------------------------------------
static uint8_t randomizer_varyTrack(const uint8_t pattern, const uint8_t track, const uint8_t* amounts)
{
	Step* steps = seq_patternSet.seq_subStepPattern[pattern][track];
	StepTiming* timing = seq_patternSet.seq_stepTiming[pattern][track];
	uint8_t* arp = seq_patternSet.arp[pattern][track];
	uint8_t length = seq_patternSet.length[pattern][track];
	if(length == 0) length = 16;
	if(length > NUM_STEPS) length = NUM_STEPS;

	uint8_t on[NUM_STEPS] = {0};
	uint8_t count = 0;
	for(uint8_t s=0;s<length;s++)
	{
		on[s] = (seq_patternSet.seq_mainSteps[s/16][pattern][track] >> (s%16)) & 1;
		count += on[s];
	}
	if(count == 0)
		return 0;

	//--- remove or move steps; the ones on the beat less often
	uint8_t touched[NUM_STEPS] = {0};
	uint8_t add = 0;
	for(uint8_t s=0;s<length;s++)
	{
		const uint32_t chance = amounts[RANDOM_VAR]*50u/100;
		if(!on[s] || touched[s] || !rnd_percent(s%4 == 0 ? chance/2 : chance))
			continue;
		if(rnd_percent(50))
		{
			const int8_t dist = (int8_t)(rnd_range(1, 2) * (rnd_percent(50) ? 1 : -1));
			const int16_t to = s + dist;
			if(to < 0 || to >= length || on[to])
				continue;
			steps[to] = steps[s];
			timing[to] = timing[s];
			arp[to] = arp[s];
			on[to] = 1;
			on[s] = 0;
			touched[to] = 1;
		}
		else if(count > 1)
		{
			on[s] = 0;
			touched[s] = 1;
			count--;
			add++;
		}
	}

	//--- add as many new ones, sometimes one more or less: the track doesn't fill up or
	//get empty after many variations
	if(rnd_percent(amounts[RANDOM_VAR]))
	{
		if(rnd_percent(50))
		{
			if(count + add < length*3/4) add++;
		}
		else if(add && count + add > 2)
			add--;
	}
	for(uint8_t tries=0; add && tries<200; tries++)
	{
		const uint8_t s = rnd_range(0, length-1);
		if(on[s] || touched[s])
			continue;
		//note of another step of the track
		uint8_t from = rnd_range(0, length-1);
		while(!on[from]) from = (uint8_t)((from+1) % length);
		steps[s].note = steps[from].note;
		steps[s].volume = STEP_ACTIVE_MASK | rnd_range(45, 105);
		steps[s].prob = 100;
		steps[s].param1Nr = NO_AUTOMATION;
		steps[s].param1Val = 0;
		steps[s].param2Nr = NO_AUTOMATION;
		steps[s].param2Val = 0;
		timing[s].flam = 0;
		timing[s].shift = 7;		//none
		arp[s] = ARP_REPEAT;
		touched[s] = 1;
		on[s] = 1;
		add--;
	}

	//--- the steps' settings
	const int16_t velRange = amounts[RANDOM_VEL]*6/10;
	for(uint8_t s=0;s<length;s++)
	{
		if(!on[s])
			continue;
		if(velRange && !touched[s])
		{
			//accents on the beat stay strong
			const int16_t change = (int16_t)rnd_range(0, (uint8_t)(2*velRange)) - velRange;
			const int16_t volume = (steps[s].volume & STEP_VOLUME_MASK) + change;
			steps[s].volume = (steps[s].volume & STEP_ACTIVE_MASK) | clampRange(volume, s%4 == 0 ? 70 : 25, 127);
		}
		//flams and probability: some of the steps draw again, so the knob sets how many
		//have one in the long run and they don't add up
		if(amounts[RANDOM_FLAM] && rnd_percent(50))
		{
			if(rnd_percent(amounts[RANDOM_FLAM]*40u/100))
				randomizer_flam(pattern, track, s);
			else
			{
				timing[s].flam = 0;
				arp[s] &= ARP_SLIDE_MASK;	//ARP_REPEAT
			}
		}
		if(amounts[RANDOM_PROB] && s != 0 && rnd_percent(50))
			steps[s].prob = rnd_percent(amounts[RANDOM_PROB]*60u/100) ? rnd_range(45, 90) : 100;
	}

	//--- on/off last, steps behind the end of the track stay as they are
	for(uint8_t bar=0;bar<NUM_BARS;bar++)
	{
		uint16_t main = seq_patternSet.seq_mainSteps[bar][pattern][track];
		for(uint8_t i=0;i<16;i++)
		{
			const uint8_t s = (uint8_t)(bar*16 + i);
			if(s >= length)
				break;
			main = (uint16_t)(on[s] ? main | (1<<i) : main & ~(1<<i));
		}
		seq_patternSet.seq_mainSteps[bar][pattern][track] = main;
	}
	return 1;
}
//---------------------------------------------------
uint8_t randomizer_varyPattern(const uint8_t pattern, const uint8_t trackMask, const uint8_t amounts[NUM_RANDOM_AMOUNTS])
{
	uint8_t changed = 0;
	for(uint8_t track=0;track<NUM_TRACKS;track++)
	{
		if(trackMask & (1<<track))
			changed |= randomizer_varyTrack(pattern, track, amounts);
	}
	return changed;
}
//---------------------------------------------------
//chance of a hit for each step of a bar in percent
static const uint8_t randomTrackStyles[][16] =
{
	{95, 3, 8,18, 40, 3,25,18, 65, 5,32,18, 40, 3,20,10},	//1: kick
	{25, 5, 8,35, 10, 5,38, 8, 15, 8,25,32, 10, 8,38,12},	//2: tom, bass
	{15,10,32,18, 10,28,12,25, 12,15,32,18, 10,28,15,22},	//3: percussion
	{ 3, 3, 5, 6, 93, 3, 6,18,  4,14, 8, 5, 93, 4,12,18},	//4: snare
	{12, 3, 5,14, 45, 3,10, 6, 10, 5,14,10, 55, 3,16, 8},	//5: cymbal, clap
	{75,32,78,32, 72,32,78,34, 75,32,78,32, 72,32,78,38},	//6: closed hi-hat
	{ 4, 3,45, 4,  4, 3,45, 6,  4, 3,45, 4,  4, 3,55, 8},	//7: open hi-hat
};
_Static_assert(sizeof(randomTrackStyles)/16 == NUM_TRACKS, "a style for each track");
//---------------------------------------------------
void randomizer_newTrack(const uint8_t pattern, const uint8_t track, const uint8_t amounts[NUM_RANDOM_AMOUNTS])
{
	if(pattern >= NUM_PATTERN || track >= NUM_TRACKS)
		return;
	Step* steps = seq_patternSet.seq_subStepPattern[pattern][track];
	uint8_t length = seq_patternSet.length[pattern][track];
	if(length == 0) length = 16;
	if(length > NUM_STEPS) length = NUM_STEPS;

	//the note the track plays now
	uint8_t note = SEQ_DEFAULT_NOTE;
	for(uint8_t s=0;s<length;s++)
	{
		if((seq_patternSet.seq_mainSteps[s/16][pattern][track] >> (s%16)) & 1)
		{
			note = steps[s].note & STEP_NOTE_MASK;
			break;
		}
	}

	//one bar that repeats with small changes, busier or sparser each time
	const uint32_t density = rnd_range(60, 135);
	uint16_t bar = 0;
	for(uint8_t i=0;i<16;i++)
	{
		if(rnd_percent(randomTrackStyles[track][i]*density/100))
			bar |= (uint16_t)(1<<i);
	}
	const uint8_t shown = length < 16 ? length : 16;
	const uint16_t shownMask = (uint16_t)((1u<<shown) - 1);
	if((bar & shownMask) == 0)
		bar |= (uint16_t)(1 << rnd_range(0, (uint8_t)(shown-1)));

	uint16_t main[NUM_BARS];
	for(uint8_t b=0;b<NUM_BARS;b++)
	{
		main[b] = bar;
		if(b)
		{
			for(uint8_t i=0;i<16;i++)
			{
				if(rnd_percent(12))
				{
					if(rnd_percent(randomTrackStyles[track][i])) main[b] |= (uint16_t)(1<<i);
					else main[b] &= (uint16_t)~(1<<i);
				}
			}
		}
	}

	for(uint8_t s=0;s<length;s++)
	{
		//strong hits where the voice typically plays
		const uint8_t strong = s%4 == 0 || randomTrackStyles[track][s%16] >= 45;
		const uint8_t range = (uint8_t)(amounts[RANDOM_VEL] * (strong ? 4u : 8u) / 10);
		steps[s].note = note;
		steps[s].volume = STEP_ACTIVE_MASK | (uint8_t)((strong ? 127 : 110) - rnd_range(0, range));
		steps[s].prob = !strong && rnd_percent(amounts[RANDOM_PROB]) ? rnd_range(45, 90) : 100;
		steps[s].param1Nr = NO_AUTOMATION;
		steps[s].param1Val = 0;
		steps[s].param2Nr = NO_AUTOMATION;
		steps[s].param2Val = 0;
		seq_patternSet.seq_stepTiming[pattern][track][s].flam = 0;
		seq_patternSet.seq_stepTiming[pattern][track][s].shift = 7;
		seq_patternSet.arp[pattern][track][s] = ARP_REPEAT;
		if(rnd_percent(amounts[RANDOM_FLAM]*40u/100))
			randomizer_flam(pattern, track, s);
	}
	for(uint8_t b=0;b<NUM_BARS;b++)
	{
		if(b*16 >= length)
			break;
		//steps behind the end of the track stay as they are
		const uint8_t used = length - b*16 < 16 ? length - b*16 : 16;
		const uint16_t mask = (uint16_t)((1u<<used) - 1);
		uint16_t* dst = &seq_patternSet.seq_mainSteps[b][pattern][track];
		*dst = (uint16_t)((*dst & ~mask) | (main[b] & mask));
	}
}
