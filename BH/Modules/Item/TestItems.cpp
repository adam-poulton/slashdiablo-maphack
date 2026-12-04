#include "TestItems.h"

namespace TestItems {
	namespace {
		const std::vector<Group> Groups = {
			{ "Runes", {
				{ "Zod Rune", "r33" },
				{ "Cham Rune", "r32" },
				{ "Jah Rune", "r31" },
				{ "Ber Rune", "r30" },
				{ "Sur Rune", "r29" },
				{ "Lo Rune", "r28" },
				{ "Ohm Rune", "r27" },
				{ "Vex Rune", "r26" },
				{ "Gul Rune", "r25" },
				{ "Ist Rune", "r24" },
				{ "Mal Rune", "r23" },
				{ "Um Rune", "r22" },
				{ "Pul Rune", "r21" },
				{ "Lem Rune", "r20" },
			} },
			{ "Uniques and sets", {
				{ "Griffon's Eye", "ci3 UNI !ID" },
				{ "Death's Fathom", "obf UNI !ID" },
				{ "Death's Web", "7gw UNI !ID" },
				{ "Eth Tomb Reaver", "7pa UNI !ID ETH" },
				{ "Eth Death Cleaver", "7wa UNI !ID ETH" },
				{ "Crown of Ages", "urn UNI !ID" },
				{ "Tyrael's Might", "uar UNI !ID ILVL=87" },
				{ "Arachnid Mesh", "ulc UNI !ID" },
				{ "Eth The Reaper's Toll", "7s8 UNI !ID ETH" },
				{ "Eth Andariel's Visage", "usk UNI !ID ETH" },
				{ "Nightwing's Veil", "uhm UNI !ID" },
				{ "Darkforce Spawn", "nef UNI !ID" },
				{ "Tal Rasha's Guardianship", "uth SET !ID" },
				{ "Tal Rasha's Adjudication", "amu SET !ID" },
				{ "Harlequin Crest", "uap UNI !ID" },
				{ "Andariel's Visage", "usk UNI !ID" },
				{ "War Traveler", "xtb UNI !ID" },
				{ "Eth Sandstorm Trek", "uvb UNI !ID ETH" },
				{ "Eth Vampire Gaze", "xh9 UNI !ID ETH" },
				{ "Eth Titan's Revenge", "ama UNI !ID ETH" },
				{ "Steelrend", "uhg UNI !ID" },
				{ "Stormlash", "7fl UNI !ID ILVL=86" },
				{ "Head Hunter's Glory", "ush UNI !ID" },
				{ "Giant Skull", "uh9 UNI !ID" },
				{ "Windforce", "6lw UNI !ID" },
				{ "Shadow Dancer", "uhb UNI !ID" },
				{ "Astreon's Iron Ward", "7ws UNI !ID" },
				{ "Tomb Reaver", "7pa UNI !ID" },
				{ "Mang Song's Lesson", "6ws UNI !ID" },
				{ "Ormus' Robes", "uui UNI !ID" },
				{ "Annihilus", "cm1 UNI !ID" },
				{ "Hellfire Torch", "cm2 UNI !ID" },
				{ "Rainbow Facet", "jew UNI !ID" },
				{ "Mara's Kaleidoscope", "amu UNI !ID" },
				{ "The Stone of Jordan", "rin UNI !ID" },
			} },
			{ "Bases", {
				{ "War Scepter, +3 Holy Shield", "wsp NMAG SK117=3" },
				{ "Divine Scepter, +3 Holy Shield", "9ws NMAG SK117=3" },
				{ "Caduceus, +3 Holy Shield", "7ws NMAG SK117=3" },
				{ "Caduceus, +3 Holy Shield, 5 sockets", "7ws NMAG SOCK=5 SK117=3" },
			} },
		};
	}

	const std::vector<Group>& Presets() {
		return Groups;
	}
}
