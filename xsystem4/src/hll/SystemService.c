/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include "system4/ain.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "cJSON.h"
#include "input.h"
#include "gfx/gfx.h"
#include "mixer.h"
#include "savedata.h"
#include "vm.h"
#include "xsystem4.h"
#include "hll.h"
#include "system4/file.h"

static int SystemService_GetMixerName(int n, struct string **name)
{
	const char *r = mixer_get_name(n);
	if (!r)
		return 0;
	*name = make_string(r, strlen(r));
	return 1;
}

static bool SystemService_GetMixerDefaultVolume(int n, int *volume)
{
	if (n < 0 || (unsigned)n >= config.mixer_nr_channels)
		return false;
	*volume = config.mixer_volumes[n];
	return true;
}

static bool SystemService_SetMixerName(int n, struct string *name)
{
	return mixer_set_name(n, name->text);
}

static int SystemService_GetGameVersion(void)
{
	return ain->game_version;
}

static void SystemService_GetGameName(struct string **game_name)
{
	if (*game_name)
		free_string(*game_name);
	*game_name = cstr_to_string(config.game_name);
}

static bool contains_icase(const char *haystack, const char *needle)
{
	if (!haystack || !needle || !*needle)
		return false;
	size_t nlen = strlen(needle);
	for (const char *p = haystack; *p; p++) {
		size_t i = 0;
		while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
			i++;
		if (i == nlen)
			return true;
	}
	return false;
}

// Rance 03 checks main() watermark substrings via SystemService.GetGameTitle.
static bool is_rance03(void)
{
	if (contains_icase(config.ain_filename, "Rance03"))
		return true;
	if (ain) {
		for (int i = 0; i < ain->nr_strings; i++) {
			if (ain->strings[i] && !strcmp(ain->strings[i]->text, "oi@64sd54di8zd5"))
				return true;
		}
	}
	return false;
}

static void SystemService_GetGameTitle(struct string **game_title)
{
	if (*game_title)
		free_string(*game_title);
	if (is_rance03()) {
		*game_title = cstr_to_string("4aluoi@64sdfg354di87sd6f5g4s8e46zd5f4gs987gas.2f1");
	} else {
		*game_title = cstr_to_string(config.game_name ? config.game_name : "");
	}
}

HLL_WARN_UNIMPLEMENTED(false, bool, SystemService, AddURLMenu, struct string *title, struct string *url);

static bool SystemService_IsFullScreen(void)
{
	return gfx_is_fullscreen();
}

static bool SystemService_ChangeNormalScreen(void)
{
	return gfx_set_fullscreen(false);
}

static bool SystemService_ChangeFullScreen(void)
{
	return gfx_set_fullscreen(true);
}

HLL_WARN_UNIMPLEMENTED(false, bool, SystemService, InitMainWindowPosAndSize);

//static bool SystemService_UpdateView(void);
HLL_QUIET_UNIMPLEMENTED(false, bool, SystemService, UpdateView);

static int SystemService_GetViewWidth(void)
{
	return config.view_width;
}

static int SystemService_GetViewHeight(void)
{
	return config.view_height;
}

static bool SystemService_MoveMouseCursorPosImmediately(int x, int y)
{
	mouse_set_pos(x, y);
	return true;
}

static bool SystemService_SetHideMouseCursorByGame(bool hide)
{
	return mouse_show_cursor(!hide);
}

static bool ss_view_resizable = false;
static bool ss_show_mipmap = false;
static int ss_wait_vsync = 1;
static bool ss_use_power2_texture = false;
static int ss_anti_aliasing_mode = 0;

static void save_window_settings(void);

static bool SystemService_SetUsePower2Texture(bool use)
{
	if (ss_use_power2_texture != use) {
		ss_use_power2_texture = use;
		save_window_settings();
	}
	return true;
}

static bool SystemService_SetAntiAliasingMode(int mode)
{
	if (ss_anti_aliasing_mode != mode) {
		ss_anti_aliasing_mode = mode;
		save_window_settings();
	}
	return true;
}

