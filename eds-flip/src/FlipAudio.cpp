// FLIP Dec 11 (user: when badly hurt, lose your hearing a little - the low-pass muffle of STALKER 2 and other shooters).
// Skyrim has no sound filter of its own, so the game's audio engine (XAudio2 2.7, a COM object from XAudio2_7.dll) gets
// one extra effect on its mastering voice - the last stop every sound passes - a two-pole low-pass (RBJ biquad, Q 0.707)
// plus a little gain. FlipStatsHud sets the cutoff every frame (FlipAudioMuffle); at 18 kHz and up it does nothing.
// How it gets in: at plugin load (before the game starts its audio) a throwaway XAudio2 object is made on a helper thread
// to find the class's shared vtable, whose CreateMasteringVoice is pointed at ours; when the game makes its mastering
// voice, our effect is appended to its effect chain. XAudio2_7.dll is pinned so the patched vtable never unloads.
// Native.ini [LowHealth] Muffle = 0 skips all of it (nothing is touched).
// Dec 13 (user: "the shrill high-pitch sound we get when deafened - a subtle bit of it"): the same effect adds a faint
// ringing AFTER the filter (it is in your head, so the muffle doesn't touch it): a ~7 kHz tone with a slow wobble,
// FlipStatsHud sets its level (FlipAudioRing: faint while badly hurt, louder after a heavy blow, fading with it).
// [LowHealth] Ringing = 0 turns it off, RingVolume scales it (1.0 default).
#include "SimpleIni.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <numbers>
#include <thread>
#include <share.h>
#include <fstream>
#include <filesystem>
#include <vector>

namespace FlipAudio {
	namespace {
		namespace W = REX::W32;
		using HR = std::int32_t;
		constexpr HR kOK = 0;
		constexpr HR kNoInterface = static_cast<HR>(0x80004002);

		std::atomic<float> g_cutoff{ 22000.0f }, g_gain{ 1.0f }, g_ring{ 0.0f };
		float g_ringScale = 1.0f;

#pragma pack(push, 1)
		struct WaveFormat { std::uint16_t tag, channels; std::uint32_t rate, avgBytes; std::uint16_t blockAlign, bits, cbSize; };
		struct LockParams { const WaveFormat* format; std::uint32_t maxFrames; };
		struct ProcParams { void* buffer; std::uint32_t flags; std::uint32_t validFrames; };
		struct RegProps {
			W::GUID clsid;
			wchar_t name[256];
			wchar_t copyright[256];
			std::uint32_t major, minor, flags, minIn, maxIn, minOut, maxOut;
		};
		struct EffectDesc { void* effect; std::int32_t initialState; std::uint32_t outputChannels; };
		struct EffectChain { std::uint32_t count; const EffectDesc* effects; };
		struct VoiceDetails { std::uint32_t creationFlags, inputChannels, inputSampleRate; };
#pragma pack(pop)

