#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace Drawing {
namespace Sprite {
	// The parts a unit is drawn from, in the order the game numbers them.
	const unsigned int ComponentCount = 16;
	const char* const ComponentNames[ComponentCount] = {
		"HD", "TR", "LG", "RA", "LA", "RH", "LH", "SH",
		"S1", "S2", "S3", "S4", "S5", "S6", "S7", "S8"
	};

	struct CofLayer {
		unsigned int component;
		bool blended;				// drawn in drawMode in place of the plain one
		unsigned int drawMode;
		std::string weaponClass;	// names the layer's .dcc, with its component
	};

	// A .cof: which parts make up one animation of a unit, and which is drawn
	// over which in each frame of each facing.
	struct Cof {
		unsigned int frames;		// to a facing
		unsigned int directions;
		unsigned int speed;			// 256ths of a frame, 25 times a second
		std::vector<CofLayer> layers;
		std::vector<uint8_t> order;	// components, back to front, a frame after a frame

		Cof() : frames(0), directions(0), speed(0) {};

		// The layers of one frame of one facing, back to front, as indices into
		// layers.
		std::vector<unsigned int> DrawOrder(unsigned int direction, unsigned int frame) const {
			std::vector<unsigned int> drawn;
			const size_t first = ((size_t)direction * frames + frame) * layers.size();
			for (size_t i = 0; i < layers.size(); i++) {
				for (unsigned int layer = 0; layer < layers.size(); layer++) {
					if (layers[layer].component == order[first + i]) {
						drawn.push_back(layer);
						break;
					}
				}
			}
			return drawn;
		};
	};

	// False for a file that is cut short or names a part there is none of.
	inline bool ParseCof(const uint8_t* file, size_t size, Cof& out) {
		const size_t headerSize = 28, layerSize = 9, speedAt = 24;
		out = Cof();
		if (!file || size < headerSize)
			return false;
		const size_t layers = file[0], frames = file[1], directions = file[2];
		const size_t orderAt = headerSize + layers * layerSize + frames;
		const size_t orderSize = layers * frames * directions;
		if (layers == 0 || frames == 0 || directions == 0 || size < orderAt + orderSize)
			return false;

		uint32_t speed;
		memcpy(&speed, file + speedAt, sizeof(speed));
		out.frames = (unsigned int)frames;
		out.directions = (unsigned int)directions;
		out.speed = speed;
		for (size_t i = 0; i < layers; i++) {
			const uint8_t* at = file + headerSize + i * layerSize;
			if (at[0] >= ComponentCount)
				return false;
			CofLayer layer;
			layer.component = at[0];
			layer.blended = at[3] != 0;
			layer.drawMode = at[4];
			layer.weaponClass.assign((const char*)at + 5, strnlen((const char*)at + 5, 3));
			out.layers.push_back(layer);
		}
		out.order.assign(file + orderAt, file + orderAt + orderSize);
		return true;
	}
}
}