enum window_settings_asect_ratio {
	ASPECT_RATIO_NORMAL,
	ASPECT_RATIO_FIXED
};

enum window_settings_scaling_type {
	SCALING_NORMAL,
	SCALING_BICUBIC,
};

struct window_settings {
	enum window_settings_asect_ratio aspect_ratio;
	enum window_settings_scaling_type scaling_type;
	bool wait_vsync;
	bool record_pos_size;
	bool minimize_by_full_screen_inactive;
	bool back_to_title_confirm;
	bool close_game_confirm;
};

static struct window_settings window_settings = {
	.aspect_ratio = ASPECT_RATIO_NORMAL,
	.scaling_type = SCALING_NORMAL,
	.wait_vsync = false,
	.record_pos_size = false,
	.minimize_by_full_screen_inactive = true,
	.back_to_title_confirm = true,
	.close_game_confirm = true,
};

enum window_settings_id {
	WINDOW_SETTINGS_ASPECT_RATIO = 0,
	WINDOW_SETTINGS_SCALING_TYPE = 1,
	WINDOW_SETTINGS_WAIT_VSYNC = 2,
	WINDOW_SETTINGS_RECORD_POS_SIZE = 3,
	WINDOW_SETTINGS_MINIMIZE_BY_FULL_SCREEN_INACTIVE = 4,
	WINDOW_SETTINGS_BACK_TO_TITLE_CONFIRM = 5,
	WINDOW_SETTINGS_CLOSE_GAME_CONFIRM = 6,
};

// XXX: Values for 'type' above 1 are invalid in Haru Urare, may be different in other games
#define NR_MOUSE_CURSOR_CONFIG 8
static int mouse_cursor_config[NR_MOUSE_CURSOR_CONFIG] = {0};

static void save_window_settings(void)
{
	cJSON *root = cJSON_CreateObject();
	cJSON_AddNumberToObject(root, "aspect_ratio", window_settings.aspect_ratio);
	cJSON_AddNumberToObject(root, "scaling_type", window_settings.scaling_type);
	cJSON_AddBoolToObject(root, "wait_vsync", window_settings.wait_vsync);
	cJSON_AddBoolToObject(root, "record_pos_size", window_settings.record_pos_size);
	cJSON_AddBoolToObject(root, "minimize_by_full_screen_inactive", window_settings.minimize_by_full_screen_inactive);
	cJSON_AddBoolToObject(root, "back_to_title_confirm", window_settings.back_to_title_confirm);
	cJSON_AddBoolToObject(root, "close_game_confirm", window_settings.close_game_confirm);
	cJSON_AddBoolToObject(root, "view_resizable", ss_view_resizable);
	cJSON_AddNumberToObject(root, "wait_vsync_mode", ss_wait_vsync);
	cJSON_AddBoolToObject(root, "use_power2_texture", ss_use_power2_texture);
	cJSON_AddNumberToObject(root, "anti_aliasing_mode", ss_anti_aliasing_mode);
	cJSON *mcc = cJSON_AddArrayToObject(root, "mouse_cursor_config");
	for (int i = 0; i < NR_MOUSE_CURSOR_CONFIG; i++) {
		cJSON_AddItemToArray(mcc, cJSON_CreateNumber(mouse_cursor_config[i]));
	}
	save_json("WindowSetting.json", root);
	cJSON_Delete(root);
}

