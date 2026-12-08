Item Link Format
================

How BH writes an item into chat as a link, for anyone building a tool that
reads or relays them. BH's own code is the reference: `ItemLink.cpp` encodes
and decodes, `LinkDescribe.cpp` turns a decoded item into its name and
tooltip, and `LinkText.cpp` finds links in a line of chat. All three are under
`BH/Modules/ChatLink/` and build without the game.

## What a link is

A player shift-clicks an item and BH sends it as text inside the chat message,
for example:

```
selling {9Kx!3a...} pm me
```

Everyone running BH sees `[Harlequin Crest]` in the item's colour instead, and
its tooltip when they hover it. Without BH, the text shows as it is.

A link carries what the item's name and tooltip show: the base, quality, name
ids, the numbers the tooltip prints, and the stat list with anything socketed
already added in. It does not carry anything that identifies one particular
item (unit id, fingerprint, position, graphics).

A link is a claim made by its sender, not proof. Anyone can write a link with
any stats they like, so it is no evidence that an item exists.

## The text

- **Frame:** `{`, then the symbols, then `}`. A whole link, braces included, is
  at most 255 characters, the longest chat message the game sends.
- **Alphabet:** the 91 printable ASCII characters from `!` (0x21) to `~` (0x7E),
  except `%`, `{` and `}`. A symbol's value is its position in that list in
  code point order: `!` is 0, `"` is 1, `#` is 2, `$` is 3, `&` is 4, and so on.
- **Packing:** the bit stream is cut into 13 bit groups, each written as two
  symbols, low first: `value = low + 91 * high`, so a pair must be below 8192.
  When 6 or fewer bits are left at the end, they are one symbol of value below 64.
  When 7 to 12 bits are left, they are a pair like any other.
- **Bit order:** every field is written least significant bit first, and the
  stream fills each byte from its least significant bit.

## The bits

| Field   | Bits | Meaning |
|---------|------|---------|
| version | 3    | Always 1. Any other version is not read. |
| check   | 8    | CRC-8 of the body (below). |
| body    | -    | The item (below). |

The check is CRC-8 with polynomial 0x07, starting at 0, unreflected and with no
final XOR, over the body's bits packed into bytes as above, the last byte
padded with zero bits.

### Body

Fields in order. Those marked *count* use the count escape described below.

| Field | Bits | When present | Meaning |
|---|---|---|---|
| base | 10 | always | Row in the base list (see Tables) |
| quality | 4 | always | 1 inferior, 2 normal, 3 superior, 4 magic, 5 set, 6 rare, 7 unique, 8 crafted |
| level | 7 | always | Item level, 0 to 127 |
| required level | 7 | always | 0 to 127 |
| identified | 1 | always | |
| ethereal | 1 | always | |
| has sockets | 1 | always | |
| sockets | 3 | has sockets | 1 to 6 |
| runeword | 1 | always | |
| runeword row | 12 | runeword | Row of Runes.txt |
| name ids | varies | identified | By quality, see below |
| personalised | 1 | always | |
| personal name | 7 per character | personalised | 1 to 15 ASCII characters 0x20 to 0x7E, ending with a 0 unless all 15 are used |
| defense | 11, count | base has defense | |
| one-hand damage | 10 + 10, count | base has it | Minimum, then maximum |
| two-hand damage | 10 + 10, count | base has it | Minimum, then maximum |
| throw damage | 10 + 10, count | base has it | Minimum, then maximum |
| durability | 8 + 8, count | base has it | Current, then maximum |
| quantity | 9, count | base is stackable | |
| stats | varies | always | Repeated stat entries, then 511 in 9 bits to end the list |

**Name ids** by quality, for an identified item only:

| Quality | Fields |
|---|---|
| Inferior | Kind, 3 bits: 0 Crude, 1 Cracked, 2 Damaged, 3 Low Quality |
| Magic | Prefix, 11 bits, then suffix, 11 bits. Each is its MagicPrefix.txt or MagicSuffix.txt row plus one, or 0 for none |
| Rare, crafted | Rare prefix row, 8 bits, then rare suffix row, 8 bits |
| Set | SetItems.txt row, 12 bits |
| Unique | UniqueItems.txt row, 12 bits |
| Normal, superior | Nothing |

**A stat entry** is:

1. The stat's id, 9 bits: its `ID` in ItemStatCost.txt, which must be known and
   below 511.
2. Its parameter, a *count* in `Save Param Bits` bits, only when that column is
   above 0. Without one, the parameter is 0.
3. Its value: when `Save Bits` is 0 or above 31, the value as 32 bits.
   Otherwise the value plus `Save Add`, in `Save Bits` bits. Where that sum does
   not fit, or comes out negative, the field is all ones and the value
   follows as 32 bits.

