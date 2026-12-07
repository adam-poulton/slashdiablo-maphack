#include "ItemLink.h"
#include <stdint.h>

namespace ItemLink {

namespace {

const unsigned int Version = 1;
const unsigned int VersionBits = 3;
const unsigned int CheckBits = 8;

const unsigned int BaseBits = 10;
const unsigned int QualityBits = 4;
const unsigned int LevelBits = 7;
const unsigned int SocketBits = 3;
const unsigned int RunewordBits = 12;
const unsigned int LowQualityBits = 3;
const unsigned int MagicAffixBits = 11;
const unsigned int RareNameBits = 8;
const unsigned int UniqueBits = 12;
const unsigned int NameCharBits = 7;

const unsigned int DefenseBits = 11;
const unsigned int DamageBits = 10;
const unsigned int DurabilityBits = 8;
const unsigned int QuantityBits = 9;

const unsigned int StatIdBits = 9;
const unsigned int StatEnd = (1u << StatIdBits) - 1;
const unsigned int RawBits = 32;

// ITEM_QUALITY_* in Constants.h, which needs the game's headers.
enum Quality {
	Inferior = 1,
	Normal = 2,
	Superior = 3,
	Magic = 4,
	Set = 5,
	Rare = 6,
	Unique = 7,
	Crafted = 8
};

const unsigned int SymbolCount = 91;
const unsigned int PairBits = 13;
// What one symbol on its own carries at the end of the text: 91 is more than 64.
const unsigned int SingleBits = 6;

class BitWriter {
public:
	BitWriter() : bits(0) {}

	void Write(uint32_t value, unsigned int count) {
		for (unsigned int i = 0; i < count; i++) {
			if ((bits & 7) == 0)
				bytes.push_back(0);
			if ((value >> i) & 1)
				bytes.back() |= (uint8_t)(1 << (bits & 7));
			bits++;
		}
	}

	size_t Bits() const { return bits; }
	const std::vector<uint8_t>& Bytes() const { return bytes; }

private:
	std::vector<uint8_t> bytes;
	size_t bits;
};

class BitReader {
public:
	BitReader(const std::vector<uint8_t>& bytes, size_t bits) :
		bytes(bytes), bits(bits), pos(0) {}

	bool Read(unsigned int count, uint32_t& value) {
		if (count > 32 || bits - pos < count)
			return false;
		value = 0;
		for (unsigned int i = 0; i < count; i++, pos++) {
			if ((bytes[pos >> 3] >> (pos & 7)) & 1)
				value |= (uint32_t)1 << i;
		}
		return true;
	}

	bool Flag(bool& value) {
		uint32_t bit;
		if (!Read(1, bit))
			return false;
		value = bit != 0;
		return true;
	}

