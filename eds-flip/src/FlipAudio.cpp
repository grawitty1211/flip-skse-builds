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

// FLIP Dec 13 (user: no screenshot on saves except your own, they hitch and blank the screen): a one-time look at how the
// game asks for the save screenshot, so the skip can be built on facts. Logs the game code around the request (already
// decrypted in memory, and before Engine Fixes patches it at data load) and every change of the "save screenshot requested"
// flag with its time. Ids are the ones Engine Fixes' save screenshot fix uses on this runtime (1.6.1170).
namespace FlipShot {
	void Dump(const char* a_what, std::uint64_t a_id, std::size_t a_from, std::size_t a_len) {
		const auto at = REL::ID(a_id).address();
		logger::info("FlipShot: {} = id {} rva 0x{:X}", a_what, a_id, at - REL::Module::get().base());
		for (std::size_t o = 0; o < a_len; o += 32) {
			std::string s;
			for (std::size_t i = o; i < std::min(a_len, o + 32); ++i) s += std::format("{:02X}", *reinterpret_cast<const std::uint8_t*>(at + a_from + i));
			logger::info("FlipShot: {} +{:03X} {}", a_what, a_from + o, s);
		}
	}
	void Diag() {
		Dump("events", 35772, 0x0, 0x300);
		Dump("menusave", 36555, 0x500, 0x180);
		Dump("render", 105674, 0x0, 0x480);
		const auto flag = REL::ID(403755).address();
		logger::info("FlipShot: flag = id 403755 rva 0x{:X} value {}", flag - REL::Module::get().base(), *reinterpret_cast<std::uint32_t*>(flag));
		std::thread([flag] {
			const auto* f = reinterpret_cast<volatile std::uint32_t*>(flag);
			std::uint32_t last = *f;
			for (int n = 0; n < 400;) {
				if (const std::uint32_t v = *f; v != last) {
					logger::info("FlipShot: flag {} -> {}", last, v);
					last = v;
					++n;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		}).detach();
	}
}

extern "C" void FlipAudioEarly() {  // C linkage: main.cpp declares it inside extern "C" SKSEPlugin_Load
	FlipShot::Diag();
	FlipAudio::Early();
}
void FlipAudioRing(float a_level) { FlipAudio::g_ring.store(a_level, std::memory_order_relaxed); }  // 0..1
void FlipAudioMuffle(float a_cutoffHz, float a_gain) {
	FlipAudio::g_cutoff.store(a_cutoffHz, std::memory_order_relaxed);
	FlipAudio::g_gain.store(a_gain, std::memory_order_relaxed);
}
