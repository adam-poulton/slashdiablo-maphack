#pragma once
#include <string>
#include <vector>

class LinkTables;

/*
 * Describes links built from random numbers, to show that no link, however
 * it was made, can take LinkDescribe out of bounds or make it write without
 * end.
 *
 * Each link has every stat the tables know, with random values and sub
 * indexes from the whole 32 bit range, a random quality and random name ids.
 * Run by the tests against the fixture tables and by the agent build against
 * the game's.
 */
namespace LinkFuzz {

	struct Report {
		unsigned int links;
		unsigned int lines;
		size_t longestName;
		size_t longestLine;
		std::vector<std::string> failures;

		Report() : links(0), lines(0), longestName(0), longestLine(0) {}
	};

	// What no name or tooltip line may run past.
	const size_t MaxName = 512;
	const size_t MaxLine = 1024;

	// The stat ids to fuzz are those of `stats`; `rounds` links are made for
	// each quality.
	Report Run(const LinkTables& tables, const std::vector<unsigned int>& stats,
		unsigned int seed, unsigned int rounds);
}
