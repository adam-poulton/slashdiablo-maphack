#pragma once
#include <cstddef>
#include <vector>

/*
 * A sound of BH's own as samples a sound device can play, from the MP3 or WAV
 * file it is kept as.
 *
 * Pure, so it can be tested without the game.
 */
namespace SoundPcm {
	struct Pcm {
		unsigned int rate;				// samples a second, of each channel
		unsigned int channels;
		std::vector<short> samples;		// 16 bit, the channels interleaved

		Pcm() : rate(0), channels(0) {}
	};

	// A drop sound is short. One longer is cut here, so that a long file put in
	// the sounds folder costs the game loop no more to decode than this.
	const unsigned int MaxSeconds = 10;

	// A WAV file by its RIFF header, and anything else as an MP3. False where
	// the bytes hold no audio BH can play: a WAV that is not PCM or float, audio
	// of more than two channels, or MP3 audio that changes its rate or channels
	// part way through, which no one device can play.
	bool Decode(const unsigned char* bytes, size_t size, Pcm& pcm);

	// The samples at a percentage of their loudness, past 100 taken as 100.
	void Scale(const std::vector<short>& from, unsigned int percent, std::vector<short>& to);
}
