#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

/*
 * Which files the game will want for the monsters of an area, from its tables.
 *
 * The game reads what a kind of monster is drawn from when the first of the
 * kind comes near: what makes up each of its animations, and the front of
 * every picture those name. All of that can be told from the tables before any
 * of them is met.
 *
 * Pure. The tables are given once, before anything is asked.
 */
namespace AreaArt {

struct Tables {
	std::string levels, monStats, monStats2, monPreset, superUniques;
};

void SetTables(const Tables& tables);

// The monsters an area's own lists give, and those that come with them, as
// rows of monstats.txt. Nightmare and Hell share a list, and Normal has its own.
std::vector<unsigned int> InArea(unsigned int area, bool normal);

// The monsters that are placed one by one in the act an area is in, whatever
// the area's lists say.
std::vector<unsigned int> PlacedInActOf(unsigned int area);

// Reads a whole file of the game's by its path. False where there is none.
typedef std::function<bool(const std::string& path, std::vector<uint8_t>& bytes)> FileReader;

// Reads what the game reads whole when it first meets a monster, and gives the
// paths of the pictures it only begins to read then. Some of those may not be
// there: the tables name more than was ever drawn.
std::vector<std::string> PicturesOf(unsigned int monster, const FileReader& read);

}
