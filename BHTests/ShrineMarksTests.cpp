#include "doctest.h"
#include <set>
#include <string>
#include <vector>
#include "Modules/Maphack/ShrineMarks.h"

/*
 * How shrines are marked on the map: no kind until it is given a marker, each kind
 * once, and how the markers are kept in the Forge's file.
 */

using namespace ShrineMarks;

namespace {

std::vector<unsigned int> KindsOf(const std::vector<Mark>& marks) {
	std::vector<unsigned int> kinds;
	for (const Mark& mark : marks)
		kinds.push_back(mark.kind);
	return kinds;
}

}  // namespace

TEST_CASE("Every kind of shrine has a key and a name of its own, and a marker that draws") {
	std::set<std::string> keys, labels;
	for (int kind = 0; kind < ShrineKind::KindCount; kind++) {
		const Named& named = NameOf((ShrineKind::Kind)kind);
		CAPTURE(named.label);
		CHECK(keys.insert(named.key).second);
		CHECK(labels.insert(named.label).second);
		CHECK_FALSE(std::string(named.help).empty());
		CHECK(StartingStyle((ShrineKind::Kind)kind).Draws());
	}
}

TEST_CASE("No two kinds start as the same marker") {
	for (int a = 0; a < ShrineKind::KindCount; a++)
		for (int b = a + 1; b < ShrineKind::KindCount; b++)
			CHECK(StartingStyle((ShrineKind::Kind)a) != StartingStyle((ShrineKind::Kind)b));
}

TEST_CASE("Nothing is marked until a kind is added, and every kind can be") {
	std::vector<Mark> marks;
	CHECK(Find(marks, ShrineKind::Skill) == -1);
	CHECK(Unmarked(marks).size() == (size_t)ShrineKind::KindCount);
	CHECK(ToJson(marks) == "{}");
}

TEST_CASE("A kind is added as it starts, in ShrineKind order whatever order they are added in") {
	std::vector<Mark> marks;
	CHECK(Add(marks, ShrineKind::Experience) == 0);
	CHECK(Add(marks, ShrineKind::Poison) == 1);
	CHECK(Add(marks, ShrineKind::Skill) == 0);
	CHECK(Add(marks, ShrineKind::Gem) == 2);
	CHECK(KindsOf(marks) == std::vector<unsigned int>{ ShrineKind::Skill,
		ShrineKind::Experience, ShrineKind::Gem, ShrineKind::Poison });
	CHECK(marks[0] == Mark(ShrineKind::Skill));
	CHECK(marks[0].style == StartingStyle(ShrineKind::Skill));
	CHECK(Find(marks, ShrineKind::Gem) == 2);
	CHECK(Find(marks, ShrineKind::Mana) == -1);
}

TEST_CASE("A kind is added once: adding it again leaves its marker as it was restyled") {
	std::vector<Mark> marks;
	Add(marks, ShrineKind::Skill);
	Add(marks, ShrineKind::Experience);
	marks[0].style.size = 5;
	marks[0].style.line = true;
	const std::vector<Mark> before = marks;
	CHECK(Add(marks, ShrineKind::Skill) == 0);
	CHECK(marks == before);
}

TEST_CASE("Only the kinds with no marker are offered") {
	std::vector<Mark> marks;
	Add(marks, ShrineKind::Refilling);
	Add(marks, ShrineKind::Poison);
	const std::vector<ShrineKind::Kind> offered = Unmarked(marks);
	CHECK(offered.size() == (size_t)ShrineKind::KindCount - 2);
	CHECK(offered.front() == ShrineKind::Health);
	CHECK(offered.back() == ShrineKind::Exploding);

	for (int kind = 0; kind < ShrineKind::KindCount; kind++)
		Add(marks, (ShrineKind::Kind)kind);
	CHECK(marks.size() == (size_t)ShrineKind::KindCount);
	CHECK(Unmarked(marks).empty());
}

TEST_CASE("The markers come back from the file as they went into it") {
	std::vector<Mark> marks;
	Add(marks, ShrineKind::Skill);
	Add(marks, ShrineKind::Experience);
	Add(marks, ShrineKind::Fire);
	Mark& skill = marks[0];
	skill.style.icon = MapIcon::Circle;
	skill.style.size = 6;
	skill.style.fillColor = MapIcon::NoColor;
	skill.style.borderColor = 0x97;
	skill.style.borderOpacity = 50;
	skill.style.borderWidth = 2;
	skill.style.line = true;
	skill.style.lineColor = 0x20;
	skill.style.lineOpacity = 40;
	marks[2].style.fillOpacity = 75;

	std::vector<Mark> read;
	REQUIRE(FromJson(ToJson(marks), read));
	CHECK(read == marks);
}

TEST_CASE("A kind in the file with nothing said of it is marked as it starts") {
	std::vector<Mark> read;
	REQUIRE(FromJson(R"({ "gem": {} })", read));
	REQUIRE(read.size() == 1);
	CHECK(read[0] == Mark(ShrineKind::Gem));
}

TEST_CASE("A part of a style the file leaves out or gets wrong is as the kind starts") {
	std::vector<Mark> read;
	REQUIRE(FromJson(R"({ "skill": { "size": 5, "icon": "no such icon", "line": "yes" } })", read));
	REQUIRE(read.size() == 1);
	MapIconStyle expected = StartingStyle(ShrineKind::Skill);
	expected.size = 5;
	CHECK(read[0].style == expected);
}

TEST_CASE("The file's kinds are read in ShrineKind order, each once, and a key that is no kind is passed over") {
	std::vector<Mark> read;
	REQUIRE(FromJson(R"({ "poison": {}, "enirhs": {}, "skill": { "size": 2 }, "refilling": 4,
		"skill": { "size": 6 } })", read));
	CHECK(KindsOf(read) == std::vector<unsigned int>{ ShrineKind::Skill, ShrineKind::Poison });
}

TEST_CASE("Text that is not an object marks nothing") {
	std::vector<Mark> read;
	Add(read, ShrineKind::Skill);
	CHECK_FALSE(FromJson("[]", read));
	CHECK(read.empty());
	Add(read, ShrineKind::Skill);
	CHECK_FALSE(FromJson("{ \"skill\": ", read));
	CHECK(read.empty());
}

TEST_CASE("The list held for the map and the window moves on only when a marker changes") {
	MarkList list;
	CHECK(list.Get().empty());
	const unsigned int first = list.Revision();

	std::vector<Mark> marks;
	Add(marks, ShrineKind::Experience);
	list.Set(marks);
	CHECK(list.Revision() != first);
	const unsigned int second = list.Revision();
	list.Set(marks);
	CHECK(list.Revision() == second);

	CHECK(list.SetJson(R"({ "experience": { "size": 6 } })"));
	CHECK(list.Revision() != second);
	REQUIRE(list.Get().size() == 1);
	CHECK(list.Get()[0].style.size == 6);
	CHECK_FALSE(list.SetJson("nonsense"));
	CHECK(list.Get().size() == 1);
}
