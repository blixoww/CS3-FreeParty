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

// Every tick: a shooter who starts an attack on the map turns to the nearest monster in front of
// them, because the flash and the blow both leave straight ahead.
void FaceTarget();

// Angle to turn to, from `from` (3 floats) facing `yaw`, to reach `to`; false if too far, or not in front.
// Cracked pillars and the like only yield to one kind of attack (slash, strike...), by the grade the weapon has in it:
// the playable enemies break them whatever they carry, at the first blow. Pure: force of the blow.
uint16_t BreakForce(uint16_t force, uint16_t health, uint16_t kinds);
bool InstallBreakHook();

bool AimAt(const float* from, float yaw, const float* to, float& angle, float& distance);

}  // namespace hiteffect
