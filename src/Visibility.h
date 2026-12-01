#pragma once

#include <string>

namespace CCC::Visibility
{
	// Starfield hides the player's body (and head) during dialogue because its dialogue
	// camera is first-person. Call every frame of a conversation to keep them visible.
	void RevealPlayer();

	// The opposite: keep the player hidden (used when their full body could not be built,
	// so the broken first-person form never shows in a shot).
	void HidePlayer();

	// Puts back whatever hidden/visible state we changed. Safe to call any time.
	// Puts back what we changed. a_visible: leave the player shown (the conversation started
	// in third person, where the game shows them) or hidden (first person).
	void Restore(bool a_visible);

	// 1.1.3: whether your character's root and head node are shown, for the log (your head
	// missing after a conversation, the 1.1.2 test in Akila; your body hidden but for the clothes).
	std::string Describe();

	// 1.1.3: in third person, after a conversation started from first person: your character's
	// root or head node left hidden (the first-person view hides them) is shown again. True if
	// anything was.
	bool ShowStuckParts();

	// 1.1.4: how big your character's head node's world bound is (its radius, m), or -1 when
	// there's no 3D or no head node. Read from the node the game's own lookup finds (no walk of
	// the tree). For telling a head with its face from one without (the headless body).
	float HeadBound();
}
