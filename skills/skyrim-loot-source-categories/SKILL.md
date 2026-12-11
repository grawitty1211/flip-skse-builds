---
name: "skyrim-loot-source-categories"
description: "Use when changing Skyrim loot, chests, shop stock or drops: tell merchant chests, loot chests, hand-designed chests, enemies, world items and script-fed lists apart and rule each separately."
---

# Tell loot sources apart, then rule each one separately

A rule written for "chests" that also hits shops, start chests or enemies is the usual way loot work goes wrong. Sort every container and list into a category first.

## Categories and how to recognise them

| Category | How to recognise it |
|---|---|
| Merchant chests | The vendor faction's merchant container, a known merchant list, or an EditorID with Merchant, Vendor, Fence, Trader, Shop, Store. Split smiths and spell vendors by Blacksmith, Forge, Spell, Wizard words. |
| Boss chests | Chest EditorID with Boss, Chief, Warlord, Overlord, Deathlord, Leader. |
| Dungeon and world chests | EditorID with Treas, Chest, Loot, Strongbox, Satchel, Urn, Coffer, Knapsack, Barrel. |
| Enemy inventories and death items | DeathItem, Outfit, LChar, Enc lists; split by Bandit, Draugr, Warlock and similar words. |
| World loot markers and hand-placed items | Placed references. Rack weapons are persistent references linked from a rack. |
| Untraced lists | Reached by nothing visible. Often fed by scripts. |

A leveled list carries the tags of every source that reaches it. Edit it in place only when all of them want the same change; otherwise the strict source gets a private copy.

## Categories the names do not show: check by hand

- **Hand-designed chests** (start rooms, quest rooms, anything the user specified item by item). Keep a protected list and print these chests after every rule change. A broad "gear becomes tokens" rule once turned a starting chest into 12 tokens.
- **Quest and scripted items inside chests:** items with a script or "artifact" in the name stay.
- **Lists scripts add to at runtime** (Creation Club start-up quests). Gated sources must point at private copies, because scripts only add to the original.
- **Masked chests:** a later plugin overriding the same container hides the change. Patch or rebuild it too.
- **Player homes:** leave storage and racks alone.

## Usual rule per category

- Shops only lose stock. Never give a shop a stand-in or a payout item.
- Chests may get stand-ins or payouts.
- Enemies keep what they carry unless the user says otherwise.
- World items are hidden, not swapped (a swapped stack keeps its count).
- Protected chests stay exactly as designed.

## After any loot rule change

Run one check per category and report the numbers: shops reaching a banned or payout item (must be 0), shops over a stock cap, protected chests printed and read, top-tier reward pools reached only by their intended source.

More detail, tool paths and the current rules: project doc `claude/skills/02-loot-source-categories.md` and `03-leveled-list-patching.md`.
