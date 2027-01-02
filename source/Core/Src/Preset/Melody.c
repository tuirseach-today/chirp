/*
 * Melody.c
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#include "Preset/Melody.h"
#include "Preset/Randomizer.h"
#include "Soundengine/Sequencer/sequencer.h"

//bit 0 = C, bit 11 = B
#define N(semitone)	(1u << (semitone))
static const struct
{
	uint16_t notes;
	uint16_t chord;		//where strong beats like to be
}melody_scales[NUM_SCALES] =
{
	{0xfff,										N(0)|N(3)|N(7)},
	{N(0)|N(2)|N(3)|N(5)|N(7)|N(8)|N(10),		N(0)|N(3)|N(7)},
	{N(0)|N(2)|N(4)|N(5)|N(7)|N(9)|N(11),		N(0)|N(4)|N(7)},
	{N(0)|N(4)|N(7)|N(10),						N(0)|N(4)|N(7)|N(10)},
	{N(0)|N(3)|N(5)|N(7)|N(10),					N(0)|N(3)|N(7)},
	{N(0)|N(1)|N(4)|N(5)|N(7)|N(8)|N(10),		N(0)|N(4)|N(7)},
	{N(0)|N(2)|N(3)|N(7)|N(8),					N(0)|N(3)|N(7)},
};
static const uint8_t melody_semitones[NUM_RANGES] = { 7, 12, 24, 36 };
#define MAX_NOTES	37
//---------------------------------------------------
//the scales start at C, as SEQ_DEFAULT_NOTE does
static uint8_t melody_isIn(const uint16_t notes, const uint8_t note)
{
	return (notes >> (note % 12)) & 1;
}
//---------------------------------------------------
uint8_t melody_stepNote(const uint8_t scale, const uint8_t note, int16_t steps)
{
	const uint16_t notes = melody_scales[scale < NUM_SCALES ? scale : SCALE_OFF].notes;
	const int16_t inc = steps < 0 ? -1 : 1;
	int16_t last = note > 127 ? 127 : note;
	int16_t n = last;
	while(steps != 0)
	{
		n += inc;
		if(n < 0 || n > 127)
			break;
		if(melody_isIn(notes, (uint8_t)n))
		{
			last = n;
			steps -= inc;
		}
	}
	return (uint8_t)last;
}
//---------------------------------------------------
static uint8_t melody_isOn(const uint8_t pattern, const uint8_t track, const uint8_t step)
{
	return (seq_patternSet.seq_mainSteps[step/16][pattern][track] >> (step%16)) & 1;
}
//---------------------------------------------------
//the next note, as position in the list
static uint8_t melody_next(const uint8_t pos, int8_t* dir, const uint8_t count, const uint8_t jump)
{
	int16_t size = 1;
	if(randomizer_percent(jump))
	{
		//the more it jumps, the further
		const uint8_t furthest = (uint8_t)(2 + (count > 3 ? (count-3) * jump / 100 : 0));
		size = randomizer_range(2, furthest);
		*dir = randomizer_percent(50) ? 1 : -1;
	}
	else if(randomizer_percent(15))
		size = 0;	//the same note again
	else if(randomizer_percent(40))
		*dir = (int8_t)-*dir;

	int16_t next = pos + *dir * size;
	if(next < 0 || next >= count)
	{
		//turn around at the ends
		*dir = (int8_t)-*dir;
		next = pos + *dir * size;
	}
	return (uint8_t)(next < 0 ? 0 : next >= count ? count-1 : next);
}
//---------------------------------------------------
static void melody_make(const uint8_t pattern, const uint8_t track, const uint8_t length, const uint8_t* list, const uint8_t count,
		const uint8_t root, const uint16_t chord, const uint8_t jump, uint8_t pos[NUM_STEPS])
{
	const uint8_t echo = randomizer_percent(50);	//the second half of a bar answers the first one
	uint8_t now = root;
	int8_t dir = randomizer_percent(50) ? 1 : -1;
	uint8_t first = 1;
	uint8_t last = root;
	uint8_t same = 0;		//how often the last note was played in a row

	for(uint8_t s=0;s<length;s++)
	{
		if(!melody_isOn(pattern, track, s))
			continue;

		//parts come back: bar 2 starts like bar 1, bars 3 and 4 are like 1 and 2
		int8_t from = -1;
		if(s >= 32)
			from = (int8_t)(s - 32);
		else if(s >= 16 && s % 16 < 8)
			from = (int8_t)(s - 16);
		else if(s % 16 >= 8 && echo)
			from = (int8_t)(s - 8);

		if(from >= 0 && melody_isOn(pattern, track, (uint8_t)from) && randomizer_percent(85))
			now = pos[from];
		else if(first)
			now = randomizer_percent(75) ? root : randomizer_range(0, (uint8_t)(count-1));
		else
		{
			now = melody_next(now, &dir, count, jump);
			if(s % 4 == 0 && !melody_isIn(chord, list[now]) && randomizer_percent(50))
			{
				//to the closest note of the chord
				for(uint8_t d=1;d<count;d++)
				{
					if(now + d < count && melody_isIn(chord, list[now + d])) { now = (uint8_t)(now + d); break; }
					if(now >= d && melody_isIn(chord, list[now - d])) { now = (uint8_t)(now - d); break; }
				}
			}
		}
		//not more than twice in a row
		if(!first && now == last && same >= 2)
			now = now == 0 ? 1 : now >= count-1 ? count-2 : (uint8_t)(now + (randomizer_percent(50) ? 1 : -1));
		same = !first && now == last ? same+1 : 1;
		last = now;
		first = 0;
		pos[s] = now;
	}
}
//---------------------------------------------------
void melody_write(const uint8_t pattern, const uint8_t track, const MelodySettings* settings)
{
	if(pattern >= NUM_PATTERN || track >= NUM_TRACKS || settings->scale >= NUM_SCALES
			|| settings->range >= NUM_RANGES || settings->direction >= NUM_DIRECTIONS || settings->slideTime >= NUM_SLIDES)
		return;
	Step* steps = seq_patternSet.seq_subStepPattern[pattern][track];
	uint8_t length = seq_patternSet.length[pattern][track];
	if(length == 0) length = 16;
	if(length > NUM_STEPS) length = NUM_STEPS;

	//the notes it can use
	const uint8_t semitones = melody_semitones[settings->range];
	const uint8_t half = (uint8_t)((semitones + 1) / 2);
	const uint8_t lowest = (uint8_t)(SEQ_DEFAULT_NOTE - (settings->direction == DIRECTION_UP ? 0 : settings->direction == DIRECTION_DOWN ? semitones : half));
	const uint8_t highest = (uint8_t)(SEQ_DEFAULT_NOTE + (settings->direction == DIRECTION_DOWN ? 0 : settings->direction == DIRECTION_UP ? semitones : half));
	uint8_t list[MAX_NOTES];
	uint8_t count = 0;
	uint8_t root = 0;
	for(uint8_t n=lowest;n<=highest && count<MAX_NOTES;n++)
	{
		if(!melody_isIn(melody_scales[settings->scale].notes, n))
			continue;
		if(n == SEQ_DEFAULT_NOTE)
			root = count;
		list[count++] = n;
	}

	//not the same again, and not on one note
	uint8_t pos[NUM_STEPS];
	for(uint8_t tries=0;tries<16;tries++)
	{
		melody_make(pattern, track, length, list, count, root, melody_scales[settings->scale].chord, settings->jump, pos);
		uint8_t hits = 0, changed = 0, moves = 0, firstPos = 0;
		for(uint8_t s=0;s<length;s++)
		{
			if(!melody_isOn(pattern, track, s))
				continue;
			if(hits++ == 0)
				firstPos = pos[s];
			moves |= pos[s] != firstPos;
			changed |= list[pos[s]] != (steps[s].note & STEP_NOTE_MASK);
		}
		if(changed && (moves || hits < 2))
			break;
	}
	//the first note comes after the last one
	uint8_t before = SEQ_DEFAULT_NOTE;
	for(uint8_t s=0;s<length;s++)
	{
		if(melody_isOn(pattern, track, s))
			before = list[pos[s]];
	}
	for(uint8_t s=0;s<length;s++)
	{
		if(!melody_isOn(pattern, track, s))
			continue;
		const uint8_t note = list[pos[s]];
		steps[s].note = (uint8_t)((steps[s].note & STEP_NOTE_REVERSE) | note);
		uint8_t* arp = &seq_patternSet.arp[pattern][track][s];
		*arp &= (uint8_t)~ARP_SLIDE_MASK;
		if(note != before && randomizer_percent(settings->slide))
			*arp |= (uint8_t)(settings->slideTime << ARP_SLIDE_SHIFT);
		before = note;
	}
}
