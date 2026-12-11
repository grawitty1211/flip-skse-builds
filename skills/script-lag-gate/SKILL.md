---
name: "script-lag-gate"
description: "Use when a Skyrim Papyrus script must react to a menu, dialogue, activation or item event and script lag causes races, missed checks or wrong kick-outs."
---

# Script lag gate: lock first, wait a moment, check once, then let the game run

Papyrus is slow and queued. In a big modlist (LoreRim) dozens of scripts react to the same events (sitting down, menu
open, item added), so a script often runs 0.5-5 s after the thing it reacts to. Anything that assumes "my script runs
first" breaks: the menu shows before the label is set, brews land before the spirit is taken, a check reads the
inventory before another mod finished changing it, the player gets kicked out by mistake.

The fix that has proven stable for this user: **gate the action, give the scripts a short settle delay, check once,
then open the gate.** A small, visible wait is far better than a race.

## The pattern
1. **Locked by default.** The thing the player could do too early (craft, buy, talk, open) starts LOCKED, and the lock
   lives where there is no lag:
   - UI: patch the menu .swf so the action is refused until a flag the script sets (e.g. `_root.X_Ready`) is true;
     show a placeholder at once ("Checking spirits...") so the UI element ALWAYS appears.
   - World: `BlockActivation(true)` / a busy flag, released only after the check.
2. **Start the check as early as possible** (OnSit, OnActivate, crosshair, the moment the menu opens), not when the
   player acts.
3. **Settle delay first.** `Utility.WaitMenuMode(0.3-1.5)` (or `Utility.Wait` outside menus) before counting
   anything, so other mods' scripts finish (bottles taken, copies added, items moved). If earlier actions must be
   booked first, wait in a loop until they are (with a cap, e.g. 4 s).
4. **Cheapest check first.** One `GetItemCount` before any inventory scan; stop at the first failure.
5. **Decide once, then don't re-check per action.** Precompute a budget (e.g. brews = min(spirits of the kind, empty
   bottles)) and let the fast side (the swf) count it down instantly. Per-action script work stays minimal (book the
   cost only).
6. **When the budget runs out, the fast side locks itself** and asks the script for a new check (mod event, e.g.
   `skse.SendModEvent("X_Out")`). The script settles, re-checks, and either unlocks with a new budget or ends the
   session with a short corner note.
7. **Show the result once per check.** Guard with a flag: pushing the same result twice can refill a counter.

## Rules that come with it
- No message boxes or pauses for restrictions: corner `Debug.Notification` + a UI sound. Close menus directly (PO3
  `HideMenu`), never with Esc taps.
- Nothing that matters at runtime should depend on event order. Use a state flag (Checking / Checked / Shown) and
  let whichever side arrives second do the push.
- While not active, give the script no item events at all (inventory filter = an empty FormList).
- Look for other mods doing the same job at the same time (e.g. Alchemy Requires Bottles also took bottles and popped
  a message box): take over the job in one place instead of racing it, and say which file was changed.
- Caprica: mod-event callbacks are `Function OnX(string e, string s, float n, Form f)`, not `Event`.

## Worked example: Spirit Brewing v5 (see project notes claude/spirit-brewing/NOTES-v5.md)
- craftingmenu.swf: in alchemy the T button always shows ("Checking spirits..." -> "Potent spirit x2 (4)"); the craft
  call is refused unless `_root.ALC_Ready` and `_root.ALC_Left >= 1`; each craft counts down in the swf; at 0 it locks
  and sends `SB_Out`.
- Script: check on sit (bottles, then spirits, lowest kind), budget = min(spirits, bottles), show once; on `SB_Out`
  wait 1.5 s, wait until every counted brew is booked, re-check: next kind or out.

Other places the same idea fixed things: one-press ore-vein step-aside (busy lock + furniture check), recipe notes
consumed in one click (mod event from the swf, script closes the menu after it is done).

## Tell the user
In plain words: "the menu now waits a moment until the script has checked; until then that action is locked". A short
wait is expected and intended.
