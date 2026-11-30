#pragma once

/*
 * How something gets from where it was to where it is wanted. Arithmetic on a
 * start, an end and how long it has been going, so that it can be worked through
 * without a game or a clock.
 */
namespace Drawing {
namespace Motion {

// How long anything takes to get where it is going, in milliseconds. Short
// enough that nothing is ever waited for: the game draws as few as 25 frames a
// second, and this is three of them.
constexpr int Duration = 120;

// Where something is, so long after setting off: quickly at first and slowing
// into place, which reads as a thing arriving rather than as one being moved.
// Never past either end, and at the end once the time is up.
inline int Eased(int from, int to, int elapsed, int duration = Duration) {
	if (duration <= 0 || elapsed >= duration)
		return to;
	if (elapsed <= 0)
		return from;
	// One less the square of what is left of the time, in millionths.
	const long long left = duration - elapsed;
	const long long done = 1000000 - (left * left * 1000000) / ((long long)duration * duration);
	return from + (int)(((long long)(to - from) * done) / 1000000);
}

}
}
