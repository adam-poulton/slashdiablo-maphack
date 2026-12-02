#include "SoundPlayer.h"
#include <Windows.h>
#include <mmsystem.h>
#include <map>
#include <string>
#include <vector>
#include "../../BH.h"
#include "DropSounds.h"
#include "SoundPcm.h"

#pragma comment(lib, "winmm.lib")

namespace SoundPlayer {
	namespace {
		// One sound playing, or played, on a device of its own, so that the
		// system mixes it with the rest.
		struct Voice {
			HWAVEOUT out;
			WAVEHDR header;
			std::vector<short> samples;	// what the device reads while it plays
			unsigned int rate, channels;
			DWORD started;

			Voice() : out(NULL), rate(0), channels(0), started(0) {
				ZeroMemory(&header, sizeof(header));
			}

			bool Busy() {
				return out != NULL && (header.dwFlags & WHDR_PREPARED) && !(header.dwFlags & WHDR_DONE);
			}

			bool Plays(const SoundPcm::Pcm& pcm) {
				return out != NULL && rate == pcm.rate && channels == pcm.channels;
			}

			void Release() {
				if (header.dwFlags & WHDR_PREPARED)
					waveOutUnprepareHeader(out, &header, sizeof(header));
				ZeroMemory(&header, sizeof(header));
			}

			bool Open(const SoundPcm::Pcm& pcm) {
				if (out != NULL) {
					waveOutClose(out);
					out = NULL;
				}
				WAVEFORMATEX format;
				ZeroMemory(&format, sizeof(format));
				format.wFormatTag = WAVE_FORMAT_PCM;
				format.nChannels = (WORD)pcm.channels;
				format.nSamplesPerSec = pcm.rate;
				format.wBitsPerSample = 16;
				format.nBlockAlign = (WORD)(format.nChannels * format.wBitsPerSample / 8);
				format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
				if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
					out = NULL;
					return false;
				}
				rate = pcm.rate;
				channels = pcm.channels;
				return true;
			}
		};

		const unsigned int VoiceCount = 4;

		// Never freed, nor any device closed: BH unloads from DllMain, where
		// waiting on a device to stop can deadlock, and a device still playing
		// reads its voice's samples to the end.
		Voice* Voices() {
			static Voice* voices = new Voice[VoiceCount];
			return voices;
		}

		// A sound as it was decoded, or with no samples where it could not be.
		struct Decoded {
			SoundPcm::Pcm pcm;
			unsigned int revision;	// of the folder when the file was read
		};

		std::map<unsigned int, Decoded>& Cache() {
			static std::map<unsigned int, Decoded>* cache = new std::map<unsigned int, Decoded>();
			return *cache;
		}

		// Read whole, being one a drop sound's length. A file too big to be one
		// is not read at all.
		void DecodeFile(const std::string& name, SoundPcm::Pcm& pcm) {
			const LONGLONG MostBytes = 32 * 1024 * 1024;
			std::string path = BH::path + DropSounds::FileFolder + "\\" + name;
			HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
			if (file == INVALID_HANDLE_VALUE)
				return;
			LARGE_INTEGER size;
			std::vector<unsigned char> bytes;
			if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= MostBytes) {
				bytes.resize((size_t)size.QuadPart);
				DWORD read = 0;
				if (!ReadFile(file, bytes.data(), (DWORD)bytes.size(), &read, NULL))
					read = 0;
				bytes.resize(read);
			}
			CloseHandle(file);
			if (!bytes.empty())
				SoundPcm::Decode(bytes.data(), bytes.size(), pcm);
		}

		// The file's samples, decoded the first time it is played and again once
		// the folder has been read again, or NULL for a sound with none to play.
		const SoundPcm::Pcm* Samples(unsigned int sound) {
			std::string file = DropSounds::FileFor(sound);
			if (file.empty() || !DropSounds::InFolder(sound))
				return NULL;

			unsigned int revision = DropSounds::FolderRevision();
			std::map<unsigned int, Decoded>& cache = Cache();
			std::map<unsigned int, Decoded>::iterator found = cache.find(sound);
			if (found == cache.end() || found->second.revision != revision) {
				Decoded& decoded = cache[sound];
				decoded.pcm = SoundPcm::Pcm();
				decoded.revision = revision;
				DecodeFile(file, decoded.pcm);
				found = cache.find(sound);
			}
			return found->second.pcm.samples.empty() ? NULL : &found->second.pcm;
		}

		// A voice that has finished, one already open to play this sound's kind
		// before any other, or else the one that started longest ago, stopped.
		Voice& FreeVoice(const SoundPcm::Pcm& pcm) {
			Voice* voices = Voices();
			Voice* idle = NULL;
			Voice* oldest = &voices[0];
			for (unsigned int i = 0; i < VoiceCount; i++) {
				Voice& voice = voices[i];
				if (!voice.Busy()) {
					if (voice.Plays(pcm))
						return voice;
					if (!idle)
						idle = &voice;
				} else if ((LONG)(voice.started - oldest->started) < 0) {
					oldest = &voice;
				}
			}
			if (idle)
				return *idle;
			waveOutReset(oldest->out);
			return *oldest;
		}
	}

	void FindFiles() {
		std::vector<std::string> names;
		WIN32_FIND_DATAA found;
		std::string pattern = BH::path + DropSounds::FileFolder + "\\*";
		HANDLE search = FindFirstFileA(pattern.c_str(), &found);
		if (search != INVALID_HANDLE_VALUE) {
			do {
				if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
					names.push_back(found.cFileName);
			} while (FindNextFileA(search, &found));
			FindClose(search);
		}
		DropSounds::SetFilesInFolder(names);
	}

	bool IsOwn(unsigned int sound) {
		return sound >= DropSounds::FirstFile;
	}

	void Play(unsigned int sound, unsigned int percent) {
		if (percent == 0)
			return;
		const SoundPcm::Pcm* pcm = Samples(sound);
		if (!pcm)
			return;

		Voice& voice = FreeVoice(*pcm);
		voice.Release();
		if (!voice.Plays(*pcm) && !voice.Open(*pcm))
			return;

		SoundPcm::Scale(pcm->samples, percent, voice.samples);
		voice.header.lpData = (LPSTR)voice.samples.data();
		voice.header.dwBufferLength = (DWORD)(voice.samples.size() * sizeof(short));
		if (waveOutPrepareHeader(voice.out, &voice.header, sizeof(voice.header)) != MMSYSERR_NOERROR) {
			ZeroMemory(&voice.header, sizeof(voice.header));
			return;
		}
		if (waveOutWrite(voice.out, &voice.header, sizeof(voice.header)) != MMSYSERR_NOERROR) {
			voice.Release();
			return;
		}
		voice.started = GetTickCount();
	}
}
