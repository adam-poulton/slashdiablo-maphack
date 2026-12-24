#pragma once
#include <Windows.h>

/*
 * Reads files out of the game's archives in place of Storm, which hands every
 * read to a thread of its own and has the game wait for that thread to come
 * round to it.
 *
 * Storm still finds and opens every file, so which archive a file comes from is
 * its answer alone. What is read is kept, and what the game is about to want is
 * read ahead of it off the game's thread.
 *
 * Safe to call from any thread.
 */
namespace GameFiles {

// Makes a read the game waits for of a file Storm has open, from where the next
// read of it starts, and moves that on. False, with nothing done, for one that
// has to be left to Storm: of a file outside the archives, one packed in a way
// that is not read here, or a read past the file's end.
bool Read(HANDLE file, void* buffer, DWORD count);

// Has the monsters of an area, and those placed in its act, read ahead.
void ReadAheadFor(unsigned int area, bool normal);

// Lets go of what is still to be read ahead.
void StopReadingAhead();

// Lets go of everything that is kept.
void Forget();

}
