---
name: "skyrim-speed-changes"
description: "Use when adding, changing or debugging anything that slows or speeds up the Skyrim player (SpeedMult): buffs, slows while eating / drinking / weapons out, stuck or burst speed after an animation."
---

# Speed changes in Skyrim (SpeedMult) without leaks, bursts or stuck speed

Movement speed is the actor value SpeedMult (100 = normal). In this modlist several things write it at once: Skyrim Motion
Control (SMC) eases it for acceleration / deceleration, Requiem / LoreRim armour weight, Needs Tweaks (cold, tired,
thirst), our DLL (FlipSlow, accessory prefixes) and spells. Most "speed stuck" bugs come from two writers fighting or from
a start without its matching finish.

## How the engine holds it
- SpeedMult = base + permanent modifier + temporary modifier + damage modifier.
- SMC changes the BASE while it is on. Our SMC config has `DisableOnWeaponDrawn = true`, so SMC lets go while weapons are
  out and takes over again once they are away.
- Needs Tweaks' SpeedCheck (load, after sleep, after rest) REMOVES any permanent SpeedMult modifier as a leak. Anything
  of ours kept on the permanent modifier comes back later as a buff.
- The game only re-reads the walking speed on certain events. The reliable trigger is a carry weight change: +0.01 then
  -0.01 CarryWeight (the "nudge"). Without it a new SpeedMult may only take effect when you stop moving.
- While the behaviour graph says `bAnimationDriven` (eating, drinking, potion, harvest animations), a nudge can lock in a
  wrong speed until you let go of the move key: the "burst after the animation" bug.

## Rules
1. Never pair `ModActorValue(SpeedMult, -x)` / `(+x)` in Papyrus effect start / finish. Sleeping, loading or script lag runs
   a finish without its start and the value piles up. Use a native effect instead: MGEF Value Modifier on SpeedMult
   (hidden, detrimental, recover), conditions on the spell. The engine undoes it by itself. Conditions are re-checked
   about once a second, so it is not instant.
2. In the DLL, put our part on the TEMPORARY modifier: `RestoreActorValue(kTemporary, kSpeedMult, delta)` adds delta.
   Remember exactly what we applied (a cosave record) and only ever move from that number. Never on the permanent one.
3. Size a slow as a share of the speed without ours: `base = SpeedMult - applied`, `want = (factor - 1) * base`.
4. Nudge (carry weight +-0.01) after a change, but NOT while `bAnimationDriven`. Remember it is pending and nudge once it
   is false, then again ~0.3 s and ~1 s after the last change ("settle"), with a log line.
5. Several slows at once: take the LOWEST wanted factor, don't multiply or add them.
6. Blend every change (user: 2 s down, 2 s up): a smooth curve from the current factor to the new one over RampIn / RampOut
   seconds, restarted whenever the wanted factor changes. No instant switches.
7. Buffs from our mods together stay at most +10 % (user). Today: the Hunter Meals roof rest (10 %) and accessory prefixes
   (clamped to whatever the roof rest leaves of 10 %).
8. On load: our applied amount comes from the cosave and the factor starts at 1, so it eases back from the save's state.
   Revert() (new game / load start) zeroes everything.

## Where it lives (EDS DLL, flip-skse-builds)
- `FlipSlow` (FlipNative.cpp): eating / drinking (EAS effect keywords aaTaberumonoIs*), ingredients (Immersive
  Interactions busy global), potions, interactions (mod event FLIP_SlowAct), weapons out (weight classes built at data load
  from every playable WEAP / shield ARMO; torch / compass like the lightest shields). Native.ini [Slow], [WeaponSlow].
  Cosave 'SLW2'. Log lines "FlipSlow: ...".
- `Prefix` (Prefix.cpp): accessories' move speed on the temporary modifier (cosave 'PAM2'), capped by the 10 % rule.
- Needs Tweaks.esp: cold / weather / tired / thirst slows as native MGEF FLIP_NativeSlow (0x920).

## Debugging
- Papyrus: `PO3_SKSEFunctions.GetActorValueModifier(player, 0 perm / 1 temp / 2 damage, "SpeedMult")` and
  `GetBaseActorValue`. Needs Tweaks logs "[NT] speed <where>: now N base B permanent P temporary T damage D".
- Fast after waking up: a permanent leak (rule 1) or a buff that ended without its finish.
- Fast only until you let go of the keys: a nudge during an animation-driven move (rule 4).
- Slow forever: an applied amount lost on load (no cosave) or two writers on the same modifier.