static void load_window_settings(void)
{
	cJSON *root = load_json("WindowSetting.json");
	if (!root)
		return;
	cJSON *v;
	if ((v = cJSON_GetObjectItem(root, "aspect_ratio")) && cJSON_IsNumber(v))
		window_settings.aspect_ratio = v->valueint;
	if ((v = cJSON_GetObjectItem(root, "scaling_type")) && cJSON_IsNumber(v))
		window_settings.scaling_type = v->valueint;
	if ((v = cJSON_GetObjectItem(root, "wait_vsync"))) {
		window_settings.wait_vsync = cJSON_IsTrue(v);
		gfx_set_wait_vsync(window_settings.wait_vsync);
	}
	if ((v = cJSON_GetObjectItem(root, "record_pos_size")) && cJSON_IsBool(v))
		window_settings.record_pos_size = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "minimize_by_full_screen_inactive")) && cJSON_IsBool(v))
		window_settings.minimize_by_full_screen_inactive = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "back_to_title_confirm")) && cJSON_IsBool(v))
		window_settings.back_to_title_confirm = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "close_game_confirm")) && cJSON_IsBool(v))
		window_settings.close_game_confirm = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "view_resizable")) && cJSON_IsBool(v))
		ss_view_resizable = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "wait_vsync_mode")) && cJSON_IsNumber(v))
		ss_wait_vsync = v->valueint;
	if ((v = cJSON_GetObjectItem(root, "use_power2_texture")) && cJSON_IsBool(v))
		ss_use_power2_texture = cJSON_IsTrue(v);
	if ((v = cJSON_GetObjectItem(root, "anti_aliasing_mode")) && cJSON_IsNumber(v))
		ss_anti_aliasing_mode = v->valueint;
	cJSON *mcc = cJSON_GetObjectItem(root, "mouse_cursor_config");
	if (mcc && cJSON_IsArray(mcc)) {
		for (int i = 0; i < NR_MOUSE_CURSOR_CONFIG && i < cJSON_GetArraySize(mcc); i++) {
			cJSON *item = cJSON_GetArrayItem(mcc, i);
			if (item && cJSON_IsNumber(item))
				mouse_cursor_config[i] = item->valueint;
		}
	}
	cJSON_Delete(root);
}

static bool SystemService_SetWindowSetting(int type, int value)
{
	bool changed = false;
	switch (type) {
	case WINDOW_SETTINGS_ASPECT_RATIO:
		changed = (window_settings.aspect_ratio != value);
		window_settings.aspect_ratio = value;
		break;
	case WINDOW_SETTINGS_SCALING_TYPE:
		changed = (window_settings.scaling_type != value);
		window_settings.scaling_type = value;
		break;
	case WINDOW_SETTINGS_WAIT_VSYNC:
		changed = (window_settings.wait_vsync != !!value);
		window_settings.wait_vsync = value;
		if (changed)
			gfx_set_wait_vsync(value);
		break;
	case WINDOW_SETTINGS_RECORD_POS_SIZE:
		changed = (window_settings.record_pos_size != !!value);
		window_settings.record_pos_size = value;
		break;
	case WINDOW_SETTINGS_MINIMIZE_BY_FULL_SCREEN_INACTIVE:
		changed = (window_settings.minimize_by_full_screen_inactive != !!value);
		window_settings.minimize_by_full_screen_inactive = value;
		break;
	case WINDOW_SETTINGS_BACK_TO_TITLE_CONFIRM:
		changed = (window_settings.back_to_title_confirm != !!value);
		window_settings.back_to_title_confirm = value;
		break;
	case WINDOW_SETTINGS_CLOSE_GAME_CONFIRM:
		changed = (window_settings.close_game_confirm != !!value);
		window_settings.close_game_confirm = value;
		break;
	default:
		WARNING("Invalid window setting type: %d", type);
		return false;
	}
	if (changed)
		save_window_settings();
	return true;
}

static bool SystemService_GetWindowSetting(int type, int *value)
{
	switch (type) {
	case WINDOW_SETTINGS_ASPECT_RATIO:
		*value = window_settings.aspect_ratio;
		break;
	case WINDOW_SETTINGS_SCALING_TYPE:
		*value = window_settings.scaling_type;
		break;
	case WINDOW_SETTINGS_WAIT_VSYNC:
		*value = window_settings.wait_vsync;
		break;
	case WINDOW_SETTINGS_RECORD_POS_SIZE:
		*value = window_settings.record_pos_size;
		break;
	case WINDOW_SETTINGS_MINIMIZE_BY_FULL_SCREEN_INACTIVE:
		*value = window_settings.minimize_by_full_screen_inactive;
		break;
	case WINDOW_SETTINGS_BACK_TO_TITLE_CONFIRM:
		*value = window_settings.back_to_title_confirm;
		break;
	case WINDOW_SETTINGS_CLOSE_GAME_CONFIRM:
		*value = window_settings.close_game_confirm;
		break;
	default:
		WARNING("Invalid window setting type: %d", type);
		return false;
	}
	return true;
}

