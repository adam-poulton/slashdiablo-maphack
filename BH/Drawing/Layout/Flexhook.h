#pragma once
#include <vector>
#include "../Hook.h"
#include "FlexSolver.h"

namespace Drawing {
	class Flexhook;

	// The group a container's children are built into, which puts them where
	// the container is and shows them only while it is shown. A group of its own
	// rather than the container itself, because a Hook and a HookGroup both
	// answer to GetX and GetY and a class that is both cannot say which of the
	// two a caller meant.
	class FlexContent : public HookGroup {
		private:
			Flexhook* box;
		public:
			FlexContent(Flexhook* owner) : box(owner) {};

			unsigned int GetX();
			unsigned int GetY();
			unsigned int GetXSize();
			unsigned int GetYSize();
			bool IsActive();
			bool IsEnabled();
			HookVisibility GetVisibility();
			bool IsCoveredAt(unsigned int x, unsigned int y);
			HookGroup* GetWindow();
	};

	// A container that lays its children out: side by side as a row, one under
	// another as a column, or all in the same place as a stack. Each child says
	// how it shares the room, and the container works out where each goes from
	// the room it is itself given, so a panel built from containers follows its
	// window's size without any arithmetic of its own.
	//
	// A child is a hook built into GetContent() and then handed to Add(), in the
	// order it is to be laid. A container is a hook too, so containers nest: a
	// form is a column of rows. A child that is put away with SetActive(false)
	// takes no room, and the rest close up over it.
	//
	// The children are placed again every frame, on the draw thread, which is
	// the one allowed to measure text. Nothing has to say that a label changed
	// or a child was hidden: the next frame is laid out to it.
	//
	// The container owns its children and destroys them with itself.
	class Flexhook : public Hook {
		public:
			enum Direction { Row, Column, Stack };

			// How one child shares the room along the container's direction,
			// and where it sits across it.
			struct Rule {
				int basis;		// the size it would like, -1 for its own, or AsItIs
				int grow;		// its share of room left over
				int shrink;		// its share of room that is missing
				int least;		// the least it is given, or -1 for its own
				int most;		// the most, or -1 for no limit
				int align;		// a Flex::Align, or -1 for the container's

				Rule() : basis(-1), grow(0), shrink(0), least(-1), most(-1), align(-1) {};

				// A basis that is whatever size the child is at now, for a
				// control its owner sizes: a dropdown made as wide as its
				// options and kept there.
				enum { AsItIs = -2 };
				static Rule Kept() { Rule rule; rule.basis = AsItIs; return rule; };

				// As long as it is told, whatever room there is.
				static Rule Fixed(int size) { Rule rule; rule.basis = size; return rule; };

				// Whatever room is left, shared by weight with the others that
				// grow, and never less than its least.
				static Rule Grow(int weight = 1, int least = 0) {
					Rule rule;
					rule.basis = 0;
					rule.grow = weight;
					rule.least = least;
					return rule;
				};

				Rule Aligned(Flex::Align across) const { Rule rule = *this; rule.align = across; return rule; };
				Rule AtMost(int size) const { Rule rule = *this; rule.most = size; return rule; };
			};

		private:
			// A child, or clear space where the hook is NULL.
			struct Child {
				Hook* hook;
				Rule rule;
			};

			Direction direction;
			FlexContent* content;
			std::vector<Child> children;
			unsigned int xSize, ySize;
			bool sized;		// whether anything has said how big the container is
			int gap;
			int padLeft, padTop, padRight, padBottom;
			Flex::Align align;
			Flex::Justify justify;
			int surfaceFill, surfaceEdge;	// palette colours, or -1 for none
			int textLine;					// the least a row's line of text is below its top
			bool wraps;						// a row whose children go on to further lines
			int lineLeast;					// the least such a line is tall

			// The children laid on one line of a row, with what the solver is
			// given for each.
			struct Line {
				std::vector<const Child*> laid;
				std::vector<Flex::Item> items;
			};

			bool Lays(const Child& child) const;

