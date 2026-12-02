#include "doctest.h"
#include <cstring>
#include <set>
#include <string>
#include "DropSounds.h"
#include "ItemForgeCodec.h"
#include "ItemForgeMatch.h"
#include "ItemTables.h"
#include "SoundPcm.h"

/*
 * The sound an item makes as it drops: what the sounds are called, which one of
 * a burst of drops is made, how a rule's sound reaches whoever makes it, and
 * the files of the player's own in the sounds folder, and how they are decoded.
 */

using namespace DropSounds;

namespace {
	ItemForge::Tier TierWithSound(unsigned int sound) {
		ItemForge::Tier tier;
		tier.name = "T1";
		tier.look.sound = sound;
		return tier;
	}

	unsigned int SoundRead(const std::string& stored) {
		std::string json = "[{\"name\":\"T1\",\"sound\":" + stored + "}]";
		std::vector<ItemForge::Tier> tiers;
		REQUIRE(ItemForge::TiersFromJson(json, tiers));
		REQUIRE(tiers.size() == 1);
		return tiers[0].look.sound;
	}

	// The files BH has heard of last as long as it runs, so a test names files
	// of its own and leaves the folder empty when it is done.
	struct Folder {
		Folder(const std::vector<std::string>& names) { SetFilesInFolder(names); }
		~Folder() { SetFilesInFolder({}); }
	};

	void Put16(std::string& to, unsigned int value) {
		to += (char)(value & 0xFF);
		to += (char)((value >> 8) & 0xFF);
	}

	void Put32(std::string& to, unsigned int value) {
		Put16(to, value & 0xFFFF);
		Put16(to, value >> 16);
	}

	// A WAV file of one format, its samples as they are written, and a chunk
	// of an odd length before them, which is padded to an even one.
	std::string Wav(unsigned int format, unsigned int channels, unsigned int rate,
			unsigned int bits, const std::string& data, bool extensible = false) {
		std::string fmt;
		Put16(fmt, extensible ? 0xFFFE : format);
		Put16(fmt, channels);
		Put32(fmt, rate);
		Put32(fmt, rate * channels * bits / 8);
		Put16(fmt, channels * bits / 8);
		Put16(fmt, bits);
		if (extensible) {
			Put16(fmt, 22);
			Put16(fmt, bits);
			Put32(fmt, channels == 1 ? 4 : 3);
			Put16(fmt, format);
			fmt += std::string("\x00\x00\x00\x00\x10\x00\x80\x00\x00\xAA\x00\x38\x9B\x71", 14);
		}
		std::string body = "WAVE";
		body += "fmt ";
		Put32(body, (unsigned int)fmt.size());
		body += fmt;
		body += "LIST";
		Put32(body, 3);
		body += std::string("abc\0", 4);
		body += "data";
		Put32(body, (unsigned int)data.size());
		body += data;
		std::string wav = "RIFF";
		Put32(wav, (unsigned int)body.size());
		return wav + body;
	}

	SoundPcm::Pcm Decoded(const std::string& bytes) {
		SoundPcm::Pcm pcm;
		CHECK(SoundPcm::Decode((const unsigned char*)bytes.data(), bytes.size(), pcm));
		return pcm;
	}

	bool Decodes(const std::string& bytes) {
		SoundPcm::Pcm pcm;
		return SoundPcm::Decode((const unsigned char*)bytes.data(), bytes.size(), pcm);
	}
}

TEST_CASE("A sound is called by its name, or by its number where it has none") {
	CHECK(Label(0) == "None");
	CHECK(Label(242) == "Rune");
	CHECK(Label(7) == "Level up");
	CHECK(Label(4000) == "Sound 4000");
}

TEST_CASE("A filter keeps a game sound by number") {
	CHECK(Key(242) == "");
	CHECK(ByKey("") == 0);
	std::string game = ItemForge::TiersToJson({ TierWithSound(242) });
	CHECK(game.find("\"sound\":242") != std::string::npos);
	CHECK(SoundRead("242") == 242);
}

