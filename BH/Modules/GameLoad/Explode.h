#pragma once
#include <cstddef>
#include <cstdint>

/*
 * Undoes PKWARE's implode, the packing most of what is in the game's archives
 * is kept in.
 *
 * Pure, and safe to call from any thread.
 */
namespace Explode {

// Unpacks into as much room as there is. Gives how much was unpacked, or -1
// for bytes that say something no packed data can.
int Unpack(const uint8_t* packed, size_t length, uint8_t* out, size_t room);

}
