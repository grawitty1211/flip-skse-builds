---
name: "skyrim-reuse-before-build"
description: "Use when asked to add or change a Skyrim mod feature: find what the modlist already has and build around it before writing a new plugin, script or DLL."
---

# Reuse before build (Skyrim modding)

Before writing anything, climb this ladder and stop at the first rung that works.

1. **Already there?** An MCM option, an ini value, an existing record or recipe. If it exists, build nothing and say so.
2. **One line in a config framework, in our own mod folder:** SPID `_DISTR.ini`, KID, Base Object Swapper `_SWAP.ini`, SkyPatcher, Container Distribution Framework, InventoryInjector, LoreBox text. Reuse the other mod's own keywords and form ids in those lines.
3. **Loose-file override:** the same file name and path inside our mod, placed higher in MO2's `modlist.txt` (top wins). Comment lines out rather than deleting them. Never edit the third-party mod's own file.
4. **Record override in our own plugin** that loads later. Copy the WINNING record (check which plugin wins, patch plugins often replace the mod's own values) and change only the field needed.
5. **Post-process step on a built plugin** instead of rewriting its generator. Make it the last step of the pipeline and make it refuse to run twice.
6. **Small change in a script we already own.** Prefer one engine call over a new system.
7. **New plugin or new script.**
8. **SKSE DLL** only when Papyrus hears about the event too late (damage before it lands, weapon reach, camera).

## How to look first

- Search the project notes for the system. Most of ours are written up.
- grep the mod list for the feature's words, then list that mod's folder: plugins, `*_DISTR.ini`, `*_SWAP.ini`, `*_KID.ini`, scripts, readme.
- Read the files, not only the readme. They disagree sometimes; report the files and mention the mismatch.
- Look for forms that can be reused as building blocks: the mod's keywords, its leveled lists, its script events.

## Rules that keep it cheap to undo

- Keep the previous builder script beside the new one. Requests get reverted within minutes.
- Do not fight another mod's script at runtime. Route around it in data (for example, private copies of lists a script adds to).
- If two rungs work, take the higher one.
- In the report, say what was reused, what was left alone, and anything added on your own initiative.

More detail and worked examples: project doc `claude/skills/01-reuse-before-build.md`.