static bool SystemService_SetMouseCursorConfig(int type, int value)
{
	if (type < 0 || type >= NR_MOUSE_CURSOR_CONFIG) {
		WARNING("Invalid mouse cursor config type: %d", type);
		return false;
	}
	int norm = !!value;
	if (mouse_cursor_config[type] != norm) {
		mouse_cursor_config[type] = norm;
		save_window_settings();
	}
	return true;
}

static bool SystemService_GetMouseCursorConfig(int type, int *value)
{
	if (type < 0 || type >= NR_MOUSE_CURSOR_CONFIG) {
		WARNING("Invalid mouse cursor config type: %d", type);
		return false;
	}
	// XXX: the value returned here is always 1 or 0
	*value = !!mouse_cursor_config[type];
	return true;
}

//bool SystemService_RunProgram(struct string *program_file_name, struct string *parameter);
//bool SystemService_IsOpenedMutex(struct string *mutex_name);

void SystemService_GetGameFolderPath(struct string **folder_path)
{
	char *sjis = utf2sjis(config.game_dir, 0);
	*folder_path = make_string(sjis, strlen(sjis));
	free(sjis);
}

static void SystemService_GetTime(int *hour, int *min, int *sec)
{
	int ms;
	get_time(hour, min, sec, &ms);
}

static bool SystemService_IsResetOnce(void)
{
	return vm_reset_once;
}

static bool SystemService_IsResetOnce_Drapeko(struct string **text)
{
	*text = cstr_to_string("XXX TTT YYY"); // ???
	return vm_reset_once;
}

static char *get_manual_filename(void) {
	char *manual_path = path_join("Manual", "index.html");
	char *file_path = path_join(config.game_dir, manual_path);
	free(manual_path);
	return file_path;
}

static bool SystemService_IsExistPlayingManual(void) {
	char *filename = get_manual_filename();
	const bool exists = file_exists(filename);
	free(filename);
	return exists;
}

