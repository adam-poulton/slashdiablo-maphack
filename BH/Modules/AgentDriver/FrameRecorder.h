#pragma once
#ifdef BH_AGENT

#include <Windows.h>
#include <string>
#include <vector>

namespace Agent {

// Keeps every frame the renderer presents, for an agent to see how the screen
// changed from one frame to the next: a frame of black between two pictures,
// or how long one stayed up. A frame is taken on the thread that presents it,
// which goes on presenting while the game loop is busy loading, and is written
// to the recording's folder as top-down BGRA by a thread of the recorder's
// own. recording.json there lists the frames, each with the time it was
// presented and what was measured of it, and the input the game window was
// given meanwhile, all on the one clock.
namespace FrameRecorder {

// Starts a recording into the folder, which ends by itself after limit frames.
// Returns why it could not, or "". On the pipe's thread.
std::string Start(const std::string& folder, int limit);

// Ends the recording once every frame is written, and writes recording.json.
// Returns why it could not, or "". On the pipe's thread.
std::string Stop(int& frames, int& dropped);

// Whether a frame presented now is wanted. On the presenting thread.
bool Recording();

// Milliseconds on the recording's clock.
double Now();

// A frame presented at ms, as top-down BGRA, read back just now: the time
// since ms is how long the read held up the presenting thread, which the
// recording notes. On the presenting thread.
void Presented(double ms, int width, int height, std::vector<unsigned char>&& pixels);

// Every message the game window gets: the mouse buttons and keys are noted.
void Observe(UINT message, WPARAM wParam);

}

}

#endif