		const W::GUID kIUnknown{ 0x00000000, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
		const W::GUID kIXAPO27{ 0xA90BC001, 0xE897, 0xE897, { 0x55, 0xE4, 0x9E, 0x47, 0x00, 0x00, 0x00, 0x00 } };
		const W::GUID kIXAPO28{ 0xA410B984, 0x9839, 0x4819, { 0xA0, 0xBE, 0x28, 0x56, 0xAE, 0x6B, 0x3A, 0xDB } };
		const W::GUID kClsidXAudio2{ 0x5a508685, 0xa254, 0x4fba, { 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf } };
		const W::GUID kIidXAudio2{ 0x8bcf1f58, 0x9fe7, 0x4583, { 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb } };

		using AllocFn = void* (*)(std::size_t);
		AllocFn g_alloc = nullptr;  // CoTaskMemAlloc: XAudio2 frees what GetRegistrationProperties hands out

		// a COM object by hand: IUnknown + IXAPO in vtable order, no virtual destructor
		struct LowPass {
			virtual HR QueryInterface(const W::GUID& a_iid, void** a_out) {
				if (!a_out) return kNoInterface;
				if (a_iid == kIUnknown || a_iid == kIXAPO27 || a_iid == kIXAPO28) {
					*a_out = this;
					AddRef();
					return kOK;
				}
				*a_out = nullptr;
				return kNoInterface;
			}
			virtual std::uint32_t AddRef() { return ++refs; }
			virtual std::uint32_t Release() { return --refs; }  // static object: never deleted
			virtual HR GetRegistrationProperties(RegProps** a_out) {
				if (!a_out || !g_alloc) return static_cast<HR>(0x80004003);
				auto* p = static_cast<RegProps*>(g_alloc(sizeof(RegProps)));
				if (!p) return static_cast<HR>(0x8007000E);
				std::memset(p, 0, sizeof(RegProps));
				const wchar_t* nm = L"FLIP low-pass";
				for (int i = 0; nm[i]; ++i) p->name[i] = nm[i];
				p->major = 1;
				p->flags = 0x3F;  // channels / rate / bits / buffer count must match, in place supported + required
				p->minIn = p->maxIn = p->minOut = p->maxOut = 1;
				*a_out = p;
				return kOK;
			}
			virtual HR IsInputFormatSupported(const WaveFormat*, const WaveFormat*, WaveFormat** a_sup) {
				if (a_sup) *a_sup = nullptr;
				return kOK;
			}
			virtual HR IsOutputFormatSupported(const WaveFormat*, const WaveFormat*, WaveFormat** a_sup) {
				if (a_sup) *a_sup = nullptr;
				return kOK;
			}
			virtual HR Initialize(const void*, std::uint32_t) { return kOK; }
			virtual void Reset() { std::memset(z, 0, sizeof(z)); }
			virtual HR LockForProcess(std::uint32_t a_n, const LockParams* a_in, std::uint32_t, const LockParams*) {
				if (a_n && a_in && a_in[0].format) {
					channels = std::min<std::uint32_t>(a_in[0].format->channels, 8);
					rate = static_cast<float>(a_in[0].format->rate);
					bits = a_in[0].format->bits;
				}
				Reset();
				return kOK;
			}
			virtual void UnlockForProcess() {}
			virtual void Process(std::uint32_t a_nIn, const ProcParams* a_in, std::uint32_t a_nOut, ProcParams* a_out, std::int32_t a_enabled) {
				if (!a_nIn || !a_in) return;
				if (a_nOut && a_out) {
					a_out[0].flags = a_in[0].flags;
					a_out[0].validFrames = a_in[0].validFrames;
				}
				auto* buf = static_cast<float*>(a_in[0].buffer);
				const std::uint32_t frames = a_in[0].validFrames;
				if (!a_enabled || !buf || bits != 32 || rate < 8000.0f) return;
				const float ringTarget = std::clamp(g_ring.load(std::memory_order_relaxed), 0.0f, 1.0f) * 0.022f * g_ringScale;  // 1.0 = about -33 dBFS
				const bool ringing = ringTarget > 1e-5f || ringAmp > 1e-5f;
				if (a_in[0].flags == 0) {  // silent input: only the ringing has something to add
					if (!ringing) return;
					std::memset(buf, 0, sizeof(float) * frames * channels);
					if (a_nOut && a_out) a_out[0].flags = 1;  // XAPO_BUFFER_VALID
				}
				const float target = std::clamp(g_cutoff.load(std::memory_order_relaxed), 80.0f, 22000.0f);
				fc = std::exp(std::log(fc) + (std::log(target) - std::log(fc)) * 0.35f);  // glide per buffer (~10 ms)
				const float gain = g_gain.load(std::memory_order_relaxed);
				const bool filter = !(fc >= 18000.0f && gain > 0.999f);
				if (!filter && active) {
					active = false;
					Reset();
				}
				if (!filter && !ringing) return;
				active = filter;
				const float w0 = 2.0f * std::numbers::pi_v<float> * std::min(fc, rate * 0.45f) / rate;
				const float cs = std::cos(w0), alpha = std::sin(w0) / (2.0f * 0.7071f), a0 = 1.0f + alpha;
				const float b0 = (1.0f - cs) * 0.5f / a0, b1 = (1.0f - cs) / a0, b2 = b0, a1 = -2.0f * cs / a0, a2 = (1.0f - alpha) / a0;
				constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
				const float glide = 1.0f - std::exp(-1.0f / (0.25f * rate));  // the ring's level moves over ~0.25 s
				for (std::uint32_t f = 0; f < frames; ++f) {
					float* s = buf + static_cast<std::size_t>(f) * channels;
					float tone = 0.0f;
					if (ringing) {
						ringAmp += (ringTarget - ringAmp) * glide;
						lfo += kTwoPi * 0.37f / rate;  // slow shimmer
						if (lfo > kTwoPi) lfo -= kTwoPi;
						phase += kTwoPi * (6950.0f + 18.0f * std::sin(lfo * 3.0f)) / rate;
						if (phase > kTwoPi) phase -= kTwoPi;
						tone = ringAmp * (0.8f + 0.2f * std::sin(lfo)) * std::sin(phase);
					}
					for (std::uint32_t c = 0; c < channels; ++c) {
						float y = s[c];
						if (filter) {
							float* st = z[c];  // x1 x2 y1 y2
							const float x = s[c];
							y = b0 * x + b1 * st[0] + b2 * st[1] - a1 * st[2] - a2 * st[3];
							st[1] = st[0];
							st[0] = x;
							st[3] = st[2];
							st[2] = (std::abs(y) < 1e-20f) ? 0.0f : y;
							y *= gain;
						}
						s[c] = y + (c < 2 ? tone : tone * 0.5f);  // front pair full, the rest softer
					}
				}
			}
			virtual std::uint32_t CalcInputFrames(std::uint32_t a_n) { return a_n; }
			virtual std::uint32_t CalcOutputFrames(std::uint32_t a_n) { return a_n; }

			std::atomic<std::uint32_t> refs{ 1 };
			std::uint32_t channels = 2, bits = 32;
			float rate = 48000.0f, fc = 22000.0f;
			bool active = false;
			float z[8][4]{};
			float ringAmp = 0.0f, phase = 0.0f, lfo = 0.0f;
		};

		LowPass g_lp;

		using CreateMV = HR (*)(void* a_self, void** a_voice, std::uint32_t a_channels, std::uint32_t a_rate, std::uint32_t a_flags,
			std::uint32_t a_device, const EffectChain* a_chain);
		CreateMV g_orig = nullptr;

		HR CreateMasteringVoice(void* a_self, void** a_voice, std::uint32_t a_channels, std::uint32_t a_rate, std::uint32_t a_flags,
			std::uint32_t a_device, const EffectChain* a_chain) {
			const HR hr = g_orig(a_self, a_voice, a_channels, a_rate, a_flags, a_device, a_chain);
			if (hr < 0 || !a_voice || !*a_voice) return hr;
			auto** vt = *reinterpret_cast<void***>(*a_voice);  // IXAudio2Voice: 0 GetVoiceDetails, 2 SetEffectChain
			VoiceDetails d{};
			reinterpret_cast<void (*)(void*, VoiceDetails*)>(vt[0])(*a_voice, &d);
			std::vector<EffectDesc> list;
			if (a_chain && a_chain->effects) list.assign(a_chain->effects, a_chain->effects + a_chain->count);
			list.push_back({ &g_lp, 1, d.inputChannels });
			const EffectChain mine{ static_cast<std::uint32_t>(list.size()), list.data() };
			const HR h2 = reinterpret_cast<HR (*)(void*, const EffectChain*)>(vt[2])(*a_voice, &mine);
			logger::info("FlipAudio: mastering voice {} ch {} Hz, low-pass {} (0x{:08X})", d.inputChannels, d.inputSampleRate, h2 >= 0 ? "in" : "refused",
				static_cast<std::uint32_t>(h2));
			return hr;
		}
	}

