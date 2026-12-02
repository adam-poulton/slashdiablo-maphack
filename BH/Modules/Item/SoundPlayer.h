#pragma once

/*
 * Plays BH's own sounds, which the game has no way to: those BH.dll carries
 * and the files in the sounds folder beside it. Each is decoded the first time
 * it is played, and played on a wave out device of BH's own, beside whatever
 * the game is playing.
 *
 * A few play at once. Past that, a new sound cuts off the one that started
 * longest ago.
 */
namespace SoundPlayer {
	// Reads which files the sounds folder holds now. A file played before is
	// read again the next time it is played.
	void FindFiles();

	// Whether a sound is one of BH's own, which Play() plays, rather than one
	// of the game's.
	bool IsOwn(unsigned int sound);

	// At a percentage of the sound's own loudness. On the game loop only.
	void Play(unsigned int sound, unsigned int percent);
}
