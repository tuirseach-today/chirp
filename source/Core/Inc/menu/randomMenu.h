/*
 * randomMenu.h
 *
 * Random sounds and patterns, from every page. Hold the first two buttons (SHIFT is
 * only needed to start), the display then shows what happens:
 *	SHIFT + KIT		new random sounds
 *	SHIFT + PATTERN		new random patterns
 *	SHIFT + MORPH		vary the pattern
 *	SHIFT + OSC		new melodies: notes for the hits of the pattern
 * and meanwhile:
 *	voice button		change this voice
 *	encoder button		change all voices
 *	encoder			step back and forward through the last changes
 *	RELOAD			one step back
 *
 * The random page (SHIFT + MORPH on its own) has the amounts on the knobs:
 *	var		steps added, removed and moved by a variation
 *	vel, flm, prb	velocity, flams and arps, probability (variations and new patterns)
 *
 * The melody page (SHIFT + OSC on its own) has what the knobs also do while SHIFT + OSC is held:
 *	scl		scale. The note knob of the step page (nte) stays in it too, off = as usual
 *	rng, dir	range, above and/or below C4
 *	jmp		how far and how often it jumps
 * and on its second screen (encoder, or OSC again):
 *	sld, len	how many notes slide from the one before, for how many steps
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of a modified version of OpenElixir-02, based on the LXR
 * firmware. It is licensed under the GNU General Public License version 3,
 * with the additional permission and terms in NOTICE.md. See LICENSE and
 * NOTICE.md in the root of the repository.
 */

#ifndef RANDOMMENU_H_
#define RANDOMMENU_H_

#include "main.h"
#include "menu/menu.h"

#define randomMenu_shown	(menu_activePage == RANDOM_PAGE || menu_activePage == MELODY_PAGE)
//SHIFT + OSC; the other actions are the numbers of their step buttons
#define RANDOM_MELODY	16

void randomMenu_open(void);
void randomMenu_openMelody(void);			//open already: the other screen
void randomMenu_encoder(int8_t inc);
//action is the held button: SEQ_KIT, SEQ_PATTERN, SEQ_MORPH or RANDOM_MELODY
#define VOICE_ALL	NUM_TRACKS
void randomMenu_hold(uint8_t action);						//just pressed
void randomMenu_change(uint8_t action, uint8_t voice);		//0-6 or VOICE_ALL
void randomMenu_history(uint8_t action, int8_t steps);		//negative: back
void randomMenu_repaintHeld(char lines[2][17]);
//the kit or the pattern was loaded (again): its random changes are gone. Interrupt safe
void randomMenu_forgetKit(void);
void randomMenu_forgetPattern(void);
void randomMenu_knob(uint8_t knob, int16_t diff);
void randomMenu_repaint(char lines[2][17]);
void randomMenu_melodyKnob(uint8_t knob, int16_t diff);		//also while SHIFT + OSC is held
uint8_t randomMenu_stepNote(uint8_t note, int16_t steps);		//the note knob

#endif /* RANDOMMENU_H_ */