#ifndef _WIN32
static char *percent_encode(const char *str) {
	const char *hex = "0123456789ABCDEF";
	// Worst case all characters are percent-encoded
	char *encoded = xmalloc(strlen(str) * 3 + 1);

	char *p = encoded;
	while (*str) {
		const unsigned char c = *str++;
		if ((c >= 'a' && c <= 'z') ||
			(c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') ||
			c == '-' || c == '_' || c == '.' || c == '~' || c == '/') {
			*p++ = (char)c;
		} else {
			*p++ = '%';
			*p++ = hex[c >> 4];
			*p++ = hex[c & 15];
		}
	}

	*p = '\0';
	return encoded;
}
#endif

static void SystemService_OpenPlayingManual(void) {
	if (!SystemService_IsExistPlayingManual()) {
		return;
	}
#ifdef __ANDROID__
	const int COMMAND_OPEN_PLAYING_MANUAL = 0x8000;
	SDL_AndroidSendMessage(COMMAND_OPEN_PLAYING_MANUAL, 0);
#elif defined(__APPLE__) && TARGET_OS_IPHONE
	// Opening local file:// manuals via SDL_OpenURL is not supported on iOS.
#else
	char *filename = get_manual_filename();

	char *real_path = realpath_utf8(filename);
	free(filename);
	if (!real_path) {
		return;
	}

#ifdef _WIN32
	const char *prefix = "file:///";
	char *path_component = real_path;
#else
	const char *prefix = "file://";
	char *path_component = percent_encode(real_path);
	free(real_path);
#endif
	char *url = xmalloc(strlen(prefix) + strlen(path_component) + 1);
	strcpy(url, prefix);
	strcat(url, path_component);

	if (SDL_OpenURL(url) < 0) {
		WARNING("Failed to open manual at '%s': %s", url, SDL_GetError());
	}

	free(url);
	free(path_component);
#endif
}

//static bool SystemService_IsExistSystemMessage(void);
HLL_QUIET_UNIMPLEMENTED(false, bool, SystemService, IsExistSystemMessage);
HLL_QUIET_UNIMPLEMENTED(false, bool, SystemService, PopSystemMessage, possibly_unused int *msg);

static void SystemService_RestrainScreensaver(void) { }

HLL_QUIET_UNIMPLEMENTED(0, int, SystemService, Debug_GetUseVideoMemorySize);
static int SystemService_GetDefaultViewWidth(void) { return config.view_width; }
static int SystemService_GetDefaultViewHeight(void) { return config.view_height; }
static void SystemService_SetViewResizableMode(bool mode)
{
	if (ss_view_resizable != mode) {
		ss_view_resizable = mode;
		save_window_settings();
	}
}
static bool SystemService_IsViewResizableMode(void) { return ss_view_resizable; }
static bool SystemService_GetUsePower2Texture(void) { return ss_use_power2_texture; }
static int SystemService_GetAntiAliasingMode(void) { return ss_anti_aliasing_mode; }
static bool SystemService_SetWaitVSyncMode(int mode)
{
	if (ss_wait_vsync != mode) {
		ss_wait_vsync = mode;
		save_window_settings();
	}
	return true;
}
static int SystemService_GetWaitVSyncMode(void) { return ss_wait_vsync; }
static void SystemService_Debug_SetShowMipmapLevel(bool v) { ss_show_mipmap = v; }
static bool SystemService_Debug_IsShowMipmapLevel(void) { return ss_show_mipmap; }

static bool SystemService_ScanFloat(struct string *text, float *value)
{
	if (!text || !value)
		return false;
	char *end = NULL;
	float v = strtof(text->text, &end);
	if (end == text->text)
		return false;
	*value = v;
	return true;
}

static void set_out_str(struct string **out, const char *s)
{
	if (!out)
		return;
	if (*out)
		free_string(*out);
	*out = cstr_to_string(s ? s : "");
}

static void SystemService_GetCPUInfo(struct string **vendor, int *sig, int *flag, struct string **brand)
{
	set_out_str(vendor, "ARM");
	if (sig) *sig = 0;
	if (flag) *flag = 0;
#if defined(__APPLE__) && TARGET_OS_IPHONE
	set_out_str(brand, "iOS");
#else
	set_out_str(brand, "Android");
#endif
}

static void SystemService_GetMemoryInfo(int *max_mb, int *use_mb)
{
	if (max_mb) *max_mb = 4096;
	if (use_mb) *use_mb = 512;
}

static void SystemService_GetOSInfo(struct string **text)
{
#if defined(__APPLE__) && TARGET_OS_IPHONE
	set_out_str(text, "iOS");
#else
	set_out_str(text, "Android");
#endif
}

static void SystemService_GetScreenInfo(struct string **text)
{
	char buf[64];
	snprintf(buf, sizeof(buf), "%dx%d", config.view_width, config.view_height);
	set_out_str(text, buf);
}

HLL_WARN_UNIMPLEMENTED(false, bool, SystemService, RenderToSurfaceImage, struct page **SurfaceImage);
HLL_WARN_UNIMPLEMENTED(false, bool, SystemService, RenderToSurfaceImageByScale, struct page **SurfaceImage, int ReductionSize);

// Rance 01
static void SystemService_Rance0123456789(struct string **text)
{
	*text = cstr_to_string("-RANCE010ECNAR-");
}

// Rance 01 trial edition
static void SystemService_XXXXX01XXXXXXXX(struct string **text)
{
	*text = cstr_to_string("RANCE01RANCEKAKKOII");
}

// Drapeko
static void SystemService_Test(struct string **text)
{
	*text = cstr_to_string("DELETE ALL 758490275489207548093");
}

// Drapeko trial edition
static void SystemService_DRPKT(struct string **text)
{
	*text = cstr_to_string("DRPKT QWERTY NUFUAUEO 75849027582754829");
}

// Rance 9
static void SystemService_Rance96161988(struct string **text) {
	*text = cstr_to_string("=Rance99/RANCE99=");
}

// Pascha3 Plus Contents
static void SystemService_XXX(struct string **text) {
	*text = cstr_to_string("FORMAT HDD ERASE 578205024758284076520478254092784789752384758204687293");
}

// Busou Shoujotai Blade Briders
static void SystemService_GetSystemBufferName(struct string **text) {
	*text = cstr_to_string("xxx4wxx:xxxx-xxxxxfx5x3");
}

static void SystemService_PreLink(void);

static void SystemService_ModuleInit(void)
{
	load_window_settings();
}

HLL_LIBRARY(SystemService,
	    HLL_EXPORT(_PreLink, SystemService_PreLink),
	    HLL_EXPORT(_ModuleInit, SystemService_ModuleInit),
	    HLL_EXPORT(GetMixerNumof, mixer_get_numof),
	    HLL_EXPORT(GetMixerName, SystemService_GetMixerName),
	    HLL_EXPORT(GetMixerVolume, mixer_get_volume),
	    HLL_EXPORT(GetMixerDefaultVolume, SystemService_GetMixerDefaultVolume),
	    HLL_EXPORT(GetMixerMute, mixer_get_mute),
	    HLL_EXPORT(SetMixerName, SystemService_SetMixerName),
	    HLL_EXPORT(SetMixerVolume, mixer_set_volume),
	    HLL_EXPORT(SetMixerMute, mixer_set_mute),
	    HLL_EXPORT(GetGameVersion, SystemService_GetGameVersion),
	    HLL_EXPORT(GetGameName, SystemService_GetGameName),
	    HLL_EXPORT(GetGameTitle, SystemService_GetGameTitle),
	    HLL_EXPORT(GetDefaultViewWidth, SystemService_GetDefaultViewWidth),
	    HLL_EXPORT(GetDefaultViewHeight, SystemService_GetDefaultViewHeight),
	    HLL_EXPORT(SetViewResizableMode, SystemService_SetViewResizableMode),
	    HLL_EXPORT(IsViewResizableMode, SystemService_IsViewResizableMode),
	    HLL_EXPORT(ScanFloat, SystemService_ScanFloat),
	    HLL_EXPORT(SetWaitVSyncMode, SystemService_SetWaitVSyncMode),
	    HLL_EXPORT(GetWaitVSyncMode, SystemService_GetWaitVSyncMode),
	    HLL_EXPORT(GetCPUInfo, SystemService_GetCPUInfo),
	    HLL_EXPORT(GetMemoryInfo, SystemService_GetMemoryInfo),
	    HLL_EXPORT(GetOSInfo, SystemService_GetOSInfo),
	    HLL_EXPORT(GetScreenInfo, SystemService_GetScreenInfo),
	    HLL_EXPORT(RenderToSurfaceImage, SystemService_RenderToSurfaceImage),
	    HLL_EXPORT(RenderToSurfaceImageByScale, SystemService_RenderToSurfaceImageByScale),
	    HLL_EXPORT(Debug_SetShowMipmapLevel, SystemService_Debug_SetShowMipmapLevel),
	    HLL_EXPORT(Debug_IsShowMipmapLevel, SystemService_Debug_IsShowMipmapLevel),
	    HLL_EXPORT(AddURLMenu, SystemService_AddURLMenu),
	    HLL_EXPORT(IsFullScreen, SystemService_IsFullScreen),
	    HLL_EXPORT(ChangeNormalScreen, SystemService_ChangeNormalScreen),
	    HLL_EXPORT(ChangeFullScreen, SystemService_ChangeFullScreen),
	    HLL_EXPORT(InitMainWindowPosAndSize, SystemService_InitMainWindowPosAndSize),
	    HLL_EXPORT(UpdateView, SystemService_UpdateView),
	    HLL_EXPORT(GetViewWidth, SystemService_GetViewWidth),
	    HLL_EXPORT(GetViewHeight, SystemService_GetViewHeight),
	    HLL_EXPORT(MoveMouseCursorPosImmediately, SystemService_MoveMouseCursorPosImmediately),
	    HLL_EXPORT(SetHideMouseCursorByGame, SystemService_SetHideMouseCursorByGame),
	    HLL_TODO_EXPORT(GetHideMouseCursorByGame, SystemService_GetHideMouseCursorByGame),
	    HLL_EXPORT(SetUsePower2Texture, SystemService_SetUsePower2Texture),
	    HLL_EXPORT(GetUsePower2Texture, SystemService_GetUsePower2Texture),
	    HLL_EXPORT(SetAntiAliasingMode, SystemService_SetAntiAliasingMode),
	    HLL_EXPORT(GetAntiAliasingMode, SystemService_GetAntiAliasingMode),
	    HLL_EXPORT(SetWindowSetting, SystemService_SetWindowSetting),
	    HLL_EXPORT(GetWindowSetting, SystemService_GetWindowSetting),
	    HLL_EXPORT(SetMouseCursorConfig, SystemService_SetMouseCursorConfig),
	    HLL_EXPORT(GetMouseCursorConfig, SystemService_GetMouseCursorConfig),
	    HLL_TODO_EXPORT(RunProgram, SystemService_RunProgram),
	    HLL_TODO_EXPORT(IsOpenedMutex, SystemService_IsOpenedMutex),
	    HLL_EXPORT(GetGameFolderPath, SystemService_GetGameFolderPath),
	    HLL_EXPORT(GetDate, get_date),
	    HLL_EXPORT(GetTime, SystemService_GetTime),
	    HLL_EXPORT(IsResetOnce, SystemService_IsResetOnce),
	    HLL_EXPORT(OpenPlayingManual, SystemService_OpenPlayingManual),
	    HLL_EXPORT(IsExistPlayingManual, SystemService_IsExistPlayingManual),
	    HLL_EXPORT(IsExistSystemMessage, SystemService_IsExistSystemMessage),
	    HLL_EXPORT(PopSystemMessage, SystemService_PopSystemMessage),
	    HLL_EXPORT(RestrainScreensaver, SystemService_RestrainScreensaver),
	    HLL_EXPORT(Debug_GetUseVideoMemorySize, SystemService_Debug_GetUseVideoMemorySize),
	    HLL_EXPORT(Rance0123456789, SystemService_Rance0123456789),
	    HLL_EXPORT(XXXXX01XXXXXXXX, SystemService_XXXXX01XXXXXXXX),
	    HLL_EXPORT(GetSystemBufferName, SystemService_GetSystemBufferName),
	    HLL_EXPORT(XXX, SystemService_XXX),
	    HLL_EXPORT(Test, SystemService_Test),
	    HLL_EXPORT(DRPKT, SystemService_DRPKT),
	    HLL_EXPORT(Rance96161988, SystemService_Rance96161988)
	);

static struct ain_hll_function *get_fun(int libno, const char *name)
{
	int fno = ain_get_library_function(ain, libno, name);
	return fno >= 0 ? &ain->libraries[libno].functions[fno] : NULL;
}

static void SystemService_PreLink(void)
{
	struct ain_hll_function *fun;
	int libno = ain_get_library(ain, "SystemService");
	assert(libno >= 0);

	fun = get_fun(libno, "IsResetOnce");
	if (fun && fun->nr_arguments == 1) {
		static_library_replace(&lib_SystemService, "IsResetOnce",
				SystemService_IsResetOnce_Drapeko);
	}
}
