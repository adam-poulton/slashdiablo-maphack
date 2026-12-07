#include "doctest.h"
#include <random>
#include <string>
#include <vector>
#include "Modules/ChatLink/ItemLink.h"

/*
 * The text a chat link travels as: that an item comes back exactly as it was
 * written, that what is written is short, and that nothing but text Encode
 * wrote is ever read as an item, however it was made.
 */

using namespace ItemLink;

namespace {

// Ids as the game's tables would number them, small enough to see at a glance.
enum Base { Ring, Shako, Phase, Javelins, Plate, BaseRows };

struct FakeTables : public ItemLink::Tables {
	unsigned int BaseCount() const override { return BaseRows; }
	unsigned int Shape(unsigned int base) const override {
		switch (base) {
		case Shako:
		case Plate:		return ShapeDefense | ShapeDurability;
		case Phase:		return ShapeTwoHand;
		case Javelins:	return ShapeOneHand | ShapeThrow | ShapeQuantity;
		default:		return 0;
		}
	}
	unsigned int NameCount(NameTable table) const override {
		switch (table) {
		case MagicPrefixes:	return 680;
		case MagicSuffixes:	return 760;
		case RarePrefixes:	return 46;
		case RareSuffixes:	return 155;
		case Uniques:		return 401;
		case SetItems:		return 127;
		case Runewords:		return 170;
		default:			return 0;
		}
	}
	bool Widths(unsigned int stat, StatWidth& width) const override {
		switch (stat) {
		case 0:		width.bits = 8; width.paramBits = 0; width.add = 32; return true;	// strength
		case 7:		width.bits = 9; width.paramBits = 0; width.add = 32; return true;	// maxhp
		case 39:	width.bits = 8; width.paramBits = 0; width.add = 50; return true;	// fireresist
		case 83:	width.bits = 3; width.paramBits = 3; width.add = 0; return true;	// item_addclassskills
		case 107:	width.bits = 3; width.paramBits = 9; width.add = 0; return true;	// item_singleskill
		case 127:	width.bits = 3; width.paramBits = 0; width.add = 0; return true;	// item_allskills
		case 204:	width.bits = 16; width.paramBits = 16; width.add = 0; return true;	// item_charged_skill
		case 216:	width.bits = 6; width.paramBits = 0; width.add = 0; return true;	// item_hp_perlevel
		case 300:	width.bits = 0; width.paramBits = 0; width.add = 0; return true;	// a stat saved in no bits
		default:	return false;
		}
	}
};

const FakeTables tables;

Link RareRing() {
	Link link;
	link.base = Ring;
	link.quality = 6;
	link.level = 85;
	link.requiredLevel = 41;
	link.prefix = 12;
	link.suffix = 140;
	link.stats.push_back(Stat(0, 0, 15));
	link.stats.push_back(Stat(39, 0, 30));
	link.stats.push_back(Stat(7, 0, 40));
	return link;
}

Link UniqueShako() {
	Link link;
	link.base = Shako;
	link.quality = 7;
	link.level = 87;
	link.requiredLevel = 62;
	link.row = 349;
	link.defense = 141;
	link.durability = 12;
	link.maxDurability = 12;
	link.stats.push_back(Stat(127, 0, 2));
	link.stats.push_back(Stat(216, 0, 12));
	link.stats.push_back(Stat(7, 0, 0));
	return link;
}

Link Runeword() {
	Link link;
	link.base = Phase;
	link.quality = 2;
	link.level = 85;
	link.requiredLevel = 65;
	link.sockets = 5;
	link.runeword = true;
	link.runewordRow = 59;
	link.damage[1][0] = 112;
	link.damage[1][1] = 1048;
	link.stats.push_back(Stat(107, 142, 3));
	link.stats.push_back(Stat(204, (52 << 6) | 3, (60 << 8) | 60));
	return link;
}

Link RoundTrip(const Link& link) {
	std::string text = Encode(link, tables);
	REQUIRE(!text.empty());
	Link read;
	REQUIRE(Decode(text, tables, read));
	return read;
}

}  // namespace

TEST_CASE("the alphabet is the printable characters past space less %, { and }") {
	int count = 0;
	for (unsigned int c = 0; c < 256; c++) {
		if (IsSymbol(c))
			count++;
	}
	CHECK(count == 91);
	CHECK_FALSE(IsSymbol(' '));
	CHECK_FALSE(IsSymbol('%'));
	CHECK_FALSE(IsSymbol('{'));
	CHECK_FALSE(IsSymbol('}'));
	CHECK_FALSE(IsSymbol(0x7F));
	CHECK(IsSymbol('!'));
	CHECK(IsSymbol('~'));
}

