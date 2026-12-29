#pragma once
// The blow of the enemies' field attack. In this game a monster is stunned, or a crate broken, by an
// element of the attack's visual effect; the enemies' own effects have none. Their added animations
// (tools/enemy_anim.py) also start a small effect of the game that is little else than such an
// element. The game keeps one copy per spelling of its name: ours are adjusted here, in memory.
#include <cstdint>

namespace hiteffect {

enum class Result { kNotOurs, kAlready, kDressed };

// `effect`: a loaded effect. Only touches the two spellings the mod asks for, with the expected content.
Result Dress(uint8_t* effect);

// Every tick: the enemies' effects that have just been loaded.
void Update();

}  // namespace hiteffect
