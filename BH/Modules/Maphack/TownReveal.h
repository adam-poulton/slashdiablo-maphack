#pragma once

// How the game's own reveal of a town leaves the automap.
//
// D2Common has the client reveal a town on the automap as the town is made, one
// room at a time (D2Common 0xCD10 calling D2Client 0x62AA0). For each room the
// client brings in the town's automap layer, reveals the room, and puts back the
// layer it had before. On arriving in another act the layer before is the old
// act's, so every room of the town costs two changes of layer, each of them a
// write of one layer to the character's map file and a read of the other.
//
// With the patch in, the layer is changed for the first room and left where it
// is. The game loop then puts the automap on the layer of the level the player
// is in, which is where the game would have it. The automap ends up the same
// either way, so the patch has no setting.
namespace TownReveal {
	void Install();
	void Unload();

	// On the game loop, before anything else works on the automap.
	void OnLoop();
}