TEST_CASE("an item comes back as it was written") {
	CHECK(RoundTrip(RareRing()) == RareRing());
	CHECK(RoundTrip(UniqueShako()) == UniqueShako());
	CHECK(RoundTrip(Runeword()) == Runeword());
}

TEST_CASE("a link is framed in braces and holds nothing but symbols") {
	std::string text = Encode(RareRing(), tables);
	REQUIRE(text.length() > 2);
	CHECK(text.front() == '{');
	CHECK(text.back() == '}');
	for (size_t i = 1; i + 1 < text.length(); i++)
		CHECK(IsSymbol((unsigned char)text[i]));
}

TEST_CASE("links are short") {
	CHECK(Encode(RareRing(), tables).length() <= 24);
	CHECK(Encode(UniqueShako(), tables).length() <= 26);
	CHECK(Encode(Runeword(), tables).length() <= 30);
}

TEST_CASE("each kind of name round trips") {
	Link magic;
	magic.base = Shako;
	magic.quality = 4;
	magic.prefix = 680;		// the last row, as the row plus one
	magic.suffix = 0;		// none
	magic.defense = 9;
	magic.durability = 3;
	magic.maxDurability = 20;
	CHECK(RoundTrip(magic) == magic);

	Link inferior;
	inferior.base = Plate;
	inferior.quality = 1;
	inferior.row = 3;
	CHECK(RoundTrip(inferior) == inferior);

	Link set;
	set.base = Ring;
	set.quality = 5;
	set.row = 126;
	CHECK(RoundTrip(set) == set);

	Link crafted = RareRing();
	crafted.quality = 8;
	CHECK(RoundTrip(crafted) == crafted);
}

TEST_CASE("an unidentified item carries no name ids") {
	Link link = UniqueShako();
	link.identified = false;
	link.row = 0;
	link.stats.clear();
	Link read = RoundTrip(link);
	CHECK(read == link);
	CHECK(Encode(link, tables).length() < Encode(UniqueShako(), tables).length());
}

TEST_CASE("flags, sockets, quantity and a personal name round trip") {
	Link link;
	link.base = Javelins;
	link.quality = 3;
	link.ethereal = true;
	link.sockets = 6;
	link.quantity = 140;
	link.damage[0][0] = 10;
	link.damage[0][1] = 22;
	link.damage[2][0] = 14;
	link.damage[2][1] = 30;
	link.personalName = "Adam";
	CHECK(RoundTrip(link) == link);

	link.personalName = "Fifteen letters";
	REQUIRE(link.personalName.length() == MaxPersonalName);
	CHECK(RoundTrip(link) == link);
}

TEST_CASE("numbers too big for their fields are written in full") {
	Link link = UniqueShako();
	link.defense = 5000;
	link.durability = 255;
	link.maxDurability = 1000;
	link.stats.push_back(Stat(0, 0, 400));		// past 8 bits less 32
	link.stats.push_back(Stat(0, 0, -100));		// below the Save Add
	link.stats.push_back(Stat(83, 3, 9));		// past 3 bits
	link.stats.push_back(Stat(107, 900, 1));	// a param past 9 bits
	link.stats.push_back(Stat(300, 0, -12345));
	CHECK(RoundTrip(link) == link);
}

TEST_CASE("what does not fit the tables or the format is not written") {
	Link link = RareRing();
	link.base = BaseRows;
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.prefix = 46;
	CHECK(Encode(link, tables).empty());

	link = UniqueShako();
	link.row = 401;
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.stats.push_back(Stat(5, 0, 1));		// not in the tables
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.stats.push_back(Stat(0, 1, 1));		// a param the stat has no room for
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.personalName = "Sixteen letters!";
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.personalName = "Bad\x7F";
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.sockets = 7;
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.quality = 9;
	CHECK(Encode(link, tables).empty());

	link = RareRing();
	link.stats.assign(MaxStats + 1, Stat(0, 0, 1));
	CHECK(Encode(link, tables).empty());
}

TEST_CASE("text that is not exactly one link is not read") {
	std::string text = Encode(RareRing(), tables);
	Link link = UniqueShako();
	const Link before = link;

	CHECK_FALSE(Decode("", tables, link));
	CHECK_FALSE(Decode("{}", tables, link));
	CHECK_FALSE(Decode("{a}", tables, link));
	CHECK_FALSE(Decode(text.substr(1), tables, link));
	CHECK_FALSE(Decode(text.substr(0, text.length() - 1), tables, link));
	CHECK_FALSE(Decode(" " + text, tables, link));
	CHECK_FALSE(Decode(text + " ", tables, link));
	CHECK_FALSE(Decode("{hello world}", tables, link));
	CHECK_FALSE(Decode("{lol}", tables, link));
	CHECK_FALSE(Decode("{100%}", tables, link));

	// A symbol more or one fewer.
	CHECK_FALSE(Decode(text.substr(0, text.length() - 2) + "}", tables, link));
	CHECK_FALSE(Decode(text.substr(0, text.length() - 1) + "!}", tables, link));

	CHECK(link == before);
}

