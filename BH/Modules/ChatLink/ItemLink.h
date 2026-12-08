#pragma once
#include <string>
#include <vector>

/*
 * An item as a chat link carries it, and the text it travels as.
 *
 * A link holds only what its name and its tooltip show: the base, the quality
 * and the ids its name is built from, the numbers the tooltip prints, and the
 * stat list with whatever is socketed in the item already added in. Nothing
 * that only identifies one particular unit is kept.
 *
 * On the wire a link is "{" + symbols + "}". The symbols are printable ASCII
 * without space, '%' and the two braces: 91 of them, two to every 13 bits. The
 * bits start with a version and a check byte over the rest, and an item read
 * back is written again and compared with the text it came from, so text that
 * merely looks like a link is never taken for one.
 *
 * A link is data from another player. Decoding is bounds-checked throughout,
 * every id is checked against the tables before it is kept, counts are capped,
 * and a failure leaves nothing half read.
 *
 * Pure: the tables are handed in, so this builds and is tested with no game.
 */
namespace ItemLink {

	// The numbers a base prints in its tooltip, which decide the fields a link
	// of it carries.
	enum BaseShape {
		ShapeDefense	= 1 << 0,
		ShapeOneHand	= 1 << 1,
		ShapeTwoHand	= 1 << 2,
		ShapeThrow		= 1 << 3,
		ShapeDurability	= 1 << 4,
		ShapeQuantity	= 1 << 5
	};

	// The tables a name id indexes, each by its row.
	enum NameTable {
		MagicPrefixes,
		MagicSuffixes,
		RarePrefixes,
		RareSuffixes,
		Uniques,
		SetItems,
		Runewords,
		NameTableCount
	};

	// How ItemStatCost.txt saves a stat: its Save Bits, Save Param Bits and Save
	// Add.
	struct StatWidth {
		unsigned int bits;
		unsigned int paramBits;
		int add;

		StatWidth() : bits(0), paramBits(0), add(0) {};
	};

	// What encoding and decoding need from the game's tables.
	struct Tables {
		virtual ~Tables() {}

		virtual unsigned int BaseCount() const = 0;
		// A mask of BaseShape. Asked only of a base below BaseCount().
		virtual unsigned int Shape(unsigned int base) const = 0;
		virtual unsigned int NameCount(NameTable table) const = 0;
		// False for a stat the tables do not carry.
		virtual bool Widths(unsigned int stat, StatWidth& width) const = 0;
	};

	// One entry of the item's stat list: the stat's id, its sub index and its
	// value, as the game holds them.
	struct Stat {
		unsigned int stat;
		unsigned int param;
		int value;

		Stat() : stat(0), param(0), value(0) {};
		Stat(unsigned int stat, unsigned int param, int value) :
			stat(stat), param(param), value(value) {};
		bool operator==(const Stat& other) const {
			return stat == other.stat && param == other.param && value == other.value;
		};
	};

	// The low quality kinds, Crude to Low Quality, in the game's order.
	const unsigned int LowQualityKinds = 4;

	// Caps a decoded link is held to.
	const unsigned int MaxStats = 64;
	const unsigned int MaxPersonalName = 15;
	const unsigned int MaxSockets = 6;
	const unsigned int MaxLevel = 127;

	struct Link {
		unsigned int base;			// row of Tables' bases
		unsigned int quality;		// ITEM_QUALITY_*, 1 to 8
		unsigned int level;			// item level
		unsigned int requiredLevel;
		bool identified;
		bool ethereal;
		unsigned int sockets;		// 0 for an item with none

		bool runeword;
		unsigned int runewordRow;

		// What the name is built from, by quality, when identified. A magic item's
		// affixes are rows plus one, 0 for none. A rare's are rows of the rare
		// name tables. A unique or a set item is its row, and an inferior item its
		// low quality kind.
		unsigned int prefix;
		unsigned int suffix;
		unsigned int row;

		std::string personalName;	// empty for an item not personalised

		// The numbers the tooltip prints, as the game works them out. Each is
		// carried only where the base's shape has it.
		unsigned int defense;
		unsigned int damage[3][2];	// one-hand, two-hand, throw; min and max
		unsigned int durability;
		unsigned int maxDurability;
		unsigned int quantity;

		std::vector<Stat> stats;

		Link();
		bool operator==(const Link& other) const;
	};

	// The link as text, "{...}", or empty for a link that cannot be written:
	// an id, count or value the tables or the format have no room for.
	std::string Encode(const Link& link, const Tables& tables);

	// Reads text that is exactly one link, braces included. False, with link
	// untouched, for anything that is not one written by Encode.
	bool Decode(const std::string& text, const Tables& tables, Link& link);

	// Whether a character can stand inside a link's braces.
	bool IsSymbol(unsigned int c);

	const char Opener = '{';
	const char Closer = '}';

	// The longest link text Decode looks at. A chat message is at most 255
	// bytes, so nothing longer can have arrived whole.
	const unsigned int MaxText = 255;
}