	void Early() {
		CSimpleIniA ini;
		ini.SetUnicode();
		bool on = true;
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") >= 0) {
			on = ini.GetBoolValue("LowHealth", "Enabled", true) && ini.GetBoolValue("LowHealth", "Muffle", true);
			g_ringScale = ini.GetBoolValue("LowHealth", "Ringing", true) ? static_cast<float>(ini.GetDoubleValue("LowHealth", "RingVolume", 1.0)) : 0.0f;
		}
		if (!on) {
			logger::info("FlipAudio: muffle off");
			return;
		}
		if (!W::LoadLibraryA("XAudio2_7.dll")) {  // also pins it: the patched vtable stays
			logger::warn("FlipAudio: XAudio2_7.dll not found, no muffle");
			return;
		}
		std::thread([] {
			auto* ole = W::LoadLibraryA("ole32.dll");
			if (!ole) return;
			using InitFn = HR (*)(void*, std::uint32_t);
			using CreateFn = HR (*)(const W::GUID&, void*, std::uint32_t, const W::GUID&, void**);
			using UninitFn = void (*)();
			auto init = reinterpret_cast<InitFn>(W::GetProcAddress(ole, "CoInitializeEx"));
			auto create = reinterpret_cast<CreateFn>(W::GetProcAddress(ole, "CoCreateInstance"));
			auto uninit = reinterpret_cast<UninitFn>(W::GetProcAddress(ole, "CoUninitialize"));
			g_alloc = reinterpret_cast<AllocFn>(W::GetProcAddress(ole, "CoTaskMemAlloc"));
			if (!init || !create || !uninit || !g_alloc) return;
			const HR ih = init(nullptr, 0);  // COINIT_MULTITHREADED, this helper thread only
			void* xa = nullptr;
			const HR hr = create(kClsidXAudio2, nullptr, 1, kIidXAudio2, &xa);  // CLSCTX_INPROC_SERVER
			if (hr >= 0 && xa) {
				auto** vt = *reinterpret_cast<void***>(xa);  // IXAudio2 (2.7): 10 = CreateMasteringVoice
				std::uint32_t old = 0;
				if (W::VirtualProtect(&vt[10], sizeof(void*), 0x04, &old)) {
					if (vt[10] != reinterpret_cast<void*>(&CreateMasteringVoice)) {
						g_orig = reinterpret_cast<CreateMV>(vt[10]);
						vt[10] = reinterpret_cast<void*>(&CreateMasteringVoice);
					}
					W::VirtualProtect(&vt[10], sizeof(void*), old, &old);
				}
				reinterpret_cast<std::uint32_t (*)(void*)>(vt[2])(xa);  // Release
			}
			if (ih >= 0) uninit();
			logger::info("FlipAudio: XAudio2 {} (0x{:08X})", g_orig ? "hooked" : "not hooked", static_cast<std::uint32_t>(hr));
		}).join();
	}
}

