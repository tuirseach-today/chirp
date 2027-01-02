/*
 * randomMenu.c
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#include "menu/randomMenu.h"
#include "Preset/Randomizer.h"
#include "Preset/KitEngines.h"
#include "Preset/PresetManager.h"
#include "Soundengine/DSPAudio/random.h"
#include "Soundengine/Sequencer/sequencer.h"
#include "buttonHandler.h"
#include "ledHandler.h"
#include <stdio.h>
#include <string.h>

static uint8_t randomMenu_amounts[NUM_RANDOM_AMOUNTS] = { 40, 30, 15, 15 };


//history of the random changes: one for the kit, one for the pattern. An entry holds what its change
//replaced; a step back swaps that with the present state, so that a step forward can bring it back
#define HISTORY_SIZE	8
typedef struct
{
	uint8_t first;				//oldest entry
	uint8_t count;
	uint8_t pos;				//changes that are in place: 0 = all undone, count = none
	uint8_t dropped;			//older changes no longer fit
	uint8_t source;				//the kit or pattern the history is about
	volatile uint8_t stale;		//it was loaded again (maybe from the sequencer interrupt): forget all
}History;
typedef struct
{
	uint8_t slots;				//only these change
	uint8_t engines[KIT_ENGINES_SIZE];
	uint8_t params[END_OF_SOUND_PARAMETERS];
}KitEntry;
typedef struct
{
	uint8_t tracks;				//only these change
	PatternBackupBuffer pattern;
}PatternEntry;
static History history_kit;
static History history_pattern;
static KitEntry history_kits[HISTORY_SIZE];
static PatternEntry history_patterns[HISTORY_SIZE];

//what the display shows while the buttons are held
#define VOICE_NONE	0xff			//nothing changed yet
static uint8_t feedback_action;
static uint8_t feedback_voice = VOICE_NONE;
static uint8_t feedback_noSteps;
//---------------------------------------------------
static void swapBytes(void* a, void* b, uint32_t size)
{
	uint8_t* pa = a;
	uint8_t* pb = b;
	while(size--)
	{
		const uint8_t tmp = *pa;
		*pa++ = *pb;
		*pb++ = tmp;
	}
}
//---------------------------------------------------
static void swapKit(KitEntry* entry)
{
	for(uint16_t par=0;par<END_OF_SOUND_PARAMETERS;par++)
	{
		const uint8_t slot = kitEngines_slotOfParam(par);
		if(slot < NUM_VOICE_SLOTS && (entry->slots & (1<<slot)))
			swapBytes(&activeParameters[par], &entry->params[par], 1);
	}
	for(uint8_t slot=0;slot<NUM_VOICE_SLOTS;slot++)
	{
		if(entry->slots & (1<<slot))
			swapBytes(&kitEngines[slot], &entry->engines[slot], 1);
	}
	if(entry->slots & (1<<(NUM_VOICE_SLOTS-1)))
		swapBytes(&kitEngines[NUM_VOICE_SLOTS], &entry->engines[NUM_VOICE_SLOTS], OPEN_HAT_SIZE);
}
//---------------------------------------------------
//what a change can replace: steps, flams, arps and on/off
static void savePattern(PatternEntry* entry, const uint8_t pattern)
{
	PatternBackupBuffer* dst = &entry->pattern;
	memcpy(dst->seq_subStepPattern, seq_patternSet.seq_subStepPattern[pattern], sizeof(dst->seq_subStepPattern));
	memcpy(dst->seq_stepTiming, seq_patternSet.seq_stepTiming[pattern], sizeof(dst->seq_stepTiming));
	memcpy(dst->arp, seq_patternSet.arp[pattern], sizeof(dst->arp));
	for(uint8_t bar=0;bar<NUM_BARS;bar++)
		memcpy(dst->seq_mainSteps[bar], seq_patternSet.seq_mainSteps[bar][pattern], sizeof(dst->seq_mainSteps[bar]));
}
//---------------------------------------------------
static void swapPattern(PatternEntry* entry, const uint8_t pattern)
{
	PatternBackupBuffer* other = &entry->pattern;
	for(uint8_t t=0;t<NUM_TRACKS;t++)
	{
		if(!(entry->tracks & (1<<t)))
			continue;
		swapBytes(other->seq_subStepPattern[t], seq_patternSet.seq_subStepPattern[pattern][t], sizeof(other->seq_subStepPattern[t]));
		swapBytes(other->seq_stepTiming[t], seq_patternSet.seq_stepTiming[pattern][t], sizeof(other->seq_stepTiming[t]));
		swapBytes(other->arp[t], seq_patternSet.arp[pattern][t], sizeof(other->arp[t]));
		for(uint8_t bar=0;bar<NUM_BARS;bar++)
			swapBytes(&other->seq_mainSteps[bar][t], &seq_patternSet.seq_mainSteps[bar][pattern][t], sizeof(uint16_t));
	}
}
//---------------------------------------------------
static uint8_t history_source(const History* h)
{
	return h == &history_kit ? menu_loadedPresetNr[CURRENT_KIT] : menu_shownPattern;
}
//---------------------------------------------------
//forget the history if the kit or pattern it belongs to is gone
static void history_check(History* h)
{
	if(h->stale || h->source != history_source(h))
	{
		h->stale = 0;
		h->first = 0;
		h->count = 0;
		h->pos = 0;
		h->dropped = 0;
		h->source = history_source(h);
	}
}
//---------------------------------------------------
//the entry for a new change; undone changes are forgotten. Returns its index
static uint8_t history_next(const History* h)
{
	return (uint8_t)((h->first + h->pos) % HISTORY_SIZE);
}
static void history_added(History* h)
{
	if(h->pos == HISTORY_SIZE)
	{
		//the entry took the place of the oldest one
		h->first = (uint8_t)((h->first + 1) % HISTORY_SIZE);
		h->dropped = 1;
	}
	else
		h->pos++;
	h->count = h->pos;
}
//---------------------------------------------------
static History* history_ofAction(const uint8_t action)
{
	return action == SEQ_KIT ? &history_kit : &history_pattern;
}
//---------------------------------------------------
void randomMenu_forgetKit(void)
{
	history_kit.stale = 1;
}
//---------------------------------------------------
void randomMenu_forgetPattern(void)
{
	history_pattern.stale = 1;
}
//---------------------------------------------------
void randomMenu_open(void)
{
	if(!randomMenu_shown)
	{
		//like the engine menu: own select mode, no steps shown
		buttonHandler_setMode(SELECT_MODE_RANDOM);
		led_clearAllBlinkLeds();
		led_clearSequencerLeds();
		menu_switchPage(RANDOM_PAGE);
		led_setBlinkLed(LED_STEP9, 1);	//the MORPH button blinks while the page is open
	}
	menu_repaintAll();
}
//---------------------------------------------------
//hits of a track of the shown pattern, or of all tracks
static uint16_t randomMenu_hits(const uint8_t voice)
{
	uint16_t hits = 0;
	for(uint8_t t=0;t<NUM_TRACKS;t++)
	{
		if(voice < NUM_TRACKS && t != voice)
			continue;
		uint8_t length = seq_patternSet.length[menu_shownPattern][t];
		if(length == 0) length = 16;
		if(length > NUM_STEPS) length = NUM_STEPS;
		for(uint8_t s=0;s<length;s++)
			hits += (seq_patternSet.seq_mainSteps[s/16][menu_shownPattern][t] >> (s%16)) & 1;
	}
	return hits;
}
//---------------------------------------------------
//show the result on whatever page is open
static void randomMenu_refresh(void)
{
	led_updateSeqLeds();
	menu_repaintAll();
}
//---------------------------------------------------
void randomMenu_hold(const uint8_t action)
{
	feedback_action = action;
	feedback_voice = VOICE_NONE;
	feedback_noSteps = 0;
	menu_repaintAll();
}
//---------------------------------------------------
void randomMenu_change(const uint8_t action, const uint8_t voice)
{
	const uint8_t all = voice >= NUM_TRACKS;
	History* h = history_ofAction(action);
	history_check(h);
	const uint8_t index = history_next(h);

	feedback_action = action;
	feedback_voice = voice;
	feedback_noSteps = action == SEQ_MORPH && randomMenu_hits(voice) == 0;
	if(feedback_noSteps)
	{
		//nothing to vary: the history stays
		menu_repaintAll();
		return;
	}
	randomizer_seed(GetRngValue() ^ HAL_GetTick());

	if(action == SEQ_KIT)
	{
		KitEntry* entry = &history_kits[index];
		//voice 6 and 7 share slot 6
		entry->slots = all ? (1 << NUM_VOICE_SLOTS) - 1 : (uint8_t)(1 << (voice < NUM_VOICE_SLOTS ? voice : NUM_VOICE_SLOTS-1));
		memcpy(entry->params, activeParameters, END_OF_SOUND_PARAMETERS);
		memcpy(entry->engines, kitEngines, KIT_ENGINES_SIZE);
		randomizer_kit(entry->slots);
		history_added(h);
	}
	else
	{
		PatternEntry* entry = &history_patterns[index];
		const uint8_t pattern = menu_shownPattern;
		entry->tracks = all ? (1 << NUM_TRACKS) - 1 : (uint8_t)(1 << voice);
		savePattern(entry, pattern);
		if(action == SEQ_PATTERN)
		{
			for(uint8_t t=0;t<NUM_TRACKS;t++)
			{
				if(entry->tracks & (1<<t))
					randomizer_newTrack(pattern, t, randomMenu_amounts);
			}
		}
		else
			randomizer_varyPattern(pattern, entry->tracks, randomMenu_amounts);
		history_added(h);
		preset_touchTimer(PRESET_PAT_TIMER);
	}
	randomMenu_refresh();
}
//---------------------------------------------------
void randomMenu_history(const uint8_t action, int8_t steps)
{
	History* h = history_ofAction(action);
	history_check(h);
	feedback_action = action;
	feedback_noSteps = 0;

	uint8_t moved = 0;
	uint8_t changed = 0;
	while(steps != 0)
	{
		if(steps < 0 ? h->pos == 0 : h->pos == h->count)
			break;
		if(steps < 0)
			h->pos--;
		const uint8_t index = history_next(h);
		if(h == &history_kit)
		{
			swapKit(&history_kits[index]);
			changed = history_kits[index].slots;
		}
		else
		{
			swapPattern(&history_patterns[index], h->source);
			changed = history_patterns[index].tracks;
		}
		if(steps > 0)
			h->pos++;
		steps = (int8_t)(steps < 0 ? steps+1 : steps-1);
		moved = 1;
	}

	if(moved)
	{
		//the voice that changed last
		feedback_voice = VOICE_ALL;
		for(uint8_t v=0;v<NUM_TRACKS;v++)
		{
			if(changed == (1<<v))
				feedback_voice = v;
		}
		if(h == &history_kit)
		{
			preset_sendDrumsetParameters();
			preset_touchTimer(PRESET_KIT_TIMER);
		}
		else
			preset_touchTimer(PRESET_PAT_TIMER);
	}
	randomMenu_refresh();
}
//---------------------------------------------------
//	Drum 1 sound		All patterns
//	modal        3/5	7 voices     1/1
void randomMenu_repaintHeld(char lines[2][17])
{
	static const char* const names[NUM_TRACKS] = { "Drum 1", "Drum 2", "Drum 3", "Snare", "Cymbal", "CL HH", "OP HH" };
	History* h = history_ofAction(feedback_action);
	history_check(h);
	const uint8_t isKit = feedback_action == SEQ_KIT;
	const uint8_t isVary = feedback_action == SEQ_MORPH;
	const uint8_t voice = feedback_voice;
	char text[17];

	if(voice == VOICE_NONE)
	{
		snprintf(lines[0], 17, "%-16s", isKit ? "Random sound" : isVary ? "Vary pattern" : "Random pattern");
		snprintf(text, sizeof(text), "press a part");
	}
	else
	{
		if(voice >= NUM_TRACKS)
			snprintf(text, sizeof(text), isKit ? "All sounds" : "All patterns");
		else
			snprintf(text, sizeof(text), "%s %s", isKit && voice >= NUM_VOICE_SLOTS-1 ? "Hi-hats" : names[voice], isKit ? "sound" : "pattern");
		snprintf(lines[0], 17, "%-16s", text);

		if(feedback_noSteps)
		{
			snprintf(lines[1], 17, "%-16s", "no steps to vary");
			return;
		}
		if(h->pos == 0)
			snprintf(text, sizeof(text), h->dropped ? "oldest" : "original");
		else if(voice >= NUM_TRACKS)
			snprintf(text, sizeof(text), isKit ? "6 sounds" : "7 parts");
		else if(isKit)
		{
			const uint8_t engine = kitEngines[voice < NUM_VOICE_SLOTS ? voice : NUM_VOICE_SLOTS-1];
			const SampleFlashEntry* sample = menu_slotSample(voice < NUM_VOICE_SLOTS ? voice : NUM_VOICE_SLOTS-1);
			if(sample)
				snprintf(text, sizeof(text), "%.*s", (int)strcspn(sample->name, "."), sample->name);
			else
				snprintf(text, sizeof(text), "%s", engine < NUM_ENGINES ? kitEngines_info[engine].name : "");
		}
		else
		{
			const unsigned hits = randomMenu_hits(voice);
			snprintf(text, sizeof(text), hits == 1 ? "%u hit" : "%u hits", hits);
		}
	}
	if(h->count)
		snprintf(lines[1], 17, "%-12.12s %u/%u", text, h->pos % 10u, h->count % 10u);
	else
		snprintf(lines[1], 17, "%-16s", text);
}
//---------------------------------------------------
void randomMenu_knob(const uint8_t knob, const int16_t diff)
{
	if(knob >= NUM_RANDOM_AMOUNTS)
		return;
	const int16_t value = randomMenu_amounts[knob] + diff;
	randomMenu_amounts[knob] = (uint8_t)(value < 0 ? 0 : value > 100 ? 100 : value);
	menu_repaintAll();
}
//---------------------------------------------------
void randomMenu_repaint(char lines[2][17])
{
	snprintf(lines[0], 17, "%-16s", "var vel flm prb");
	snprintf(lines[1], 17, "%3u %3u %3u %3u ", randomMenu_amounts[0], randomMenu_amounts[1],
			randomMenu_amounts[2], randomMenu_amounts[3]);
}
