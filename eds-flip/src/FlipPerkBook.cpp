// FlipPerkBook (Dec 10, user): the skills menu on parchment, flat, in place of the 3D star menu.
// v26 (Dec 12, user): every art tree runs bottom-up by level - the ranks are dealt to the pictures by the level they need,
// lowest at the bottom of the picture; a level box's line starts at a dot inside its perk and meets the box at the corner
// facing it (top corner when the line runs down to the box, bottom corner when it runs up); the boxes (and the hovered
// name) stay inside the page; the jagged outer outline shows at all times again (zoomed in too); the perk menus of other
// trees (Destiny...) open under a short black curtain, so the game's camera pan into the sky doesn't show.
// v25 (Dec 11, user): the hovered (or zoomed) perk: its inner border turns maroon and goes over every other border, with a
// light maroon fill (no glow at all). Zoomed in, the thick outer outline goes away. Each perk's level sits in a small box
// outside the picture with a line to the perk; the boxes are placed once per tree (beside the picture's edge at that height,
// stacked so none overlap) and never move: the hovered one dark (the card back's brown, light number, thicker line), the
// ones it opens light (dark number, thin line); its name beside its box. Boxes and the name fade in (0.12 s) and out
// (0.1 s); a box that stays up changes colour at once when the hover moves. Skills page: smaller badge and level number.
// A perk menu of other trees (Destiny...) never sees the book: until the skills menu says which trees it shows, wait.
// v24 (Dec 11, user: "the shadows don't draw at all and the size increase isn't looking good, the glow is the better
// option, for every menu"): no pop and no shadow anywhere. A hovered perk's glow fades in under its pictures and over the
// thick outline (the v21 layers); a hovered level-up banner / attribute / YES / NO gets a soft warm glow round it
// (lvl/glow_*.dds in its 'gl' holder). The perks it opens keep their faint white fill; the level-up icons keep their sway.
// v23 (Dec 11, user: stuck on "Raise Health?" - while the game's box is open our window gets no mouse, so YES never
// lit up): our card asks first, while the mouse still reaches us; YES sends the choice and the game's box that follows is
// answered yes at once, unseen (it shows itself if it can't be pressed). YES / NO are narrower (190 x 70 at the card's scale).
// v22 (Dec 11, user): the book only takes over the 18 skills' menu: a perk menu of other trees (Custom Skills Framework's
// Destiny from Subclasses of Skyrim, werewolf / vampire lord) stays the game's own (StatsMenu skillTrees outside 6..23).
// A zoomed perk's big card tells its story (Interface/FLIP_PerkBook/flavour.txt: plugin|0xID|text, per perk chain) and the
// cards on the right carry every effect: what no weapon / spell card takes goes on a card of the skill itself.
// The hovered perk pops out of the page instead of glowing: a little bigger, over the others, a soft shadow down-left (light
// from the top right) that slides out, blurs and fades as it rises. The perks it opens are filled faintly white (no glow).
// Level-up card: the hovered banner rises the same way (no rim) and its icon sways while hovered, easing back after; the
// clickable parts move with it. Health / Stamina / Magicka (that order) carry the alchemy bottle, 75 % full, red / green /
// blue. The pop's numbers can be tuned without a build: Interface/FLIP_PerkBook/pop.txt, lines
// "perk|card grow dist0 dist1 blur0 blur1 alpha0 alpha1" (read each time the book / the level-up card opens).
// v21 (Dec 11, user): layers in an art tree, bottom up: the thick outer outline, the hover glows, the pictures (colour /
// faint), the inner borders - so a glow never dims the perk it lights and always has the black outline round it; no tint
// on the One-Handed page; the level badge is the vector badge again (badge4.svg, 256 px shown at 64 px).
// v20 (Dec 11, user): the perks a hovered one opens get a steady faint silver glow (it flickered: Color.setTransform set the
// alpha back to 100 every refresh while the blink pulled it down); the game's "increase Health?" box is replaced by a
// confirmation card on the level-up card (cf: YES / NO banners; the answer goes to the hidden box's own buttonPress).
// v19 (Dec 11, user): the level-up window is a parchment card too (namespace Lvl, Interface/levelupmenu.swf from FLIP -
// Perk Trees over Norden UI's): banners with the skills' white icons, - n +, Health / Magicka / Stamina along the bottom.
// v18 (Dec 11, user): a tree's pictures load when it opens, not while the mouse passes over the skills (that lagged);
// the lines are sharp (tree.txt 'scales g e o h': art units per texel; the outer outline comes in square tiles
// 'otile|x|y' = o<n>.dds); zoomed in, the outlines and borders stay fully black (only the other perks' pictures dim) and
// page strips fade every tree out at the top and bottom; the hovered perk's name sits over its level, and level labels
// on one side push apart instead of overlapping; the perks it opens shimmer pale silver, not the hovered one's yellow;
// the level badge is the user's octagon (256 px, shown at 72 px).
// v17: a long upright picture (sword, key, potion, lyre) lies tilted on its skill card (tree.txt 'tilt -45 k') and turns
// upright as it grows into the tree; helms, crest, star stay upright.
// v16: trees drawn from the user's own pictures, cut along the PSD layers he made, are data, not code:
// Interface/FLIP_PerkBook/art/<actor value>/tree.txt lists the sections (one per perk RANK: a perk with two ranks is two
// sections, the second higher up and not joined to the first), hit.bin is the hover map, and per section c<j> (colour),
// g<j> (faint black-and-white), e<j> (its borders) and h<j> (hover glow) DDS files; ol.dds is the outer outline.
// Nothing learned: only the outline and the borders. Can be learned now: the faint black-and-white piece. Learned: the
// piece in colour, and the borders between two learned pieces go away. One-Handed, Block and Enchanting have art now.
// v15: the hold's sound is our own (FLIP - Perk Trees.esp SNDR FLIP_PerkBookCharge -> Sound/FX/FLIP/PerkBook_Charge.wav,
// a dragon-soul swell cut to the 2 s hold, UI category = heard in menus) and fades out when let go early; a perk with
// ranks shows the finished picture at owned/ranks opacity over the sketch; the zoomed sword fades into the page at top
// and bottom (fdT / fdB); Esc fades the book out at once (the skills menu closes beneath); no keyboard focus boxes.
// v14: bigger level numbers beside the perks (the swf's badge number is bigger too).
// v12: the sword's parts follow its growth: the start at the pommel, up the grip, the guard and both blade edges, the
// tips, and the sun disc at its heart last (Relentless, 100). Hovering a perk shows the level it needs beside it, and the
// perks it opens (only those, not the ones before it) glow and show theirs smaller and fainter.
// v11: every skill card has its name on a ribbon with its level in a badge at the ribbon's left end, the ribbon over
// the icon (it slides off when the icon grows into the tree); skills without art show the crafting menu's icon for now;
// zoomed cards stack by how far they're grown (one shrinking back stays above the resting ones: no pop behind).
// v10: the One-Handed skill is hovered through its sword's shape (in within 6 px, out only past 30 px), glows and bobs
// with eased starts and stops; no underline under the skills; its level sits clear of the hilt; the grow into the tree
// swaps pictures right at the icon (ease-out); the hold hums like a restoration spell charging (no more gasps).
// v9: a zoomed perk sits in the middle with a big still card on the left (its name, rank and whole text); the right
// cards are only what it's about (a sentence about two things goes on both; Fists get a fist), bigger, dark on the icon
// face and light on the text face, the hovered one grows on top; texts shrink to fit; leaving a tree no longer flickers.
// v8: hovering a perk makes the perks joined to it blink (sword parts glow, nodes and their lines pulse); the hold is 2 s.
// v7: the page floats over FWMF's backdrop with a little parallax; skills with art show their icon (outline, filled
// bottom-up by the level) and bob on hover; opening a tree grows the icon into the tree (and back); a tree can tint
// the page; cards: braid-bordered pictures, a hit area that doesn't flip, the back dark with light icon + text;
// texts fade in; a locked perk stays in outline even when hovered.
// v6: One-Handed is the user's 3-stage sword picture cut into its perks (FLIP_PerkBook/1h/*.dds: outline always, sketched
// = can be learned, rendered = learned, bottom-up by ranks; a contour round it fills bottom-up with the skill level).
// Hover picks a perk (the last one hovered stays); hold Activate on it 5 s to learn it (the choice is locked while held
// and 0.5 s after); scroll up on a skill opens it, scroll down on a tree goes back; Esc / Tab closes the book.
// Opening the skills menu shows Interface/FLIP_PerkBook.swf on top of it (the stars below take no input):
//  - a top bar: level + xp bar, magicka / health / stamina, perk points;
//  - the skills page: 18 cards (name, level, progress); click one to open its perks;
//  - a tree page: One-Handed is the user's sword (each part a perk), every other tree is drawn flat from its perk
//    layout (exported 'node' / 'line' symbols). Hover a perk to read its full text (no length limit; a hub also lists
//    its cluster parts), click it to choose it, click again to learn it.
// Esc / Tab / B: tree page -> skills page -> closes the skills menu (the book goes once it's gone). The book opens the
// moment the skills menu does (menu open event) and sits right above it; a level-up window or a message box goes above
// the book. The page is Interface/FLIP_Parchment.dds (vector parchment under it if the picture is missing). The swf only reports _root.hov / _root.clk (AS2 rollover / release); everything else is done here.
#include "SimpleIni.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace FlipPerkTree {
	void RefreshStars();

	namespace {
		namespace Book {
			using Ctl = RE::BSEventNotifyControl;
			constexpr const char*                   kName = "FLIP_PerkBook";
			constexpr const char*                   kPlugin = "FLIP - Perk Trees.esp";
			constexpr const char*                   kLevelUp = "LevelUp Menu";
			constexpr std::uint32_t                 kOneHanded = 6;
			constexpr std::array<std::uint32_t, 18> kOrder{ 10, 11, 9, 7, 6, 8, 12, 15, 14, 13, 17, 16, 21, 19, 20, 22, 18, 23 };

			struct SwordDef
			{
				RE::FormID  id;
				const char* key;   // the part's pictures: FLIP_PerkBook/1h/<key>_sk / _rd / _hl.dds, swf clip sw2.p_<key>
				double      x, y;  // its centre in the picture (220 x 988)
				double      lx;    // where its level label goes (x in the picture, beside the outline; y = its centre)
				int         side;  // the label's side: 1 right, -1 left
			};
			const std::vector<SwordDef>& Sword() {
				static const std::vector<SwordDef> d{   // (Dec 10, user) bottom up: the core is the last to light
					{ 0x96E, "pm", 110, 935, 156, 1 },    // Weapon Mastery (the start): the pommel
					{ 0x855, "g2", 110, 852, 143, 1 },    // Weapon Focus: the lower grip
					{ 0xA8A, "g1", 110, 752, 143, 1 },    // Thundering Blow: the collar and upper grip
					{ 0x973, "a1", 110, 669, 27, -1 },    // Twin Blades: the ring's lower loops
					{ 0x975, "a2", 111, 623, 205, 1 },    // Parrying Blades: the ring's sides
					{ 0x976, "a3", 110, 574, 190, 1 },    // Twin Fang: the crest wings
					{ 0x85B, "bR1", 140, 474, 160, 1 },   // Duelist's Stance: blade, right, lowest
					{ 0x972, "bR2", 130, 325, 157, 1 },   // Riposte
					{ 0x85A, "bR3", 129, 172, 155, 1 },   // Final Stand
					{ 0xA8C, "bL1", 81, 474, 60, -1 },    // Spellsword: Spellblade (blade, left)
					{ 0xA8D, "bL2", 91, 325, 62, -1 },    // Spellsword: Energy Roil
					{ 0xA8E, "bL3", 92, 172, 64, -1 },    // Spellsword: Rend Resistances
					{ 0x858, "tL", 93, 51, 74, -1 },      // Focus Mastery: tip, left
					{ 0xA8B, "tR", 128, 52, 145, 1 },     // Aftershock: tip, right
					{ 0x85D, "wm", 111, 620, 16, -1 }     // Relentless (100, the last): the sun disc at the heart of the guard
				};
				return d;
			}

			struct Def
			{
				RE::BGSPerk*             first = nullptr;
				std::vector<std::string> clips;  // under _root.pageTree
				std::string              key;    // One-Handed picture part ("" for the node trees)
				double                   ax = 0.0, ay = 0.0;   // where it sits in its clip (the zoom centres on it)
				double                   lx = 0.0, ly = 0.0;   // its level label on the tree page
				int                      side = 1;             // the label's side (1 right, -1 left)
				double                   bx = 0.0, by = 0.0;   // v25 art trees: its level box's middle (placed once, PlaceBoxes)
				double                   dx = 0.0, dy = 0.0;   // v26 art trees: a dot inside the perk (page units), where its line starts
				int                      rank = -1;            // art trees: this rank only (0 = the first); -1 = all ranks
				int                      art = -1;             // art trees: its section index
			};

			std::atomic<bool> g_open{ false };    // the book's movie is up: the stars below take no input
			double        g_artK = 1.0, g_artX = 0.0;   // that art inside sw2: its scale and left edge (sw2 units; top at 10, 968 tall)
			std::atomic<bool> g_fDown{ false };   // the Activate key is held
			std::atomic<int>  g_wheel{ 0 };       // +1 scrolled up, -1 down (one step at most every kWheelGap)
			constexpr double  kHold = 2.0, kAfter = 0.5, kWheelGap = 0.35;
			double            g_wheelAt = 0.0, g_holdAt = 0.0, g_lockUntil = 0.0, g_drain = -1.0, g_drainAt = 0.0, g_doneAt = 0.0;
			bool              g_holding = false, g_wasDown = false, g_swell2 = false, g_artLoaded = false;
			int               g_holdDef = -1, g_tick = 0;
			std::string       g_key = "E";
			int               g_zoomDef = -1, g_cardHover = -1;   // the perk looked at closely (-1: none), the card under the mouse
			double            g_zoom = 0.0, g_lastT = 0.0;        // 0..1 (eased in Zoom)
			bool              g_zoomIn = false;
			struct Card
			{
				std::string title, text, icon;
				double      flip = 0.0;
				bool        iconDone = false;
				int         depth = 0;   // its depth in the cards clip (1 + index resting, 30+ while grown)
			};
			std::vector<Card> g_cards;
			struct Line
			{
				std::string  name;   // under _root.pageTree.tree
				RE::BGSPerk* a;
				RE::BGSPerk* b;
			};
			std::vector<Line>        g_lines;       // a node tree's lines and the perks at their ends
			std::vector<int>         g_links;       // the perks joined to the hovered one (they blink)
			std::vector<std::string> g_linkLines;   // the lines between them
			int               g_transDir = 0, g_transCard = -1;   // +1 growing into a tree, -1 shrinking back to the skills
			double            g_trans = 0.0, g_px = 0.0, g_py = 0.0, g_capAt = 0.0;
			bool              g_fitted = false, g_iconsLoaded = false, g_capCan = false, g_bigLoaded = false;
			int               g_iconOn = -1;      // the skill whose icon shape the mouse is on (-1: none)
			int               g_piFit = 0;        // skill cards whose placeholder icon is fitted (bits)
			std::array<double, 18> g_bob{};      // per skill card: its icon's hover (0..1, eased): bob, grow, glow
			std::atomic<bool> g_lmb{ false };     // the left mouse button went down
			constexpr double  kTransTime = 0.6, kSC = 0.82, kSX = 960.0 - 110.5 * 0.82, kSY = 176.0 - 10.0 * 0.82, kIconK = 0.21173;
			std::pair<double, double> CardCenter(int i) { return { 140.0 + (i % 6) * 278.0 + 125.0, 230.0 + (i / 6) * 230.0 + 74.0 }; }
			// v16: a tree with art = Interface/FLIP_PerkBook/art/<av>/tree.txt (written by the art packer):
			//   size W H / hit w h cell / icon <46 x 46 hover distances> / tilt deg k (optional) / sec|plugin|0xID|rank|cx cy w h|ex ey w h|hx hy|mid x y|label x|side|key
			struct ArtSec
			{
				std::string plugin, key;
				RE::FormID  id = 0;
				int         rank = 0, side = 1;
				double      cx0 = 0, cy0 = 0, ex0 = 0, ey0 = 0, hx0 = 0, hy0 = 0, mx = 0, my = 0, lx = 0;
			};
			struct ArtTree
			{
				bool                      ok = false;
				double                    W = 0, H = 0;
				int                       hw = 0, hh = 0, cell = 8;
				std::vector<std::uint8_t> hit;
				std::string               icon;
				double                    tilt = 0.0, iconK = 1.0;   // the card icon lies tilted (degrees) and shrunk by iconK
				double                    gS = 2.0, eS = 2.0, oS = 2.0, hS = 2.0;   // v18: art units per texel (faint, borders, outline, glow)
				std::vector<std::pair<double, double>> otiles;   // v18: the outer outline's tiles (o<n>.dds), top-left in art units
				std::vector<ArtSec>       secs;
			};
			std::unordered_map<std::uint32_t, ArtTree> g_art;
			const ArtTree* Art(std::uint32_t a_av) {
				auto it = g_art.find(a_av);
				if (it == g_art.end()) {
					ArtTree           t;
					const std::string dir = "Data/Interface/FLIP_PerkBook/art/" + std::to_string(a_av) + "/";
					std::ifstream     f(dir + "tree.txt");
					std::string       line;
					while (f && std::getline(f, line)) {
						if (!line.empty() && line.back() == '\r') line.pop_back();
						if (line.rfind("size ", 0) == 0) std::istringstream(line.substr(5)) >> t.W >> t.H;
						else if (line.rfind("hit ", 0) == 0) std::istringstream(line.substr(4)) >> t.hw >> t.hh >> t.cell;
						else if (line.rfind("icon ", 0) == 0) t.icon = line.substr(5);
						else if (line.rfind("tilt ", 0) == 0) std::istringstream(line.substr(5)) >> t.tilt >> t.iconK;
						else if (line.rfind("scales ", 0) == 0) std::istringstream(line.substr(7)) >> t.gS >> t.eS >> t.oS >> t.hS;
						else if (line.rfind("otile|", 0) == 0) {
							const auto b = line.find('|', 6);
							if (b != std::string::npos) t.otiles.emplace_back(std::atof(line.c_str() + 6), std::atof(line.c_str() + b + 1));
						}
						else if (line.rfind("sec|", 0) == 0) {
							std::vector<std::string> p;
							std::size_t              a = 4;
							while (a <= line.size()) {
								auto b = line.find('|', a);
								if (b == std::string::npos) b = line.size();
								p.push_back(line.substr(a, b - a));
								a = b + 1;
							}
							if (p.size() < 18) continue;
							auto   n = [&](int i) { return std::atof(p[i].c_str()); };
							ArtSec s;
							s.plugin = p[0];
							s.id = static_cast<RE::FormID>(std::strtoul(p[1].c_str(), nullptr, 16));
							s.rank = std::atoi(p[2].c_str());
							s.cx0 = n(3), s.cy0 = n(4), s.ex0 = n(7), s.ey0 = n(8), s.hx0 = n(11), s.hy0 = n(12), s.mx = n(13), s.my = n(14), s.lx = n(15);
							s.side = std::atoi(p[16].c_str()) < 0 ? -1 : 1;
							s.key = p[17];
							t.secs.push_back(std::move(s));
						}
					}
					if (t.hw > 0 && t.hh > 0) {
						std::ifstream hb(dir + "hit.bin", std::ios::binary);
						t.hit.resize(static_cast<std::size_t>(t.hw) * t.hh);
						if (!hb || !hb.read(reinterpret_cast<char*>(t.hit.data()), static_cast<std::streamsize>(t.hit.size()))) t.hit.clear();
					}
					t.ok = t.W > 0 && t.H > 0 && !t.secs.empty() && t.icon.size() >= 46 * 46;
					if (t.ok) logger::info("FlipPerkBook: art for skill {}: {} x {}, {} sections, hover map {}", a_av, t.W, t.H, t.secs.size(), t.hit.empty() ? "missing" : "ok");
					it = g_art.emplace(a_av, std::move(t)).first;
				}
				return it->second.ok ? &it->second : nullptr;
			}
			bool        IsArt(std::uint32_t a_av) { return Art(a_av) != nullptr; }
			const char* IconOf(std::uint32_t a_av) {   // skills with art: their card icon (icon_line / _fill / _glow.dds)
				static std::unordered_map<std::uint32_t, std::string> paths;
				if (!IsArt(a_av)) return nullptr;
				auto& p = paths[a_av];
				if (p.empty()) p = "FLIP_PerkBook/art/" + std::to_string(a_av) + "/icon";
				return p.c_str();
			}
			// the One-Handed icon's shape for the hover: distance to it / 2 px ('a' = on it) on 46 x 46 cells of 4 px, round the
			// icon's centre (/home/claude/sw/art5.py -> icon_hit.txt)
			constexpr const char* kIconHit =
				"lkjiiiijklmnopqrtuwxyzzzzzzzzzzzzzzzzzzzzzzzzz"
				"kihgggghijklmnpqrtuwxyzzzzzzzzzzzzzzzzzzzzzzzz"
				"jhgeeeffghijlmnoqrtuwxyzzzzzzzzzzzzzzzzzzzzzzz"
				"igedccdeefgijkmnoqrtuwxyzzzzzzzzzzzzzzzzzzzzzz"
				"igecaabcdefghjkmnoqrtuwxyzzzzzzzzzzzzzzzzzzzzz"
				"igecaaaabcdfghjkmnoqrtuwxyzzzzzzzzzzzzzzzzzzzz"
				"jhfdbaaaabcdfghjkmnoqrtuwxyzzzzzzzzzzzzzzzzzzz"
				"jhfecaaaaaacdfghjkmnoqrtuvxyzzzzzzzzzzzzzzzzzz"
				"kigedbaaaaaacdfghjkmnoqrsuvxyzzzzzzzzzzzzzzzzz"
				"ljhfecbaaaaaacdfghjkmnoqrsuvxyzzzzzzzzzzzzzzzz"
				"mkigfecbaaaaaacdfghjkmnoqrsuvxyzzzzzzzzzzzzzzz"
				"nljigfecbaaaaaacdfghjklnoqrsuvxyyzzzzzzzzzzzzz"
				"omljigfdcbaaaaaacdfghiklnoqrsuvwwxyzzzzzzzzzzz"
				"pnmljigfecbaaaaaacdeghiklnoqrstuvvwxyzzzzzzzzz"
				"qpnmljhgfecaaaaaaacdeghiklnoqrrsttuvwyzzzzzzzz"
				"sqpnmkjigfdcaaaaaaabdeghiklnopqqrstuvwxzzzzzzz"
				"tsqpnmljhgfdcaaaaaaabdeghiklmnoopqrstvwxzzzzzz"
				"vtrqpnmkjhgfdcaaaaaaabdeghikklmmnopqstvwyzzzzz"
				"wutrqpnmkjhgfdcaaaaaaabdeghijjkllmopqstvwyzzzz"
				"xwutrqonmkjhgfdcaaaaaaabdegghiijklmnpqsuvxzzzz"
				"yxwutrqonmkjhgfdcaaaaaaabdeefgghijlmoprtvwyzzz"
				"zzxwutrqonmkjhgfdcaaaaaaabcceeefgijlnoqsuwxzzz"
				"zzyxwutrqonmkjhgfdcaaaaaaaabcccefgikmnprtvxzzz"
				"zzzyxwutrqonmkjhgfdcaaaaaaaaaabcefhjlnpqsuwyzz"
				"zzzzyxwutrqonmkjhgfdcaaaaaaaaaabdegikmoqsuwyzz"
				"zzzzzyxwutrqonmkjhgfdcaaaaaaaaaacegikmoqsuvxyz"
				"zzzzzzyxwutrqonmkjhgecaaaaaaaaaacegikmoqrsuvxy"
				"zzzzzzzyxwutrqonmkigecbaaaaaaaaacegiklnoqrsuvw"
				"zzzzzzzzyxwutrqomljhfecaaaaaaaaacefhiklnoqrsuv"
				"zzzzzzzzzyxwutrpnlkigecaaaaaaaaabdeghiklnoqrst"
				"zzzzzzzzzzyxvusqomkigfdbaaaaaaaaabdeghiklnopqr"
				"zzzzzzzzzzzywusrpnljhgedbaaaaaaaaabdeghiklmopq"
				"zzzzzzzzzzzzxvtrpomkjhgedcccccbaaaabdeghiklmno"
				"zzzzzzzzzzzzywusqpnlkihgfeeeedcbaaaabdeghijkln"
				"zzzzzzzzzzzzyxvtrqonlkjihggggfecbaaaabdefhhjkl"
				"zzzzzzzzzzzzzywutrqonlkjjiiiigfecbaaaabcefghjk"
				"zzzzzzzzzzzzzzxvusrqonmllkkkjigfecbaaaabcdegij"
				"zzzzzzzzzzzzzzyxvusrqponmmmmljigfecbaaaaabdfhj"
				"zzzzzzzzzzzzzzzyxvutrrqpooonmljigfecaaaaabdfhj"
				"zzzzzzzzzzzzzzzzyxvutssrqqqpnmljigfdcaaaaacegi"
				"zzzzzzzzzzzzzzzzzyxwvuttsssqpnmljigfdbaaabdfhj"
				"zzzzzzzzzzzzzzzzzzzyxwvvuutsqpnmkjhfeccbbcefhj"
				"zzzzzzzzzzzzzzzzzzzzzyxxwwvtsqpnmkigfedddefhik"
				"zzzzzzzzzzzzzzzzzzzzzzzzyxwvtsqonljihgfffghikl"
				"zzzzzzzzzzzzzzzzzzzzzzzzzzxwutrpomljiihhhhiklm"
				"zzzzzzzzzzzzzzzzzzzzzzzzzzzxvusqpnmlkkjjjjklmo";
			constexpr double kIconIn = 6.0, kIconOut = 30.0;
			double IconDist(int i, double a_x, double a_y) {   // from the mouse (root coordinates) to skill card i's icon, px
				const auto [cx, cy] = CardCenter(i);
				const int gx = static_cast<int>(std::floor((a_x - cx + 92.0) / 4.0)), gy = static_cast<int>(std::floor((a_y - cy + 92.0) / 4.0));
				if (gx < 0 || gy < 0 || gx >= 46 || gy >= 46) return 999.0;
				const auto* t = Art(kOrder[i]);
				const char* hit = t ? t->icon.c_str() : kIconHit;   // v16: each art skill's own icon shape
				return (hit[gy * 46 + gx] - 'a') * 2.0;
			}
			const char* AvIcon(std::uint32_t a_av);
			int TintOf(std::uint32_t) { return 0; }      // tint frame (1 cool grey, 2 dark warm, 3 light; 0 none) - v21 (user): no tree is tinted
			double TintAlpha(std::uint32_t) { return 0.0; }
			RE::BSSoundHandle g_charge, g_ready;
			namespace Snd {   // Skyrim.esm sound descriptors (UI sounds play in menus; the charge: MAGRestorationChargeSD, then MAGRestorationReadyLPSD)
				constexpr RE::FormID kFocus = 0x3C759, kCancel = 0x3C752, kTick = 0x3C753, kCharge = 0x56622, kReady = 0x3F363, kForward = 0x604E7, kBack = 0x604E8,
				                     kForge = 0x10C646, kMagic = 0xECF93, kThief = 0xC06CE;
			}
			constexpr RE::FormID kChargeOwn = 0xCD4;   // FLIP_PerkBookCharge in FLIP - Perk Trees.esp
			void Play(RE::FormID a_id, RE::BSSoundHandle* a_keep = nullptr, const char* a_file = "Skyrim.esm") {
				auto* f = RE::TESDataHandler::GetSingleton()->LookupForm<RE::BGSSoundDescriptorForm>(a_id, a_file);
				auto* am = RE::BSAudioManager::GetSingleton();
				if (!f || !am) return;
				RE::BSSoundHandle h;
				am->BuildSoundDataFromDescriptor(h, f);
				if (auto* pl = RE::PlayerCharacter::GetSingleton()) h.SetPosition(pl->GetPosition());   // (a 3D sound plays at the player)
				h.Play();
				if (a_keep) *a_keep = h;
			}
			void StopCharge() {   // (faded, never cut)
				g_charge.FadeOutAndRelease(220);
				g_ready.Stop();
			}
			std::string KeyName() {   // the Activate key's label (keyboard)
				auto* cm = RE::ControlMap::GetSingleton();
				auto* ue = RE::UserEvents::GetSingleton();
				if (!cm || !ue) return "E";
				const auto k = cm->GetMappedKey(std::string_view(ue->activate.c_str()), RE::INPUT_DEVICE::kKeyboard);
				const std::array<std::pair<std::uint32_t, const char*>, 4> rows{ { { 0x02, "1234567890" }, { 0x10, "QWERTYUIOP" }, { 0x1E, "ASDFGHJKL" }, { 0x2C, "ZXCVBNM" } } };
				for (auto& [first, keys] : rows) {
					const std::string row = keys;
					if (k >= first && k < first + row.size()) return std::string(1, row[k - first]);
				}
				if (k >= 0x3B && k <= 0x44) return "F" + std::to_string(k - 0x3A);
				switch (k) {
				case 0x39: return "SPACE";
				case 0x1C: return "ENTER";
				case 0x0F: return "TAB";
				case 0x2A: case 0x36: return "SHIFT";
				case 0x1D: return "CTRL";
				case 0x38: return "ALT";
				default: return "E";
				}
			}
			bool IsActivate(RE::INPUT_DEVICE a_dev, std::uint32_t a_code) {
				auto* cm = RE::ControlMap::GetSingleton();
				auto* ue = RE::UserEvents::GetSingleton();
				return cm && ue && a_code == cm->GetMappedKey(std::string_view(ue->activate.c_str()), a_dev);
			}
			std::atomic<bool> g_back{ false };    // Esc on a tree page
			std::atomic<int>  g_page{ 0 };        // 0 skills, 1 tree
			bool              g_want = false, g_suppress = false;
			double            g_wantAt = 0.0;
			bool              g_closing = false, g_logged = false;
			int               g_moves = 0;
			RE::IMenu*        g_self = nullptr;
			int               g_ticks = 0;
			std::uint32_t     g_tree = 0;
			std::vector<Def>  g_defs;
			std::unordered_map<std::string, int> g_byClip;
			int                                  g_hover = -1, g_sel = -1;
			std::string                          g_hoverName;
			std::unordered_map<RE::BGSPerk*, std::vector<RE::BGSPerk*>> g_parts;   // cluster hub -> its parts (Native.ini)
			std::unordered_set<RE::BGSPerk*>                            g_sats;

			double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
			RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
			RE::TESForm*         Parse(std::string v) {  // 0xID~Plugin
                while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.erase(0, 1);
                while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.pop_back();
                const auto t = v.find('~');
                if (t == std::string::npos) return nullptr;
                const auto id = static_cast<RE::FormID>(std::strtoul(v.substr(0, t).c_str(), nullptr, 16));
                return RE::TESDataHandler::GetSingleton()->LookupForm(id, v.substr(t + 1));
			}
			void LoadParts() {
				CSimpleIniA ini;
				ini.SetUnicode();
				ini.SetMultiKey(false);
				if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") < 0) return;
				CSimpleIniA::TNamesDepend keys;
				if (!ini.GetAllKeys("PerkClusters", keys)) return;
				for (auto& k : keys) {
					auto* hf = Parse(k.pItem);
					auto* hub = hf ? hf->As<RE::BGSPerk>() : nullptr;
					if (!hub) continue;
					std::string list = ini.GetValue("PerkClusters", k.pItem, "");
					std::size_t a = 0;
					while (a <= list.size()) {
						auto b = list.find(',', a);
						if (b == std::string::npos) b = list.size();
						if (auto* f = Parse(list.substr(a, b - a)); f && f->As<RE::BGSPerk>()) {
							g_parts[hub].push_back(f->As<RE::BGSPerk>());
							g_sats.insert(f->As<RE::BGSPerk>());
						}
						a = b + 1;
					}
				}
			}
			RE::ActorValueInfo* AVI(std::uint32_t a_av) {
				auto* l = RE::ActorValueList::GetSingleton();  // the list's own array (GetActorValueInfo is miswired on 1.6.1170)
				return l && a_av < static_cast<std::uint32_t>(RE::ActorValue::kTotal) ? l->actorValues[a_av] : nullptr;
			}
			std::string SkillName(std::uint32_t a_av) {
				auto*       avi = AVI(a_av);
				const char* s = avi ? avi->GetFullName() : nullptr;
				return s ? s : "";
			}
			std::string Name(RE::BGSPerk* a_p) {
				const char* s = a_p ? a_p->GetFullName() : nullptr;
				return s ? s : "";
			}
			std::string Desc(RE::BGSPerk* a_p) {
				if (!a_p) return {};
				RE::BSString s;
				a_p->GetDescription(s, a_p);
				const char* c = s.c_str();
				return c ? c : "";
			}
			// v22: a perk chain's story for the big card (flavour.txt: plugin|0xID|text), keyed by the chain's first perk
			const std::string* Flavour(RE::BGSPerk* a_p) {
				static std::unordered_map<RE::FormID, std::string> map;
				static bool                                        loaded = false;
				if (!loaded) {
					loaded = true;
					std::ifstream f("Data/Interface/FLIP_PerkBook/flavour.txt");
					auto*         dh = RE::TESDataHandler::GetSingleton();
					for (std::string line; f && std::getline(f, line);) {
						if (!line.empty() && line.back() == '\r') line.pop_back();
						if (line.empty() || line[0] == '#') continue;
						const auto a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
						if (b == std::string::npos) continue;
						auto* form = dh ? dh->LookupForm(static_cast<RE::FormID>(std::strtoul(line.substr(a + 1, b - a - 1).c_str(), nullptr, 16)), line.substr(0, a)) : nullptr;
						if (form) map[form->GetFormID()] = line.substr(b + 1);
					}
					logger::info("FlipPerkBook: {} perk stories", map.size());
				}
				const auto it = a_p ? map.find(a_p->GetFormID()) : map.end();
				return it == map.end() ? nullptr : &it->second;
			}
			// v22: 1 = the skills menu of the 18 skills, 0 = another tree (Custom Skills Framework, werewolf...), -1 = not known yet
			int StatsKind() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui) return -1;
				auto m = ui->GetMenu(RE::StatsMenu::MENU_NAME);
				if (!m) return -1;
				auto& rd = static_cast<RE::StatsMenu*>(m.get())->GetRuntimeData();
				if (rd.skillTrees.empty()) return -1;
				for (auto av : rd.skillTrees) {
					const auto v = static_cast<std::uint32_t>(av);
					if (v < 6 || v > 23) return 0;
				}
				return 1;
			}
			std::vector<RE::BGSSkillPerkTreeNode*> Nodes(std::uint32_t a_av) {   // every node of the tree, root first
				std::vector<RE::BGSSkillPerkTreeNode*> out;
				auto*                                  avi = AVI(a_av);
				if (!avi || !avi->perkTree) return out;
				std::vector<RE::BGSSkillPerkTreeNode*>        todo{ avi->perkTree };
				std::unordered_set<RE::BGSSkillPerkTreeNode*> seen;
				while (!todo.empty()) {
					auto* n = todo.back();
					todo.pop_back();
					if (!n || !seen.insert(n).second) continue;
					out.push_back(n);
					for (auto* c : n->children) todo.push_back(c);
				}
				return out;
			}
			RE::BGSSkillPerkTreeNode* Node(std::uint32_t a_av, RE::BGSPerk* a_perk) {
				for (auto* n : Nodes(a_av))
					if (n->perk == a_perk) return n;
				return nullptr;
			}
			bool Shown(RE::BGSSkillPerkTreeNode* a_n) { return a_n && a_n->perk && !g_sats.contains(a_n->perk); }

			struct Info
			{
				RE::BGSPerk* first = nullptr;
				RE::BGSPerk* next = nullptr;   // the rank you'd learn now (none: all learned)
				RE::BGSPerk* needs = nullptr;  // a perk before it that isn't learned yet
				int          ranks = 0, owned = 0;
				bool         parentOk = false, condOk = false;
				float        req = 0.f;
			};
			Info Get(RE::BGSPerk* a_first) {
				Info  i;
				auto* pc = PC();
				i.first = a_first;
				for (auto* p = i.first; p && i.ranks < 8; p = p->nextPerk) {
					++i.ranks;
					if (pc->HasPerk(p)) ++i.owned;
					else if (!i.next) i.next = p;
				}
				if (auto* n = Node(g_tree, i.first)) {
					if (n->parents.empty()) i.parentOk = true;
					for (auto* par : n->parents) {
						if (!par || !par->perk || pc->HasPerk(par->perk)) { i.parentOk = true; break; }
						i.needs = par->perk;
					}
				}
				if (i.next) {
					i.condOk = i.next->perkConditions.IsTrue(pc, pc);
					for (auto* c = i.next->perkConditions.head; c; c = c->next)
						if (c->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetBaseActorValue &&
							reinterpret_cast<std::uintptr_t>(c->data.functionData.params[0]) == g_tree)
							i.req = c->data.comparisonValue.f;
				}
				return i;
			}
			// v16: one rank of a perk on its own (art trees): learned = has that rank; can be learned once the rank before it is
			// (the first rank: once a perk before it in the tree is) and its own conditions hold
			Info GetRank(RE::BGSPerk* a_first, int a_rank) {
				Info         i;
				auto*        pc = PC();
				RE::BGSPerk* prev = nullptr;
				RE::BGSPerk* p = a_first;
				for (int n = 0; n < a_rank && p; ++n) {
					prev = p;
					p = p->nextPerk;
				}
				if (!p) return i;
				i.first = p;
				i.ranks = 1;
				if (pc->HasPerk(p)) i.owned = 1;
				else i.next = p;
				if (a_rank == 0) {
					if (auto* n = Node(g_tree, a_first)) {
						if (n->parents.empty()) i.parentOk = true;
						for (auto* par : n->parents) {
							if (!par || !par->perk || pc->HasPerk(par->perk)) { i.parentOk = true; break; }
							i.needs = par->perk;
						}
					}
				} else {
					i.parentOk = prev && pc->HasPerk(prev);
					if (!i.parentOk) i.needs = prev;
				}
				if (i.next) {
					i.condOk = i.next->perkConditions.IsTrue(pc, pc);
					for (auto* c = i.next->perkConditions.head; c; c = c->next)
						if (c->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetBaseActorValue &&
							reinterpret_cast<std::uintptr_t>(c->data.functionData.params[0]) == g_tree)
							i.req = c->data.comparisonValue.f;
				}
				return i;
			}
			Info GetDef(int k) { return g_defs[k].rank >= 0 ? GetRank(g_defs[k].first, g_defs[k].rank) : Get(g_defs[k].first); }
			int  Points() { return static_cast<int>(PC()->GetGameStatsData().perkCount); }
			bool CanLearn(const Info& i) { return i.next && i.parentOk && i.condOk && Points() > 0; }
			int  Frame(const Info& i) { return i.owned > 0 ? 3 : (i.next && i.parentOk && i.condOk ? 2 : 1); }

			void Set(RE::GFxMovieView* a_mv, const std::string& a_path, const std::string& a_text) { a_mv->SetVariable(a_path.c_str(), a_text.c_str()); }
			void SetNum(RE::GFxMovieView* a_mv, const std::string& a_path, double a_v) { a_mv->SetVariable(a_path.c_str(), RE::GFxValue(a_v)); }
			void SetBool(RE::GFxMovieView* a_mv, const std::string& a_path, bool a_v) { a_mv->SetVariable(a_path.c_str(), RE::GFxValue(a_v)); }
			void Goto(RE::GFxMovieView* a_mv, const std::string& a_path, double a_frame) {
				RE::GFxValue mc;
				if (!a_mv->GetVariable(&mc, a_path.c_str()) || !mc.IsDisplayObject()) return;
				RE::GFxValue arg(a_frame);
				mc.Invoke("gotoAndStop", nullptr, &arg, 1);
			}
			std::string Num(float a_v) { return std::to_string(static_cast<int>(std::lround(a_v))); }

			void Head(RE::GFxMovieView* a_mv, const std::string& r = "_root.") {
				auto* pc = PC();
				auto* av = pc->AsActorValueOwner();
				Set(a_mv, r + "tLevel.htmlText", std::to_string(pc->GetLevel()));
				if (auto* sk = pc->GetInfoRuntimeData().skills; sk && sk->data && sk->data->levelThreshold > 0.f)
					SetNum(a_mv, r + "xp._xscale", std::clamp(sk->data->xp / sk->data->levelThreshold, 0.f, 1.f) * 100.0);
				const std::array<std::pair<RE::ActorValue, const char*>, 3> bars{ { { RE::ActorValue::kMagicka, "tMag.htmlText" },
					{ RE::ActorValue::kHealth, "tHea.htmlText" },
					{ RE::ActorValue::kStamina, "tSta.htmlText" } } };
				for (auto& [v, path] : bars) {
					const float cur = av->GetActorValue(v);
					const float max = av->GetPermanentActorValue(v) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, v);
					Set(a_mv, r + path, Num(cur) + " / " + Num(max));
				}
				Set(a_mv, r + "tPoints.htmlText", std::to_string(Points()));
			}
			void Cards(RE::GFxMovieView* a_mv, const std::string& r = "_root.") {
				auto*      pc = PC();
				auto*      av = pc->AsActorValueOwner();
				const bool loading = r == "_root." && !g_iconsLoaded;
				for (int i = 0; i < 18; ++i) {
					const auto        a = kOrder[i];
					const std::string c = r + "pageSkills.sk" + std::to_string(i);
					const float       base = av->GetBaseActorValue(static_cast<RE::ActorValue>(a));
					const float       cur = av->GetActorValue(static_cast<RE::ActorValue>(a));
					std::string       lvl = Num(cur);   // the badge: the level now (green when raised, red when lowered)
					if (std::lround(cur) > std::lround(base)) lvl = "<font color='#A6D98A'>" + lvl + "</font>";
					else if (std::lround(cur) < std::lround(base)) lvl = "<font color='#E08A6E'>" + lvl + "</font>";
					std::string name = SkillName(a);
					for (auto& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
					Set(a_mv, c + ".rb.tName.htmlText", name);
					Set(a_mv, c + ".rb.tLvl.htmlText", "<font size='22'>" + lvl + "</font>");   // v25 (user): smaller (100 fits)
					Goto(a_mv, c, r == "_root." && g_page == 0 && !IconOf(a) && g_hoverName == "sk" + std::to_string(i) ? 2 : 1);   // (art: its shape glows instead)
					if (loading) {   // the pictures, once per opening: ribbon, badge, the art (or the crafting menu's icon for now)
						std::vector<std::pair<std::string, std::string>> loads{ { c + ".rb.r.i", "FLIP_PerkBook/ribbon.dds" }, { c + ".rb.bd.i", "FLIP_PerkBook/badge.dds" } };
						if (const char* ic = IconOf(a))
							for (const char* part : { "ln", "fl", "gw" })
								loads.push_back({ c + ".icoG." + part + ".i", std::string(ic) + (part[0] == 'l' ? "_line.dds" : (part[0] == 'f' ? "_fill.dds" : "_glow.dds")) });
						else
							loads.push_back({ c + ".pi.i", "skyui/icons_item_psychosteve.swf" });
						for (const auto& [hp, url] : loads) {
							RE::GFxValue h;
							if (a_mv->GetVariable(&h, hp.c_str()) && h.IsDisplayObject()) {
								RE::GFxValue u(url.c_str());
								h.Invoke("loadMovie", nullptr, &u, 1);
							}
						}
						SetNum(a_mv, c + ".rb.bd._x", -112.0);   // v25 (user): the vector badge at 52 px round the level's centre (-86, -2)
						SetNum(a_mv, c + ".rb.bd._y", -28.0);
						SetNum(a_mv, c + ".rb.bd._xscale", 52.0 / 256.0 * 100.0);
						SetNum(a_mv, c + ".rb.bd._yscale", 52.0 / 256.0 * 100.0);
						SetNum(a_mv, c + ".rb.tLvl._y", -16.0);   // (a 22 px number in the 32 px field: down 7 to stay centred)
					}
					if (IconOf(a)) SetNum(a_mv, c + ".icoG.m._yscale", std::clamp(static_cast<double>(base), 0.0, 100.0));   // the outline fills bottom-up by the level
				}
				if (loading) g_iconsLoaded = true;
			}
			// what the hold would do with perk k: the prompt text, and whether it can be learned now
			std::string Status(int k, bool& a_can) {
				a_can = false;
				const auto i = GetDef(k);
				if (!i.next) return "Learned";
				if (!i.parentOk) return "Learn " + (i.needs ? Name(i.needs) : std::string("the perk before it")) + " first";
				if (!i.condOk) return i.req > 0.f ? "Requires " + SkillName(g_tree) + " " + Num(i.req) : std::string("Not yet");
				if (Points() <= 0) return "No perk points";
				a_can = true;
				return "Hold to learn";
			}
			int Target() { return g_zoomDef >= 0 ? g_zoomDef : g_hover; }   // what the hold works on
			void BigCard(RE::GFxMovieView* a_mv);
			// the caption under the tree (hovered perk), the header over the cards (zoomed perk), the hold prompt
			void Panel(RE::GFxMovieView* a_mv, int) {
				const int   k = Target();
				bool        can = false;
				std::string cap, head, prompt;
				if (k >= 0) {
					const auto i = GetDef(k);
					std::string name = Name(i.next ? i.next : i.first);
					if (i.ranks > 1) name += "   (" + std::to_string(i.owned) + " / " + std::to_string(i.ranks) + ")";
					prompt = Status(k, can);
					if (g_zoomDef >= 0) head = name + "<br><font size='24'>" + prompt + "</font>";
					else if (!(i.next && i.req > 0.f)) cap = name;   // v27 (user: two names overlapping): with a level box the name
					                                                 // already stands beside it - the caption only names the others
				}
				Set(a_mv, "_root.pageTree.tTitle.htmlText", head);
				BigCard(a_mv);
				Set(a_mv, "_root.pageTree.tState.htmlText", cap);
				SetBool(a_mv, "_root.pageTree.keyP._visible", k >= 0);
				g_capCan = can;
				g_capAt = Now();   // the caption and the prompt fade in (Tick)
				Set(a_mv, "_root.pageTree.keyP.tKey.htmlText", g_key);
				for (auto& ch : prompt) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
				Set(a_mv, "_root.pageTree.keyP.tKeyLbl.htmlText", prompt);
				Set(a_mv, "_root.pageTree.tHint.htmlText", g_zoomDef >= 0 ? "Scroll down / S: step back      Esc: close" :
				                                                               "Scroll up / W or click a perk: look closer      Scroll down / S: back      Esc: close");
			}
			// the perks joined to perk k in the tree, before and after it (hidden cluster parts are passed through)
			void Links(int k) {
				g_links.clear();
				g_linkLines.clear();
				auto* n0 = k >= 0 && g_defs[k].rank <= 0 ? Node(g_tree, g_defs[k].first) : nullptr;   // (a later rank opens nothing)
				if (!n0) return;
				std::unordered_map<RE::BGSPerk*, int> byPerk;
				for (int j = 0; j < static_cast<int>(g_defs.size()); ++j)
					if (g_defs[j].rank <= 0) byPerk[g_defs[j].first] = j;
				for (const bool up : { false }) {   // (Dec 10, user) only the perks it opens, not the ones before it
					std::vector<RE::BGSSkillPerkTreeNode*>        todo;
					std::unordered_set<RE::BGSSkillPerkTreeNode*> seen{ n0 };
					auto next = [&](RE::BGSSkillPerkTreeNode* n) {
						for (auto* m : up ? n->parents : n->children)
							if (m && seen.insert(m).second) todo.push_back(m);
					};
					next(n0);
					while (!todo.empty()) {
						auto* n = todo.back();
						todo.pop_back();
						const auto it = n->perk ? byPerk.find(n->perk) : byPerk.end();
						if (it == byPerk.end()) next(n);
						else if (it->second != k && std::find(g_links.begin(), g_links.end(), it->second) == g_links.end()) g_links.push_back(it->second);
					}
				}
				for (auto& l : g_lines)
					for (int j : g_links)
						if ((l.a == g_defs[k].first && l.b == g_defs[j].first) || (l.b == g_defs[k].first && l.a == g_defs[j].first)) g_linkLines.push_back(l.name);
			}
			bool Has(const std::vector<int>& a_v, int a_k) { return std::find(a_v.begin(), a_v.end(), a_k) != a_v.end(); }
			// the level a perk needs, beside it: big for the hovered one, smaller and fainter for the ones it opens (reddish while
			// the skill is still below it); nothing once it's all learned
			// v25 (user): art trees - the level in a small box outside the picture, a line from the perk to it. The hovered one:
			// a dark box (the card back's brown), light number, thicker line, its name beside the box; the ones it opens: a light
			// box, dark number (reddish while the skill is below it), thin line. Box border = line colour. Nothing else shows.
			constexpr double  kBoxW = 64.0, kBoxH = 26.0, kBoxGap = 16.0, kBoxStep = 6.0;
			constexpr double  kPageL = 60.0, kPageR = 1860.0, kPageT = 150.0, kPageB = 968.0;   // v26: the boxes stay inside these
			std::vector<double> g_lbA;    // v25 (user): each box's fade (0..1); the last one is the name
			std::vector<char>   g_lbOn;   // ... and whether it should be up
			std::string         LbPath(int k) { return k < static_cast<int>(g_defs.size()) ? "_root.pageTree.lv.q" + std::to_string(k) : "_root.pageTree.lv.nm"; }
			void ArtLabels(RE::GFxMovieView* a_mv, int k0, float lvl) {
				const std::size_t n = g_defs.size() + 1;
				if (g_lbA.size() != n) g_lbA.assign(n, 0.0), g_lbOn.assign(n, 0);
				g_lbOn[g_defs.size()] = 0;
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k) {
					const std::string q = "_root.pageTree.lv.q" + std::to_string(k);
					const bool        main = k == k0, shown = main || Has(g_links, k);
					const Info        i = shown ? GetDef(k) : Info{};
					const bool        lv = shown && i.next && i.req > 0.f;
					RE::GFxValue      c;
					if (!a_mv->GetVariable(&c, q.c_str()) || !c.IsDisplayObject()) continue;
					g_lbOn[k] = lv;   // (shown at once, faded by LabelFade; a hidden one fades out as it was)
					if (lv) c.SetMember("_visible", RE::GFxValue(true));
					if (main && lv) {   // its name beside its box, outward - v27 (user: two names overlapping): only with a box; a perk
						                // with no level needed has no box, and the caption under the tree already names it
						const auto&       d = g_defs[k];
						const bool        left = d.side < 0;
						std::string       name = Name(i.next ? i.next : i.first);
						if (i.ranks > 1) name += " (" + std::to_string(i.owned) + "/" + std::to_string(i.ranks) + ")";
						const std::string n = "_root.pageTree.lv.nm";
						const double      w = 300.0, x0 = std::clamp(d.bx + (left ? -(kBoxW / 2 + 8.0) - w : kBoxW / 2 + 8.0), kPageL, kPageR - w);
						Set(a_mv, n + ".tx.htmlText", std::string("<p align='") + (left ? "right" : "left") + "'><font size='20' color='#3C2816'>" + name + "</font></p>");
						SetNum(a_mv, n + "._x", x0);
						SetNum(a_mv, n + "._y", d.by - (2.0 + 0.55 * 20.0));
						SetNum(a_mv, n + ".tx._x", 0.0);
						SetNum(a_mv, n + ".tx._y", 0.0);
						SetNum(a_mv, n + ".tx._width", w);
						SetNum(a_mv, n + ".tx._height", 30.0);
						SetBool(a_mv, n + "._visible", true);
						g_lbOn[g_defs.size()] = 1;
					}
					if (!lv) continue;
					const auto&  d = g_defs[k];
					const double sz = main ? 18.0 : 15.0, nx = -d.side * kBoxW / 2;   // (the box's side towards the perk)
					const bool   low = lvl < i.req;
					c.Invoke("clear", nullptr, nullptr, 0);
					auto call = [&](const char* a_f, std::initializer_list<double> a_args) {
						std::vector<RE::GFxValue> v;
						for (double x : a_args) v.emplace_back(x);
						c.Invoke(a_f, nullptr, v.data(), v.size());
					};
					// v26 (user): from a dot inside the perk to the box's corner that faces it - the top corner when the line runs
					// down to the box, the bottom one when it runs up, the side's middle when the perk is level with the box
					const double ax = d.dx - d.bx, ay = d.dy - d.by;
					const double ey = ay < -kBoxH / 2 ? -kBoxH / 2 : (ay > kBoxH / 2 ? kBoxH / 2 : 0.0);
					call("lineStyle", { main ? 2.0 : 1.0, static_cast<double>(0x2A1A0C), 100.0 });
					call("moveTo", { ax, ay });
					call("lineTo", { nx, ey });
					call("lineStyle", {});
					call("beginFill", { static_cast<double>(0x2A1A0C), 100.0 });
					{
						const double rr = main ? 3.4 : 2.6;
						call("moveTo", { ax + rr, ay });
						for (int a = 1; a <= 12; ++a) call("lineTo", { ax + rr * std::cos(a * 3.14159265 / 6.0), ay + rr * std::sin(a * 3.14159265 / 6.0) });
					}
					c.Invoke("endFill", nullptr, nullptr, 0);
					call("lineStyle", { 1.0, static_cast<double>(0x2A1A0C), 100.0 });
					call("beginFill", { static_cast<double>(main ? 0x3A2614 : 0xE9DBB8), 100.0 });
					call("moveTo", { -kBoxW / 2, -kBoxH / 2 });
					call("lineTo", { kBoxW / 2, -kBoxH / 2 });
					call("lineTo", { kBoxW / 2, kBoxH / 2 });
					call("lineTo", { -kBoxW / 2, kBoxH / 2 });
					call("lineTo", { -kBoxW / 2, -kBoxH / 2 });
					c.Invoke("endFill", nullptr, nullptr, 0);
					const char* col = main ? (low ? "#F0A080" : "#F2E2BC") : (low ? "#8C3A22" : "#3C2816");
					Set(a_mv, q + ".tx.htmlText", std::string("<p align='center'><font color='") + col + "' size='" + std::to_string(static_cast<int>(sz)) + "'>LV " + Num(i.req) + "</font></p>");
					SetNum(a_mv, q + ".tx._x", -kBoxW / 2);
					SetNum(a_mv, q + ".tx._y", -(2.0 + 0.55 * sz));
					SetNum(a_mv, q + ".tx._width", kBoxW);
					SetNum(a_mv, q + ".tx._height", sz * 1.6);
				}
			}
			void LabelFade(RE::GFxMovieView* a_mv, double a_dt) {   // every frame on the tree page
				for (int k = 0; k < static_cast<int>(g_lbA.size()); ++k) {
					double&      a = g_lbA[k];
					const double want = g_lbOn[k] ? 1.0 : 0.0;
					if (a == want) continue;
					a = want > a ? (std::min)(1.0, a + a_dt / 0.12) : (std::max)(0.0, a - a_dt / 0.10);
					SetNum(a_mv, LbPath(k) + "._alpha", 100.0 * a);
					if (a <= 0.0) SetBool(a_mv, LbPath(k) + "._visible", false);
				}
			}
			// v25: where each art perk's level box goes, once per tree: outward of the picture's edge (the hover map) at that
			// height, the boxes on a side stacked top-down so none overlap
			void PlaceBoxes() {
				const auto* t = Art(g_tree);
				if (!t || t->hit.empty() || g_artK <= 0.0) return;
				auto         artY = [&](double a_py) { return ((a_py - kSY) / kSC - 10.0) / g_artK; };
				auto         pageX = [&](double a_ax) { return kSX + (g_artX + a_ax * g_artK) * kSC; };
				for (const int side : { -1, 1 }) {
					std::vector<int> ks;
					for (int k = 0; k < static_cast<int>(g_defs.size()); ++k)
						if (g_defs[k].art >= 0 && g_defs[k].side == side) ks.push_back(k);
					std::stable_sort(ks.begin(), ks.end(), [](int a, int b) { return g_defs[a].ly < g_defs[b].ly; });
					double last = -1e9;
					for (const int k : ks) {
						auto& d = g_defs[k];
						d.by = (std::max)(d.ly, last + kBoxH + kBoxStep);
						last = d.by;
						const int r0 = (std::max)(0, static_cast<int>(std::floor(artY((std::min)(d.ly, d.by) - kBoxH) / t->cell))),
								  r1 = (std::min)(t->hh - 1, static_cast<int>(std::floor(artY((std::max)(d.ly, d.by) + kBoxH) / t->cell)));
						double edge = side < 0 ? 1e18 : -1e18;
						for (int r = r0; r <= r1; ++r)
							for (int cx = 0; cx < t->hw; ++cx)
								if (t->hit[static_cast<std::size_t>(r) * t->hw + cx]) {
									const double ax = side < 0 ? cx * t->cell : (cx + 1.0) * t->cell;
									edge = side < 0 ? (std::min)(edge, ax) : (std::max)(edge, ax);
								}
						const double ex = std::abs(edge) < 1e17 ? pageX(edge) : d.lx;
						d.bx = (side < 0 ? (std::min)(ex, d.lx) : (std::max)(ex, d.lx)) + side * (kBoxGap + kBoxW / 2);
						d.bx = std::clamp(d.bx, kPageL + kBoxW / 2, kPageR - kBoxW / 2);   // v26: inside the page
					}
					// v26 (user: boxes ran off the page): a stack that runs past the bottom moves up as a whole, never above the top
					if (!ks.empty()) {
						const double over = g_defs[ks.back()].by + kBoxH / 2 - kPageB, room = g_defs[ks.front()].by - kBoxH / 2 - kPageT;
						const double up = (std::min)((std::max)(0.0, over), (std::max)(0.0, room));
						for (const int k : ks) g_defs[k].by -= up;
						for (const int k : ks) g_defs[k].by = std::clamp(g_defs[k].by, kPageT + kBoxH / 2, kPageB - kBoxH / 2);
					}
				}
			}
			void Labels(RE::GFxMovieView* a_mv) {
				const int   k0 = g_zoomDef < 0 ? g_hover : -1;
				const float lvl = PC()->AsActorValueOwner()->GetBaseActorValue(static_cast<RE::ActorValue>(g_tree));
				if (IsArt(g_tree)) {   // v25
					ArtLabels(a_mv, k0, lvl);
					return;
				}
				struct Box
				{
					int    k;
					double y, top, bot;   // where it wants to be, and its extent round that
				};
				std::vector<Box> boxes[2];   // left, right
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k) {
					const std::string q = "_root.pageTree.lv.q" + std::to_string(k);
					const bool        main = k == k0;
					std::string       txt;
					bool              lv = false;
					if (main || Has(g_links, k)) {
						const auto i = GetDef(k);
						if (i.next && i.req > 0.f) {
							const char* col = lvl >= i.req ? "#3C2816" : "#8C3A22";
							txt = std::string("<font color='") + col + "'>" + (main ? "<font size='18'>LV </font><font size='40'>" : "<font size='14'>LV </font><font size='27'>") +
								  Num(i.req) + "</font></font>";
							lv = true;
						}
						if (main && lv) {   // v18 (user): the hovered perk's name over its level (v27: only over a level - else the caption names it)
							std::string name = Name(i.next ? i.next : i.first);
							if (i.ranks > 1) name += " (" + std::to_string(i.owned) + "/" + std::to_string(i.ranks) + ")";
							txt = "<font size='21' color='#3C2816'>" + name + "</font>" + (lv ? "<br>" + txt : std::string());
						}
					}
					SetBool(a_mv, q + "._visible", !txt.empty());
					if (txt.empty()) continue;
					const bool   left = g_defs[k].side < 0;
					const double w = main ? 330.0 : 170.0, nameH = main ? 26.0 : 0.0;
					Set(a_mv, q + ".tx.htmlText", left ? "<p align='right'>" + txt + "</p>" : txt);
					SetNum(a_mv, q + ".tx._width", w);
					SetNum(a_mv, q + ".tx._height", main ? 110.0 : 56.0);
					SetNum(a_mv, q + ".tx._x", left ? -w : 0.0);
					SetNum(a_mv, q + ".tx._y", -28.0 - nameH);
					SetNum(a_mv, q + "._alpha", main ? 100.0 : 64.0);
					boxes[left ? 0 : 1].push_back({ k, g_defs[k].ly, -28.0 - nameH, main ? (lv ? 18.0 : -2.0) : 4.0 });
				}
				// v18 (user: numbers overlapped): on each side the hovered one stays put, the others step aside (up if they sit
				// above it, down if below), each past whatever it would cover
				for (auto& side : boxes) {
					std::stable_sort(side.begin(), side.end(), [&](const Box& a, const Box& b) {
						if ((a.k == k0) != (b.k == k0)) return a.k == k0;
						const double ya = g_defs[a.k].ly, yb = g_defs[b.k].ly;
						return std::abs(ya - (k0 >= 0 ? g_defs[k0].ly : ya)) < std::abs(yb - (k0 >= 0 ? g_defs[k0].ly : yb));
					});
					std::vector<const Box*> placed;
					for (auto& b : side) {
						const double want = b.y;
						for (int pass = 0; pass < 8; ++pass) {
							bool moved = false;
							for (const Box* o : placed) {
								const double gap = 4.0;
								if (b.y + b.top < o->y + o->bot + gap && b.y + b.bot > o->y + o->top - gap) {
									b.y = want <= o->y ? o->y + o->top - gap - b.bot : o->y + o->bot + gap - b.top;
									moved = true;
								}
							}
							if (!moved) break;
						}
						placed.push_back(&b);
						SetNum(a_mv, "_root.pageTree.lv.q" + std::to_string(b.k) + "._y", b.y);
					}
				}
			}
			double Ease(double u) { return u * u * (3.0 - 2.0 * u); }
			// v22: a clip drawn plain white through an AS2 Color (the faint fill of a perk the hovered one opens)
			// v25: a clip drawn in one colour (0xRRGGBB) through an AS2 Color, or as drawn (a_rgb < 0)
			void Tint(RE::GFxMovieView* a_mv, const std::string& a_path, int a_rgb) {
				RE::GFxValue clip, col, tr;
				if (!a_mv->GetVariable(&clip, a_path.c_str()) || !clip.IsDisplayObject()) return;
				a_mv->CreateObject(&col, "Color", &clip, 1);
				a_mv->CreateObject(&tr);
				if (!col.IsObject() || !tr.IsObject()) return;
				const bool   on = a_rgb >= 0;
				const double r = on ? (a_rgb >> 16 & 255) : 0, g = on ? (a_rgb >> 8 & 255) : 0, b = on ? (a_rgb & 255) : 0, m = on ? 0.0 : 100.0;
				const std::array<std::pair<const char*, double>, 6> v{ { { "ra", m }, { "rb", r }, { "ga", m }, { "gb", g }, { "ba", m }, { "bb", b } } };
				for (auto& [k, x] : v) tr.SetMember(k, RE::GFxValue(x));
				col.Invoke("setTransform", nullptr, &tr, 1);
			}
			void White(RE::GFxMovieView* a_mv, const std::string& a_path) { Tint(a_mv, a_path, 0xFFFFFF); }
			constexpr int kMaroon = 0x7A1E1E;   // v25: the hovered perk's border and fill
			int           g_hotArt = -1;        // v25: the section drawn maroon now
			void Paint(RE::GFxMovieView* a_mv) {
				Links(g_zoomDef < 0 ? g_hover : -1);
				for (auto& l : g_lines)
					if (std::find(g_linkLines.begin(), g_linkLines.end(), l.name) == g_linkLines.end()) SetNum(a_mv, "_root.pageTree.tree." + l.name + "._alpha", 100.0);
				if (const int tk = Target(), hot = tk >= 0 && tk < static_cast<int>(g_defs.size()) ? g_defs[tk].art : -1; hot != g_hotArt && IsArt(g_tree)) {
					const std::string ed = "_root.pageTree.sw2.art.ed.e", pp = "_root.pageTree.sw2.art.p";
					auto depth = [&](int a_j, double a_d) {
						RE::GFxValue e, d(a_d);
						if (a_mv->GetVariable(&e, (ed + std::to_string(a_j)).c_str()) && e.IsDisplayObject()) e.Invoke("swapDepths", nullptr, &d, 1);
					};
					if (g_hotArt >= 0) {   // the last one back as drawn, in its own place
						Tint(a_mv, ed + std::to_string(g_hotArt), -1);
						White(a_mv, pp + std::to_string(g_hotArt) + ".w");
						depth(g_hotArt, 1.0 + g_hotArt);
					}
					if (hot >= 0) {   // v25: maroon, over every other border
						Tint(a_mv, ed + std::to_string(hot), kMaroon);
						Tint(a_mv, pp + std::to_string(hot) + ".w", kMaroon);
						depth(hot, 900.0);
					}
					g_hotArt = hot;
				}
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k) {
					const auto i = GetDef(k);
					const bool linked = Has(g_links, k);
					if (g_defs[k].art >= 0) {   // v16: learned = colour; can be learned = faint black-and-white; borders while not learned
						const std::string j = std::to_string(g_defs[k].art), p = "_root.pageTree.sw2.art.p" + j, hl = "_root.pageTree.sw2.art.hl.h" + j;
						const bool        avail = i.next && i.parentOk && i.condOk, hov = k == Target();
						SetBool(a_mv, p + ".c._visible", i.owned > 0);
						SetBool(a_mv, p + ".g._visible", i.owned == 0 && avail);
						SetBool(a_mv, "_root.pageTree.sw2.art.ed.e" + j + "._visible", i.owned == 0 || hov);   // (v25: the hovered one's border, maroon)
						const bool white = linked && !hov && i.owned == 0;   // v22: the perks it opens, faint white; v25: the hovered one faint maroon
						SetBool(a_mv, p + ".w._visible", white || hov);
						if (white || hov) SetNum(a_mv, p + ".w._alpha", hov ? 28.0 : 45.0);
						continue;
					}
					if (g_defs[k].key.empty()) {
						const double f = Frame(i) + (k == Target() || linked ? 3 : 0);
						for (auto& c : g_defs[k].clips) {
							Goto(a_mv, "_root.pageTree." + c, f);
							if (g_zoomDef < 0 && !linked) SetNum(a_mv, "_root.pageTree." + c + "._alpha", 100.0);
						}
						continue;
					}
					const std::string p = "_root.pageTree.sw2.p_" + g_defs[k].key;
					const bool        avail = i.next && i.parentOk && i.condOk, hov = k == Target();
					SetBool(a_mv, p + ".sk._visible", (avail && i.owned < i.ranks) || (i.owned > 0 && i.owned < i.ranks));
					SetBool(a_mv, p + ".rd._visible", i.owned > 0);
					SetNum(a_mv, p + ".mk._yscale", i.owned > 0 ? 100.0 : 0.0);   // (Dec 10, user) ranks: the finished picture at owned/ranks opacity over the sketch
					SetNum(a_mv, p + ".rd._alpha", i.ranks > 0 ? 100.0 * i.owned / i.ranks : 0.0);
					SetBool(a_mv, p + ".hl._visible", hov || linked);
					if (hov) SetNum(a_mv, p + ".hl._alpha", 100.0);
				}
				if (g_tree == kOneHanded)
					SetNum(a_mv, "_root.pageTree.sw2.lvM._yscale",
						std::clamp(static_cast<double>(PC()->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kOneHanded)), 0.0, 100.0));
				Labels(a_mv);
			}
			void Hook(RE::GFxMovieView* a_mv, RE::GFxValue& a_clip) {   // the swf's own rollover / release reporters
				RE::GFxValue f;
				if (a_mv->GetVariable(&f, "_root.fOver")) a_clip.SetMember("onRollOver", f);
				if (a_mv->GetVariable(&f, "_root.fOut")) a_clip.SetMember("onRollOut", f);
				if (a_mv->GetVariable(&f, "_root.fRel")) a_clip.SetMember("onRelease", f);
				a_clip.SetMember("tabEnabled", RE::GFxValue(false));   // no keyboard focus (its yellow box)
				a_clip.SetMember("_focusrect", RE::GFxValue(false));
			}
			// the One-Handed pictures: loaded once per opening of the book, when the tree opens or its skill is hovered
			void LoadArt(RE::GFxMovieView* a_mv) {
				if (g_artLoaded) return;
				g_artLoaded = true;
				auto load = [&](const std::string& a_clip, const std::string& a_file) {
					RE::GFxValue      c;
					const std::string path = "_root.pageTree.sw2." + a_clip + ".i", url = "FLIP_PerkBook/1h/" + a_file + ".dds";
					if (!a_mv->GetVariable(&c, path.c_str()) || !c.IsDisplayObject()) return;
					RE::GFxValue u(url.c_str());
					c.Invoke("loadMovie", nullptr, &u, 1);
				};
				load("lvA", "lvl_hatch");
				load("lvB", "lvl_ink");
				load("base", "outline");
				for (const char* fd : { "fdT", "fdB" }) {   // the page strips that fade the zoomed sword out at the top and bottom
					RE::GFxValue      c;
					const std::string path = std::string("_root.pageTree.") + fd + ".i", url = std::string("FLIP_PerkBook/1h/") + (fd[2] == 'T' ? "fade_top.dds" : "fade_bot.dds");
					if (a_mv->GetVariable(&c, path.c_str()) && c.IsDisplayObject()) {
						RE::GFxValue u(url.c_str());
						c.Invoke("loadMovie", nullptr, &u, 1);
					}
				}
				for (auto& s : Sword())
					for (const char* st : { "sk", "rd", "hl" }) load(std::string("p_") + s.key + "." + st, std::string(s.key) + "_" + st);
			}
			std::uint32_t g_artBuilt = 0xFFFFFFFF;   // the tree whose art is in sw2 now
			bool          g_olShown = true;          // v25: the thick outer outline (hidden while zoomed in)
			int           g_fadeTint = -1;           // v18: which page strips are loaded (-1 none, 0 plain, 1 One-Handed's tint)
			// v16: an art tree's pictures, made inside sw2 (whose transform the zoom and the grow from the icon already drive):
			// the sections (colour / faint), their borders, the hover glows, the outer outline on top. Once per tree per opening.
			void BuildArt(RE::GFxMovieView* a_mv, std::uint32_t a_av) {
				const auto* t = Art(a_av);
				if (!t || g_artBuilt == a_av) return;
				RE::GFxValue sw;
				if (!a_mv->GetVariable(&sw, "_root.pageTree.sw2") || !sw.IsDisplayObject()) return;
				g_artBuilt = a_av;
				g_hotArt = -1;   // v25 (new clips)
				g_olShown = true;
				for (const char* c : { "lvA", "lvB", "lvM", "base" }) SetBool(a_mv, std::string("_root.pageTree.sw2.") + c + "._visible", false);
				for (auto& s : Sword()) SetBool(a_mv, std::string("_root.pageTree.sw2.p_") + s.key + "._visible", false);   // the old sword
				auto mc = [](RE::GFxValue& a_parent, const std::string& a_name, double a_depth) {
					RE::GFxValue out, m[2]{ RE::GFxValue(a_name.c_str()), RE::GFxValue(a_depth) };
					a_parent.Invoke("createEmptyMovieClip", &out, m, 2);
					return out;
				};
				RE::GFxValue art = mc(sw, "art", 900.0);   // (a new one replaces the last tree's)
				if (!art.IsDisplayObject()) return;
				g_artK = 968.0 / t->H;
				g_artX = 110.5 - t->W * g_artK / 2.0;
				art.SetMember("_x", RE::GFxValue(g_artX));
				art.SetMember("_y", RE::GFxValue(10.0));
				art.SetMember("_xscale", RE::GFxValue(g_artK * 100.0));
				art.SetMember("_yscale", RE::GFxValue(g_artK * 100.0));
				const std::string dir = "FLIP_PerkBook/art/" + std::to_string(a_av) + "/";
				auto pic = [&](RE::GFxValue& a_parent, const std::string& a_name, double a_depth, double a_x, double a_y, double a_scale, const std::string& a_file, bool a_shown) {
					RE::GFxValue h = mc(a_parent, a_name, a_depth);
					if (!h.IsDisplayObject()) return;
					h.SetMember("_x", RE::GFxValue(a_x));
					h.SetMember("_y", RE::GFxValue(a_y));
					h.SetMember("_xscale", RE::GFxValue(a_scale * 100.0));
					h.SetMember("_yscale", RE::GFxValue(a_scale * 100.0));
					h.SetMember("_visible", RE::GFxValue(a_shown));
					RE::GFxValue i = mc(h, "i", 1.0);
					if (!i.IsDisplayObject()) return;
					const std::string url = dir + a_file;   // (the value keeps the pointer: the string must outlive the call)
					RE::GFxValue      u(url.c_str());
					i.Invoke("loadMovie", nullptr, &u, 1);
				};
				RE::GFxValue ed = mc(art, "ed", 800.0), hl = mc(art, "hl", 3.0);   // v21: glows under the pictures, over the outline (1)
				for (int j = 0; j < static_cast<int>(t->secs.size()); ++j) {
					const auto&       s = t->secs[j];
					const std::string n = std::to_string(j);
					RE::GFxValue      p = mc(art, "p" + n, 10.0 + j);
					if (p.IsDisplayObject()) {
						pic(p, "c", 1.0, s.cx0, s.cy0, 1.0, "c" + n + ".dds", false);   // the colour pieces are full size, the rest half
						pic(p, "g", 2.0, s.cx0, s.cy0, t->gS, "g" + n + ".dds", false);
						pic(p, "w", 3.0, s.cx0, s.cy0, t->gS, "g" + n + ".dds", false);   // v22: the same shape drawn white
						White(a_mv, "_root.pageTree.sw2.art.p" + n + ".w");
					}
					if (ed.IsDisplayObject()) pic(ed, "e" + n, 1.0 + j, s.ex0, s.ey0, t->eS, "e" + n + ".dds", true);
				}
				if (t->otiles.empty()) pic(art, "ol", 1.0, 0.0, 0.0, 2.0, "ol.dds", true);
				else if (RE::GFxValue ol = mc(art, "ol", 1.0); ol.IsDisplayObject())   // v18: square tiles of one picture
					for (int n = 0; n < static_cast<int>(t->otiles.size()); ++n)
						pic(ol, "o" + std::to_string(n), 1.0 + n, t->otiles[n].first, t->otiles[n].second, t->oS, "o" + std::to_string(n) + ".dds", true);
				const int tint = TintOf(a_av) == 1 ? 1 : 0;   // v18: the page strips that fade the zoomed tree out, in its page's tint
				if (tint != g_fadeTint) {
					g_fadeTint = tint;
					for (const char* fd : { "fdT", "fdB" }) {
						RE::GFxValue      c;
						const std::string path = std::string("_root.pageTree.") + fd + ".i",
										  url = std::string("FLIP_PerkBook/1h/") + (fd[2] == 'T' ? "fade_top" : "fade_bot") + (tint ? "" : "0") + ".dds";
						if (a_mv->GetVariable(&c, path.c_str()) && c.IsDisplayObject()) {
							RE::GFxValue u(url.c_str());
							c.Invoke("loadMovie", nullptr, &u, 1);
						}
					}
				}
				logger::info("FlipPerkBook: art built for skill {} ({} sections)", a_av, t->secs.size());
			}
			// the section under the mouse (art trees, whole tree in view): the hover map, through sw2's resting transform
			int ArtHit(RE::GFxMovieView* a_mv) {
				const auto* t = Art(g_tree);
				if (!t || t->hit.empty() || g_zoomDef >= 0 || g_artBuilt != g_tree) return -1;
				RE::GFxValue mx, my;
				if (!a_mv->GetVariable(&mx, "_root._xmouse") || !a_mv->GetVariable(&my, "_root._ymouse") || !mx.IsNumber() || !my.IsNumber()) return -1;
				const double u = (mx.GetNumber() - kSX) / kSC, v = (my.GetNumber() - kSY) / kSC;
				const double px = (u - g_artX) / g_artK, py = (v - 10.0) / g_artK;
				const int    gx = static_cast<int>(std::floor(px / t->cell)), gy = static_cast<int>(std::floor(py / t->cell));
				if (gx < 0 || gy < 0 || gx >= t->hw || gy >= t->hh) return -1;
				const int s = static_cast<int>(t->hit[static_cast<std::size_t>(gy) * t->hw + gx]) - 1;
				if (s < 0) return -1;
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k)
					if (g_defs[k].art == s) return k;
				return -1;
			}
			// a level label per perk (the exported 'lab'), beside it, all hidden until Labels shows some
			void MakeLabels(RE::GFxMovieView* a_mv) {
				RE::GFxValue page, lv;
				if (!a_mv->GetVariable(&page, "_root.pageTree") || !page.IsDisplayObject()) return;
				RE::GFxValue mk[2]{ RE::GFxValue("lv"), RE::GFxValue(46.0) };
				page.Invoke("createEmptyMovieClip", &lv, mk, 2);
				if (!lv.IsDisplayObject()) return;
				const bool art = IsArt(g_tree);
				if (art) PlaceBoxes();   // v25
				g_lbA.clear();
				g_lbOn.clear();
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k) {
					const std::string name = "q" + std::to_string(k);
					RE::GFxValue      q, a[3]{ RE::GFxValue("lab"), RE::GFxValue(name.c_str()), RE::GFxValue(1.0 + k) };
					lv.Invoke("attachMovie", &q, a, 3);
					if (!q.IsDisplayObject()) continue;
					const bool box = art && g_defs[k].art >= 0;
					q.SetMember("_x", RE::GFxValue(box ? g_defs[k].bx : g_defs[k].lx));
					q.SetMember("_y", RE::GFxValue(box ? g_defs[k].by : g_defs[k].ly));
					q.SetMember("_visible", RE::GFxValue(false));
					q.SetMember("_alpha", RE::GFxValue(0.0));
					if (box) {   // (no text glow inside a box)
						RE::GFxValue tx, none;
						a_mv->CreateArray(&none);
						if (q.GetMember("tx", &tx) && tx.IsDisplayObject()) tx.SetMember("filters", none);
					}
				}
				RE::GFxValue nm, b[3]{ RE::GFxValue("lab"), RE::GFxValue("nm"), RE::GFxValue(1.0 + g_defs.size()) };   // v25: the hovered one's name
				lv.Invoke("attachMovie", &nm, b, 3);
				if (nm.IsDisplayObject()) {
					nm.SetMember("_visible", RE::GFxValue(false));
					nm.SetMember("_alpha", RE::GFxValue(0.0));
				}
			}
			// v26: the skill level one rank of a perk needs (0: none), learned or not
			float ReqOf(RE::BGSPerk* a_first, int a_rank) {
				RE::BGSPerk* p = a_first;
				for (int n = 0; n < a_rank && p; ++n) p = p->nextPerk;
				if (!p) return 0.f;
				for (auto* c = p->perkConditions.head; c; c = c->next)
					if (c->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetBaseActorValue &&
						reinterpret_cast<std::uintptr_t>(c->data.functionData.params[0]) == g_tree)
						return c->data.comparisonValue.f;
				return 0.f;
			}
			// v26: a point well inside section j (the hover-map cell of that section nearest its middle), in art units
			std::pair<double, double> InsideOf(const ArtTree& t, int j) {
				const auto& s = t.secs[j];
				if (t.hit.empty() || t.cell <= 0) return { s.mx, s.my };
				const double cx = s.mx / t.cell, cy = s.my / t.cell;
				double best = 1e18, bx = s.mx, by = s.my;
				for (int y = 0; y < t.hh; ++y)
					for (int x = 0; x < t.hw; ++x)
						if (t.hit[static_cast<std::size_t>(y) * t.hw + x] == j + 1) {
							const double d = (x + 0.5 - cx) * (x + 0.5 - cx) + (y + 0.5 - cy) * (y + 0.5 - cy);
							if (d < best) best = d, bx = (x + 0.5) * t.cell, by = (y + 0.5) * t.cell;
						}
				return { bx, by };
			}
			void BuildTree(RE::GFxMovieView* a_mv) {
				g_defs.clear();
				g_lines.clear();
				g_links.clear();
				g_linkLines.clear();
				g_byClip.clear();
				RE::GFxValue page, tree;
				a_mv->GetVariable(&page, "_root.pageTree");
				RE::GFxValue mk[2]{ RE::GFxValue("tree"), RE::GFxValue(40.0) };
				page.Invoke("createEmptyMovieClip", &tree, mk, 2);   // a fresh, empty 'tree' (replaces the last one)
				SetBool(a_mv, "_root.pageTree.sw2._visible", IsArt(g_tree));
				if (const auto* t = Art(g_tree)) {   // v16: an art tree, one section per perk rank
					BuildArt(a_mv, g_tree);
					// v26 (user: "the very bottom of the tree should be level 0 perk or level 1 perk, and then it should go
					// upward... every single tree"): the ranks are dealt to the pictures by the level they need, the lowest
					// at the bottom of the picture and upward from there (same level: lower picture first)
					struct Pk
					{
						RE::BGSPerk* first;
						int          rank;
						float        req;
						double       y;
					};
					std::vector<Pk>  pk;
					std::vector<int> order;
					for (int j = 0; j < static_cast<int>(t->secs.size()); ++j) {
						const auto& s = t->secs[j];
						auto*       f = RE::TESDataHandler::GetSingleton()->LookupForm(s.id, s.plugin);
						auto*       perk = f ? f->As<RE::BGSPerk>() : nullptr;
						if (!perk) {
							logger::warn("FlipPerkBook: art section {} ({:X}~{}) is no perk", s.key, s.id, s.plugin);
							continue;
						}
						pk.push_back({ perk, s.rank, ReqOf(perk, s.rank), s.my });
						order.push_back(j);
					}
					std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return t->secs[a].my > t->secs[b].my; });
					std::stable_sort(pk.begin(), pk.end(), [](const Pk& a, const Pk& b) {
						if (a.req != b.req) return a.req < b.req;
						if (a.first == b.first) return a.rank < b.rank;
						return a.y > b.y;
					});
					for (std::size_t i = 0; i < order.size(); ++i) {
						const int   j = order[i];
						const auto& s = t->secs[j];
						Def         d{ pk[i].first, { "sw2.art.p" + std::to_string(j), "sw2.art.ed.e" + std::to_string(j) }, "",
							g_artX + s.mx * g_artK, 10.0 + s.my * g_artK };
						d.rank = pk[i].rank;
						d.art = j;
						d.lx = kSX + (g_artX + s.lx * g_artK) * kSC;
						d.ly = kSY + d.ay * kSC;
						d.side = s.side;
						const auto [ix, iy] = InsideOf(*t, j);
						d.dx = kSX + (g_artX + ix * g_artK) * kSC;
						d.dy = kSY + (10.0 + iy * g_artK) * kSC;
						g_defs.push_back(std::move(d));
					}
					MakeLabels(a_mv);
					return;
				}
				// every other tree: flat from its perk layout (higher grid X is further left, like the stars)
				std::vector<RE::BGSSkillPerkTreeNode*> shown;
				for (auto* n : Nodes(g_tree))
					if (Shown(n)) shown.push_back(n);
				if (shown.empty() || !tree.IsDisplayObject()) return;
				auto pos = [](RE::BGSSkillPerkTreeNode* n) {
					return std::pair<double, double>{ -(static_cast<double>(n->perkGridX) + n->horizontalPosition), static_cast<double>(n->perkGridY) + n->verticalPosition };
				};
				double u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9;
				for (auto* n : shown) {
					auto [u, v] = pos(n);
					u0 = std::min(u0, u);
					u1 = std::max(u1, u);
					v0 = std::min(v0, v);
					v1 = std::max(v1, v);
				}
				const double s = std::min({ 1500.0 / std::max(u1 - u0, 0.5), 700.0 / std::max(v1 - v0, 0.5), 150.0 });
				const double cx = 960.0, by = 900.0;
				auto         at = [&](RE::BGSSkillPerkTreeNode* n) {
                    auto [u, v] = pos(n);
                    return std::pair<double, double>{ cx + (u - (u0 + u1) / 2) * s, by - (v - v0) * s };
				};
				std::unordered_map<RE::BGSSkillPerkTreeNode*, int> idx;
				for (int k = 0; k < static_cast<int>(shown.size()); ++k) idx[shown[k]] = k;
				int depth = 1;
				for (auto* n : shown)
					for (auto* c : n->children) {
						if (!idx.contains(c)) continue;
						auto [x0, y0] = at(n);
						auto [x1, y1] = at(c);
						const std::string lname = "l" + std::to_string(depth);
						RE::GFxValue      ln, a[3]{ RE::GFxValue("line"), RE::GFxValue(lname.c_str()), RE::GFxValue(static_cast<double>(depth)) };
						tree.Invoke("attachMovie", &ln, a, 3);
						++depth;
						if (!ln.IsDisplayObject()) continue;
						g_lines.push_back({ lname, n->perk, c->perk });
						ln.SetMember("_x", RE::GFxValue(x0));
						ln.SetMember("_y", RE::GFxValue(y0));
						ln.SetMember("_xscale", RE::GFxValue(std::hypot(x1 - x0, y1 - y0)));
						ln.SetMember("_rotation", RE::GFxValue(std::atan2(y1 - y0, x1 - x0) * 57.29577951308232));
					}
				for (int k = 0; k < static_cast<int>(shown.size()); ++k) {
					const std::string name = "n" + std::to_string(k);
					RE::GFxValue      nd, a[3]{ RE::GFxValue("node"), RE::GFxValue(name.c_str()), RE::GFxValue(1000.0 + k) };
					tree.Invoke("attachMovie", &nd, a, 3);
					if (!nd.IsDisplayObject()) continue;
					auto [x, y] = at(shown[k]);
					nd.SetMember("_x", RE::GFxValue(x));
					nd.SetMember("_y", RE::GFxValue(y));
					Hook(a_mv, nd);
					g_byClip[name] = static_cast<int>(g_defs.size());
					Def nd2{ shown[k]->perk, { "tree." + name }, {}, x, y };
					nd2.lx = x + 24.0;
					nd2.ly = y;
					g_defs.push_back(std::move(nd2));
				}
				MakeLabels(a_mv);
			}
			// ---- looking closely at one perk: the tree zooms onto it, the rest dims, cards come out of it on the right ----
			constexpr double kZoomTime = 0.35, kCardX = 1590.0, kCardY = 575.0;
			struct Cat
			{
				const char* word;
				const char* title;
				const char* icon;   // a frame label in Interface/skyui/icons_item_psychosteve.swf (the crafting menu's icons), or a picture of ours (a path)
			};
			constexpr std::array<Cat, 18> kCats{ { { "one-handed", "One-Handed", "weapon_sword" }, { "fist", "Fists", "FLIP_PerkBook/fist" },
				{ "unarmed", "Fists", "FLIP_PerkBook/fist" }, { "dagger", "Daggers", "weapon_dagger" }, { "axe", "War Axes", "weapon_waraxe" },
				{ "mace", "Maces", "weapon_mace" }, { "sword", "Swords", "weapon_sword" }, { "shield", "Shields", "armor_shield" },
				{ "bow", "Bows", "weapon_bow" }, { "arrow", "Arrows", "weapon_arrow" }, { "spell", "Spells", "default_destruction" },
				{ "magicka", "Magicka", "potion_magic" }, { "stamina", "Stamina", "potion_stam" }, { "health", "Health", "potion_health" },
				{ "fire", "Fire", "magic_fire" }, { "frost", "Frost", "magic_frost" }, { "shock", "Shock", "magic_shock" },
				{ "armor", "Armor", "armor_body" } } };
			const char* AvIcon(std::uint32_t a_av) {   // a skill's icon in the crafting menu's icon swf
				switch (a_av) {
				case 6: return "weapon_sword";
				case 7: return "weapon_greatsword";
				case 8: return "weapon_bow";
				case 9: return "armor_shield";
				case 10: return "misc_ingot";
				case 11: return "armor_body";
				case 12: return "lightarmor_body";
				case 13: return "misc_goldsack";
				case 14: return "misc_lockpick";
				case 15: return "default_misc";
				case 16: return "default_potion";
				case 17: return "misc_gold";
				case 18: return "default_alteration";
				case 19: return "default_conjuration";
				case 20: return "default_destruction";
				case 21: return "default_illusion";
				case 22: return "default_restoration";
				default: return "soulgem_full";
				}
			}
			const char* TreeIcon() { return AvIcon(g_tree); }
			std::string Lower(std::string a_s) {
				for (auto& ch : a_s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
				return a_s;
			}
			const char* Match(const std::string& a_text) {
				const auto t = Lower(a_text);
				for (auto& c : kCats)
					if (t.find(c.word) != std::string::npos) return c.icon;
				return nullptr;
			}
			const char* IconFor(const std::string& a_text) {
				const char* m = Match(a_text);
				return m ? m : TreeIcon();
			}
			// the cards on the right: a hub's cluster parts; otherwise one card per thing its text is about (a sentence about two
			// things goes on both). Its whole text is on the big card, so text about nothing in particular has no card of its own.
			std::vector<Card> CardsFor(int k) {
				std::vector<Card> out;
				const auto        i = GetDef(k);
				if (auto it = g_parts.find(i.first); it != g_parts.end() && !it->second.empty()) {
					for (auto* p : it->second) {   // its name first ('Fists' gets the fist even if its text says one-handed)
						const char* ic = Match(Name(p));
						out.push_back({ Name(p), Desc(p), ic ? ic : IconFor(Name(p) + " " + Desc(p)) });
					}
				} else {
					const std::string text = Desc(i.next ? i.next : i.first);
					std::string       rest;   // v22: sentences about nothing in particular
					std::size_t       a = 0;
					while (a < text.size()) {
						auto b = text.find(". ", a);
						b = b == std::string::npos ? text.size() : b + 1;
						const std::string sent = text.substr(a, b - a);
						a = b;
						while (a < text.size() && text[a] == ' ') ++a;
						const auto low = Lower(sent);
						bool       any = false;
						for (const auto& c : kCats) {
							if (low.find(c.word) == std::string::npos) continue;
							any = true;
							auto g = std::find_if(out.begin(), out.end(), [&](const Card& e) { return e.title == c.title; });
							if (g == out.end()) out.push_back({ c.title, sent, c.icon });
							else if (g->text.find(sent) == std::string::npos) g->text += " " + sent;
						}
						if (!any) rest += (rest.empty() ? "" : " ") + sent;
					}
					if (!rest.empty() && Flavour(g_defs[k].first)) out.insert(out.begin(), Card{ SkillName(g_tree), rest, TreeIcon() });   // v22
				}
				if (out.size() > 6) out.resize(6);
				return out;
			}
			// card slots round (kCardX, kCardY): 1 centre, 2 side by side, 3 a triangle, 4 a diamond, 5-6 two columns
			std::pair<double, double> Slot(int i, int n, double& a_scale) {
				a_scale = n <= 3 ? 0.95 : (n == 4 ? 0.74 : 0.72);
				if (n == 1) return { 0.0, 0.0 };
				if (n == 2) return { i == 0 ? -124.0 : 124.0, 0.0 };
				if (n == 3) {
					constexpr std::array<std::pair<double, double>, 3> t{ { { 0.0, -175.0 }, { -124.0, 175.0 }, { 124.0, 175.0 } } };
					return t[i];
				}
				if (n == 4) {
					constexpr std::array<std::pair<double, double>, 4> d{ { { 0.0, -250.0 }, { -120.0, 0.0 }, { 120.0, 0.0 }, { 0.0, 250.0 } } };
					return d[i];
				}
				if (n == 5 && i == 4) return { 0.0, 255.0 };
				return { i % 2 == 0 ? -100.0 : 100.0, -255.0 + (i / 2) * 255.0 };
			}
			// a text field's html at the largest font size (a_size down to a_min) whose text fits a_maxH
			void FitText(RE::GFxMovieView* a_mv, const std::string& a_path, const std::string& a_html, int a_size, int a_min, double a_maxH) {
				for (int z = a_size; z >= a_min; --z) {
					Set(a_mv, a_path + ".htmlText", "<font size='" + std::to_string(z) + "'>" + a_html + "</font>");
					RE::GFxValue h;
					if (!a_mv->GetVariable(&h, (a_path + ".textHeight").c_str()) || !h.IsNumber() || h.GetNumber() <= a_maxH) return;
				}
			}
			std::string CardPath(int i) { return "_root.pageTree.cards.c" + std::to_string(i); }
			void BuildCards(RE::GFxMovieView* a_mv, int k) {
				g_cards = CardsFor(k);
				g_cardHover = -1;
				RE::GFxValue page, box;
				a_mv->GetVariable(&page, "_root.pageTree");
				RE::GFxValue mk[2]{ RE::GFxValue("cards"), RE::GFxValue(60.0) };
				page.Invoke("createEmptyMovieClip", &box, mk, 2);
				if (!box.IsDisplayObject()) return;
				for (int c = 0; c < static_cast<int>(g_cards.size()); ++c) {
					const std::string name = "c" + std::to_string(c);
					RE::GFxValue      cd, a[3]{ RE::GFxValue("card"), RE::GFxValue(name.c_str()), RE::GFxValue(1.0 + c) };
					box.Invoke("attachMovie", &cd, a, 3);
					if (!cd.IsDisplayObject()) continue;
					g_cards[c].depth = 1 + c;
					cd.SetMember("_alpha", RE::GFxValue(0.0));
					Hook(a_mv, cd);
					std::string title = g_cards[c].title;
					for (auto& ch : title) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
					Set(a_mv, CardPath(c) + ".fl.front.tN.htmlText", title);
					FitText(a_mv, CardPath(c) + ".fl.back.tB", "<b>" + title + "</b><br>" + g_cards[c].text, 17, 11, 214.0);
					SetBool(a_mv, CardPath(c) + ".fl.back._visible", false);
					const std::string icon = g_cards[c].icon.find('/') != std::string::npos ? g_cards[c].icon + ".dds" : std::string("skyui/icons_item_psychosteve.swf");
					const std::array<std::pair<const char*, std::string>, 4> loads{ { { ".fl.front.ico.i", icon }, { ".fl.back.icoB.i", icon },
						{ ".fl.front.bg.i", "FLIP_PerkBook/card_dark.dds" }, { ".fl.back.bg.i", "FLIP_PerkBook/card_light.dds" } } };
					for (const auto& [hp, url] : loads) {
						RE::GFxValue      ic;
						const std::string ip = CardPath(c) + hp;
						if (a_mv->GetVariable(&ic, ip.c_str()) && ic.IsDisplayObject()) {
							RE::GFxValue u(url.c_str());
							ic.Invoke("loadMovie", nullptr, &u, 1);
						}
					}
				}
			}
			// once the icon swf is in: its frame for this card, fitted into 110 px round the holder
			bool FitOne(RE::GFxMovieView* a_mv, const std::string& a_path, const std::string& a_label, double a_size) {
				RE::GFxValue ic;
				if (!a_mv->GetVariable(&ic, a_path.c_str()) || !ic.IsDisplayObject()) return false;
				if (a_label.find('/') == std::string::npos) {   // a frame of the icon swf (a picture of ours is only fitted)
					RE::GFxValue lbl(a_label.c_str());
					if (!ic.Invoke("gotoAndStop", nullptr, &lbl, 1)) return false;
				}
				ic.SetMember("_xscale", RE::GFxValue(100.0));
				ic.SetMember("_yscale", RE::GFxValue(100.0));
				RE::GFxValue b;
				if (!ic.Invoke("getBounds", &b, &ic, 1) || !b.IsObject()) return false;
				RE::GFxValue x0, x1, y0, y1;
				b.GetMember("xMin", &x0);
				b.GetMember("xMax", &x1);
				b.GetMember("yMin", &y0);
				b.GetMember("yMax", &y1);
				if (!x0.IsNumber() || !x1.IsNumber() || !y0.IsNumber() || !y1.IsNumber()) return false;
				const double w = x1.GetNumber() - x0.GetNumber(), h = y1.GetNumber() - y0.GetNumber();
				if (w < 1.0 || h < 1.0 || w > 5000.0) return false;   // not loaded yet
				const double s = a_size / std::max(w, h);
				ic.SetMember("_xscale", RE::GFxValue(s * 100.0));
				ic.SetMember("_yscale", RE::GFxValue(s * 100.0));
				ic.SetMember("_x", RE::GFxValue(-(x0.GetNumber() + x1.GetNumber()) / 2.0 * s));
				ic.SetMember("_y", RE::GFxValue(-(y0.GetNumber() + y1.GetNumber()) / 2.0 * s));
				return true;
			}
			// once the icon swf is in: its frame for this card, fitted round the holders (front 110 px, back 52 px)
			void FitIcon(RE::GFxMovieView* a_mv, int c) {
				const bool f = FitOne(a_mv, CardPath(c) + ".fl.front.ico.i", g_cards[c].icon, 120.0);
				const bool k = FitOne(a_mv, CardPath(c) + ".fl.back.icoB.i", g_cards[c].icon, 40.0);
				g_cards[c].iconDone = f && k;
			}
			// the big card on the left of a zoomed perk: its name, rank and whole text
			void BigCard(RE::GFxMovieView* a_mv) {
				if (g_zoomDef < 0) return;
				if (!g_bigLoaded) {
					RE::GFxValue h;
					if (a_mv->GetVariable(&h, "_root.pageTree.big.bg.i") && h.IsDisplayObject()) {
						RE::GFxValue u("FLIP_PerkBook/card_big.dds");
						h.Invoke("loadMovie", nullptr, &u, 1);
						g_bigLoaded = true;
					}
				}
				const auto  i = GetDef(g_zoomDef);
				auto*       shown = i.next ? i.next : i.first;
				std::string name = Name(shown);
				for (auto& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
				FitText(a_mv, "_root.pageTree.big.bName", name, 32, 22, 90.0);
				Set(a_mv, "_root.pageTree.big.bRank.htmlText", i.ranks > 1 ? "RANK " + std::to_string(i.owned) + " / " + std::to_string(i.ranks) :
				                                                (i.owned > 0 ? std::string("LEARNED") : std::string("NOT LEARNED YET")));
				std::string text = Desc(shown);
				if (const auto* fl = Flavour(g_defs[g_zoomDef].first)) text = "<i>" + *fl + "</i>";   // v22: the story; the effects are on the cards
				else if (auto it = g_parts.find(i.first); text.empty() && it != g_parts.end())   // a hub without its own text: its parts
					for (auto* p : it->second) text += (text.empty() ? "" : "<br><br>") + std::string("<b>") + Name(p) + "</b><br>" + Desc(p);
				FitText(a_mv, "_root.pageTree.big.bText", text, 21, 12, 392.0);
			}
			std::string ZoomClip() { return IsArt(g_tree) ? "_root.pageTree.sw2" : "_root.pageTree.tree"; }
			void SetZoomTransform(RE::GFxMovieView* a_mv, double e) {
				const bool   art = IsArt(g_tree);
				const double bs = art ? kSC : 1.0, bx = art ? kSX : 0.0, by = art ? kSY : 0.0;
				double       s = bs, x = bx, y = by;
				if (g_zoomDef >= 0) {
					const auto&  d = g_defs[g_zoomDef];
					const double zs = art ? 1.8 : 2.0, tx = 960.0 - d.ax * zs, ty = 560.0 - d.ay * zs;   // the perk in the middle
					s = bs + (zs - bs) * e;
					x = bx + (tx - bx) * e;
					y = by + (ty - by) * e;
				}
				SetNum(a_mv, ZoomClip() + "._rotation", 0.0);
				SetNum(a_mv, ZoomClip() + "._xscale", s * 100.0);
				SetNum(a_mv, ZoomClip() + "._yscale", s * 100.0);
				SetNum(a_mv, "_root.pageTree.tTitle._alpha", 0.0);   // the name is on the big card now
				SetBool(a_mv, "_root.pageTree.lv._visible", g_zoomDef < 0);   // level labels only on the whole tree
				for (const char* fd : { "_root.pageTree.fdT", "_root.pageTree.fdB" }) {   // the zoomed sword fades into the page
					SetBool(a_mv, std::string(fd) + "._visible", art && e > 0.001);   // v18: every art tree (the strips are in its tint)
					SetNum(a_mv, std::string(fd) + "._alpha", 100.0 * e);
				}
				SetNum(a_mv, "_root.pageTree.keyP._x", 1292.0 + (760.0 - 1292.0) * e);   // the key prompt goes under the perk
				SetBool(a_mv, "_root.pageTree.big._visible", e > 0.001);   // the big card opens on the left and stays still
				SetNum(a_mv, "_root.pageTree.big._alpha", 100.0 * e);
				SetNum(a_mv, "_root.pageTree.big._x", 300.0 + 40.0 * e);
				SetNum(a_mv, "_root.pageTree.big._xscale", 90.0 + 10.0 * e);
				SetNum(a_mv, "_root.pageTree.big._yscale", 90.0 + 10.0 * e);
				SetNum(a_mv, ZoomClip() + "._x", x);
				SetNum(a_mv, ZoomClip() + "._y", y);
				const double dim = 100.0 - 72.0 * e;
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k)
					for (std::size_t c = 0; c < g_defs[k].clips.size(); ++c)
						if (g_defs[k].art < 0 || c == 0)   // v18: an art tree's borders (clip 1) and outline stay fully black: only pictures dim
							SetNum(a_mv, "_root.pageTree." + g_defs[k].clips[c] + "._alpha", k == g_zoomDef ? 100.0 : dim);
				// cards fly out of the perk to their slots, bob a little, and flip to the hovered one's back
				if (g_zoomDef < 0) return;
				const auto&  d = g_defs[g_zoomDef];
				const double px = x + d.ax * s, py = y + d.ay * s, t = Now();
				const int    n = static_cast<int>(g_cards.size());
				for (int c = 0; c < n; ++c) {
					auto&        cd = g_cards[c];
					const double want = c == g_cardHover ? 1.0 : 0.0, step = std::min(t - g_lastT, 0.1) * 3.5;
					cd.flip = cd.flip < want ? std::min(want, cd.flip + step) : std::max(want, cd.flip - step);
					double       sc = 1.0;
					const auto   [sx, sy] = Slot(c, n, sc);
					const double ec0 = std::clamp(e * 1.35 - c * 0.07, 0.0, 1.0), ec = ec0 * ec0 * (3.0 - 2.0 * ec0);
					const double grow = cd.flip * cd.flip * (3.0 - 2.0 * cd.flip), k = sc * (0.25 + 0.75 * ec) * (1.0 + 0.3 * grow);   // the hovered one grows
					const double bob = 7.0 * std::sin(t * 1.7 + c * 1.3) * ec * (1.0 - grow);
					const double hw = 120.0 * k, hh = 168.0 * k;   // and stays on the page
					const double cx = std::clamp(kCardX + sx, 1345.0 + hw, 1840.0 - hw), cy = std::clamp(kCardY + sy, 195.0 + hh, 960.0 - hh);
					const auto   cp = CardPath(c);
					SetNum(a_mv, cp + "._x", px + (cx - px) * ec);
					SetNum(a_mv, cp + "._y", py + (cy - py) * ec + bob);
					SetNum(a_mv, cp + "._rotation", 1.4 * std::sin(t * 1.1 + c * 2.1) * ec * (1.0 - grow));
					SetNum(a_mv, cp + "._xscale", k * 100.0);
					SetNum(a_mv, cp + "._yscale", k * 100.0);
					SetNum(a_mv, cp + "._alpha", 100.0 * ec);
					SetNum(a_mv, cp + ".fl._xscale", std::abs(std::cos(cd.flip * 3.14159265)) * 100.0);
					SetBool(a_mv, cp + ".fl.front._visible", cd.flip < 0.5);
					SetBool(a_mv, cp + ".fl.back._visible", cd.flip >= 0.5);
					if (!cd.iconDone) FitIcon(a_mv, c);
				}
				// stacking: the hovered card on top, then any still shrinking back (the larger above), then the resting ones
				std::vector<int> order(n);
				for (int c = 0; c < n; ++c) order[c] = c;
				auto key = [&](int c) { return c == g_cardHover ? 2.0 : g_cards[c].flip; };
				std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return key(x) < key(y); });
				for (int k = 0; k < n; ++k) {
					const int c = order[k], want = key(c) > 0.0 ? 30 + k : 1 + c;
					if (g_cards[c].depth == want) continue;
					RE::GFxValue cd;
					if (!a_mv->GetVariable(&cd, CardPath(c).c_str()) || !cd.IsDisplayObject()) continue;
					RE::GFxValue dp(static_cast<double>(want));
					cd.Invoke("swapDepths", nullptr, &dp, 1);
					for (auto& o : g_cards)
						if (o.depth == want) o.depth = g_cards[c].depth;   // whoever was there took its old place
					g_cards[c].depth = want;
				}
			}
			void ZoomIn(RE::GFxMovieView* a_mv, int k) {
				if (k < 0 || k >= static_cast<int>(g_defs.size())) return;
				g_zoomDef = k;
				g_zoomIn = true;
				g_zoom = 0.0;
				BuildCards(a_mv, k);
				Play(Snd::kForward);
				Paint(a_mv);
				Panel(a_mv, k);
			}
			void ZoomOut() {
				if (g_zoomDef < 0 || !g_zoomIn) return;
				g_zoomIn = false;
				Play(Snd::kBack);
			}
			void ResetZoom(RE::GFxMovieView* a_mv) {   // at once (leaving the tree)
				const int k = g_zoomDef;
				g_zoomDef = -1;
				g_zoom = 0.0;
				g_zoomIn = false;
				g_cards.clear();
				g_cardHover = -1;
				RE::GFxValue page, box;
				if (a_mv->GetVariable(&page, "_root.pageTree")) {
					RE::GFxValue mk[2]{ RE::GFxValue("cards"), RE::GFxValue(60.0) };
					page.Invoke("createEmptyMovieClip", &box, mk, 2);   // an empty one in place of the cards
				}
				if (k >= 0 || g_page == 1) SetZoomTransform(a_mv, 0.0);
			}
			void StepZoom(RE::GFxMovieView* a_mv, double dt) {
				if (g_zoomDef < 0) return;
				g_zoom = std::clamp(g_zoom + (g_zoomIn ? dt : -dt) / kZoomTime, 0.0, 1.0);
				const double e = g_zoom * g_zoom * (3.0 - 2.0 * g_zoom);
				SetZoomTransform(a_mv, e);
				if (!g_zoomIn && g_zoom <= 0.0) {
					ResetZoom(a_mv);
					Paint(a_mv);
					Panel(a_mv, -1);
				}
			}
			void ShowSkills(RE::GFxMovieView* a_mv) {
				if (g_zoomDef >= 0) ResetZoom(a_mv);
				g_holding = false;
				StopCharge();
				g_page = 0;
				g_hover = g_sel = -1;
				g_transDir = 0;
				SetBool(a_mv, "_root.pageSkills._visible", true);
				SetBool(a_mv, "_root.pageTree._visible", false);
				SetNum(a_mv, "_root.pageSkills._alpha", 100.0);
				SetNum(a_mv, "_root.pageTree._alpha", 100.0);
				SetNum(a_mv, "_root.tint._alpha", 0.0);
				for (int i = 0; i < 18; ++i) {
					const std::string c = "_root.pageSkills.sk" + std::to_string(i);
					SetNum(a_mv, c + ".icoG._alpha", 100.0);
					SetNum(a_mv, c + ".rb._alpha", 100.0);
					SetNum(a_mv, c + ".rb._y", 152.0);
					SetNum(a_mv, c + ".rb._xscale", 100.0);
				}
				Cards(a_mv);
				Head(a_mv);
			}
			void ShowTree(RE::GFxMovieView* a_mv, std::uint32_t a_av) {
				g_page = 1;
				g_tree = a_av;
				g_hover = g_sel = -1;
				SetBool(a_mv, "_root.pageSkills._visible", false);
				SetBool(a_mv, "_root.pageTree._visible", true);
				BuildTree(a_mv);
				ResetZoom(a_mv);
				const float base = PC()->AsActorValueOwner()->GetBaseActorValue(static_cast<RE::ActorValue>(a_av));
				std::string t = SkillName(a_av) + "  " + Num(base);
				for (auto& ch : t) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
				Set(a_mv, "_root.pageTree.tTree.htmlText", t);
				g_holding = false;
				StopCharge();
				Paint(a_mv);
				Panel(a_mv, -1);
				Head(a_mv);
				if (const int tf = TintOf(a_av)) Goto(a_mv, "_root.tint", tf);
				SetNum(a_mv, "_root.tint._alpha", TintAlpha(a_av));
				logger::info("FlipPerkBook: {} ({} perks)", SkillName(a_av), g_defs.size());
			}
			// ---- into a tree and back: the skill's icon grows (and turns upright) into the tree while the pages cross-fade ----
			void Morph(RE::GFxMovieView* a_mv, double e) {
				const auto [cx0, cy0] = CardCenter(std::max(g_transCard, 0));
				const bool art = IsArt(g_tree);
				// from: the icon on the card (upright, 152 px for the art's 968 units), to: the tree in place
				const double px = art ? 110.5 : 960.0, py = art ? 494.0 : 560.0;          // the clip point that travels
				const ArtTree* at = art ? Art(g_tree) : nullptr;   // a long picture lies tilted on its card: it turns upright as it grows
				const double s0 = at ? 152.0 / 968.0 * at->iconK : 0.18, s1 = art ? kSC : 1.0, r0 = at ? at->tilt : 0.0;
				const double x1 = art ? kSX + px * kSC : 960.0, y1 = art ? kSY + py * kSC : 560.0;
				const double s = s0 + (s1 - s0) * e, rot = r0 * (1.0 - e), cx = cx0 + (x1 - cx0) * e, cy = cy0 + (y1 - cy0) * e;
				const double a = rot * 3.14159265358979 / 180.0;
				SetNum(a_mv, ZoomClip() + "._rotation", rot);
				SetNum(a_mv, ZoomClip() + "._xscale", s * 100.0);
				SetNum(a_mv, ZoomClip() + "._yscale", s * 100.0);
				SetNum(a_mv, ZoomClip() + "._x", cx - s * (px * std::cos(a) - py * std::sin(a)));
				SetNum(a_mv, ZoomClip() + "._y", cy - s * (px * std::sin(a) + py * std::cos(a)));
				SetNum(a_mv, "_root.pageSkills._alpha", 100.0 * std::clamp(1.0 - e * 1.8, 0.0, 1.0));
				SetNum(a_mv, "_root.pageTree._alpha", 100.0 * std::clamp(e * 12.0, 0.0, 1.0));
				SetNum(a_mv, "_root.pageSkills.sk" + std::to_string(std::max(g_transCard, 0)) + ".icoG._alpha", 100.0 * std::clamp(1.0 - e * 12.0, 0.0, 1.0));
				{   // the moving card's ribbon slides down and fades first (by time: e is quick at the start)
					const std::string rb = "_root.pageSkills.sk" + std::to_string(std::max(g_transCard, 0)) + ".rb";
					const double      k = std::clamp(g_trans * 5.0, 0.0, 1.0), q = k * k * (3.0 - 2.0 * k);
					SetNum(a_mv, rb + "._alpha", 100.0 * (1.0 - q));
					SetNum(a_mv, rb + "._y", 152.0 + 26.0 * q);
					SetNum(a_mv, rb + "._xscale", 100.0 - 25.0 * q);
				}
				SetNum(a_mv, "_root.tint._alpha", TintAlpha(g_tree) * e);
			}
			void EnterTree(RE::GFxMovieView* a_mv, int i) {
				Play(Snd::kForward);
				ShowTree(a_mv, kOrder[i]);
				SetBool(a_mv, "_root.pageSkills._visible", true);   // it fades out under the growing tree
				g_transCard = i;
				g_transDir = 1;
				g_trans = 0.0;
				Morph(a_mv, 0.0);
			}
			void LeaveTree(RE::GFxMovieView* a_mv) {
				if (g_zoomDef >= 0) ResetZoom(a_mv);
				g_holding = false;
				StopCharge();
				Play(Snd::kBack);
				g_transCard = -1;
				for (int i = 0; i < 18; ++i)
					if (kOrder[i] == g_tree) g_transCard = i;
				if (g_transCard < 0) {
					ShowSkills(a_mv);
					return;
				}
				SetBool(a_mv, "_root.pageSkills._visible", true);
				Cards(a_mv);
				g_transDir = -1;
				g_trans = 1.0;
				SetBool(a_mv, "_root.pageTree.lv._visible", false);
				Morph(a_mv, 1.0);   // at once: the skills page was drawn fully for a frame (the flicker)
			}
			void StepTrans(RE::GFxMovieView* a_mv, double dt) {
				if (g_transDir == 0) return;
				g_trans = std::clamp(g_trans + g_transDir * dt / kTransTime, 0.0, 1.0);
				const double u = 1.0 - g_trans;
				Morph(a_mv, 1.0 - u * u * u);   // ease-out: quick near the icon (the picture swap is hardly seen), slow into place
				if (g_transDir > 0 && g_trans >= 1.0) {
					g_transDir = 0;
					SetBool(a_mv, "_root.pageSkills._visible", false);
					SetNum(a_mv, "_root.pageSkills._alpha", 100.0);
					SetNum(a_mv, "_root.pageSkills.sk" + std::to_string(g_transCard) + ".icoG._alpha", 100.0);
					SetZoomTransform(a_mv, 0.0);
				} else if (g_transDir < 0 && g_trans <= 0.0) {
					ShowSkills(a_mv);
					SetZoomTransform(a_mv, 0.0);
				}
			}
			void Learn(RE::GFxMovieView* a_mv, int k) {
				auto*      pc = PC();
				const auto i = GetDef(k);
				if (!CanLearn(i)) return;
				pc->AddPerk(i.next);
				if (!pc->HasPerk(i.next)) { logger::warn("FlipPerkBook: {:08X} wasn't added", i.next->GetFormID()); return; }
				pc->GetGameStatsData().perkCount -= 1;
				logger::info("FlipPerkBook: learned {} ({:08X})", Name(i.next), i.next->GetFormID());
				RefreshStars();
				Head(a_mv);
			}
			std::atomic<bool> g_fadeOut{ false };   // closing: the book fades out (Tick) while the skills menu closes beneath it
			double            g_fadeAt = 0.0;
			void CloseAll() {
				g_suppress = true;
				g_fadeOut = true;
				RE::UIMessageQueue::GetSingleton()->AddMessage("StatsMenu", RE::UI_MESSAGE_TYPE::kHide, nullptr);   // the book goes once it has closed
			}
			std::string Str(RE::GFxMovieView* a_mv, const char* a_path) {
				RE::GFxValue v;
				if (a_mv->GetVariable(&v, a_path) && v.IsString() && v.GetString()) return v.GetString();
				return {};
			}
			// ---- v19 (Dec 11, user): the level-up window as a parchment card. Interface/levelupmenu.swf (FLIP - Perk Trees, over
			// Norden UI's): 18 dark banners in columns of 4 / 5 / 5 / 4 (the book's skill order), each with the skill's white
			// icon, its level and - n +; the hovered skill's name and what the next point costs on the header line; Health /
			// Magicka / Stamina along the bottom (picking one finishes the level-up). Static Skill Leveling still does the
			// points: its script calls _root.LevelUpMenu_mc.setSkillCaps / setLevelingSettings / setPlayer (kept as strings
			// capsS / lvsS by the swf); the pick sends SSL's own mod event SSL_SkillsDistributionCompleted ("d0;...;d17" in
			// actor value order from One-Handed, points left) and then the game's addHealth / addMagicka / addStamina, as Norden
			// UI's window did. Driven here from the mouse position (UI task every 16 ms while the window is open).
			namespace Lvl {
				constexpr double             kCX = 160.0, kCY = 96.0, kCW = 1600.0, kCH = 888.0, kBW = 336.0, kBH = 88.0, kGap = 16.0, kAW = 420.0, kAH = 92.0;
				constexpr std::array<int, 4> kRows{ 4, 5, 5, 4 };
				std::atomic<bool>            g_open{ false };   // the level-up window is open
				std::atomic<int>             g_clicks{ 0 };     // left clicks since the last look
				RE::GFxMovieView*            g_mv = nullptr;
				bool                         g_ready = false, g_done = false, g_dirty = true;
				bool                         g_conf = false, g_waitBox = false;   // our confirmation card is up / v23: YES sent, the game's box to answer
				double                       g_boxAt = 0.0;
				int                          g_pickA = 0, g_confH = -1;
				double                       g_pickAt = 0.0;
				double                       g_t0 = 0.0;
				int                          g_hover = -1, g_left = 0, g_total = 0, g_maxUp = 0, g_gain = 10;   // hover: banner 0..17, 100+ attribute
				std::array<int, 18>          g_base{}, g_cap{}, g_add{};   // by actor value - 6
				std::array<int, 4>           g_cost{};
				constexpr std::array<int, 3> kAttr{ 0, 2, 1 };   // v22 (user): left to right Health, Stamina, Magicka (0 health, 1 magicka, 2 stamina)
				std::array<double, 21>       g_lp{}, g_lb{};      // v22: per banner (0..17) / attribute (18..20): how far it has risen, its icon's sway
				double                       g_lt = 0.0;
				std::pair<double, double>    Pos(int i) {   // banner i (book order) top-left
					int c = 0, r = i;
					while (c < 3 && r >= kRows[c]) r -= kRows[c++];
					const double y0 = kCY + 168.0 + std::floor((5 - kRows[c]) * (kBH + kGap) / 2.0);
					return { kCX + 96.0 + c * (kBW + 32.0), y0 + r * (kBH + kGap) };
				}
				std::pair<double, double> APos(int a) { return { 960.0 - (3.0 * kAW + 80.0) / 2.0 + a * (kAW + 40.0), kCY + kCH - 58.0 - kAH }; }
				int Cost(int v) { return v < 25 ? g_cost[0] : v < 50 ? g_cost[1] : v < 75 ? g_cost[2] : g_cost[3]; }
				int Val(int s) { return g_base[s] + g_add[s]; }
				bool CanUp(int s) { return g_ready && !g_done && Cost(Val(s)) <= g_left && g_add[s] < g_maxUp && Val(s) < g_cap[s]; }
				std::vector<int> Ints(const std::string& a_s) {
					std::vector<int> v;
					std::stringstream ss(a_s);
					for (std::string t; std::getline(ss, t, ',');) v.push_back(std::atoi(t.c_str()));
					return v;
				}
				void Load(RE::GFxMovieView* a_mv, const std::string& a_path, const std::string& a_url) {
					RE::GFxValue h;
					if (!a_mv->GetVariable(&h, a_path.c_str()) || !h.IsDisplayObject()) return;
					RE::GFxValue u(a_url.c_str());
					h.Invoke("loadMovie", nullptr, &u, 1);
				}
				void ReadBase() {
					auto* av = PC()->AsActorValueOwner();
					for (int s = 0; s < 18; ++s) g_base[s] = static_cast<int>(std::lround(av->GetBaseActorValue(static_cast<RE::ActorValue>(s + 6))));
				}
				void Start(RE::GFxMovieView* a_mv) {   // a new window: pictures, fresh state
					g_mv = a_mv;
					a_mv->SetVariable("_root.flipInit", RE::GFxValue(true));
					g_ready = g_done = false;
					g_dirty = true;
					g_add.fill(0);
					g_cap.fill(100);
					g_hover = -1;
					g_left = g_total = 0;
					g_t0 = g_lt = Now();
					g_clicks = 0;
					g_lp.fill(0.0);
					g_lb.fill(0.0);
					ReadBase();
					if (auto* gs = RE::GameSettingCollection::GetSingleton())
						if (auto* st = gs->GetSetting("iAVDhmsLevelUp")) g_gain = st->GetSInt();
					Load(a_mv, "_root.card.i", "FLIP_PerkBook/lvl/card.dds");
					Load(a_mv, "_root.cf.bg.i", "FLIP_PerkBook/lvl/confirm.dds");   // v20
					for (const char* b : { "y", "n" }) {
						Load(a_mv, std::string("_root.cf.") + b + ".bg.i", "FLIP_PerkBook/lvl/btn.dds");
						Load(a_mv, std::string("_root.cf.") + b + ".gl.i", "FLIP_PerkBook/lvl/glow_n.dds");   // v24
					}
					Set(a_mv, "_root.cf.y.tx.htmlText", "YES");
					Set(a_mv, "_root.cf.n.tx.htmlText", "NO");
					SetBool(a_mv, "_root.cf._visible", false);
					g_conf = g_waitBox = false;
					for (int i = 0; i < 18; ++i) {
						const std::string b = "_root.b" + std::to_string(i);
						Load(a_mv, b + ".bg.i", "FLIP_PerkBook/lvl/banner.dds");
						Load(a_mv, b + ".gl.i", "FLIP_PerkBook/lvl/glow_b.dds");   // v24
						Load(a_mv, b + ".ic.i", "FLIP_PerkBook/art/" + std::to_string(kOrder[i]) + "/icon_solid.dds");
					}
					const std::array<const char*, 3> names{ "HEALTH", "MAGICKA", "STAMINA" };
					for (int a = 0; a < 3; ++a) {
						Load(a_mv, "_root.a" + std::to_string(a) + ".bg.i", "FLIP_PerkBook/lvl/attr.dds");
						Load(a_mv, "_root.a" + std::to_string(a) + ".gl.i", "FLIP_PerkBook/lvl/glow_a.dds");   // v24
						Load(a_mv, "_root.a" + std::to_string(a) + ".ic.i", "FLIP_PerkBook/lvl/potion" + std::to_string(kAttr[a]) + ".dds");   // v22
						Set(a_mv, "_root.a" + std::to_string(a) + ".tx.htmlText", std::string(names[kAttr[a]]) + "  +" + std::to_string(g_gain));
					}
					logger::info("FlipPerkBook: level-up card opened (level {})", PC()->GetLevel());
				}
				void Data(RE::GFxMovieView* a_mv) {   // Static Skill Leveling's numbers have come (its script waits for the last level-up's skills)
					const auto caps = Ints(Str(a_mv, "_root.capsS")), lvs = Ints(Str(a_mv, "_root.lvsS"));
					if (caps.size() < 18 || lvs.size() < 7) return;
					for (int s = 0; s < 18; ++s) g_cap[s] = caps[s];
					g_maxUp = lvs[1];
					g_total = g_left = (std::max)(0, lvs[2]);
					for (int k = 0; k < 4; ++k) g_cost[k] = (std::max)(1, lvs[3 + k]);
					ReadBase();
					g_ready = g_dirty = true;
					logger::info("FlipPerkBook: level-up card: {} points, {} raises per skill, costs {}/{}/{}/{} (after {:.1f} s)", g_total, g_maxUp, g_cost[0], g_cost[1],
						g_cost[2], g_cost[3], Now() - g_t0);
				}
				int Hit(double x, double y, int& a_part) {   // banner (0..17, part 1 minus, 2 plus) or attribute (100+)
					a_part = 0;
					for (int i = 0; i < 18; ++i) {
						const auto [bx, by] = Pos(i);
						const double lx = x - bx, ly = y - by;
						if (lx < 0 || ly < 0 || lx > kBW || ly > kBH) continue;
						if (std::abs(ly - kBH / 2) < 32) {
							if (std::abs(lx - 214) < 24) a_part = 1;
							else if (std::abs(lx - 298) < 26) a_part = 2;
						}
						return i;
					}
					for (int a = 0; a < 3; ++a) {
						const auto [ax, ay] = APos(a);
						const double lx = x - ax, ly = y - ay;
						if (lx >= 0 && ly >= 0 && lx <= kAW && ly <= kAH) return 100 + a;
					}
					return -1;
				}
				void Paint(RE::GFxMovieView* a_mv) {
					g_dirty = false;
					Set(a_mv, "_root.tLevel.htmlText", "LEVEL " + std::to_string(PC()->GetLevel()));
					Set(a_mv, "_root.tPts.htmlText", g_ready ? std::to_string(g_left) + " / " + std::to_string(g_total) : std::string("..."));
					for (int i = 0; i < 18; ++i) {
						const int         s = static_cast<int>(kOrder[i]) - 6;
						const std::string b = "_root.b" + std::to_string(i), on = "#D6B274", off = "#6E5638";
						Set(a_mv, b + ".tv.htmlText", "<font color='" + std::string(g_add[s] > 0 ? "#A6D98A" : "#F2E2BC") + "'>" + std::to_string(Val(s)) + "</font>");
						Set(a_mv, b + ".tm.htmlText", "<font color='" + (g_add[s] > 0 && !g_done ? on : off) + "'>\xE2\x80\x93</font>");   // (an en dash)
						Set(a_mv, b + ".tn.htmlText", std::to_string(g_add[s]));
						Set(a_mv, b + ".tp.htmlText", "<font color='" + (CanUp(s) ? on : off) + "'>+</font>");
					}   // (v22: no rims - the hovered one rises, Pop)
					std::string name, info;
					if (g_hover >= 0 && g_hover < 18) {
						const int s = static_cast<int>(kOrder[g_hover]) - 6, v = Val(s);
						name = SkillName(kOrder[g_hover]);
						for (auto& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
						info = std::to_string(g_base[s]) + (g_add[s] > 0 ? "  >  " + std::to_string(v) : std::string());
						if (!g_ready) info += "      checking...";
						else if (v >= g_cap[s]) info += "      at its cap for now (" + std::to_string(g_cap[s]) + ")";
						else if (g_add[s] >= g_maxUp) info += "      " + std::to_string(g_maxUp) + " per skill each level";
						else if (Cost(v) > g_left) info += "      the next point costs " + std::to_string(Cost(v)) + ", not enough left";
						else info += "      next point costs " + std::to_string(Cost(v));
					} else if (g_hover >= 100) {
						const std::array<const char*, 3> n{ "HEALTH", "MAGICKA", "STAMINA" };
						name = n[kAttr[g_hover - 100]];
						info = "+" + std::to_string(g_gain) + ", and this finishes the level-up";
					}
					Set(a_mv, "_root.tName.htmlText", name);
					Set(a_mv, "_root.tInfo.htmlText", info);
					Set(a_mv, "_root.tHint.htmlText", g_ready || g_done ? "Spend your points, then pick what grows: that finishes the level-up" : "Checking your skills...");
				}
				// v22 (user): the hovered banner / attribute's icon sways a little while hovered (as on the skills page), easing
				// back after; v24: it glows (no rise, no shadow)
				void Pop(RE::GFxMovieView* a_mv) {
					const double now = Now(), dt = std::clamp(now - g_lt, 0.0, 0.1);
					g_lt = now;
					for (int i = 0; i < 21; ++i) {
						const bool   on = i < 18 ? g_hover == i : g_hover == 82 + i;   // (attributes are 100..102)
						const double u0 = g_lp[i], b0 = g_lb[i];
						double&      u = g_lp[i];
						double&      b = g_lb[i];
						u = on ? (std::min)(1.0, u + dt / 0.18) : (std::max)(0.0, u - dt / 0.22);
						b += ((on ? 1.0 : 0.0) - b) * (std::min)(1.0, dt * 6.0);
						if (!on && b < 0.002) b = 0.0;
						const std::string c = i < 18 ? "_root.b" + std::to_string(i) : "_root.a" + std::to_string(i - 18);
						if (u != u0) SetNum(a_mv, c + ".gl._alpha", 100.0 * Ease(u));   // v24: the glow round it
						if (b > 0.0 || b0 > 0.0) {   // the icon (152 px at half size, top-left at 14,6 / 8,8) turns and bobs round its middle
							const double cx = i < 18 ? 52.0 : 46.0, cy = i < 18 ? 44.0 : 46.0, th = 2.5 * b * std::sin(now * 1.7), r = th * 0.017453292519943295,
										 k = 0.5 * (1.0 + 0.06 * b), dy = 2.5 * b * std::sin(now * 2.6);
							SetNum(a_mv, c + ".ic._rotation", th);
							SetNum(a_mv, c + ".ic._xscale", 100.0 * k);
							SetNum(a_mv, c + ".ic._yscale", 100.0 * k);
							SetNum(a_mv, c + ".ic._x", cx - 76.0 * k * (std::cos(r) - std::sin(r)));
							SetNum(a_mv, c + ".ic._y", cy + dy - 76.0 * k * (std::sin(r) + std::cos(r)));
						}
					}
				}
				void Commit(RE::GFxMovieView* a_mv, int a) {   // (v23: after YES on our card)
					g_done = g_dirty = g_waitBox = true;
					g_boxAt = 0.0;
					if (g_ready) {
						std::string d;
						for (int s = 0; s < 18; ++s) d += (s ? ";" : "") + std::to_string(g_add[s]);
						RE::GFxValue args[2]{ RE::GFxValue(d.c_str()), RE::GFxValue(static_cast<double>(g_left)) };
						a_mv->Invoke("_root.send", nullptr, args, 2);
						logger::info("FlipPerkBook: level-up card: skills {} ({} points left)", d, g_left);
					}
					const std::array<const char*, 3> cb{ "addHealth", "addMagicka", "addStamina" };
					RE::GFxValue                      n(cb[a]);
					Play(Snd::kForward);
					g_pickA = a;
					g_pickAt = Now();
					a_mv->Invoke("_root.pick", nullptr, &n, 1);
					logger::info("FlipPerkBook: level-up card: {}", cb[a]);
				}
				// v20: the game's own "increase ...?" box (MessageBoxMenu) stays open but off screen; our card asks instead and
				// presses the box's button for the answer (gfx.io.GameDelegate.call("buttonPress", [i]); 0 = yes, 1 = no)
				RE::GFxMovieView* Box() {
					auto* ui = RE::UI::GetSingleton();
					if (!ui) return nullptr;
					auto b = ui->GetMenu("MessageBoxMenu");
					return b ? b->uiMovie.get() : nullptr;
				}
				void HideBox(bool a_hide) {
					if (auto* b = Box()) {
						b->SetVariable("_root._x", RE::GFxValue(a_hide ? -4000.0 : 0.0));
						b->SetVariable("_root._alpha", RE::GFxValue(a_hide ? 0.0 : 100.0));
					}
				}
				bool Answer(int a_i) {
					auto* b = Box();
					if (!b) return false;
					RE::GFxValue gd;
					for (const char* path : { "_global.gfx.io.GameDelegate", "gfx.io.GameDelegate" })
						if (b->GetVariable(&gd, path) && !gd.IsUndefined() && !gd.IsNull()) break;
					if (gd.IsUndefined() || gd.IsNull()) {
						logger::warn("FlipPerkBook: level-up card: the box's GameDelegate wasn't found - showing the box");
						return false;
					}
					RE::GFxValue arr;
					b->CreateArray(&arr);
					arr.PushBack(RE::GFxValue(static_cast<double>(a_i)));
					RE::GFxValue args[2]{ RE::GFxValue("buttonPress"), arr };
					gd.Invoke("call", nullptr, args, 2);
					logger::info("FlipPerkBook: level-up card: confirmation answered {}", a_i == 0 ? "yes" : "no");
					return true;
				}
				void ShowConfirm(RE::GFxMovieView* a_mv, bool a_on) {
					g_conf = a_on;
					g_confH = -1;
					SetBool(a_mv, "_root.cf._visible", a_on);
					for (const char* b : { "y", "n" }) SetNum(a_mv, std::string("_root.cf.") + b + ".gl._alpha", 0.0);
					if (!a_on) return;
					const std::array<const char*, 3> n{ "HEALTH", "MAGICKA", "STAMINA" };
					Set(a_mv, "_root.cf.tq.htmlText", std::string("Raise ") + n[g_pickA] + " by " + std::to_string(g_gain) + "?");
					Set(a_mv, "_root.cf.ts.htmlText", "This finishes the level-up.");
				}
				void Ask(RE::GFxMovieView* a_mv, int a) {   // v23: an attribute clicked: our card asks first (nothing is sent yet)
					if (g_done) return;
					if (!g_ready && Now() - g_t0 < 10.0) {   // Static Skill Leveling hasn't sent its numbers yet: picking now would lose the points
						Play(Snd::kCancel);
						return;
					}
					g_pickA = a;
					ShowConfirm(a_mv, true);
					Play(Snd::kFocus);
				}
				// the game's box opened (menu event, UI thread) after our YES: hide it at once, before it is drawn
				void BoxOpened() {
					if (g_open && g_waitBox) HideBox(true);
				}
				void Tick() {
					auto* ui = RE::UI::GetSingleton();
					if (!ui) return;
					auto  m = ui->GetMenu(kLevelUp);
					auto* mv = m ? m->uiMovie.get() : nullptr;
					if (!mv) {
						g_mv = nullptr;
						return;
					}
					RE::GFxValue ours, init;
					if (!mv->GetVariable(&ours, "_root.flipLU") || !ours.IsBool() || !ours.GetBool()) return;   // not our window (Norden UI's)
					if (mv != g_mv || !mv->GetVariable(&init, "_root.flipInit") || !init.IsBool()) Start(mv);
					if (!g_ready && !g_done) Data(mv);
					RE::GFxValue mx, my;
					const bool   hasMouse = mv->GetVariable(&mx, "_root._xmouse") && mv->GetVariable(&my, "_root._ymouse") && mx.IsNumber() && my.IsNumber();
					const bool   boxUp = ui->IsMenuOpen("MessageBoxMenu");
					if (g_waitBox) {   // v23: YES was clicked on our card: the game's own box is answered yes, unseen
						if (boxUp) {
							HideBox(true);
							if (g_boxAt == 0.0) g_boxAt = Now();
							if (Now() - g_boxAt > 0.05) {
								if (Answer(0)) g_waitBox = false;
								else if (Now() - g_boxAt > 1.5) {   // couldn't press it: the player answers the game's box
									g_waitBox = false;
									HideBox(false);
								}
							}
						} else if (Now() - g_pickAt > 4.0) g_waitBox = false;   // no box came
						return;
					}
					if (g_conf) {   // our card: only YES / NO now (the mouse is still ours: the game's box isn't open yet)
						int ch = -1;
						if (hasMouse) {
							const double x = mx.GetNumber(), y = my.GetNumber(), by = 572.0;   // (makelvl.py: buttons 190 x 70 at 750 / 980)
							if (y >= by && y <= by + 70.0) ch = x >= 750.0 && x <= 940.0 ? 0 : (x >= 980.0 && x <= 1170.0 ? 1 : -1);
						}
						if (ch != g_confH) {
							g_confH = ch;
							SetNum(mv, "_root.cf.y.gl._alpha", ch == 0 ? 100.0 : 0.0);
							SetNum(mv, "_root.cf.n.gl._alpha", ch == 1 ? 100.0 : 0.0);
							if (ch >= 0) Play(Snd::kFocus);
						}
						if (g_clicks.exchange(0) > 0 && ch >= 0) {
							ShowConfirm(mv, false);
							if (ch == 0) Commit(mv, g_pickA);
							else {
								g_dirty = true;
								Play(Snd::kBack);
							}
						}
						return;
					}
					int part = 0, h = -1;
					if (hasMouse) h = Hit(mx.GetNumber(), my.GetNumber(), part);
					if (h != g_hover) {
						g_hover = h;
						g_dirty = true;
						if (h >= 0) Play(Snd::kFocus);
					}
					for (int c = g_clicks.exchange(0); c > 0 && h >= 0 && !g_done; --c) {
						if (h >= 100) {
							Ask(mv, kAttr[h - 100]);
							break;
						}
						const int s = static_cast<int>(kOrder[h]) - 6;
						if (part == 2 && CanUp(s)) {
							g_left -= Cost(Val(s));
							++g_add[s];
							Play(Snd::kTick);
						} else if (part == 1 && g_add[s] > 0) {
							--g_add[s];
							g_left += Cost(Val(s));
							Play(Snd::kTick);
						} else if (part) Play(Snd::kCancel);
						g_dirty = true;
					}
					Pop(mv);
					if (g_dirty) Paint(mv);
				}
				class Clicks : public RE::BSTEventSink<RE::InputEvent*>
				{
				public:
					static Clicks* Get() {
						static Clicks c;
						return &c;
					}
					Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
						if (!a_ev || !g_open) return Ctl::kContinue;
						for (auto* ev = *a_ev; ev; ev = ev->next)
							if (auto* b = ev->AsButtonEvent(); b && b->GetDevice() == RE::INPUT_DEVICE::kMouse && b->GetIDCode() == 0 && b->IsDown()) ++g_clicks;
						return Ctl::kContinue;
					}
				};
			}
			// Dec 10: the page showed zoomed in (only its top-left 1114 x 627 on screen = the upscaler's render size). The
			// menu no longer asks to be the topmost rendered one (that skipped the frame the upscaler works on); if the
			// movie still sees a smaller area than its 1920 x 1080 stage, the page is scaled down to fit it.
			void Fit(RE::GFxMovieView* a_mv) {
				const auto r = a_mv->GetVisibleFrameRect();
				double     x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
				if (w > 8000.0) { x /= 20.0; y /= 20.0; w /= 20.0; h /= 20.0; }   // twips
				logger::info("FlipPerkBook: visible area {}x{} at {},{}", w, h, x, y);
				if (w < 200.0 || h < 200.0) return;
				const double s = std::min(w / 1920.0, h / 1080.0);
				if (s > 0.98) return;
				RE::GFxValue root;
				if (!a_mv->GetVariable(&root, "_root") || !root.IsDisplayObject()) return;
				root.SetMember("_xscale", RE::GFxValue(s * 100.0));
				root.SetMember("_yscale", RE::GFxValue(s * 100.0));
				root.SetMember("_x", RE::GFxValue(x + (w - 1920.0 * s) / 2.0));
				root.SetMember("_y", RE::GFxValue(y + (h - 1080.0 * s) / 2.0));
				g_fitted = true;
				logger::info("FlipPerkBook: page scaled to {:.3f}", s);
			}
			bool Locked(double a_now) { return g_fDown || g_holding || a_now < g_lockUntil; }
			void Ring(RE::GFxMovieView* a_mv, double a_p) { Goto(a_mv, "_root.pageTree.keyP.ring", 1.0 + std::round(std::clamp(a_p, 0.0, 1.0) * 60.0)); }
			// hold Activate on the target perk for kHold seconds: a ring fills round the key, a charge swells, soft ticks come
			// faster; let go early and the ring runs back. The choice stays locked while held and kAfter seconds after.
			void Hold(RE::GFxMovieView* a_mv, double a_now) {
				const bool down = g_fDown.load();
				if (!down && g_wasDown) g_lockUntil = a_now + kAfter;
				const bool pressed = down && !g_wasDown;
				g_wasDown = down;
				if (g_holding) {
					const double p = (a_now - g_holdAt) / kHold;
					if (!down) {
						g_holding = false;
						StopCharge();
						g_drain = p;
						g_drainAt = a_now;
					} else if (p >= 1.0) {
						g_holding = false;
						StopCharge();
						Ring(a_mv, 1.0);
						Learn(a_mv, g_holdDef);
						const auto tr = g_tree;
						Play(tr <= 11 ? Snd::kForge : (tr <= 17 ? Snd::kThief : Snd::kMagic));   // warrior: the forge; thief; mage
						g_doneAt = a_now;
						Paint(a_mv);
						Panel(a_mv, -1);
						return;
					} else {
						Ring(a_mv, p);
						const int tick = static_cast<int>(std::pow(p, 1.8) * 14.0);
						if (tick > g_tick) { g_tick = tick; Play(Snd::kTick); }
					}
				} else if (pressed && g_page == 1) {
					const int k = Target();
					if (k >= 0 && CanLearn(GetDef(k))) {
						g_holding = true;
						g_holdDef = k;
						g_holdAt = a_now;
						g_tick = 0;
						g_swell2 = false;
						g_drain = -1.0;
						g_doneAt = 0.0;
						Play(kChargeOwn, &g_charge, kPlugin);   // the swell (it fades in by itself)
					} else Play(Snd::kCancel);
				}
				if (!g_holding && g_drain >= 0.0) {   // let go early: the ring runs back
					const double p = g_drain - (a_now - g_drainAt) * 3.0;
					Ring(a_mv, p);
					if (p <= 0.0) g_drain = -1.0;
				} else if (!g_holding && g_doneAt > 0.0 && !down && a_now - g_doneAt > 0.8) {
					g_doneAt = 0.0;
					Ring(a_mv, 0.0);
				}
			}
			int HoverDef(const std::string& a_name) {   // h_<key>_<n> (sword part) or n<k> (node)
				std::string n = a_name;
				if (n.rfind("h_", 0) == 0) {
					if (auto u = n.rfind('_'); u > 1) n = n.substr(0, u);
				}
				auto it = g_byClip.find(n);
				return it == g_byClip.end() ? -1 : it->second;
			}
			void Tick(RE::GFxMovieView* a_mv, bool a_first) {
				const double now = Now();
				if (a_first) {
					Fit(a_mv);
					for (const auto& [hp, url] : { std::pair<const char*, const char*>{ "_root.paperImg", "FLIP_Parchment.dds" },
						     std::pair<const char*, const char*>{ "_root.bdImg.i", "FLIP_PerkBook/backdrop.dds" } }) {
						RE::GFxValue img;
						if (a_mv->GetVariable(&img, hp) && img.IsDisplayObject()) {
							RE::GFxValue u(url);
							img.Invoke("loadMovie", nullptr, &u, 1);
						}
					}
					g_px = g_py = 0.0;
					ShowSkills(a_mv);
					g_lastT = now;
					return;
				}
				if (g_fadeOut) {   // Esc: gone in a quarter second, nothing else happens meanwhile
					if (g_fadeAt <= 0.0) {
						g_fadeAt = now;
						StopCharge();
					}
					SetNum(a_mv, "_root._alpha", 100.0 * std::clamp(1.0 - (now - g_fadeAt) / 0.25, 0.0, 1.0));
					a_mv->SetVariable("_root.clk", "");
					g_lastT = now;
					return;
				}
				const double dt = std::clamp(now - g_lastT, 0.0, 0.1);
				if (!g_fitted) {   // parallax: the page drifts a little against the mouse, the backdrop more
					RE::GFxValue mx, my;
					if (a_mv->GetVariable(&mx, "_root._xmouse") && a_mv->GetVariable(&my, "_root._ymouse") && mx.IsNumber() && my.IsNumber()) {
						const double sx = g_px + mx.GetNumber(), sy = g_py + my.GetNumber(), k = std::min(1.0, dt * 5.0);
						g_px += (-(sx - 960.0) * 0.010 - g_px) * k;
						g_py += (-(sy - 540.0) * 0.010 - g_py) * k;
						SetNum(a_mv, "_root._x", g_px);
						SetNum(a_mv, "_root._y", g_py);
						SetNum(a_mv, "_root.bdImg._x", -192.0 - g_px * 3.4);
						SetNum(a_mv, "_root.bdImg._y", -108.0 - g_py * 3.4);
					}
				}
				StepTrans(a_mv, dt);
				if (g_transDir != 0) {   // growing into / out of a tree: no input meanwhile
					a_mv->SetVariable("_root.clk", "");
					g_wheel = 0;
					g_lmb = false;
					g_back = false;
					g_lastT = now;
					return;
				}
				if (g_back.exchange(false)) {   // gamepad B
					if (g_zoomDef >= 0) ZoomOut();
					else if (g_page == 1) {
						LeaveTree(a_mv);
						g_lastT = now;
						return;
					}
				}
				if (g_page == 1 && IsArt(g_tree)) LabelFade(a_mv, dt);   // v25: the level boxes fade in / out
				if (g_page == 1 && !g_olShown && IsArt(g_tree)) {   // v26 (user): the jagged outer outline shows at all times (v25 hid it zoomed in)
					g_olShown = true;
					SetBool(a_mv, "_root.pageTree.sw2.art.ol._visible", g_olShown);
				}
				if (g_page == 1) {   // the caption and the prompt fade in after a change
					const double f = std::clamp((now - g_capAt) / 0.22, 0.0, 1.0);
					SetNum(a_mv, "_root.pageTree.tState._alpha", 100.0 * f);
					SetNum(a_mv, "_root.pageTree.keyP._alpha", (g_capCan ? 100.0 : 45.0) * f);
					SetNum(a_mv, "_root.pageTree.lv._alpha", 100.0 * f);
					const double glow = 0.5 + 0.5 * std::sin(now * 5.5);   // the perks joined to the hovered one blink
					for (int j : g_links) {
						if (g_defs[j].art >= 0) continue;   // v20: art trees: a steady faint glow (set in Paint), no blink
						else if (!g_defs[j].key.empty()) SetNum(a_mv, "_root.pageTree.sw2.p_" + g_defs[j].key + ".hl._alpha", 15.0 + 75.0 * glow);
						else
							for (auto& c : g_defs[j].clips) SetNum(a_mv, "_root.pageTree." + c + "._alpha", 45.0 + 55.0 * glow);
					}
					for (auto& l : g_linkLines) SetNum(a_mv, "_root.pageTree.tree." + l + "._alpha", 30.0 + 70.0 * glow);
				} else {   // skills with art: hovered through the icon's shape (in near it, out only well away), glow + bob, eased
					RE::GFxValue mx, my;
					const bool   hasMouse = a_mv->GetVariable(&mx, "_root._xmouse") && a_mv->GetVariable(&my, "_root._ymouse") && mx.IsNumber() && my.IsNumber();
					for (int i = 0; i < 18; ++i) {
						if (!IconOf(kOrder[i])) continue;
						const double d = hasMouse ? IconDist(i, mx.GetNumber(), my.GetNumber()) : 999.0;
						if (g_iconOn == i && d > kIconOut) g_iconOn = -1;
						else if (g_iconOn < 0 && d < kIconIn) g_iconOn = i;
						auto& b = g_bob[i];
						b += ((g_iconOn == i ? 1.0 : 0.0) - b) * std::min(1.0, dt * 6.0);
						const std::string ic = "_root.pageSkills.sk" + std::to_string(i) + ".icoG";
						SetNum(a_mv, ic + "._y", 74.0 + 4.0 * b * std::sin(now * 2.6));
						SetNum(a_mv, ic + "._rotation", 2.0 * b * std::sin(now * 1.7));
						SetNum(a_mv, ic + "._xscale", 100.0 + 6.0 * b);
						SetNum(a_mv, ic + "._yscale", 100.0 + 6.0 * b);
						SetNum(a_mv, ic + ".gw._alpha", 100.0 * b);
					}
					for (int i = 0; i < 18; ++i)   // skills without art yet: the crafting menu's icon, fitted once it has loaded
						if (!IconOf(kOrder[i]) && !(g_piFit & (1 << i)) && FitOne(a_mv, "_root.pageSkills.sk" + std::to_string(i) + ".pi.i", AvIcon(kOrder[i]), 96.0))
							g_piFit |= 1 << i;
				}
				if (++g_ticks % 20 == 0) {   // a level-up's skills are applied a moment after its window closes
					Head(a_mv);
					if (g_page == 0) Cards(a_mv);
					else Paint(a_mv);
				}
				StepZoom(a_mv, dt);
				g_lastT = now;
				if (auto* ui = RE::UI::GetSingleton(); ui->IsMenuOpen(kLevelUp) || ui->IsMenuOpen("MessageBoxMenu")) {
					a_mv->SetVariable("_root.clk", "");   // that window is on top: it takes the clicks
					g_wheel = 0;
					g_lmb = false;
					return;
				}
				Hold(a_mv, now);
				const auto clk = Str(a_mv, "_root.clk");
				const auto hov = Str(a_mv, "_root.hov");
				const int  wheel = g_wheel.exchange(0);
				const bool lmb = g_lmb.exchange(false);
				if (!clk.empty()) {
					a_mv->SetVariable("_root.clk", "");
					logger::info("FlipPerkBook: click {}", clk);
				}
				if (g_page == 0) {
					// a skill with art counts as hovered only through its shape (g_iconOn), not its card's rectangle
					auto artCard = [](const std::string& a_n) { return a_n.rfind("sk", 0) == 0 && IconOf(kOrder[std::clamp(std::atoi(a_n.c_str() + 2), 0, 17)]) != nullptr; };
					const std::string hovE = g_iconOn >= 0 ? "sk" + std::to_string(g_iconOn) : (artCard(hov) ? std::string() : hov);
					std::string       on = !clk.empty() && !artCard(clk) ? clk : (wheel > 0 ? hovE : std::string());
					if (lmb && g_iconOn >= 0) on = hovE;
					if (on.rfind("sk", 0) == 0) {   // click or scroll up on a skill: its tree
						const int i = std::atoi(on.c_str() + 2);
						if (i >= 0 && i < 18) {
							EnterTree(a_mv, i);
							return;
						}
					}
					if (hovE != g_hoverName) {
						g_hoverName = hovE;
						if (!hovE.empty()) Play(Snd::kFocus);
						Cards(a_mv);
					}
					return;
				}
				// a tree
				if (clk == "bBack") {
					if (g_zoomDef >= 0) ZoomOut();
					else {
						LeaveTree(a_mv);
						return;
					}
				}
				if (hov != g_hoverName) {
					g_hoverName = hov;
					Goto(a_mv, "_root.pageTree.bBack", hov == "bBack" ? 2 : 1);
				}
				if (g_zoomDef >= 0) {   // looking closely: the cards take the mouse, scroll down steps back
					const int c = hov.size() > 1 && hov[0] == 'c' && std::isdigit(static_cast<unsigned char>(hov[1])) ? std::atoi(hov.c_str() + 1) : -1;
					if (c != g_cardHover) {
						if (c >= 0) Play(Snd::kFocus);
						g_cardHover = c;
					}
					if (wheel < 0 && g_zoomIn && !Locked(now)) ZoomOut();
					return;
				}
				if (wheel < 0 && !Locked(now)) {
					LeaveTree(a_mv);
					return;
				}
				if (Locked(now)) return;
				const bool art = IsArt(g_tree);   // v16: art trees are hovered and clicked through their hover map
				const int  ah = art ? ArtHit(a_mv) : -1;
				const int  clicked = art ? (lmb ? ah : -1) : (clk.empty() ? -1 : HoverDef(clk));
				if (clicked >= 0 || (wheel > 0 && g_hover >= 0 && (art ? ah : HoverDef(hov)) == g_hover)) {   // click / scroll up on a perk: look closer
					ZoomIn(a_mv, clicked >= 0 ? clicked : g_hover);
					return;
				}
				const int h = art ? ah : HoverDef(hov);
				if (h >= 0 && h != g_hover) {   // the last one hovered stays picked
					g_hover = h;
					Play(Snd::kFocus);
					Paint(a_mv);
					Panel(a_mv, h);
				}
			}

			class Menu : public RE::IMenu
			{
			public:
				Menu() {
					menuFlags.set(RE::UI_MENU_FLAGS::kPausesGame);
					menuFlags.set(RE::UI_MENU_FLAGS::kUsesCursor);
					menuFlags.set(RE::UI_MENU_FLAGS::kDisablePauseMenu);
					menuFlags.set(RE::UI_MENU_FLAGS::kRequiresUpdate);
					depthPriority = 9;
					if (auto stats = RE::UI::GetSingleton()->GetMenu(RE::StatsMenu::MENU_NAME))
						depthPriority = stats->depthPriority;   // same depth as the skills menu and the level-up window (3): the game keeps
						                                         // re-sorting the stack by depth, so only same-depth menus keep the order we set
					inputContext = Context::kMenuMode;
					g_self = this;
					g_logged = false;
					g_moves = 0;
					g_want = false;
					g_artLoaded = false;
					g_artBuilt = 0xFFFFFFFF;
					g_fadeTint = -1;
					g_key = KeyName();
					g_fDown = false;
					g_wasDown = g_holding = false;
					g_lockUntil = 0.0;
					g_wheel = 0;
					g_drain = -1.0;
					g_doneAt = 0.0;
					g_zoomDef = g_cardHover = -1;
					g_zoom = 0.0;
					g_cards.clear();
					g_transDir = 0;
					g_fitted = g_iconsLoaded = g_bigLoaded = false;
					g_iconOn = -1;
					g_piFit = 0;
					g_bob.fill(0.0);
					g_lmb = false;
					g_fadeOut = false;
					g_fadeAt = 0.0;
					g_hoverName.clear();
					ok = RE::BSScaleformManager::GetSingleton()->LoadMovie(this, uiMovie, kName, RE::GFxMovieView::ScaleModeType::kShowAll);
					g_open = ok && uiMovie;
					logger::info("FlipPerkBook: open ({})", g_open ? "page loaded" : "Interface/FLIP_PerkBook.swf missing - closing");
				}
				~Menu() override {
					g_open = false;
					StopCharge();
					if (g_self == this) g_self = nullptr;
				}
				static RE::IMenu* Create() { return new Menu(); }
				void              AdvanceMovie(float a_interval, std::uint32_t a_currentTime) override {
                    RE::IMenu::AdvanceMovie(a_interval, a_currentTime);
                    if (!g_open || !uiMovie) {
                        if (!closing) { closing = true; CloseAll(); }
                        return;
                    }
                    Tick(uiMovie.get(), first);
                    first = false;
				}

			private:
				bool ok = false, first = true, closing = false;
			};

			class Keys : public RE::BSTEventSink<RE::InputEvent*>
			{
			public:
				static Keys* Get() {
					static Keys k;
					return &k;
				}
				Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
					if (!a_ev || !g_open) return Ctl::kContinue;
					if (auto* ui = RE::UI::GetSingleton(); ui->IsMenuOpen(kLevelUp) || ui->IsMenuOpen("MessageBoxMenu")) return Ctl::kContinue;
					for (auto* ev = *a_ev; ev; ev = ev->next) {
						auto* b = ev->AsButtonEvent();
						if (!b) continue;
						const auto dev = b->GetDevice();
						const auto code = b->GetIDCode();
						if (IsActivate(dev, code)) {   // held / let go
							if (b->IsPressed()) g_fDown = true;
							if (b->IsUp()) g_fDown = false;
							continue;
						}
						if (!b->IsDown()) continue;
						const bool kb = dev == RE::INPUT_DEVICE::kKeyboard, mouse = dev == RE::INPUT_DEVICE::kMouse;
						if (mouse && code == 0) g_lmb = true;
						const int  step = (mouse && code == 8) || (kb && (code == 0x11 || code == 0xC8)) ? 1 :
						                  ((mouse && code == 9) || (kb && (code == 0x1F || code == 0xD0)) ? -1 : 0);   // wheel, W / S, arrows
						if (step != 0) {
							const double now = Now();
							if (now - g_wheelAt >= kWheelGap) {
								g_wheelAt = now;
								g_wheel = step;
							}
							continue;
						}
						if (kb && (code == 1 || code == 15)) {   // Esc / Tab: the only way out
							CloseAll();
							break;
						}
						if (dev == RE::INPUT_DEVICE::kGamepad && code == 0x2000) {
							if (g_page == 1) g_back = true;
							else CloseAll();
							break;
						}
					}
					return Ctl::kContinue;
				}
			};

			// the menu stack (drawn bottom to top): the book right above the skills menu, under a level-up window or a message box
			int Index(RE::UI* a_ui, RE::IMenu* a_m) {
				if (!a_m) return -1;
				for (std::uint32_t i = 0; i < a_ui->menuStack.size(); ++i)
					if (a_ui->menuStack[i].get() == a_m) return static_cast<int>(i);
				return -1;
			}
			void MoveTo(RE::UI* a_ui, int a_from, int a_to) {
				auto& st = a_ui->menuStack;
				for (; a_from < a_to; ++a_from) std::swap(st[static_cast<std::uint32_t>(a_from)], st[static_cast<std::uint32_t>(a_from + 1)]);
				for (; a_from > a_to; --a_from) std::swap(st[static_cast<std::uint32_t>(a_from)], st[static_cast<std::uint32_t>(a_from - 1)]);
			}
			void EnsureOrder() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui || !g_self || g_moves > 6) return;   // the order keeps being put back: stop (no blinking)
				int        iB = Index(ui, g_self);
				const auto stats = ui->GetMenu(RE::StatsMenu::MENU_NAME);
				const int  iS = Index(ui, stats.get());
				if (iB < 0) return;
				if (!g_logged) {
					g_logged = true;
					logger::info("FlipPerkBook: menu stack {} (skills menu #{} depth {}, book #{} depth {})", ui->menuStack.size(), iS,
						stats ? static_cast<int>(stats->depthPriority) : -1, iB, static_cast<int>(g_self->depthPriority));
				}
				if (iS >= 0 && iB < iS) {
					MoveTo(ui, iB, iS);
					iB = iS;
					++g_moves;
					logger::info("FlipPerkBook: moved above the skills menu");
				}
				for (const char* name : { kLevelUp, "MessageBoxMenu" }) {
					const auto m = ui->GetMenu(name);
					const int  iL = Index(ui, m.get());
					if (iL >= 0 && iB > iL) {
						MoveTo(ui, iB, iL);
						iB = iL;
						if (++g_moves > 6) logger::warn("FlipPerkBook: the menu order keeps being put back - stopped moving it");
						logger::info("FlipPerkBook: {} moved above the book (its depth {})", name, static_cast<int>(m->depthPriority));
					}
				}
			}
			void Show() {
				g_want = true;
				g_wantAt = Now();
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
			}
			void Hide() {
				if (g_closing) return;
				g_closing = true;
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
			}
			// v25 (user: the Destiny menu's fade to black was spoilt - the book had opened for a moment before it was known to be
			// another tree): the book opens only once the skills menu says it shows the 18 skills; until then (a frame or two)
			// it is checked again every frame, and after 0.6 s of not knowing it opens anyway
			double g_statsAt = 0.0;
			// v26 (user: "the Destiny perk tree entering animation still has that weird see-through at the start"): the game's
			// skills menu pans the camera up into the sky as it opens; for the other trees (the book stays away) a black curtain
			// in the menu's own movie covers that - held 0.45 s from the opening, then faded out in 0.3 s
			double g_curtainAt = -1.0;
			void   CurtainTick() {
				auto* ui = RE::UI::GetSingleton();
				auto  m = ui ? ui->GetMenu(RE::StatsMenu::MENU_NAME) : nullptr;
				auto* mv = m ? m->uiMovie.get() : nullptr;
				if (!mv || g_curtainAt < 0.0) {
					g_curtainAt = -1.0;
					return;
				}
				RE::GFxValue c;
				if (!mv->GetVariable(&c, "_root.flipCurtain") || !c.IsDisplayObject()) {
					RE::GFxValue root, a[2]{ RE::GFxValue("flipCurtain"), RE::GFxValue(99990.0) };
					if (!mv->GetVariable(&root, "_root") || !root.IsDisplayObject()) return;
					root.Invoke("createEmptyMovieClip", &c, a, 2);
					if (!c.IsDisplayObject()) {
						g_curtainAt = -1.0;
						return;
					}
					const auto   r = mv->GetVisibleFrameRect();
					RE::GFxValue f[2]{ RE::GFxValue(0.0), RE::GFxValue(100.0) };
					c.Invoke("beginFill", nullptr, f, 2);
					const double xs[5] = { r.left - 20.0, r.right + 20.0, r.right + 20.0, r.left - 20.0, r.left - 20.0 },
								 ys[5] = { r.top - 20.0, r.top - 20.0, r.bottom + 20.0, r.bottom + 20.0, r.top - 20.0 };
					for (int i = 0; i < 5; ++i) {
						RE::GFxValue p[2]{ RE::GFxValue(xs[i]), RE::GFxValue(ys[i]) };
						c.Invoke(i ? "lineTo" : "moveTo", nullptr, p, 2);
					}
					c.Invoke("endFill", nullptr, nullptr, 0);
				}
				const double t = Now() - g_curtainAt, al = t < 0.45 ? 100.0 : (std::max)(0.0, 100.0 * (1.0 - (t - 0.45) / 0.3));
				c.SetMember("_alpha", RE::GFxValue(al));
				if (al <= 0.0) {
					c.Invoke("removeMovieClip", nullptr, nullptr, 0);
					g_curtainAt = -1.0;
					return;
				}
				if (auto* tk = SKSE::GetTaskInterface()) tk->AddUITask([] { CurtainTick(); });
			}
			void Curtain() {
				if (g_curtainAt >= 0.0 || Now() - g_statsAt > 0.6) return;   // (only while the menu is still opening)
				g_curtainAt = g_statsAt;
				if (auto* tk = SKSE::GetTaskInterface()) tk->AddUITask([] { CurtainTick(); });
			}
			void   Decide() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui || !ui->IsMenuOpen(RE::StatsMenu::MENU_NAME) || g_open || g_want || g_suppress) return;
				const int kind = StatsKind();
				if (kind == 0) {
					g_suppress = true;
					Curtain();   // v26
					logger::info("FlipPerkBook: a perk menu of other trees - the book stays away");
				} else if (kind == 1 || Now() - g_statsAt > 0.6) {
					if (kind < 0) logger::info("FlipPerkBook: the skills menu didn't say its trees - opening the book anyway");
					Show();
				} else if (auto* t = SKSE::GetTaskInterface())
					t->AddUITask([] { Decide(); });
			}
			// the moment the skills menu opens, the book opens over it; it closes when the skills menu has closed
			class Opens : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
			{
			public:
				static Opens* Get() {
					static Opens o;
					return &o;
				}
				Ctl ProcessEvent(const RE::MenuOpenCloseEvent* a_ev, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
					if (!a_ev) return Ctl::kContinue;
					if (a_ev->menuName == "StatsMenu") {
						if (a_ev->opening) {   // v22: Destiny / werewolf trees stay the game's own menu; v25: decided before the book shows
							g_suppress = false;
							g_statsAt = Now();
							Decide();
						} else if (g_open) Hide();
					} else if (a_ev->menuName == kLevelUp && !a_ev->opening) {
						Lvl::g_open = false;   // v19
					} else if (a_ev->opening && (a_ev->menuName == kName || a_ev->menuName == kLevelUp || a_ev->menuName == "MessageBoxMenu")) {
						if (a_ev->menuName == kLevelUp) Lvl::g_open = true;
						if (a_ev->menuName == "MessageBoxMenu" && Lvl::g_open) Lvl::BoxOpened();   // v20: hide it before it is drawn
						if (auto* t = SKSE::GetTaskInterface()) t->AddUITask([] { EnsureOrder(); });
					}
					return Ctl::kContinue;
				}
			};
			// the same, checked on the UI thread every 150 ms (in case an event was missed)
			void Watch() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui) return;
				if (Lvl::g_open) Lvl::Tick();   // v19: the level-up card (every 16 ms while it is open)
				if (!g_open) g_closing = false;
				if (!ui->IsMenuOpen(RE::StatsMenu::MENU_NAME)) {
					g_suppress = false;
					g_want = false;
					if (g_open) Hide();
					return;
				}
				if (!g_suppress && StatsKind() == 0) {   // v22: known only now: not the 18 skills - give the menu back
					g_suppress = true;
					Curtain();   // v26
					logger::info("FlipPerkBook: a perk menu of other trees - the book stays away");
					if (g_open) Hide();
					return;
				}
				if (g_open) {
					EnsureOrder();
					return;
				}
				if (g_want && Now() - g_wantAt > 3.0) g_want = false;   // the show didn't come: try again
				if (g_want || g_suppress) return;
				Decide();   // v25 (not Show: the trees must be known first)
			}
			struct StatsInput
			{
				static bool thunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event) {
					if (g_open) return false;
					return func(a_this, a_event);
				}
				static inline REL::Relocation<decltype(thunk)> func;
			};
		}
	}

	void FlipPerkBookInit() {
		Book::LoadParts();
		RE::UI::GetSingleton()->Register(Book::kName, Book::Menu::Create);
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(Book::Lvl::g_open ? 16 : 150));   // v19: smooth while the level-up card is up
				if (auto* t = SKSE::GetTaskInterface()) t->AddUITask([] { Book::Watch(); });
			}
		}).detach();
		REL::Relocation<std::uintptr_t> vt1{ RE::VTABLE_StatsMenu[1] };
		Book::StatsInput::func = vt1.write_vfunc(0x1, Book::StatsInput::thunk);
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Book::Keys::Get()));
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Book::Lvl::Clicks::Get()));
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Book::Opens::Get());
		logger::info("FlipPerkBook: ready ({} cluster hubs)", Book::g_parts.size());
	}
}

// FlipNative.cpp declares this inside FlipPerkTree::Init; MSVC puts a block-scope declaration in the global namespace
void FlipPerkBookInit() { FlipPerkTree::FlipPerkBookInit(); }
