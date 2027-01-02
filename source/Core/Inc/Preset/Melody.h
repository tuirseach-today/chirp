/*
 * Melody.h
 *
 * Notes in a scale: random melodies on the hits that a track already has, and the steps of
 * the note knob. C4 (SEQ_DEFAULT_NOTE) is the root; it plays a sound or sample at its own pitch.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#ifndef MELODY_H_
#define MELODY_H_

#include "stm32f7xx_hal.h"

enum MelodyScales
{
	SCALE_OFF,			//all 12 notes
	SCALE_MINOR,
	SCALE_MAJOR,
	SCALE_7,			//C E G A#
	SCALE_PENTATONIC,	//minor pentatonic
	SCALE_PHRYGIAN_DOM,
	SCALE_HIRAJOSHI,
	NUM_SCALES
};

enum MelodyRanges
{
	RANGE_HALF,			//a fifth
	RANGE_1_OCTAVE,
	RANGE_2_OCTAVES,
	RANGE_3_OCTAVES,
	NUM_RANGES
};

enum MelodyDirections
{
	DIRECTION_UP,		//from the root up
	DIRECTION_DOWN,
	DIRECTION_BOTH,		//half of the range above, half below
	NUM_DIRECTIONS
};

typedef struct
{
	uint8_t scale;
	uint8_t range;
	uint8_t direction;
	uint8_t jump;		//0-100: from the next note of the scale to anywhere in the range
	uint8_t slide;		//0-100: how many notes slide from the one before
	uint8_t slideTime;	//1 to NUM_SLIDES-1
}MelodySettings;

//new notes and slides for the steps of a track that are on; everything else stays
void melody_write(uint8_t pattern, uint8_t track, const MelodySettings* settings);

//the note this many notes of the scale away. A note outside of the scale goes to the next one in it
uint8_t melody_stepNote(uint8_t scale, uint8_t note, int16_t steps);

#endif /* MELODY_H_ */