TEST_CASE("A sound a filter names that BH does not have is not read") {
	CHECK(SoundRead("\"Rune\"") == 0);
	// A file's number lasts only while BH runs, so a number is only ever read
	// as one of the game's.
	CHECK(SoundRead(std::to_string(FirstFile)) < FirstFile);
}

TEST_CASE("Only an .mp3 or a .wav by a name with no folder in it is a sound file") {
	CHECK(IsSoundFile("AlertSound1.mp3"));
	CHECK(IsSoundFile("Loud Ping.WAV"));
	CHECK_FALSE(IsSoundFile(".mp3"));
	CHECK_FALSE(IsSoundFile("song.ogg"));
	CHECK_FALSE(IsSoundFile("notes.txt"));
	CHECK_FALSE(IsSoundFile("deep/AlertSound1.mp3"));
	CHECK_FALSE(IsSoundFile("..\\AlertSound1.mp3"));
	CHECK_FALSE(IsSoundFile("C:AlertSound1.mp3"));
}

TEST_CASE("The folder's sound files are offered after the game's, by name") {
	Folder folder({ "zeta.wav", "Alpha.mp3", "readme.txt", "beta.MP3" });
	std::vector<Named> offered = Offered();
	REQUIRE(offered.size() >= 4);
	std::vector<std::string> labels;
	for (size_t i = offered.size() - 3; i < offered.size(); i++) {
		CHECK(offered[i].number >= FirstFile);
		CHECK(InFolder(offered[i].number));
		labels.push_back(offered[i].label);
	}
	CHECK(labels == std::vector<std::string>({ "Alpha", "beta", "zeta" }));
	CHECK(offered[offered.size() - 4].number < FirstFile);
}

TEST_CASE("Files numbered in their names are offered in the order of their numbers") {
	Folder folder({ "AlertSound10.mp3", "AlertSound2.mp3", "AlertSound1.mp3",
		"AlertSoundShChaos.mp3", "AlertSound16.mp3", "AlertSound3.mp3" });
	std::vector<Named> offered = Offered();
	REQUIRE(offered.size() >= 6);
	std::vector<std::string> labels;
	for (size_t i = offered.size() - 6; i < offered.size(); i++)
		labels.push_back(offered[i].label);
	CHECK(labels == std::vector<std::string>({ "AlertSound1", "AlertSound2", "AlertSound3",
		"AlertSound10", "AlertSound16", "AlertSoundShChaos" }));
}

TEST_CASE("Names are ordered by letter whatever its case, and by number") {
	CHECK(InNameOrder("AlertSound2", "AlertSound10"));
	CHECK_FALSE(InNameOrder("AlertSound10", "AlertSound2"));
	CHECK(InNameOrder("alpha", "Beta"));
	CHECK(InNameOrder("Ping", "Ping 2"));
	CHECK(InNameOrder("track 9b", "track 10a"));
	CHECK(InNameOrder("v1.2", "v1.10"));
	CHECK(InNameOrder("Sound9", "SoundA"));
	CHECK(InNameOrder("x99999999999999999999", "x100000000000000000000"));
	// Alike but for leading zeros or case, they are still put in one order.
	CHECK(InNameOrder("A01", "A1") != InNameOrder("A1", "A01"));
	CHECK(InNameOrder("ping", "Ping") != InNameOrder("Ping", "ping"));
	CHECK_FALSE(InNameOrder("Same", "Same"));
}

TEST_CASE("A file keeps its extension where another in the folder has its name") {
	Folder folder({ "Ping.mp3", "PING.wav", "Pong.mp3" });
	CHECK(Label(ByKey("sounds/Ping.mp3")) == "Ping.mp3");
	CHECK(Label(ByKey("sounds/PING.wav")) == "PING.wav");
	CHECK(Label(ByKey("sounds/Pong.mp3")) == "Pong");
}