			// What a child measures along an axis, and the least it can be drawn
			// at. Measuring a container measures all that is in it, so neither is
			// asked for where a rule has no use for the answer.
			int NaturalOf(const Child& child, bool wide) const;
			int LeastOf(const Child& child, bool wide) const;

			Flex::Item ItemFor(const Child& child, bool wide) const;
			Flex::Item TallItem(const Child& child, int inside) const;
			Flex::Span AcrossFor(const Child& child, bool wide, int room) const;
			Flex::Align AlignOf(const Child& child) const;

			// The line of text a row's children share, as far down the row as the
			// deepest of their own.
			int TextLine() const;
			int TextLine(const Line& line) const;

			// A row's children as the lines they are laid on in a width: all on
			// one, unless the row wraps. How tall a line then is, with each child
			// as wide as it was given.
			std::vector<Line> Lines(int inside) const;
			int LineHeight(const Line& line, const std::vector<Flex::Span>& spans) const;

			// What the children come to along one axis and across the other, at
			// their own sizes or at their least, without the padding.
			unsigned int Along(bool wide, bool least) const;
			unsigned int Over(bool wide, bool least) const;
			unsigned int Extent(bool wide, bool least);

			void Arrange();

		public:
			Flexhook(HookGroup* group, Direction direction);
			~Flexhook();

			HookGroup* GetContent() { return content; };

			// Lays a child next, and hands it back.
			template <class Control> Control* Add(Control* child, Rule rule = Rule()) {
				AddChild(child, rule);
				return child;
			};
			void AddChild(Hook* child, Rule rule);

			// Changes how a child already laid shares the room: for a pane whose
			// width follows what it holds.
			void SetRule(Hook* child, Rule rule);

			// Clear space: so many pixels, and a share of whatever is left over.
			// With a share it pushes what follows it to the far end.
			void AddSpace(int size, int grow = 0);

			// A line between what was laid before it and what is laid after:
			// down a row, or across a column, as long as the container is across.
			// Two panes with one between them are a split.
			void AddDivider();

			// Draws the container as a surface of its own behind its children: a
			// fill, and an edge round it where one is given. A card is a
			// container on the raised tone with padding.
			void SetSurface(int fill, int edge = -1) { Lock(); surfaceFill = fill; surfaceEdge = edge; Unlock(); };

			// Destroys every child.
			void Clear();

			void SetGap(int between) { Lock(); gap = between; Unlock(); };
			void SetPadding(int left, int top, int right, int bottom);
			void SetPadding(int all) { SetPadding(all, all, all, all); };
			void SetAlign(Flex::Align across) { Lock(); align = across; Unlock(); };
			void SetJustify(Flex::Justify along) { Lock(); justify = along; Unlock(); };

			// How far below a row's top its line of text is put, where nothing on
			// the row needs it lower. For rows that have to share a line with
			// rows something else lays out.
			void SetTextLine(int down) { Lock(); textLine = down; Unlock(); };

			// Makes a row one whose children go on to a further line where they
			// do not all fit on one, each line at least as tall as is said. Such
			// a row is as tall as its lines come to in the width it has, which
			// GetHeightFor() answers, so whoever lays it out gives it that
			// height. Every line shares the row's rule for its own line of text.
			void SetWrap(bool wrap, int lineHeight = 0) { Lock(); wraps = wrap; lineLeast = lineHeight; Unlock(); };

			// The room the container has been given, or what its children come
			// to where nothing has given it any.
			unsigned int GetXSize();
			unsigned int GetYSize();

			unsigned int GetNaturalXSize() { return Extent(true, false); };
			unsigned int GetNaturalYSize() { return Extent(false, false); };
			unsigned int GetMinXSize() { return Extent(true, true); };
			unsigned int GetMinYSize() { return Extent(false, true); };
			unsigned int GetHeightFor(unsigned int width);
			void Resize(unsigned int width, unsigned int height);

			// Places the children now, and has each of them place its own. The
			// container does this for itself as it draws; this is for a panel
			// that has to know where a child went before then. Measures text, so
			// from the draw thread.
			void LayOut();

			// A column shows each child as far as it is whole, and anything else
			// is shown as one.
			void ShowTo(int height);

			void OnDraw();
	};
};