TEST_CASE("a changed symbol is caught") {
	std::string text = Encode(UniqueShako(), tables);
	int read = 0;
	for (size_t i = 1; i + 1 < text.length(); i++) {
		for (unsigned int c = 0x21; c < 0x7F; c++) {
			if (!IsSymbol(c) || (unsigned char)text[i] == c)
				continue;
			std::string changed = text;
			changed[i] = (char)c;
			Link link;
			if (Decode(changed, tables, link)) {
				read++;
				// Whatever is read is an item that writes as exactly this text.
				CHECK(Encode(link, tables) == changed);
			}
		}
	}
	// The check byte lets about one change in 256 past, and the read back has
	// to be canonical as well.
	CHECK(read < 20);
}

TEST_CASE("fuzz: random text between braces never reads as anything but itself") {
	std::mt19937 random(20261205);
	std::vector<char> symbols;
	for (unsigned int c = 0; c < 128; c++) {
		if (IsSymbol(c))
			symbols.push_back((char)c);
	}

	int read = 0;
	for (int n = 0; n < 200000; n++) {
		size_t length = 1 + random() % 60;
		std::string text = "{";
		for (size_t i = 0; i < length; i++)
			text.push_back(symbols[random() % symbols.size()]);
		text.push_back('}');

		Link link;
		if (Decode(text, tables, link)) {
			read++;
			CHECK(Encode(link, tables) == text);
		}
	}
	CHECK(read < 50);
}

TEST_CASE("fuzz: raw bytes never crash the reader") {
	std::mt19937 random(5);
	for (int n = 0; n < 50000; n++) {
		size_t length = random() % 300;
		std::string text;
		for (size_t i = 0; i < length; i++)
			text.push_back((char)(random() & 0xFF));
		if (length > 2 && (random() & 1)) {
			text[0] = '{';
			text[length - 1] = '}';
		}
		Link link;
		if (Decode(text, tables, link))
			CHECK(Encode(link, tables) == text);
	}
}

TEST_CASE("fuzz: random items round trip") {
	std::mt19937 random(99);
	const unsigned int knownStats[] = { 0, 7, 39, 83, 107, 127, 204, 216, 300 };
	for (int n = 0; n < 20000; n++) {
		Link link;
		link.base = random() % BaseRows;
		link.quality = 1 + random() % 8;
		link.level = random() % 128;
		link.requiredLevel = random() % 128;
		link.identified = (random() % 4) != 0;
		link.ethereal = (random() % 2) != 0;
		link.sockets = random() % 7;
		link.runeword = (random() % 5) == 0;
		link.runewordRow = link.runeword ? random() % 170 : 0;
		if (link.identified) {
			switch (link.quality) {
			case 1: link.row = random() % 4; break;
			case 4: link.prefix = random() % 681; link.suffix = random() % 761; break;
			case 6: case 8: link.prefix = random() % 46; link.suffix = random() % 155; break;
			case 5: link.row = random() % 127; break;
			case 7: link.row = random() % 401; break;
			default: break;
			}
		}
		if (random() % 6 == 0) {
			size_t length = 1 + random() % MaxPersonalName;
			for (size_t i = 0; i < length; i++)
				link.personalName.push_back((char)(0x20 + random() % 95));
		}
		unsigned int shape = tables.Shape(link.base);
		if (shape & ShapeDefense)
			link.defense = random() % 3000;
		for (int kind = 0; kind < 3; kind++) {
			if (shape & (ShapeOneHand << kind)) {
				link.damage[kind][0] = random() % 2000;
				link.damage[kind][1] = random() % 2000;
			}
		}
		if (shape & ShapeDurability) {
			link.durability = random() % 400;
			link.maxDurability = random() % 400;
		}
		if (shape & ShapeQuantity)
			link.quantity = random() % 700;
		size_t count = random() % 12;
		for (size_t i = 0; i < count; i++) {
			unsigned int stat = knownStats[random() % 9];
			StatWidth width;
			tables.Widths(stat, width);
			unsigned int param = width.paramBits ? random() % 70000 : 0;
			int value = (int)(random() % 2000) - 1000;
			link.stats.push_back(Stat(stat, param, value));
		}

		std::string text = Encode(link, tables);
		REQUIRE(!text.empty());
		Link read;
		REQUIRE(Decode(text, tables, read));
		CHECK(read == link);
	}
}