// FLIP Dec 13 (user: "remove the screenshotting during every save except the custom saves ... and any other instance where
// the game automatically takes screenshots ... give the saves a default thumbnail"). How the game does it (code read from
// memory by the zzm5 dump, runtime 1.6.1170; the same spots Engine Fixes' SaveScreenshots fix patches nearby):
// - BGSSaveLoadManager's event loop (id 35772): a queued save (F5, our autosaves, Papyrus RequestSave) asks "screenshot
//   ready?" (call at +0x1B8); if not, it requests one and waits a frame or more while the scene is rendered for it - the
//   hitch and the blank frames. Now: no journal open -> "ready", the save goes ahead at once with no picture taken.
// - The main loop (id 36555): while a menu that pauses the game is open it requests a screenshot for a possible save from
//   that menu (condition call at +0x5C3). Now only while the Journal is open (your own saves keep their real picture).
// - A save made without a picture gets SaveThumb.bmp (next to Native.ini; any 24/32-bit bmp, scaled) written into its
//   picture block once the game has finished the file (.ess: header, then width x height x RGBA, then the packed rest).
// Native.ini [SaveShots] Skip = false turns all of it off.
namespace FlipShot {
	using ReadyFn = bool (*)();
	using WantFn = bool (*)(void*);
	REL::Relocation<ReadyFn> g_ready;
	REL::Relocation<WantFn> g_want;
	std::atomic<bool> g_watching{ false };
	std::filesystem::path g_dir, g_bmp;

