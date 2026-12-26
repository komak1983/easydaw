#pragma once
// The effects in pictures (simon: a child should see what an effect does): a small icon that stays by its knob, and,
// while the knob turns, a larger picture that follows its value. An effect and what shapes it share one picture.
// Drawing only, main context; nothing is kept from one frame to the next.
#include <enaga/app.hpp>

namespace easydaw {

enum Picture : int8_t { kNoPicture = -1, kPicReverb, kPicDelay, kPicFlanger, kPicWidth, kPicDisto, kPicCrush, kPicLofi, kPicCrunch,
                        kPicFilter, kPicReso, kPicEnv, kPicType, kPicComp, kPicPump, kPicPunch, kPicChop, kPicPan, kPicVibrato, kPicTremolo,
                        kPicOctave, kPicBlur, kPicAttack, kPicRelease, kPicRoom, kPicDub, kPicComb, kPicStutter, kPicRobot, kPicUnison,
                        kPicGrain, kPicCloud, kPicFall, kPicScratch, kPicWave, kPicSync, kPicRing, kPicStop, kPicTension, kPictureCount };
// The picture of a setting by its French name (as target_name gives it), or kNoPicture.
Picture picture_of(const char *name);
void picture_icon(enaga::Canvas &canvas, Picture p, int x, int y, uint8_t grey);   // 11 by 9

// A picture's values, 0 to 127 each (two-way settings: 64 the middle): a the effect, b and c what shapes it.
struct PictureValues { int a = 0, b = 64, c = 64; };
// The look of a stage's knobs (draw_bank): 0 MIDI dark, 1 SYNTHESE grey, 2 PISTE white, 3 GLOBAL black, white rim.
void draw_picture(enaga::Canvas &canvas, Picture p, int x, int y, int w, int h, int look, const PictureValues &v);
// FORME, LARGEUR and SYNC: their small icon is the wave as it is set, in place of a fixed one.
void draw_wave_icon(enaga::Canvas &canvas, Picture p, int x, int y, uint8_t grey, const PictureValues &v);   // 11 by 9
// The notes' echo: how many times (0 none), how many steps apart (1 to 16), each keep / 128 of the one before.
void draw_echoes(enaga::Canvas &canvas, int x, int y, int w, int h, int look, int times, float steps, int keep);
// The arpeggio: its mode (Groove::arp_mode: 0 off, up, down, up-down, down-up, random), 1-3 octaves, its speed 0-127.
void draw_arpeggio(enaga::Canvas &canvas, int x, int y, int w, int h, int look, int mode, int octaves, int speed);

}  // namespace easydaw
