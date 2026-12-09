#pragma once
#include <string>
#include <vector>
#include "SharedList.h"
#include "ShrineKind.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"

// How shrines are marked on the automap. None is until its kind is given a
// marker, and a kind has at most one.
//
// Pure, so it can be tested without the game.
namespace ShrineMarks {
	// The setting no shrine's marker is drawn without.
	const char* const CustomizeSetting = "Customize Shrines";

	struct Named {
		const char* key;		// as the file writes it
		const char* label;		// as the game names it in English, without "Shrine"
		const char* help;		// what it does, as a sentence
	};
	const Named& NameOf(ShrineKind::Kind kind);

	// What a kind's marker is drawn as when it is given one. The shape says what
	// sort of shrine it is and the colour which: a plus refills, a diamond is a
	// boost that wears off, a star is a boost worth a detour, a circle does one
	// thing once, and a triangle hurts.
	MapIconStyle StartingStyle(ShrineKind::Kind kind);

	// The marker of one kind of shrine.
	struct Mark {
		unsigned int kind;		// a ShrineKind::Kind
		MapIconStyle style;

		Mark() : kind(ShrineKind::Refilling), style(StartingStyle(ShrineKind::Refilling)) {};
		explicit Mark(ShrineKind::Kind kind) : kind(kind), style(StartingStyle(kind)) {};

		bool operator==(const Mark& other) const {
			return kind == other.kind && style == other.style;
		};
		bool operator!=(const Mark& other) const { return !(*this == other); };

		// A mark has only the one form.
		void Normalize() {};
	};

	// Where the kind's mark is in a list, or -1 where it has none.
	int Find(const std::vector<Mark>& marks, unsigned int kind);

	// Gives the kind a mark, as it starts, where it has none, keeping the list in
	// ShrineKind order. Answers where its mark is.
	unsigned int Add(std::vector<Mark>& marks, ShrineKind::Kind kind);

	// The kinds with no mark, in ShrineKind order.
	std::vector<ShrineKind::Kind> Unmarked(const std::vector<Mark>& marks);

	// The marks as the text of a JSON object, and back. It holds the kinds that are
	// marked, each with the whole of its style:
	//
	//   { "skill": { "icon": "star", "size": 3, "fill": "0x6F", "border": "none",
	//                "borderWidth": 1, "line": false, "lineColor": "0x6F" } }
	//
	// An opacity is written only where it is not full. Reading gives the marks in
	// ShrineKind order whatever order the text has them in. A part of a style that
	// is missing or cannot be read is as the kind starts, and a key that is no kind
	// is passed over. It answers false for text that is not an object, leaving
	// nothing marked.
	std::string ToJson(const std::vector<Mark>& marks);
	bool FromJson(const std::string& text, std::vector<Mark>& marks);

	typedef SharedList<Mark> MarkList;
}
