---
name: "skyrim-crafting-menu-sections"
description: "Use when adding or fixing icon-bar sections, tab icons or custom rows in Skyrim crafting menus (alchemy, enchanting, forge, campfire, cooking) by patching their swf."
---

# Crafting menu sections and icon bars (SkyUI / Norden UI swf patching)

What worked for Spirit Brewing (alchemy Brew | Spirits) and Campfire Maintenance (Cook | Maintenance), Dec 2026.
Project notes: claude/skse-ports/NOTES-1206-*craftmenu*, *cm20*, *round2-bar-enum*, *cl310-lids16-...-coc-selector*.

## 1. Find the movie the menu really loads
- Alchemy and enchanting load `interface/craftingmenu.swf`.
- With Constructible Object Custom Keyword System (CraftingCategories.dll) every forge, workbench, campfire and cooking
  pot menu loads `interface/constructibleobjectmenu.swf` instead. Patching only craftingmenu.swf there does nothing.
- Prove it before building: add `skse.Log("FLIP cm: script loaded " + subtype)` and check skse64.log. No line = wrong movie.
- Build from the WINNING file (here Norden UI 16x9). Put the result as a loose override in our own mod, higher in
  MO2. Keep the previous swf in the mod's Source/ folder with its md5.

## 2. Inject code, don't hand-edit bytecode
- Compile AS2 with our compiler (edsui/as2c.py) and append it to the end of the CraftingMenu class DoInitAction.
  Find that block by its strings (CRAFT_BUTTON + onExitButtonPress), not by sprite id. The two swfs use different ids.
- It runs before any list or filter exists, so wrapped prototype functions are the ones the menu captures.
- `getTimer()` must compile to opcode 0x34 (ActionGetTime), not a function call, or it returns undefined.

## 3. Filtering: wrap all three filter modes
- ItemTypeFilter has `entryMatchesFilter`, `entryMatchesPartitionedFilter` and `entryMatchesTieredFilter`.
  The keyword system uses the tiered one. Wrap all three, or our rows mix with the menu's rows.
- Our rows carry their own flag (e.g. `flipCat`): they match only our section, and our section matches only them.
- Our rows never reach the game. Handle select, highlight and press in the swf: SetSelectedItem(-1) on highlight,
  and `skse.SendModEvent("FLIP_Repair", id)` on press.

## 4. The icon bar (IconTabList, sprite 99 in Norden UI)
- An unused top bar makes 0 clips: UpdateList reads `listEnumeration.size()`, and the menu only makes an enumeration
  for its category list. Give the bar one yourself:
  `bar.listEnumeration = new skyui.components.list.BasicEnumeration(bar.entryList)`. Also set `_bSuspended = false`
  before filling entries.
- New icons are new frames on the tab icon sprite. Find that sprite by its frame labels.
- A clip takes its icon only once, when it is created. After changing `iconArt`, gotoAndStop each shown clip again.
- Bar mode: if the top bar is not the menu's category list (alchemy, the camp campfire's left-list layout), it becomes
  our section bar (`_root.FLIP_Sec`, 0 = game rows, 1 = ours). Otherwise (benches) append our section to the categories.
- In bar mode, a change of the left category list must NOT reset the section. Only category mode resets it, or
  picking a row jumps back to the first section.
- Selector look: `selectorCenter` is sprite 97. Norden's constructible movie has an arrow (shape 96). craftingmenu.swf
  has an underline (shape 96) plus a radial glow (shape 286). Copy shapes 96 and 286 and sprite 97 from craftingmenu
  into the other movie (selpatch.py in Spirit Brewing/Source/v21_selector) so every bar looks the same.

## 5. DLL <-> swf handshake (see the script-lag-gate skill)
- The swf sends `skse.SendModEvent("FLIP_CM_Ready", subtype)` once, from its first list call. A thread polling for
  `_root.FLIP_Refresh` from the DLL ran 90 tries in one frame and missed it.
- On that event the DLL sets the data strings (`_root.ALC_SpiritsStr`, `_root.FLIP_RepStr`, `FLIP_RepKind`), then calls
  `_root.FLIP_Refresh()`. Refresh adds the section if it is missing, re-injects the rows and redraws.
- Rows are a flat string: `id|text|count|enabled|...;` - cheap to send, easy to log.

## 6. Debugging
- `skse.Log("FLIP cm: ...")` lines go to skse64.log. Log on script load, every refresh, and a probe of the bar and its
  first two clips about 20 frames after it is built (visible, x/y, alpha, icon frame).
- Our sim.py does not evaluate computed member keys (`a[b - 1]`). A HUDModes check that fails in the sim may still be
  fine in game.
- Check whether swf / dll / esp files are locked before replacing them (`open(path, 'r+b')`). The game may be running.

## Report to the user
In the banner table: what each section shows now, which movie was patched, and "test: open X, press T / click the
icon". Mention that forge and bench bars change too when constructibleobjectmenu.swf is patched.