TEST_CASE("A file keeps its number while BH runs, and is matched whatever its case") {
	unsigned int number;
	{
		Folder folder({ "Keeps.mp3" });
		number = ByKey("sounds/Keeps.mp3");
		CHECK(number >= FirstFile);
		CHECK(ByKey("SOUNDS/keeps.MP3") == number);
		CHECK(FileFor(number) == "Keeps.mp3");
		CHECK(Key(number) == "sounds/Keeps.mp3");
		CHECK(Label(number) == "Keeps");
		CHECK(InFolder(number));
	}
	// Taken out of the folder, it is still the file it was.
	CHECK_FALSE(InFolder(number));
	CHECK(ByKey("sounds/Keeps.mp3") == number);
	CHECK(Label(number) == "Keeps");
	for (const Named& named : Offered())
		CHECK(named.number != number);
}

TEST_CASE("Reading the folder again is a new revision") {
	unsigned int before = FolderRevision();
	Folder folder({ "Again.mp3" });
	CHECK(FolderRevision() != before);
}

TEST_CASE("A filter keeps a file by name, whether or not the folder holds it") {
	unsigned int missing = SoundRead("\"sounds/NotHere.mp3\"");
	REQUIRE(missing >= FirstFile);
	CHECK_FALSE(InFolder(missing));
	std::string written = ItemForge::TiersToJson({ TierWithSound(missing) });
	CHECK(written.find("\"sound\":\"sounds/NotHere.mp3\"") != std::string::npos);

	CHECK(SoundRead("\"sounds/\"") == 0);
	CHECK(SoundRead("\"sounds/NotHere.ogg\"") == 0);
	CHECK(SoundRead("\"sounds/deep/NotHere.mp3\"") == 0);
	CHECK(SoundRead("\"NotHere.mp3\"") == 0);
}

TEST_CASE("The frame an encoder writes to describe the rest is not heard") {
	// An ID3 tag, then MPEG-1 layer III frames, stereo at 44100 Hz and 128 kbps,
	// of 417 bytes and 1152 samples a channel each, all silent. The first is an
	// Info frame, its tag where a frame's main data starts: past the header and
	// the 32 bytes of side information.
	std::string tag = std::string("ID3\x03\x00\x00\x00\x00\x00\x14", 10) + std::string(20, '\0');
	std::string frame = std::string("\xFF\xFB\x90\x00", 4) + std::string(413, '\0');
	std::string info = frame;
	info.replace(4 + 32, 4, "Info");
	const size_t Frames = 20;
	std::string mp3 = tag + info;
	std::string plain = tag + frame;
	for (size_t i = 0; i < Frames; i++) {
		mp3 += frame;
		plain += frame;
	}

	SoundPcm::Pcm pcm = Decoded(mp3);
	CHECK(pcm.rate == 44100);
	CHECK(pcm.channels == 2);
	CHECK(pcm.samples.size() == Frames * 1152 * 2);
	CHECK(Decoded(plain).samples.size() == (Frames + 1) * 1152 * 2);
}

TEST_CASE("A WAV's samples are read as 16 bits whatever their width") {
	std::string data16;
	Put16(data16, 1000);
	Put16(data16, (unsigned int)(unsigned short)(short)-1000);
	SoundPcm::Pcm pcm = Decoded(Wav(1, 1, 22050, 16, data16));
	CHECK(pcm.rate == 22050);
	CHECK(pcm.channels == 1);
	CHECK(pcm.samples == std::vector<short>({ 1000, -1000 }));

	std::string data8 = std::string("\x80\xFF\x00", 3);
	CHECK(Decoded(Wav(1, 1, 8000, 8, data8)).samples == std::vector<short>({ 0, 127 << 8, -32768 }));

	// 24 and 32 bit keep their top 16 bits.
	std::string data24 = std::string("\x11\x34\x12\xFF\xCB\xED", 6);
	CHECK(Decoded(Wav(1, 1, 8000, 24, data24)).samples == std::vector<short>({ 0x1234, (short)0xEDCB }));
	std::string data32 = std::string("\x11\x22\x34\x12", 4);
	CHECK(Decoded(Wav(1, 1, 8000, 32, data32)).samples == std::vector<short>({ 0x1234 }));

	std::string floats;
	for (float value : { 0.5f, -1.0f, 2.0f }) {
		unsigned int bits;
		memcpy(&bits, &value, sizeof(bits));
		Put32(floats, bits);
	}
	CHECK(Decoded(Wav(3, 1, 8000, 32, floats)).samples == std::vector<short>({ 16383, -32767, 32767 }));
}