	bool Journal() {
		auto* ui = RE::UI::GetSingleton();
		return ui && ui->IsMenuOpen(RE::JournalMenu::MENU_NAME);
	}

	// the default picture, w x h RGBA (nearest-neighbour from the bmp); empty if there is none
	std::vector<std::uint8_t> Thumb(std::uint32_t a_w, std::uint32_t a_h) {
		std::ifstream f(g_bmp, std::ios::binary);
		std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
		if (b.size() < 54 || b[0] != 'B' || b[1] != 'M') return {};
		auto u32 = [&](std::size_t o) { std::uint32_t v; std::memcpy(&v, &b[o], 4); return v; };
		const std::uint32_t off = u32(10), bw = u32(18), bpp = b[28] | (b[29] << 8);
		const std::int32_t bhRaw = static_cast<std::int32_t>(u32(22));
		const std::uint32_t bh = static_cast<std::uint32_t>(std::abs(bhRaw));
		if ((bpp != 24 && bpp != 32) || !bw || !bh || bw > 8192 || bh > 8192) return {};
		const std::size_t stride = ((bw * bpp / 8) + 3) & ~std::size_t(3);
		if (off + stride * bh > b.size()) return {};
		std::vector<std::uint8_t> out(static_cast<std::size_t>(a_w) * a_h * 4);
		for (std::uint32_t y = 0; y < a_h; ++y)
			for (std::uint32_t x = 0; x < a_w; ++x) {
				const std::uint32_t sx = x * bw / a_w, sy = y * bh / a_h;
				const std::uint32_t row = bhRaw > 0 ? bh - 1 - sy : sy;  // positive height = bottom-up rows
				const std::uint8_t* px = &b[off + row * stride + sx * (bpp / 8)];
				std::uint8_t* o = &out[(static_cast<std::size_t>(y) * a_w + x) * 4];
				o[0] = px[2], o[1] = px[1], o[2] = px[0], o[3] = 255;
			}
		return out;
	}

	// the picture block of a finished .ess: checks the header field by field before writing anything
	bool Patch(const std::filesystem::path& a_ess) {
		FILE* f = _wfsopen(a_ess.c_str(), L"r+b", _SH_DENYRW);  // fails while the game still has the file open
		if (!f) return false;
		bool ok = false;
		char magic[13];
		std::uint32_t hs = 0;
		std::vector<std::uint8_t> h;
		if (std::fread(magic, 1, 13, f) == 13 && !std::memcmp(magic, "TESV_SAVEGAME", 13) && std::fread(&hs, 4, 1, f) == 1 && hs >= 40 && hs < 4096) {
			h.resize(hs);
			if (std::fread(h.data(), 1, hs, f) == hs) {
				std::size_t o = 8;  // version, save number
				auto ws = [&] { if (o + 2 > hs) { o = hs + 1; return; } o += 2 + (h[o] | (h[o + 1] << 8)); };
				std::uint32_t ver, w = 0, ht = 0;
				std::memcpy(&ver, h.data(), 4);
				ws();          // player name
				o += 4;        // level
				ws(), ws(), ws();  // location, game date, race
				o += 2 + 4 + 4 + 8;  // sex, xp, xp to next, file time
				if (o + 10 == hs && ver >= 12) {
					std::memcpy(&w, &h[o], 4), std::memcpy(&ht, &h[o + 4], 4);
					if (w && ht && w <= 4096 && ht <= 4096) {
						const auto px = Thumb(w, ht);
						ok = !px.empty() && std::fseek(f, 17 + static_cast<long>(hs), SEEK_SET) == 0 && std::fwrite(px.data(), 1, px.size(), f) == px.size();
					}
				}
			}
		}
		std::fclose(f);
		logger::info("FlipShot: {} - default picture {}", a_ess.filename().string(), ok ? "written" : "not written (format)");
		return true;  // done with this file either way
	}

