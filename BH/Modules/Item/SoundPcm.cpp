#include "SoundPcm.h"
#include <cstring>

#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"

namespace SoundPcm {
	namespace {
		// An ID3v2 tag before the audio, whose size is written seven bits a byte.
		size_t TagSize(const unsigned char* mp3, size_t size) {
			if (size < 10 || memcmp(mp3, "ID3", 3) != 0)
				return 0;
			size_t body = ((size_t)(mp3[6] & 0x7F) << 21) | ((size_t)(mp3[7] & 0x7F) << 14) |
				((size_t)(mp3[8] & 0x7F) << 7) | (size_t)(mp3[9] & 0x7F);
			// A footer, flagged in the header, is ten bytes more.
			size_t footer = (mp3[5] & 0x10) ? 10 : 0;
			size_t whole = 10 + body + footer;
			return whole <= size ? whole : size;
		}

		// A Xing or Info frame, which an encoder writes first to describe the
		// rest and which decodes as a frame of silence. Its tag follows the
		// header, the checksum where there is one, and the side information,
		// whose length is set by the MPEG version and whether it is mono.
		bool DescribesTheRest(const unsigned char* frame, size_t size) {
			if (size < 4)
				return false;
			bool mpeg1 = ((frame[1] >> 3) & 3) == 3;
			bool mono = (frame[3] >> 6) == 3;
			bool checksum = (frame[1] & 1) == 0;
			size_t at = 4 + (checksum ? 2 : 0) + (mpeg1 ? (mono ? 17 : 32) : (mono ? 9 : 17));
			return at + 4 <= size &&
				(memcmp(frame + at, "Xing", 4) == 0 || memcmp(frame + at, "Info", 4) == 0);
		}

		unsigned int Word(const unsigned char* at) {
			return (unsigned int)at[0] | ((unsigned int)at[1] << 8);
		}

		unsigned int Long(const unsigned char* at) {
			return Word(at) | (Word(at + 2) << 16);
		}

		bool Playable(unsigned int rate, unsigned int channels) {
			return rate > 0 && (channels == 1 || channels == 2);
		}

		size_t MostFrames(unsigned int rate) {
			return (size_t)rate * MaxSeconds;
		}

		bool DecodeMp3(const unsigned char* mp3, size_t size, Pcm& pcm) {
			mp3dec_t decoder;
			mp3dec_init(&decoder);
			short frame[MINIMP3_MAX_SAMPLES_PER_FRAME];

			size_t at = TagSize(mp3, size);
			bool first = true;
			while (at < size) {
				mp3dec_frame_info_t info;
				int remaining = (int)(size - at);
				int count = mp3dec_decode_frame(&decoder, mp3 + at, remaining, frame, &info);
				if (info.frame_bytes == 0)
					break;
				const unsigned char* start = mp3 + at + info.frame_offset;
				size_t length = (size_t)(info.frame_bytes - info.frame_offset);
				at += info.frame_bytes;
				if (count == 0)
					continue;
				if (first) {
					first = false;
					pcm.rate = (unsigned int)info.hz;
					pcm.channels = (unsigned int)info.channels;
					if (!Playable(pcm.rate, pcm.channels))
						return false;
					if (DescribesTheRest(start, length))
						continue;
				} else if ((unsigned int)info.hz != pcm.rate || (unsigned int)info.channels != pcm.channels) {
					return false;
				}
				pcm.samples.insert(pcm.samples.end(), frame, frame + count * info.channels);
				if (pcm.samples.size() >= MostFrames(pcm.rate) * pcm.channels) {
					pcm.samples.resize(MostFrames(pcm.rate) * pcm.channels);
					break;
				}
			}
			return true;
		}

		const unsigned int FormatPcm = 1;
		const unsigned int FormatFloat = 3;
		const unsigned int FormatExtensible = 0xFFFE;

		// One sample as 16 bits, from integer samples of any width, which keep
		// their top 16 bits, or from 32 bit floats running from -1 to 1.
		short Sample(const unsigned char* at, unsigned int bytes, bool isFloat) {
			if (isFloat) {
				unsigned int bits = Long(at);
				float value;
				memcpy(&value, &bits, sizeof(value));
				if (value != value)
					value = 0.0f;
				if (value < -1.0f)
					value = -1.0f;
				if (value > 1.0f)
					value = 1.0f;
				return (short)(value * 32767.0f);
			}
			if (bytes == 1)
				return (short)(((int)at[0] - 128) << 8);
			return (short)Word(at + bytes - 2);
		}

		bool DecodeWav(const unsigned char* wav, size_t size, Pcm& pcm) {
			unsigned int format = 0, bytes = 0;
			const unsigned char* data = NULL;
			size_t dataSize = 0;
			// The chunks after the RIFF header, each padded to an even length.
			size_t at = 12;
			while (at + 8 <= size) {
				size_t length = Long(wav + at + 4);
				const unsigned char* body = wav + at + 8;
				size_t room = size - (at + 8);
				if (memcmp(wav + at, "fmt ", 4) == 0 && length >= 16 && room >= 16) {
					format = Word(body);
					pcm.channels = Word(body + 2);
					pcm.rate = Long(body + 4);
					unsigned int block = Word(body + 12);
					bytes = pcm.channels ? block / pcm.channels : 0;
					if (format == FormatExtensible && length >= 26 && room >= 26)
						format = Word(body + 24);
				} else if (memcmp(wav + at, "data", 4) == 0) {
					data = body;
					dataSize = length < room ? length : room;
					break;
				}
				if (length >= room)
					break;
				at += 8 + length + (length & 1);
			}

			bool isFloat = format == FormatFloat && bytes == 4;
			bool isInteger = format == FormatPcm && bytes >= 1 && bytes <= 4;
			if (!data || !(isFloat || isInteger) || !Playable(pcm.rate, pcm.channels))
				return false;

			size_t frames = dataSize / (bytes * pcm.channels);
			if (frames > MostFrames(pcm.rate))
				frames = MostFrames(pcm.rate);
			pcm.samples.resize(frames * pcm.channels);
			for (size_t i = 0; i < pcm.samples.size(); i++)
				pcm.samples[i] = Sample(data + i * bytes, bytes, isFloat);
			return true;
		}
	}

	bool Decode(const unsigned char* bytes, size_t size, Pcm& pcm) {
		pcm = Pcm();
		bool wav = size >= 12 && memcmp(bytes, "RIFF", 4) == 0 && memcmp(bytes + 8, "WAVE", 4) == 0;
		bool read = wav ? DecodeWav(bytes, size, pcm) : DecodeMp3(bytes, size, pcm);
		if (!read || pcm.samples.empty()) {
			pcm = Pcm();
			return false;
		}
		return true;
	}

	void Scale(const std::vector<short>& from, unsigned int percent, std::vector<short>& to) {
		if (percent > 100)
			percent = 100;
		to.resize(from.size());
		for (size_t i = 0; i < from.size(); i++)
			to[i] = (short)((int)from[i] * (int)percent / 100);
	}
}