	size_t Pos() const { return pos; }
	size_t Remaining() const { return bits - pos; }

private:
	const std::vector<uint8_t>& bytes;
	size_t bits;
	size_t pos;
};

uint32_t Mask(unsigned int bits) {
	return bits >= 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
}

// A count in its field, or the field's all-ones and then the count in full,
// for one too big for it.
void WriteCount(BitWriter& out, uint32_t value, unsigned int bits) {
	if (value < Mask(bits)) {
		out.Write(value, bits);
	} else {
		out.Write(Mask(bits), bits);
		out.Write(value, RawBits);
	}
}

bool ReadCount(BitReader& in, unsigned int bits, uint32_t& value) {
	if (!in.Read(bits, value))
		return false;
	if (value == Mask(bits) && !in.Read(RawBits, value))
		return false;
	return true;
}

// A stat's value as the game saves it, offset by its Save Add, falling back to
// all-ones and the value in full where it does not fit. A stat saved in no bits
// at all, or in a whole word, is always written in full.
void WriteValue(BitWriter& out, int value, const StatWidth& width) {
	if (width.bits == 0 || width.bits > 31) {
		out.Write((uint32_t)value, RawBits);
		return;
	}
	int64_t stored = (int64_t)value + width.add;
	if (stored >= 0 && stored < (int64_t)Mask(width.bits)) {
		out.Write((uint32_t)stored, width.bits);
	} else {
		out.Write(Mask(width.bits), width.bits);
		out.Write((uint32_t)value, RawBits);
	}
}

bool ReadValue(BitReader& in, const StatWidth& width, int& value) {
	uint32_t raw;
	if (width.bits == 0 || width.bits > 31) {
		if (!in.Read(RawBits, raw))
			return false;
		value = (int)raw;
		return true;
	}
	if (!in.Read(width.bits, raw))
		return false;
	if (raw == Mask(width.bits)) {
		if (!in.Read(RawBits, raw))
			return false;
		value = (int)raw;
		return true;
	}
	value = (int)((int64_t)raw - width.add);
	return true;
}

uint8_t Crc8(const std::vector<uint8_t>& bytes) {
	uint8_t crc = 0;
	for (size_t i = 0; i < bytes.size(); i++) {
		crc ^= bytes[i];
		for (int b = 0; b < 8; b++)
			crc = (uint8_t)((crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1));
	}
	return crc;
}

char SymbolAt(unsigned int index) {
	// The printable characters past space, less the three that are not symbols.
	unsigned int c = 0x21;
	for (;; c++) {
		if (!IsSymbol(c))
			continue;
		if (index == 0)
			return (char)c;
		index--;
	}
}

int SymbolIndex(unsigned char c) {
	static int table[128];
	static bool built = false;
	if (!built) {
		for (int i = 0; i < 128; i++)
			table[i] = -1;
		for (unsigned int i = 0; i < SymbolCount; i++)
			table[(unsigned char)SymbolAt(i)] = (int)i;
		built = true;
	}
	return c < 128 ? table[c] : -1;
}

bool QualityValid(unsigned int quality) {
	return quality >= Inferior && quality <= Crafted;
}

// Whether every field of a link is within what the tables and the format hold.
// The writer and the reader both ask, so a link that reads back is one that
// could have been written.
bool Valid(const Link& link, const Tables& tables) {
	if (link.base >= tables.BaseCount() || link.base > Mask(BaseBits))
		return false;
	if (!QualityValid(link.quality))
		return false;
	if (link.level > MaxLevel || link.requiredLevel > MaxLevel)
		return false;
	if (link.sockets > MaxSockets)
		return false;
	if (link.runeword && (link.runewordRow >= tables.NameCount(Runewords) ||
			link.runewordRow > Mask(RunewordBits)))
		return false;
	if (link.personalName.length() > MaxPersonalName)
		return false;
	for (size_t i = 0; i < link.personalName.length(); i++) {
		unsigned char c = (unsigned char)link.personalName[i];
		if (c < 0x20 || c > 0x7E)
			return false;
	}
	if (link.identified) {
		switch (link.quality) {
		case Inferior:
			if (link.row >= LowQualityKinds)
				return false;
			break;
		case Magic:
			if (link.prefix > tables.NameCount(MagicPrefixes) ||
					link.suffix > tables.NameCount(MagicSuffixes) ||
					link.prefix > Mask(MagicAffixBits) || link.suffix > Mask(MagicAffixBits))
				return false;
			break;
		case Rare:
		case Crafted:
			if (link.prefix >= tables.NameCount(RarePrefixes) ||
					link.suffix >= tables.NameCount(RareSuffixes) ||
					link.prefix > Mask(RareNameBits) || link.suffix > Mask(RareNameBits))
				return false;
			break;
		case Set:
			if (link.row >= tables.NameCount(SetItems) || link.row > Mask(UniqueBits))
				return false;
			break;
		case Unique:
			if (link.row >= tables.NameCount(Uniques) || link.row > Mask(UniqueBits))
				return false;
			break;
		default:
			break;
		}
	}
	if (link.stats.size() > MaxStats)
		return false;
	for (size_t i = 0; i < link.stats.size(); i++) {
		const Stat& stat = link.stats[i];
		StatWidth width;
		if (stat.stat >= StatEnd || !tables.Widths(stat.stat, width))
			return false;
		if (width.paramBits == 0 ? stat.param != 0 : width.paramBits > 32)
			return false;
	}
	return true;
}

void WriteBody(const Link& link, const Tables& tables, BitWriter& out) {
	out.Write(link.base, BaseBits);
	out.Write(link.quality, QualityBits);
	out.Write(link.level, LevelBits);
	out.Write(link.requiredLevel, LevelBits);
	out.Write(link.identified, 1);
	out.Write(link.ethereal, 1);
	out.Write(link.sockets > 0, 1);
	if (link.sockets > 0)
		out.Write(link.sockets, SocketBits);
	out.Write(link.runeword, 1);
	if (link.runeword)
		out.Write(link.runewordRow, RunewordBits);

	if (link.identified) {
		switch (link.quality) {
		case Inferior:
			out.Write(link.row, LowQualityBits);
			break;
		case Magic:
			out.Write(link.prefix, MagicAffixBits);
			out.Write(link.suffix, MagicAffixBits);
			break;
		case Rare:
		case Crafted:
			out.Write(link.prefix, RareNameBits);
			out.Write(link.suffix, RareNameBits);
			break;
		case Set:
		case Unique:
			out.Write(link.row, UniqueBits);
			break;
		default:
			break;
		}
	}

	out.Write(!link.personalName.empty(), 1);
	if (!link.personalName.empty()) {
		for (size_t i = 0; i < link.personalName.length(); i++)
			out.Write((unsigned char)link.personalName[i], NameCharBits);
		if (link.personalName.length() < MaxPersonalName)
			out.Write(0, NameCharBits);
	}

	unsigned int shape = tables.Shape(link.base);
	if (shape & ShapeDefense)
		WriteCount(out, link.defense, DefenseBits);
	const unsigned int damageShapes[3] = { ShapeOneHand, ShapeTwoHand, ShapeThrow };
	for (int kind = 0; kind < 3; kind++) {
		if (!(shape & damageShapes[kind]))
			continue;
		WriteCount(out, link.damage[kind][0], DamageBits);
		WriteCount(out, link.damage[kind][1], DamageBits);
	}
	if (shape & ShapeDurability) {
		WriteCount(out, link.durability, DurabilityBits);
		WriteCount(out, link.maxDurability, DurabilityBits);
	}
	if (shape & ShapeQuantity)
		WriteCount(out, link.quantity, QuantityBits);

	for (size_t i = 0; i < link.stats.size(); i++) {
		const Stat& stat = link.stats[i];
		StatWidth width;
		tables.Widths(stat.stat, width);
		out.Write(stat.stat, StatIdBits);
		if (width.paramBits > 0)
			WriteCount(out, stat.param, width.paramBits);
		WriteValue(out, stat.value, width);
	}
	out.Write(StatEnd, StatIdBits);
}

bool ReadBody(BitReader& in, const Tables& tables, Link& link) {
	uint32_t v;
	bool flag;

	if (!in.Read(BaseBits, v) || v >= tables.BaseCount())
		return false;
	link.base = v;
	if (!in.Read(QualityBits, v) || !QualityValid(v))
		return false;
	link.quality = v;
	if (!in.Read(LevelBits, v))
		return false;
	link.level = v;
	if (!in.Read(LevelBits, v))
		return false;
	link.requiredLevel = v;
	if (!in.Flag(link.identified) || !in.Flag(link.ethereal))
		return false;
	if (!in.Flag(flag))
		return false;
	link.sockets = 0;
	if (flag) {
		if (!in.Read(SocketBits, v) || v == 0 || v > MaxSockets)
			return false;
		link.sockets = v;
	}
	if (!in.Flag(link.runeword))
		return false;
	link.runewordRow = 0;
	if (link.runeword) {
		if (!in.Read(RunewordBits, v) || v >= tables.NameCount(Runewords))
			return false;
		link.runewordRow = v;
	}

	link.prefix = link.suffix = link.row = 0;
	if (link.identified) {
		switch (link.quality) {
		case Inferior:
			if (!in.Read(LowQualityBits, v) || v >= LowQualityKinds)
				return false;
			link.row = v;
			break;
		case Magic:
			if (!in.Read(MagicAffixBits, v) || v > tables.NameCount(MagicPrefixes))
				return false;
			link.prefix = v;
			if (!in.Read(MagicAffixBits, v) || v > tables.NameCount(MagicSuffixes))
				return false;
			link.suffix = v;
			break;
		case Rare:
		case Crafted:
			if (!in.Read(RareNameBits, v) || v >= tables.NameCount(RarePrefixes))
				return false;
			link.prefix = v;
			if (!in.Read(RareNameBits, v) || v >= tables.NameCount(RareSuffixes))
				return false;
			link.suffix = v;
			break;
		case Set:
			if (!in.Read(UniqueBits, v) || v >= tables.NameCount(SetItems))
				return false;
			link.row = v;
			break;
		case Unique:
			if (!in.Read(UniqueBits, v) || v >= tables.NameCount(Uniques))
				return false;
			link.row = v;
			break;
		default:
			break;
		}
	}

	link.personalName.clear();
	if (!in.Flag(flag))
		return false;
	if (flag) {
		while (link.personalName.length() < MaxPersonalName) {
			if (!in.Read(NameCharBits, v))
				return false;
			if (v == 0)
				break;
			if (v < 0x20 || v > 0x7E)
				return false;
			link.personalName.push_back((char)v);
		}
		if (link.personalName.empty())
			return false;
	}

	unsigned int shape = tables.Shape(link.base);
	link.defense = 0;
	if ((shape & ShapeDefense) && !ReadCount(in, DefenseBits, link.defense))
		return false;
	const unsigned int damageShapes[3] = { ShapeOneHand, ShapeTwoHand, ShapeThrow };
	for (int kind = 0; kind < 3; kind++) {
		link.damage[kind][0] = link.damage[kind][1] = 0;
		if (!(shape & damageShapes[kind]))
			continue;
		uint32_t low, high;
		if (!ReadCount(in, DamageBits, low) || !ReadCount(in, DamageBits, high))
			return false;
		link.damage[kind][0] = low;
		link.damage[kind][1] = high;
	}
	link.durability = link.maxDurability = 0;
	if (shape & ShapeDurability) {
		uint32_t current, most;
		if (!ReadCount(in, DurabilityBits, current) || !ReadCount(in, DurabilityBits, most))
			return false;
		link.durability = current;
		link.maxDurability = most;
	}
	link.quantity = 0;
	if (shape & ShapeQuantity) {
		uint32_t quantity;
		if (!ReadCount(in, QuantityBits, quantity))
			return false;
		link.quantity = quantity;
	}

	link.stats.clear();
	while (true) {
		uint32_t id;
		if (!in.Read(StatIdBits, id))
			return false;
		if (id == StatEnd)
			break;
		if (link.stats.size() >= MaxStats)
			return false;
		StatWidth width;
		if (!tables.Widths(id, width) || width.paramBits > 32)
			return false;
		Stat stat;
		stat.stat = id;
		if (width.paramBits > 0) {
			uint32_t param;
			if (!ReadCount(in, width.paramBits, param))
				return false;
			stat.param = param;
		}
		if (!ReadValue(in, width, stat.value))
			return false;
		link.stats.push_back(stat);
	}
	return true;
}

std::string ToSymbols(const BitWriter& bits) {
	std::string text;
	BitReader in(bits.Bytes(), bits.Bits());
	while (in.Remaining() > 0) {
		size_t take = in.Remaining() < PairBits ? in.Remaining() : PairBits;
		uint32_t value;
		in.Read((unsigned int)take, value);
		if (take <= SingleBits) {
			text.push_back(SymbolAt(value));
		} else {
			text.push_back(SymbolAt(value % SymbolCount));
			text.push_back(SymbolAt(value / SymbolCount));
		}
	}
	return text;
}

bool FromSymbols(const std::string& symbols, BitWriter& bits) {
	size_t i = 0;
	while (i < symbols.length()) {
		int low = SymbolIndex((unsigned char)symbols[i]);
		if (low < 0)
			return false;
		if (i + 1 == symbols.length()) {
			if (low >= (1 << SingleBits))
				return false;
			bits.Write((uint32_t)low, SingleBits);
			i++;
			continue;
		}
		int high = SymbolIndex((unsigned char)symbols[i + 1]);
		if (high < 0)
			return false;
		uint32_t value = (uint32_t)low + SymbolCount * (uint32_t)high;
		if (value >= (1u << PairBits))
			return false;
		bits.Write(value, PairBits);
		i += 2;
	}
	return true;
}

}	// namespace

Link::Link() : base(0), quality(Normal), level(0), requiredLevel(0), identified(true),
	ethereal(false), sockets(0), runeword(false), runewordRow(0), prefix(0), suffix(0),
	row(0), defense(0), durability(0), maxDurability(0), quantity(0) {
	for (int kind = 0; kind < 3; kind++)
		damage[kind][0] = damage[kind][1] = 0;
}

bool Link::operator==(const Link& other) const {
	for (int kind = 0; kind < 3; kind++) {
		if (damage[kind][0] != other.damage[kind][0] || damage[kind][1] != other.damage[kind][1])
			return false;
	}
	return base == other.base && quality == other.quality && level == other.level &&
		requiredLevel == other.requiredLevel && identified == other.identified &&
		ethereal == other.ethereal && sockets == other.sockets &&
		runeword == other.runeword && runewordRow == other.runewordRow &&
		prefix == other.prefix && suffix == other.suffix && row == other.row &&
		personalName == other.personalName && defense == other.defense &&
		durability == other.durability && maxDurability == other.maxDurability &&
		quantity == other.quantity && stats == other.stats;
}

bool IsSymbol(unsigned int c) {
	return c > 0x20 && c < 0x7F && c != '%' && c != (unsigned int)Opener &&
		c != (unsigned int)Closer;
}

std::string Encode(const Link& link, const Tables& tables) {
	if (!Valid(link, tables))
		return "";

	BitWriter body;
	WriteBody(link, tables, body);

	BitWriter all;
	all.Write(Version, VersionBits);
	all.Write(Crc8(body.Bytes()), CheckBits);
	BitReader copy(body.Bytes(), body.Bits());
	while (copy.Remaining() > 0) {
		unsigned int take = copy.Remaining() < 32 ? (unsigned int)copy.Remaining() : 32;
		uint32_t value;
		copy.Read(take, value);
		all.Write(value, take);
	}

	std::string text = Opener + ToSymbols(all) + Closer;
	return text.length() <= MaxText ? text : "";
}

bool Decode(const std::string& text, const Tables& tables, Link& link) {
	if (text.length() < 3 || text.length() > MaxText || text[0] != Opener ||
			text[text.length() - 1] != Closer)
		return false;

	BitWriter bits;
	if (!FromSymbols(text.substr(1, text.length() - 2), bits))
		return false;

	BitReader in(bits.Bytes(), bits.Bits());
	uint32_t version, check;
	if (!in.Read(VersionBits, version) || version != Version)
		return false;
	if (!in.Read(CheckBits, check))
		return false;

	size_t bodyStart = in.Pos();
	Link read;
	if (!ReadBody(in, tables, read))
		return false;

	BitWriter body;
	BitReader again(bits.Bytes(), bits.Bits());
	uint32_t skip;
	again.Read((unsigned int)bodyStart, skip);
	for (size_t n = bodyStart; n < in.Pos(); n++) {
		uint32_t bit;
		again.Read(1, bit);
		body.Write(bit, 1);
	}
	if (Crc8(body.Bytes()) != check)
		return false;

	// Only the one way of writing an item is an item: padding, an escape that
	// was not needed or an id past the tables all fail to come back the same.
	if (!Valid(read, tables) || Encode(read, tables) != text)
		return false;

	link = read;
	return true;
}

}	// namespace ItemLink
