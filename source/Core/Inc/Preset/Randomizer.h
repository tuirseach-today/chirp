/*
 * Randomizer.h
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#ifndef RANDOMIZER_H_
#define RANDOMIZER_H_

#include "stm32f7xx_hal.h"

//amounts of randomizer_varyPattern(), 0-100
enum RandomAmounts
{
	RANDOM_VAR,		//add, remove and move steps
	RANDOM_VEL,		//velocity
	RANDOM_FLAM,	//flams and arps
	RANDOM_PROB,	//step probability
	NUM_RANDOM_AMOUNTS
};

void randomizer_seed(uint32_t seed);
uint8_t randomizer_range(uint8_t lo, uint8_t hi);		//both included
uint8_t randomizer_percent(uint32_t percent);			//1 with this probability

//new sounds for the slots in slotMask (bit 0 = slot 1). The engines, the audio outputs and the FX stay
void randomizer_kit(uint8_t slotMask);

//Random hits: while it is on, every hit of the slots in slotMask gets a sound of its own. amount 1-100:
//from small changes of the kit's sound to a new one each time. Nothing is stored: when it is off (slotMask 0),
//each voice gets its kit sound back with its next hit, so that what still sounds rings out
void randomHits_set(uint8_t slotMask, uint8_t amount);
void randomHits_beforeHit(uint8_t track);
void randomHits_restore(uint8_t track);

//vary the tracks in trackMask of a pattern. Empty tracks stay empty; returns 0 if all of them are
uint8_t randomizer_varyPattern(uint8_t pattern, uint8_t trackMask, const uint8_t amounts[NUM_RANDOM_AMOUNTS]);

//a new pattern for a track (its length stays), typical for the voice: kick on the beat, snare on
//the backbeat... The velocity, flam and probability amounts apply
void randomizer_newTrack(uint8_t pattern, uint8_t track, const uint8_t amounts[NUM_RANDOM_AMOUNTS]);

#endif /* RANDOMIZER_H_ */
