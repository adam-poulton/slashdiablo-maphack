#pragma once
#include <algorithm>
#include <vector>
#include "../../Drawing/Layout/Columns.h"
#include "../../Drawing/Layout/Flexhook.h"

// The rows of a Forge editor that hold two fields each, which share two columns:
// the second field of every row starts under the one above it. In an editor
// without the room for both columns every row lays its fields one under the
// other, and none of them side by side.
class FieldPairs {
	private:
		struct Field {
			Drawing::Flexhook* row;
			Drawing::Flexhook* field;
		};
		std::vector<Field> fields;		// a row's first, then its second

	public:
		// Between the two columns, which is also what keeps anything else laid
		// to them apart.
		static int Gap() { return Drawing::Tokens::Space::XL; };

		// Makes a row one that holds two fields, each line of it as tall as said.
		static void MakePair(Drawing::Flexhook* row, int lineHeight) {
			row->SetWrap(true, lineHeight);
			row->SetGap(Gap());
		};

		void Add(Drawing::Flexhook* row, Drawing::Flexhook* field) { fields.push_back({ row, field }); };

		// Lays the second column to start where something else's does, or every
		// field under the one before it where that is 0.
		void AlignTo(unsigned int width, unsigned int second) {
			typedef Drawing::Flexhook::Rule Rule;
			for (size_t i = 0; i < fields.size(); i++) {
				Rule rule = second == 0 ? Rule::Fixed((int)width) :
					i % 2 == 0 ? Rule::Fixed((int)second - Gap()) : Rule::Grow();
				fields[i].row->SetRule(fields[i].field, rule.Aligned(Drawing::Flex::AlignStart));
			}
		};

		// Shares a width among the fields, the second column at least as wide as
		// is said, and answers with the columns, for whatever else is laid to
		// them.
		Drawing::Columns::Pair Share(unsigned int width, unsigned int secondLeast = 0) {
			typedef Drawing::Flexhook::Rule Rule;
			int needs[2] = { 0, (int)secondLeast };
			for (size_t i = 0; i < fields.size(); i++)
				needs[i % 2] = (std::max)(needs[i % 2], (int)fields[i].field->GetNaturalXSize());
			const Drawing::Columns::Pair pair =
				Drawing::Columns::Fields((int)width, Gap(), needs[0], needs[1]);
			for (size_t i = 0; i < fields.size(); i++) {
				Rule rule = pair.second == 0 || i % 2 == 0 ? Rule::Fixed(pair.first) :
					Rule::Grow(1, needs[1]);
				fields[i].row->SetRule(fields[i].field, rule.Aligned(Drawing::Flex::AlignStart));
			}
			return pair;
		};
};
