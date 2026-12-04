#pragma once

#include "../../Hook.h"

namespace Drawing {
	class Framehook : public Hook {
		private:
			unsigned int color;//Color of the frame hook 0-255.
			unsigned int xSize, ySize;//Size of the frame hook.
			BoxTrans transparency;//Type of transparency.

		public:
			//Framehook Initaliztors, one for basic hooks and one for groups.
			Framehook(HookVisibility visiblity, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize);
			Framehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize);

			//Returns the color of the frame hook.
			unsigned int GetColor();

			//Sets the color of the frame hook.
			void SetColor(unsigned int newColor);


			//Get the size of the frame hook.
			unsigned int GetXSize();

			//Set the size of the x hook.
			void SetXSize(unsigned int newX);


			//Get the height of the frame hook.
			unsigned int GetYSize();

			//Set the height of the frame hook.
			void SetYSize(unsigned int newY);


			//Returns the type of transparency used.
			BoxTrans GetTransparency();

			//Set the frame transparency.
			void SetTransparency(BoxTrans trans);

			// The edge of a rectangle: its outermost pixels, one pixel wide, in a
			// colour of the palette. The same on every screen, and drawn from
			// nothing the game has to have loaded. No pixel is drawn twice, so a
			// see-through edge is as see-through at its corners.
			static void DrawEdge(unsigned int x, unsigned int y, unsigned int xSize,
				unsigned int ySize, int color = Tokens::Fill::Edge, BoxTrans trans = BTNormal);

			//Draw the text.
			void OnDraw();

			//Checks if we've been clicked on and calls the handler if so.
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);

			//Checks if we've been clicked on and calls the handler if so.
			bool OnRightClick(bool up, unsigned int x, unsigned int y);

			//Static Draw Function
			static bool Draw(unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize, unsigned int color, BoxTrans trans);
	};
};