Stats carry the values the game stores, packed the way the game packs them: a
skill and its level share a parameter, charges keep both counts in the value,
and life, mana and stamina are in 256ths. There are at most 64 entries. They
may come in any order and an id may repeat.

**The count escape:** a number below the field's all-ones value is written in
the field. Anything else is written as the field set to all ones, followed by
the number as 32 bits.

## Tables

Decoding depends on the game's tables, so a reader must have exactly the tables
the sender had:

- **The base list** is every row of Weapons.txt, then Armor.txt, then Misc.txt,
  skipping rows with an empty `code`. A code that appears again later keeps its
  first position. A link's `base` is a position in this list.
- **A base's numbers** decide which body fields are present:

  | Field | Present when |
  |---|---|
  | Defense | `maxac` above 0 (not weapons) |
  | One-hand damage | `maxdam` above 0, on a weapon that is not two-handed, or is `1or2handed` |
  | Two-hand damage | `2handmaxdam` above 0, on a two-handed weapon |
  | Throw damage | `maxmisdam` above 0 |
  | Durability | `durability` above 0, with `nodurability` and `stackable` not set |
  | Quantity | `stackable` is set |
- **ItemStatCost.txt** gives each stat's widths: `Save Bits`, `Save Param Bits`
  and `Save Add`.
- **Row counts** of MagicPrefix, MagicSuffix, RarePrefix, RareSuffix,
  UniqueItems, SetItems and Runes bound the name ids.

These are the 1.13c tables as BH loads them from the game's MPQ files. The
version field does not cover them. With tables that differ from the sender's,
most links fail to read and stay as text, but some read as a different item:
a base list shifted by one row names the wrong base and passes every check. A
tool outside the game is best built on BH's own code with the tables exported
from it, not on a fresh reading of the text files.

## Validity

A string is a link only if all of these hold:

1. It is framed and holds nothing but symbols, and is at most 255 characters.
2. Every pair is below 8192 and a lone last symbol is below 64.
3. The version is 1.
4. The body reads to the end of the stat list without running out of bits.
5. Every field is in range: the base, quality, levels, sockets, runeword row,
   name ids and personal name as the tables above say, every stat id known, and
   at most 64 stats.
6. The check matches the CRC-8 of the bits the body used.
7. **Canonical:** encoding the item read gives back exactly the same text.

The last rule means each item has one spelling. Padding, a needless escape, or
trailing bits all fail it, so random text between braces is never taken for an
item.

## Showing a link

- **In game** BH writes `[Name]` in the item's colour, then the colour the
  line was already in, and shows the tooltip while the cursor is on the name.
  A link that does not read is left as the text it arrived as.
- **In the Battle.net lobby** the same, with the colour restated after each
  space so the chat box's wrap keeps it, and only as many links as fit the
  box's 0x23F character buffer.
- **The name** is built as the game builds it: affix, rare, set, unique or
  runeword name and the base name, with the personal name in front. The colour
  follows the quality. A runeword has its own colour, and a socketed or
  ethereal normal or superior item is grey.

## The chat bot and the Discord relay

Chat between games goes through a message bus with two parts, both maintained
outside this repository:

- **The chat bot** takes a line a player sends in game and broadcasts it to the
  players in the other games.
- **The Discord relay** carries messages both ways between the chat bot and a
  Discord channel.

![How item links move through the chat bot and the Discord relay](images/item-link-relay-flow.png)

The chat bot needs nothing new. It already passes a line on unchanged, so a
link reaches the other games as it was sent, and each player's BH decodes it
there.

### Proposal: links in Discord

This part is a proposed change to the Discord relay. The dashed steps in the
picture are the ones it adds.

- **Game to Discord:** the relay would run each line it gets from the chat bot
  through the link code above. It would post the line with each link written
  as `[Item name]`, then a detail block for each item.
- **Its own posts:** the relay would skip them, so the renamed lines and
  detail blocks never reach a game.

The picture's source is
[images/item-link-relay-flow.html](images/item-link-relay-flow.html).

## Hostile links

A link is data from another player and is read as such:

- **Bounded reading:** the bit reader is bounds checked. Every id is checked
  against its table before anything looks it up, and counts are capped.
- **No partial reads:** a link that fails to read changes nothing and stays as
  text.
- **Stat descriptions:** a link's parameters and values only reach code that
  looks rows up by value and treats a missing row as no row. Description
  strings are filled by BH's own substitution, never by `printf`.
- **Long lines:** BH writes every name into a buffer sized to it. The game
  wraps a long chat line into lines it allocates to length, and its message
  log copies at most 0x3FF characters a line.
- **Tests:** `BHTests` fuzzes the reader with random bytes and random symbols,
  and the describer with random values across the whole 32 bit range of every
  field, against the same tables.
