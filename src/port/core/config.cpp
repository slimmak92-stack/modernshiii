#include "config.h"
#include "log.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

DisplayConfig g_cfg;
volatile LONG g_cfgSeq = 1;

static float ClampF(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static int ClampI(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static void TrimStr(char *s)
{
	char *p = s;
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
	if (p != s) memmove(s, p, strlen(p) + 1);
	size_t n = strlen(s);
	while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n'))
		s[--n] = 0;
}

const char *ReflexModeName(ReflexMode m)
{
	switch (m) {
	case ReflexMode::Off:   return "off";
	case ReflexMode::On:    return "on";
	case ReflexMode::Boost: return "boost";
	}
	return "boost";
}

const char *ScalingModeName(ScalingMode m)
{
	switch (m) {
	case ScalingMode::Stretch: return "stretch";
	case ScalingMode::Aspect:  return "aspect";
	case ScalingMode::Integer: return "integer";
	}
	return "stretch";
}

const char *RenderBackendName(RenderBackend b)
{
	return (b == RenderBackend::D3D11) ? "d3d11" : "d3d9";
}

void FormatFpsLimit(int v, char *buf, size_t cap)
{
	if (v < 0)      snprintf(buf, cap, "auto");
	else if (v == 0) snprintf(buf, cap, "0");
	else            snprintf(buf, cap, "%d", v);
}

void ConfigNotifyChanged()
{
	InterlockedIncrement(&g_cfgSeq);
}

// All ModernDisplay settings live in the [Display] section of dualpass.ini (same folder / same base name as the .asi).
static const char kIniSection[] = "Display";

static void BuildIniPath(char *out, size_t cap)
{
	char path[MAX_PATH] = {};
	GetModuleFileNameA(g_module, path, MAX_PATH);
	char *dot = strrchr(path, '.');
	char *slash = strrchr(path, '\\');
	if (dot && (!slash || dot > slash)) strcpy_s(dot, path + MAX_PATH - dot, ".ini");
	else strcat_s(path, ".ini");
	snprintf(out, cap, "%s", path);
}


static FILETIME g_lastIniWriteTime = {};
static bool     g_hasIniWriteTime = false;

static void RecordIniWriteTime()
{
	char path[MAX_PATH];
	BuildIniPath(path, sizeof(path));
	WIN32_FILE_ATTRIBUTE_DATA fad = {};
	if (GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) {
		g_lastIniWriteTime = fad.ftLastWriteTime;
		g_hasIniWriteTime = true;
	}
}

void ConfigPollHotReload()
{
	static DWORD s_lastPoll = 0;
	DWORD now = GetTickCount();
	if (now - s_lastPoll < 500) return;
	s_lastPoll = now;

	char path[MAX_PATH];
	BuildIniPath(path, sizeof(path));
	WIN32_FILE_ATTRIBUTE_DATA fad = {};
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return;
	if (!g_hasIniWriteTime) {
		g_lastIniWriteTime = fad.ftLastWriteTime;
		g_hasIniWriteTime = true;
		return;
	}
	if (fad.ftLastWriteTime.dwLowDateTime != g_lastIniWriteTime.dwLowDateTime ||
	    fad.ftLastWriteTime.dwHighDateTime != g_lastIniWriteTime.dwHighDateTime) {
		g_lastIniWriteTime = fad.ftLastWriteTime;
		ConfigLoad();
	}
}

// Writes only the [Display] keys with WritePrivateProfileString, so every other section and every comment of
// dualpass.ini ([DualPass], [AO], [Post], [FX], [Menu]) is left exactly as it is.
void ConfigSave()
{
	char path[MAX_PATH];
	BuildIniPath(path, sizeof(path));
	char b[160];
	bool ok = true;
	auto put = [&](const char *key, const char *val) {
		if (!WritePrivateProfileStringA(kIniSection, key, val, path)) ok = false;
	};
	auto putI = [&](const char *key, int v)          { snprintf(b, sizeof(b), "%d", v);   put(key, b); };
	auto putF = [&](const char *key, float v)        { snprintf(b, sizeof(b), "%.2f", v); put(key, b); };

	char fpsStr[16];
	FormatFpsLimit(g_cfg.fpsLimit, fpsStr, sizeof(fpsStr));

	putI("english",               g_cfg.english ? 1 : 0);
	put ("backend",               RenderBackendName(g_cfg.backend));
	put ("reflex",                ReflexModeName(g_cfg.reflex));
	putI("async_present",         g_cfg.asyncPresent ? 1 : 0);
	putI("vsync",                 g_cfg.vsync ? 1 : 0);
	putI("native_resolution",     g_cfg.nativeResolution ? 1 : 0);
	putI("direct_render_targets", g_cfg.directRenderTargets ? 1 : 0);
	putI("state_cache",           g_cfg.stateCache ? 1 : 0);
	putI("smart_managed",         g_cfg.smartManaged ? 1 : 0);
	putI("compressed_mip_cache",  g_cfg.compressedMipCache ? 1 : 0);
	putI("hiz_cull",              g_cfg.hizCull ? 1 : 0);
	putI("async_screenshot",      g_cfg.asyncScreenshot ? 1 : 0);
	put ("fps_limit",             fpsStr);
	putI("bg_fps_limit",          g_cfg.bgFpsLimit);
	putI("ao",                    g_cfg.aoQuality);
	putF("ao_strength",           g_cfg.aoStrength);
	putI("aa",                    g_cfg.aaQuality);
	putI("ssr",                   g_cfg.ssrQuality);
	putF("gi",                    g_cfg.giStrength);
	putI("ssgi_display_res",      g_cfg.ssgiDisplayRes ? 1 : 0);
	putI("rain_fx",               g_cfg.rainFx ? 1 : 0);
	putI("rain_lighting",         g_cfg.rainLighting ? 1 : 0);
	putI("rain_lens_drops",       g_cfg.rainLensDrops ? 1 : 0);
	putI("wheel_spray",           g_cfg.wheelSpray);
	putF("bloom",                 g_cfg.bloomStrength);
	putI("bloom_flare",           g_cfg.bloomFlare ? 1 : 0);
	putF("fog",                   g_cfg.fogStrength);
	putF("sun_shadows",           g_cfg.sunShadows);
	putF("pbr_relief",            g_cfg.pbrRelief);
	putF("sky_clouds",            g_cfg.skyClouds);
	putI("brightness",            g_cfg.brightness);
	putF("dyn_lights",            g_cfg.dynLights);
	putI("tonemap",               g_cfg.tonemapMode);
	putF("clarity",               g_cfg.clarity);
	putF("sharpness",             g_cfg.sharpness);
	putI("depth_cas",             g_cfg.depthCas ? 1 : 0);
	putI("anisotropy",            g_cfg.anisotropy);
	putF("vibrance",              g_cfg.vibrance);
	putI("deband",                g_cfg.deband ? 1 : 0);
	putI("output_10bit",          g_cfg.output10Bit ? 1 : 0);
	put ("lut",                   g_cfg.lutName[0] ? g_cfg.lutName : "");
	putF("render_scale",          g_cfg.renderScale);
	putI("gamma",                 g_cfg.gammaLut ? 1 : 0);
	put ("scaling",               ScalingModeName(g_cfg.scaling));
	putI("overlay",               g_cfg.overlay ? 1 : 0);
	putI("windowed",              g_cfg.forceWindowed ? 1 : 0);
	putI("window_ui_fix",         g_cfg.windowUiFix ? 1 : 0);

	if (!ok) Log("Config: could not write the [Display] section of dualpass.ini");
	RecordIniWriteTime();
}

bool ParseBrightness(const char *value, int &percent)
{
	char *end = nullptr;
	const long n = strtol(value, &end, 10);
	if (end == value || *end || n < 25 || n > 150) return false;
	percent = static_cast<int>(n);
	return true;
}

void ConfigLoad()
{
	char path[MAX_PATH];
	BuildIniPath(path, sizeof(path));

	FILE *f = nullptr;
	const errno_t openErr = fopen_s(&f, path, "r");
	if (openErr != 0 || !f) {
		if (openErr != ENOENT) Log("Config: dualpass.ini could not be read (error=%d)", openErr);
		ConfigNotifyChanged();
		return;
	}

	char line[256];
	bool firstLine = true;
	bool inDisplay = false, sawDisplay = false;
	bool hasLang = false, hasBackend = false, sawRuComments = false, sawEnComments = false;
	bool hasStateCache = false, hasSmartManaged = false, hasAsyncShot = false, hasWinUiFix = false, hasLegacyKey = false;
	bool hasAo = false, hasAa = false, hasAf = false, hasDeband = false, hasScale = false;
	bool hasSsr = false, hasGi = false, hasRainFx = false, hasRainLighting = false, hasBloom = false, hasFog = false, hasTonemap = false, hasClarity = false;
	bool hasSunShadows = false, hasPbrRelief = false, hasSkyClouds = false, hasDynLights = false;
	while (fgets(line, sizeof(line), f)) {
		if (!sawRuComments && strstr(line, "Все настройки ниже")) sawRuComments = true;
		if (!sawEnComments && strstr(line, "All settings below")) sawEnComments = true;
		char *s = line;
		if (firstLine) {
			firstLine = false;
			// Skip UTF-8 BOM if present
			if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
				s += 3;
		}
		if (char *c = strchr(s, ';')) *c = 0;
		if (char *c = strchr(s, '#')) *c = 0;
		TrimStr(s);
		if (!s[0]) continue;
		if (s[0] == '[') {                       // dualpass.ini has many sections: only [Display] belongs to the port
			char *rb = strchr(s, ']');
			if (rb) { *rb = 0; TrimStr(s + 1); inDisplay = (_stricmp(s + 1, kIniSection) == 0); if (inDisplay) sawDisplay = true; }
			continue;
		}
		if (!inDisplay) continue;

		char *eq = strchr(s, '=');
		if (!eq) continue;
		*eq = 0;
		char *k = s;
		char *v = eq + 1;
		TrimStr(k);
		TrimStr(v);
		if (!k[0]) continue;
		if (_stricmp(k, "lut") == 0) {
			if (!v[0] || _stricmp(v, "off") == 0 || strcmp(v, "0") == 0) g_cfg.lutName[0] = 0;
			else strncpy_s(g_cfg.lutName, v, _TRUNCATE);
			continue;
		}
		if (!v[0]) continue;

		if (_stricmp(k, "english") == 0) {
			g_cfg.english = (atoi(v) != 0);
			hasLang = true;
		} else if (_stricmp(k, "backend") == 0 || _stricmp(k, "renderer") == 0) {
			if (_stricmp(v, "d3d9") == 0 || _stricmp(v, "dx9") == 0 || strcmp(v, "0") == 0)
				g_cfg.backend = RenderBackend::D3D9;
			else
				g_cfg.backend = RenderBackend::D3D11;
			hasBackend = true;
		} else if (_stricmp(k, "reflex") == 0 || _stricmp(k, "low_latency") == 0) {
			if (_stricmp(v, "off") == 0 || strcmp(v, "0") == 0)       g_cfg.reflex = ReflexMode::Off;
			else if (_stricmp(v, "on") == 0 || strcmp(v, "1") == 0)  g_cfg.reflex = ReflexMode::On;
			else                                                     g_cfg.reflex = ReflexMode::Boost;
		} else if (_stricmp(k, "async_present") == 0) {
			g_cfg.asyncPresent = (atoi(v) != 0);
		} else if (_stricmp(k, "vsync") == 0) {
			g_cfg.vsync = (atoi(v) != 0);
		} else if (_stricmp(k, "native_resolution") == 0) {
			g_cfg.nativeResolution = (atoi(v) != 0);
		} else if (_stricmp(k, "direct_render_targets") == 0) {
			g_cfg.directRenderTargets = (atoi(v) != 0);
		} else if (_stricmp(k, "state_cache") == 0) {
			g_cfg.stateCache = (atoi(v) != 0);
			hasStateCache = true;
		} else if (_stricmp(k, "smart_managed") == 0) {
			g_cfg.smartManaged = (atoi(v) != 0);
			hasSmartManaged = true;
		} else if (_stricmp(k, "compressed_mip_cache") == 0) {
			g_cfg.compressedMipCache = (atoi(v) != 0);
		} else if (_stricmp(k, "hiz_cull") == 0) {
			g_cfg.hizCull = (atoi(v) != 0);
		} else if (_stricmp(k, "async_screenshot") == 0) {
			g_cfg.asyncScreenshot = (atoi(v) != 0);
			hasAsyncShot = true;
		} else if (_stricmp(k, "zero_copy") == 0) {
			hasLegacyKey = true;
		} else if (_stricmp(k, "ao") == 0) {
			if (_stricmp(v, "low") == 0)       g_cfg.aoQuality = 1;
			else if (_stricmp(v, "med") == 0 || _stricmp(v, "medium") == 0) g_cfg.aoQuality = 2;
			else if (_stricmp(v, "high") == 0) g_cfg.aoQuality = 3;
			else                               g_cfg.aoQuality = ClampI(atoi(v), 0, 3);
			hasAo = true;
		} else if (_stricmp(k, "ao_strength") == 0) {
			g_cfg.aoStrength = ClampF((float)atof(v), 0.1f, 2.0f);
		} else if (_stricmp(k, "aa") == 0 || _stricmp(k, "smaa") == 0 || _stricmp(k, "taa") == 0) {
			if (_stricmp(v, "off") == 0) g_cfg.aaQuality = 0;
			else if (_stricmp(v, "med") == 0 || _stricmp(v, "medium") == 0 || _stricmp(v, "on") == 0) g_cfg.aaQuality = 1;
			else if (_stricmp(v, "high") == 0) g_cfg.aaQuality = 2;
			else if (_stricmp(v, "taa") == 0 || _stricmp(v, "t2x") == 0 || _stricmp(v, "ultra") == 0) g_cfg.aaQuality = 3;
			else g_cfg.aaQuality = ClampI(atoi(v), 0, 3);
			hasAa = true;
		} else if (_stricmp(k, "ssr") == 0) {
			if (_stricmp(v, "off") == 0) g_cfg.ssrQuality = 0;
			else if (_stricmp(v, "med") == 0 || _stricmp(v, "medium") == 0 || _stricmp(v, "on") == 0) g_cfg.ssrQuality = 1;
			else if (_stricmp(v, "high") == 0 || _stricmp(v, "ultra") == 0) g_cfg.ssrQuality = 2;
			else g_cfg.ssrQuality = ClampI(atoi(v), 0, 2);
			hasSsr = true;
		} else if (_stricmp(k, "gi") == 0 || _stricmp(k, "ssgi") == 0) {
			float g = (float)atof(v);
			if (g > 1.0f) g *= 0.01f;
			g_cfg.giStrength = ClampF(g, 0.0f, 1.0f);
			hasGi = true;
		} else if (_stricmp(k, "ssgi_display_res") == 0) {
			g_cfg.ssgiDisplayRes = atoi(v) != 0;
		} else if (_stricmp(k, "rain_fx") == 0 || _stricmp(k, "rainfx") == 0 || _stricmp(k, "drops") == 0) {
			g_cfg.rainFx = (atoi(v) != 0);
			hasRainFx = true;
		} else if (_stricmp(k, "rain_lighting") == 0) {
			g_cfg.rainLighting = atoi(v) != 0;
			hasRainLighting = true;
		} else if (_stricmp(k, "rain_lens_drops") == 0) {
			g_cfg.rainLensDrops = atoi(v) != 0;
		} else if (_stricmp(k, "wheel_spray") == 0) {
			g_cfg.wheelSpray = ClampI(atoi(v), 0, 2);
		} else if (_stricmp(k, "bloom") == 0) {
			float bl = (float)atof(v);
			if (bl > 1.0f) bl *= 0.01f;
			g_cfg.bloomStrength = ClampF(bl, 0.0f, 1.0f);
			hasBloom = true;
		} else if (_stricmp(k, "bloom_flare") == 0 || _stricmp(k, "flare") == 0) {
			g_cfg.bloomFlare = (atoi(v) != 0);
		} else if (_stricmp(k, "fog") == 0) {
			float fg = (float)atof(v);
			if (fg > 1.0f) fg *= 0.01f;
			g_cfg.fogStrength = ClampF(fg, 0.0f, 1.0f);
			hasFog = true;
		} else if (_stricmp(k, "sun_shadows") == 0 || _stricmp(k, "sss") == 0) {
			float ss = (float)atof(v);
			if (ss > 1.0f) ss *= 0.01f;
			g_cfg.sunShadows = ClampF(ss, 0.0f, 1.0f);
			hasSunShadows = true;
		} else if (_stricmp(k, "pbr_relief") == 0 || _stricmp(k, "pbr") == 0) {
			float pr = (float)atof(v);
			if (pr > 1.0f) pr *= 0.01f;
			g_cfg.pbrRelief = ClampF(pr, 0.0f, 1.0f);
			hasPbrRelief = true;
		} else if (_stricmp(k, "brightness") == 0) {
			ParseBrightness(v, g_cfg.brightness);
		} else if (_stricmp(k, "sky_clouds") == 0 || _stricmp(k, "sky") == 0) {
			float sc = (float)atof(v);
			if (sc > 1.0f) sc *= 0.01f;
			g_cfg.skyClouds = ClampF(sc, 0.0f, 1.0f);
			hasSkyClouds = true;
		} else if (_stricmp(k, "dyn_lights") == 0 || _stricmp(k, "lights") == 0) {
			float dl = (float)atof(v);
			if (dl > 1.0f) dl *= 0.01f;
			g_cfg.dynLights = ClampF(dl, 0.0f, 1.0f);
			hasDynLights = true;
		} else if (_stricmp(k, "tonemap") == 0 || _stricmp(k, "tm") == 0) {
			if (_stricmp(v, "off") == 0) g_cfg.tonemapMode = 0;
			else if (_stricmp(v, "aces") == 0 || _stricmp(v, "on") == 0) g_cfg.tonemapMode = 1;
			else if (_stricmp(v, "agx") == 0) g_cfg.tonemapMode = 2;
			else g_cfg.tonemapMode = ClampI(atoi(v), 0, 2);
			hasTonemap = true;
		} else if (_stricmp(k, "clarity") == 0) {
			float cl = (float)atof(v);
			if (cl > 1.0f) cl *= 0.01f;
			g_cfg.clarity = ClampF(cl, 0.0f, 1.0f);
			hasClarity = true;
		} else if (_stricmp(k, "depth_cas") == 0) {
			g_cfg.depthCas = (atoi(v) != 0);
		} else if (_stricmp(k, "anisotropy") == 0 || _stricmp(k, "af") == 0) {
			int af = atoi(v);
			if (af <= 0) g_cfg.anisotropy = 0;
			else if (af <= 2) g_cfg.anisotropy = 2;
			else if (af <= 4) g_cfg.anisotropy = 4;
			else if (af <= 8) g_cfg.anisotropy = 8;
			else g_cfg.anisotropy = 16;
			hasAf = true;
		} else if (_stricmp(k, "deband") == 0) {
			g_cfg.deband = (atoi(v) != 0);
			hasDeband = true;
		} else if (_stricmp(k, "output_10bit") == 0) {
			g_cfg.output10Bit = (atoi(v) != 0);
		} else if (_stricmp(k, "lut") == 0) {
			if (_stricmp(v, "off") == 0 || strcmp(v, "0") == 0) g_cfg.lutName[0] = 0;
			else strncpy_s(g_cfg.lutName, v, _TRUNCATE);
		} else if (_stricmp(k, "render_scale") == 0 || _stricmp(k, "ssaa") == 0) {
			g_cfg.renderScale = ClampF((float)atof(v), 1.0f, 2.0f);
			hasScale = true;
		} else if (_stricmp(k, "fps_limit") == 0) {
			if (_stricmp(v, "auto") == 0 || _stricmp(v, "vrr") == 0 || atoi(v) < 0) {
				g_cfg.fpsLimit = -1;
			} else {
				int n = atoi(v);
				g_cfg.fpsLimit = (n <= 0) ? 0 : ClampI(n, 20, 1000);
			}
		} else if (_stricmp(k, "bg_fps_limit") == 0) {
			int n = atoi(v);
			g_cfg.bgFpsLimit = (n <= 0) ? 0 : ClampI(n, 10, 240);
		} else if (_stricmp(k, "sharpness") == 0) {
			float sh = (float)atof(v);
			if (sh > 1.0f) sh *= 0.01f;
			g_cfg.sharpness = ClampF(sh, 0.0f, 1.0f);
		} else if (_stricmp(k, "vibrance") == 0) {
			float vb = (float)atof(v);
			if (vb > 1.0f || vb < -1.0f) vb *= 0.01f;
			g_cfg.vibrance = ClampF(vb, -1.0f, 1.0f);
		} else if (_stricmp(k, "fxaa") == 0) {
			hasLegacyKey = true;
		} else if (_stricmp(k, "scaling") == 0) {
			if (_stricmp(v, "aspect") == 0 || strcmp(v, "1") == 0)       g_cfg.scaling = ScalingMode::Aspect;
			else if (_stricmp(v, "integer") == 0 || strcmp(v, "2") == 0) g_cfg.scaling = ScalingMode::Integer;
			else                                                         g_cfg.scaling = ScalingMode::Stretch;
		} else if (_stricmp(k, "gamma") == 0) {
			g_cfg.gammaLut = (atoi(v) != 0);
		} else if (_stricmp(k, "overlay") == 0) {
			g_cfg.overlay = (atoi(v) != 0);
		} else if (_stricmp(k, "windowed") == 0) {
			g_cfg.forceWindowed = (atoi(v) != 0);
		} else if (_stricmp(k, "window_ui_fix") == 0) {
			g_cfg.windowUiFix = (atoi(v) != 0);
			hasWinUiFix = true;
		}
	}
	fclose(f);
	if (!hasRainLighting) g_cfg.rainLighting = g_cfg.rainFx;
	// first start with an ini that has no [Display] block yet: append the defaults (nothing else in the file is touched)
	if (!sawDisplay) ConfigSave();
	RecordIniWriteTime();
	ConfigNotifyChanged();

	char fpsStr[16];
	FormatFpsLimit(g_cfg.fpsLimit, fpsStr, sizeof(fpsStr));
	Log("Config: path='%s'", path);
	Log("Config: backend=%s, reflex=%s, async=%d, cache=%d, managed=%d, hiz=%d, shot=%d, fps=%s, bgfps=%d, ao=%d(%.2f), aa=%d, ssr=%d, gi=%.2f, rainfx=%d, bloom=%.2f(flare=%d), fog=%.2f, tm=%d, clarity=%.2f, cas=%.2f(3d=%d), af=%dx, vib=%.2f, deband=%d, 10b=%d, lut='%s', ssaa=%.2f, scale=%s, gamma=%d, hud=%d, win=%d",
		RenderBackendName(g_cfg.backend), ReflexModeName(g_cfg.reflex), g_cfg.asyncPresent ? 1 : 0, g_cfg.stateCache ? 1 : 0, g_cfg.smartManaged ? 1 : 0, g_cfg.hizCull ? 1 : 0,
		g_cfg.asyncScreenshot ? 1 : 0, fpsStr, g_cfg.bgFpsLimit,
		g_cfg.aoQuality, g_cfg.aoStrength, g_cfg.aaQuality, g_cfg.ssrQuality,
		g_cfg.giStrength, g_cfg.rainFx ? 1 : 0,
		g_cfg.bloomStrength, g_cfg.bloomFlare ? 1 : 0, g_cfg.fogStrength, g_cfg.tonemapMode, g_cfg.clarity,
		g_cfg.sharpness, g_cfg.depthCas ? 1 : 0, g_cfg.anisotropy,
		g_cfg.vibrance, g_cfg.deband ? 1 : 0, g_cfg.output10Bit ? 1 : 0, g_cfg.lutName, g_cfg.renderScale,
		ScalingModeName(g_cfg.scaling), g_cfg.gammaLut ? 1 : 0, g_cfg.overlay ? 1 : 0,
		g_cfg.forceWindowed ? 1 : 0);
}