TEST_CASE("A WAV's format is read through its extensible header") {
	std::string data;
	Put16(data, 5);
	Put16(data, 6);
	SoundPcm::Pcm pcm = Decoded(Wav(1, 2, 44100, 16, data, true));
	CHECK(pcm.channels == 2);
	CHECK(pcm.samples == std::vector<short>({ 5, 6 }));
}

TEST_CASE("A WAV BH cannot play decodes as nothing") {
	std::string data(12, '\0');
	CHECK_FALSE(Decodes(Wav(2, 1, 8000, 4, data)));
	CHECK_FALSE(Decodes(Wav(1, 3, 8000, 16, data)));
	CHECK_FALSE(Decodes(Wav(3, 1, 8000, 64, data)));
	CHECK_FALSE(Decodes(Wav(1, 1, 8000, 16, "")));
	std::string whole = Wav(1, 1, 8000, 16, data);
	CHECK_FALSE(Decodes(whole.substr(0, 30)));
}

TEST_CASE("A sound longer than a drop sound's most is cut there") {
	unsigned int rate = 8000;
	std::string data((size_t)rate * (SoundPcm::MaxSeconds + 2) * 2, '\x01');
	SoundPcm::Pcm pcm = Decoded(Wav(1, 1, rate, 16, data));
	CHECK(pcm.samples.size() == (size_t)rate * SoundPcm::MaxSeconds);
}

TEST_CASE("What is not MP3 audio decodes as nothing") {
	SoundPcm::Pcm pcm;
	const unsigned char noise[] = "not a sound at all, only some text";
	CHECK_FALSE(SoundPcm::Decode(noise, sizeof(noise), pcm));
	CHECK(pcm.samples.empty());
	CHECK_FALSE(SoundPcm::Decode(noise, 0, pcm));
}

TEST_CASE("A sound is made as loud as the percentage asked") {
	std::vector<short> from = { 0, 1000, -1000, 32767, -32768 };
	std::vector<short> to;
	SoundPcm::Scale(from, 100, to);
	CHECK(to == from);
	SoundPcm::Scale(from, 50, to);
	CHECK(to == std::vector<short>({ 0, 500, -500, 16383, -16384 }));
	SoundPcm::Scale(from, 0, to);
	CHECK(to == std::vector<short>(5, 0));
	SoundPcm::Scale(from, 250, to);
	CHECK(to == from);
}

TEST_CASE("No sound is offered twice, and none of them is no sound") {
	std::set<unsigned int> numbers;
	std::set<std::string> labels;
	for (const Named& named : Offered()) {
		CHECK(named.number != 0);
		CHECK(numbers.insert(named.number).second);
		CHECK(labels.insert(named.label).second);
	}
	CHECK(numbers.size() > 10);
}

TEST_CASE("A drop's sound is made once its burst has had time to arrive") {
	Burst burst;
	CHECK(burst.Take(1000) == 0);

	burst.Offer(242, 3, 1000);
	CHECK(burst.Take(1000) == 0);
	CHECK(burst.Take(1000 + BurstMs - 1) == 0);
	CHECK(burst.Take(1000 + BurstMs) == 242);
	// And once only.
	CHECK(burst.Take(1000 + BurstMs + 500) == 0);
}

