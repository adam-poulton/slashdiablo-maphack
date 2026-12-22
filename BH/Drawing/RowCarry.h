#pragma once
#include <algorithm>
#include <cstdlib>
#include "Hook.h"
#include "Atoms/Boxhook/Boxhook.h"
#include "Atoms/Framehook/Framehook.h"
#include "Atoms/Icons/Icons.h"
#include "Motion/Motion.h"
#include "Tokens/Tokens.h"

namespace Drawing {
	// What a row that can be held and carried to another place looks and feels
	// like, shared by every list that has them: a handle ahead of it, which says it
	// can be held, or a lock in its place on one that is to stay as it is, and while
	// one is carried, the row left where it was as a placeholder, a copy of it in the
	// mouse's hand that the list is seen through, and a line where it would land.
	namespace RowCarry {
		// The handle is kept off the near edge of a selected row.
		const unsigned int HandleInset = 2;
		const unsigned int HandleSize = 8;

		// How far the mouse moves with a row held before it is carried rather
		// than clicked, how far off a list's ends it can be and still be over it,
		// in rows, and how long a list being carried past its end takes over each
		// row it scrolls.
		const int Threshold = 4;
		const int Reach = 2;
		const unsigned long long ScrollMs = 80;

		const unsigned int LandingHeight = 2;

		inline bool HasMoved(int x, int y, int fromX, int fromY) {
			return std::abs(x - fromX) >= Threshold || std::abs(y - fromY) >= Threshold;
		}

		inline void DrawHandle(unsigned int x, unsigned int rowY, unsigned int rowHeight, int color) {
			Icons::Draw(Icons::Handle, x + HandleInset, rowY + (rowHeight - HandleSize) / 2,
				HandleSize, color);
		}

		inline void DrawLock(unsigned int x, unsigned int rowY, unsigned int rowHeight, int color) {
			Icons::Draw(Icons::Lock, x + HandleInset, rowY + (rowHeight - HandleSize) / 2,
				HandleSize, color);
		}

		// Behind the row that is being carried, where it still stands.
		inline void DrawPlaceholder(unsigned int x, unsigned int y, unsigned int width,
				unsigned int rowHeight) {
			Boxhook::Draw(x, y, width, rowHeight, Tokens::Fill::Raised, BTNormal);
		}

		// The copy of a row that is carried. Over a list that would take the row it
		// is as wide as that list's rows and in line with them, moving only up and
		// down. Over anywhere else it is as wide as what is on it and under the
		// mouse. It slides between the two, and starts out as the row it was.
		class Copy {
			private:
				Tween left, width;
				const void* over;
				bool sent;		// somewhere, since it was picked up

			public:
				struct Place {
					int x, y;
					unsigned int width;
				};

				Copy() : over(NULL), sent(false) {};

				void PickUp(int x, unsigned int rowWidth) {
					left.Jump(x);
					width.Jump((int)rowWidth);
					sent = false;
				}

				// Where it is this frame. The list is the one it is over, or NULL,
				// and the place is its rows' or the copy's own to match.
				Place Toward(const void* list, const Place& place) {
					const bool turns = !sent || list != over;
					over = list;
					sent = true;
					const int x = turns ? left.Toward(place.x) : left.Follow(place.x);
					const int across = turns ? width.Toward((int)place.width) : width.Follow((int)place.width);
					return { x, place.y, (unsigned int)across };
				}
		};

		// The fill and the edge of the copy. Whoever carries the row draws what is on
		// it over this, with the landing between the two so that it is never hidden.
		inline void DrawCopy(const Copy::Place& at, unsigned int rowHeight) {
			Boxhook::Draw(at.x, at.y, at.width, rowHeight, Tokens::Fill::Band, BTOneFourth);
			Framehook::DrawEdge(at.x, at.y, at.width, rowHeight, Tokens::Fill::Mark);
		}

		// So far from the mouse, and never off the near edges of the screen.
		inline Copy::Place InHand(int grabX, int grabY, unsigned int width) {
			return { (std::max)(0, (int)Hook::GetMouseX() - grabX),
				(std::max)(0, (int)Hook::GetMouseY() - grabY), width };
		}

		// How far along the copy the mouse holds it, for a row taken hold of so far
		// along: past its end, it is held by its end.
		inline int GrabAlong(int x, unsigned int width) {
			return (std::max)(0, (std::min)(x, (int)width - 1));
		}

		// Between two rows, with y where one ends and the next starts.
		inline void DrawLanding(unsigned int x, unsigned int y, unsigned int width) {
			Boxhook::Draw(x, y - LandingHeight / 2, width, LandingHeight, Tokens::Fill::Accent, BTNormal);
		}
	}
}
