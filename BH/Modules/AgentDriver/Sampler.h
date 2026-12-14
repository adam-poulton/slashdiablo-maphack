#pragma once
#ifdef BH_AGENT

#include <Windows.h>
#include <string>

namespace Agent {

// Says where the game's threads spend a stretch of time, for an agent to find
// what a load or a stall is made of. About a thousand times a second it stops
// each thread that has run since it last looked, and the game's own thread
// whether it has run or not, and keeps where the thread was and the addresses on
// its stack that calls return to. samples.bin in the folder holds the samples,
// on the frame recorder's clock, and modules.json the modules loaded, by which
// an address is placed. AgentHarness/samples.py reads the two.
//
// samples.bin is the eight bytes "BHSAMPL1", the size of a sample and the number
// of return addresses one has room for, both 32 bits, then the samples:
//
//     double  ms       when, on the recording's clock
//     uint32  thread   its id
//     uint32  ran      whether it had run since the sample before
//     uint32  eip, esp, ebp
//     uint32  words    how many return addresses follow
//     uint32  stack[]  the return addresses on its stack, innermost first: every
//                      word that points just past a call, so some are left over
//                      from calls that have returned
namespace Sampler {

// Starts sampling into the folder. Returns why it could not, or "". On the
// pipe's thread.
std::string Start(const std::string& folder);

// Ends the sampling and writes its two files. Nothing when none is under way.
// Returns why they could not be written, or "". On the pipe's thread.
std::string Stop();

// The thread the game runs on, which is sampled while it waits as well.
void NoteGameThread(DWORD thread);

}

}

#endif