TEST_CASE("Of a burst of drops, the best ranked is the one heard") {
	Burst burst;
	burst.Offer(221, 5, 1000);
	burst.Offer(242, 0, 1010);
	burst.Offer(217, 2, 1020);
	// The first of two that tie.
	burst.Offer(241, 0, 1030);
	CHECK(burst.Take(1000 + BurstMs) == 242);

	// The burst is timed from its first drop, not its last.
	burst.Offer(221, 5, 2000);
	burst.Offer(217, 2, 2000 + BurstMs - 1);
	CHECK(burst.Take(2000 + BurstMs) == 217);
}

TEST_CASE("No sound is no offer, and the next burst starts afresh") {
	Burst burst;
	burst.Offer(0, 0, 1000);
	CHECK(burst.Take(5000) == 0);

	burst.Offer(221, 5, 6000);
	CHECK(burst.Take(6000 + BurstMs) == 221);
	burst.Offer(217, 9, 7000);
	CHECK(burst.Take(7000 + BurstMs) == 217);
}

TEST_CASE("A burst is timed rightly across the clock wrapping round") {
	Burst burst;
	unsigned long nearly = 0xFFFFFFFFul - 10;
	burst.Offer(242, 0, nearly);
	CHECK(burst.Take(nearly + 5) == 0);
	CHECK(burst.Take(nearly + BurstMs) == 242);
}

TEST_CASE("A rule's sound is heard only where the rule pings") {
	ItemForge::Look look;
	look.marker.icon = MapIcon::Square;
	look.sound = 242;
	look.pingLevel = 4;

	Action action = ItemForge::ActionFor(look);
	action.soundRank = 2;
	CHECK(action.sound == 242);

	ItemForge::Verdict verdict;
	verdict.claimed = true;
	verdict.look = look;

	RuleMatch heard = ItemForge::MatchFor(verdict, &action, 4);
	CHECK(heard.sound == 242);
	CHECK(heard.soundRank == 2);

	// Above the ping level in force it is neither shown nor heard.
	CHECK(ItemForge::MatchFor(verdict, &action, 3).sound == 0);

	verdict.hide = true;
	CHECK(ItemForge::MatchFor(verdict, &action, 4).sound == 0);
}

TEST_CASE("A rule ranks by the place of its tier, and after every tier with none") {
	ItemForge::Filter filter = ItemForge::Defaults();
	ItemForge::Group group;
	ItemForge::Rule third, none;
	third.condition = "rin";
	third.tier = "T3";
	third.sets = ItemForge::Sound;
	third.look.sound = 241;
	none.condition = "amu";
	none.look.sound = 205;
	none.look.marker.icon = MapIcon::Square;
	group.rules.push_back(third);
	group.rules.push_back(none);
	filter.groups.push_back(group);

	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	ItemForge::Matcher matcher(filter, settings);

	// With stats and a base to be asked about, which the name parts ask.
	struct NoStats : StatSource {
		std::vector<StatEntry> none;
		int Stat(unsigned int stat, unsigned int sub) const override { return 0; }
		const std::vector<StatEntry>& Stats() const override { return none; }
	} stats;
	ItemAttributes attrs = {};
	ItemFacts item = {};
	item.attrs = &attrs;
	item.stats = &stats;
	FilterContext context = {};
	RuleMatch match;
	ItemForge::Verdict verdict;

	item.code[0] = 'r'; item.code[1] = 'i'; item.code[2] = 'n';
	REQUIRE(matcher.Judge(item, context, 9, match, verdict));
	CHECK(match.sound == 241);
	CHECK(match.soundRank == 2);

	item.code[0] = 'a'; item.code[1] = 'm'; item.code[2] = 'u';
	REQUIRE(matcher.Judge(item, context, 9, match, verdict));
	CHECK(match.sound == 205);
	CHECK(match.soundRank == 6);
}