	// after a save went ahead without a picture: wait for its .ess to be finished (up to 60 s), then patch it
	void Watch() {
		if (g_watching.exchange(true)) return;
		if (g_dir.empty()) {  // the game's ini is read by now: My Games\Skyrim Special Edition\<sLocalSavePath> (MO2: __MO_Saves)
			const auto* st = RE::INISettingCollection::GetSingleton() ? RE::INISettingCollection::GetSingleton()->GetSetting("sLocalSavePath:General") : nullptr;
			const char* sub = st && st->GetType() == RE::Setting::Type::kString && st->GetString() ? st->GetString() : "Saves\\";
			if (auto dir = SKSE::log::log_directory()) g_dir = dir->parent_path() / sub;
			logger::info("FlipShot: saves folder {}", g_dir.string());
		}
		const auto since = std::filesystem::file_time_type::clock::now() - std::chrono::seconds(2);
		std::thread([since] {
			std::filesystem::path last;
			std::uintmax_t size = 0;
			for (int i = 0; i < 300; ++i) {
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				std::error_code ec;
				std::filesystem::path best;
				auto bestT = since;
				for (const auto& e : std::filesystem::directory_iterator(g_dir, ec))
					if (e.path().extension() == ".ess" && e.last_write_time(ec) > bestT) bestT = e.last_write_time(ec), best = e.path();
				if (best.empty()) continue;
				const auto sz = std::filesystem::file_size(best, ec);
				if (best != last || sz != size || sz == 0) {  // still being written
					last = best, size = sz;
					continue;
				}
				if (Patch(best)) break;
			}
			g_watching = false;
		}).detach();
	}

	bool Ready() {
		// the first save of a session still takes its picture the normal way: the save code reads the picture's buffer,
		// so it must have been filled once (safety; one hitch per launch at most)
		static bool s_had = false;
		if (Journal() || !s_had) {
			const bool r = g_ready();
			s_had = s_had || r;
			if (r && !Journal()) Watch();
			return r;
		}
		Watch();
		return true;
	}
	bool Want(void* a_ui) { return g_want(a_ui) && Journal(); }

	void Install() {
		CSimpleIniA ini;
		ini.SetUnicode();
		ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini");
		if (!ini.GetBoolValue("SaveShots", "Skip", true)) {
			logger::info("FlipShot: off (Native.ini [SaveShots] Skip = false)");
			return;
		}
		const auto a = REL::ID(35772).address() + 0x1B8, m = REL::ID(36555).address() + 0x5C3, m2 = REL::ID(36555).address() + 0x5CC;
		auto target = [](std::uintptr_t at) { return at + 5 + *reinterpret_cast<const std::int32_t*>(at + 1); };
		const auto* pa = reinterpret_cast<const std::uint8_t*>(a);
		const auto* pm = reinterpret_cast<const std::uint8_t*>(m);
		const auto* pm2 = reinterpret_cast<const std::uint8_t*>(m2);
		if (*pa != 0xE8 || *pm != 0xE8 || *pm2 != 0xE8 || target(a) != target(m2)) {  // both must call the same "ready?" check
			logger::warn("FlipShot: game code not as expected - save screenshots left alone");
			return;
		}
		g_bmp = std::filesystem::path("Data/SKSE/Plugins/EquipmentDurability/SaveThumb.bmp");
		auto& t = SKSE::GetTrampoline();
		g_ready = t.write_call<5>(a, Ready);
		g_want = t.write_call<5>(m, Want);
		logger::info("FlipShot: queued saves skip the screenshot, menus take one only in the Journal");
	}
}

extern "C" void FlipAudioEarly() {  // C linkage: main.cpp declares it inside extern "C" SKSEPlugin_Load
	FlipShot::Install();
	FlipAudio::Early();
}
void FlipAudioRing(float a_level) { FlipAudio::g_ring.store(a_level, std::memory_order_relaxed); }  // 0..1
void FlipAudioMuffle(float a_cutoffHz, float a_gain) {
	FlipAudio::g_cutoff.store(a_cutoffHz, std::memory_order_relaxed);
	FlipAudio::g_gain.store(a_gain, std::memory_order_relaxed);
}
