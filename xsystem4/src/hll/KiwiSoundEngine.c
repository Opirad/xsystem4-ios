/* Copyright (C) 2021 Nunuhara Cabbage <nunuhara@haniwa.technology>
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

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "system4.h"
#include "system4/ain.h"
#include "system4/archive.h"
#include "system4/file.h"
#include "system4/hashtable.h"
#include "system4/string.h"

#include "vm.h"
#include "hll.h"
#include "asset_manager.h"
#include "audio.h"
#include "mixer.h"
#include "xsystem4.h"

HLL_QUIET_UNIMPLEMENTED( , void, KiwiSoundEngine, SetGlobalFocus, possibly_unused int nNum);

static bool kiwi_sound_prepare_from_file(int ch, struct string *filename)
{
	if (!filename)
		return false;
	char *path = unix_path(filename->text);
	bool r = wav_prepare_from_file(ch, path);
	free(path);
	return r;
}

static struct archive_data *kiwi_get_asset(const char *name, enum asset_type *type_out, int *id_out)
{
	if (!name || !*name)
		return NULL;
	static const enum asset_type search_order[] = { ASSET_SOUND, ASSET_VOICE, ASSET_BGM };
	for (unsigned i = 0; i < sizeof(search_order) / sizeof(*search_order); i++) {
		int id = -1;
		struct archive_data *dfile = asset_get_by_name(search_order[i], name, &id);
		if (dfile) {
			if (type_out)
				*type_out = search_order[i];
			if (id_out)
				*id_out = id;
			return dfile;
		}
	}
	return NULL;
}

static bool kiwi_asset_exists(const char *name)
{
	if (!name || !*name)
		return false;
	if (asset_exists_by_name(ASSET_SOUND, name, NULL)
			|| asset_exists_by_name(ASSET_VOICE, name, NULL)
			|| asset_exists_by_name(ASSET_BGM, name, NULL)) {
		return true;
	}
	char *path = unix_path(name);
	bool ok = file_exists(path);
	free(path);
	return ok;
}

struct kiwi_slot {
	int ext_id;
	int pool_ch;
	int group_num;
	bool prepared;
};

struct kiwi_se_slot {
	int se_id;
	int play_span;
	bool multi_play;
	int pool_ch;
};

static struct hash_table *kiwi_slots = NULL;
static struct hash_table *kiwi_se_slots = NULL;

static struct kiwi_slot *kiwi_find_slot(int id, bool create)
{
	if (!kiwi_slots)
		kiwi_slots = ht_create(64);
	struct ht_slot *s = ht_put_int(kiwi_slots, id, NULL);
	if (s->value || !create)
		return s->value;
	struct kiwi_slot *slot = xcalloc(1, sizeof(struct kiwi_slot));
	slot->ext_id = id;
	slot->pool_ch = -1;
	slot->group_num = 0;
	s->value = slot;
	return slot;
}

static void kiwi_free_slot(int id)
{
	if (!kiwi_slots)
		return;
	struct ht_slot *s = ht_put_int(kiwi_slots, id, NULL);
	struct kiwi_slot *slot = s->value;
	if (!slot)
		return;
	if (slot->pool_ch >= 0)
		bgm_unprepare(slot->pool_ch);
	free(slot);
	s->value = NULL;
}

static struct kiwi_se_slot *kiwi_find_se_slot(int se_id, bool create)
{
	if (!kiwi_se_slots)
		kiwi_se_slots = ht_create(32);
	struct ht_slot *s = ht_put_int(kiwi_se_slots, se_id, NULL);
	if (s->value || !create)
		return s->value;
	struct kiwi_se_slot *slot = xcalloc(1, sizeof(struct kiwi_se_slot));
	slot->se_id = se_id;
	slot->pool_ch = -1;
	slot->multi_play = false;
	s->value = slot;
	return slot;
}

static int KiwiSoundEngine_GetFreeID(int min_id, int max_id)
{
	if (max_id < min_id)
		return -1;
	for (int id = min_id; id <= max_id; id++) {
		if (!kiwi_find_slot(id, false))
			return id;
	}
	return -1;
}

static bool KiwiSoundEngine_IsExistID(int id)
{
	return kiwi_find_slot(id, false) != NULL;
}

static int KiwiSoundEngine_GetFreeSeID(int min_id, int max_id)
{
	if (max_id < min_id)
		return -1;
	for (int id = min_id; id <= max_id; id++) {
		if (!kiwi_find_se_slot(id, false))
			return id;
	}
	return -1;
}

static bool KiwiSoundEngine_IsExistSeID(int se_id)
{
	return kiwi_find_se_slot(se_id, false) != NULL;
}

static bool KiwiSoundEngine_SetSeParam(int se_id, int play_span, bool multi_play)
{
	struct kiwi_se_slot *se = kiwi_find_se_slot(se_id, true);
	se->play_span = play_span;
	se->multi_play = multi_play;
	return true;
}

static bool KiwiSoundEngine_PlaySe(int se_id, struct string *sound_name)
{
	if (!sound_name || !sound_name->text[0])
		return false;
	struct kiwi_se_slot *se = kiwi_find_se_slot(se_id, true);
	if (se->pool_ch >= 0) {
		wav_unprepare(se->pool_ch);
		se->pool_ch = -1;
	}

	int ch = wav_get_unused_channel();
	enum asset_type atype = ASSET_SOUND;
	struct archive_data *dfile = kiwi_get_asset(sound_name->text, &atype, NULL);
	bool prepared = false;
	if (dfile) {
		prepared = wav_prepare_from_archive_data(ch, AUDIO_NO_METADATA, dfile);
	} else {
		char *path = unix_path(sound_name->text);
		prepared = wav_prepare_from_file(ch, path);
		free(path);
	}
	if (!prepared || !wav_play(ch)) {
		if (prepared)
			wav_unprepare(ch);
		return false;
	}
	se->pool_ch = ch;
	return true;
}

static bool KiwiSoundEngine_StopSe(int se_id)
{
	struct kiwi_se_slot *se = kiwi_find_se_slot(se_id, false);
	if (!se || se->pool_ch < 0)
		return false;
	wav_stop(se->pool_ch);
	wav_unprepare(se->pool_ch);
	se->pool_ch = -1;
	return true;
}

static bool KiwiSoundEngine_IsPlaySe(int se_id)
{
	struct kiwi_se_slot *se = kiwi_find_se_slot(se_id, false);
	if (!se || se->pool_ch < 0)
		return false;
	if (!wav_is_playing(se->pool_ch)) {
		wav_unprepare(se->pool_ch);
		se->pool_ch = -1;
		return false;
	}
	return true;
}

static bool KiwiSoundEngine_Prepare(int id, struct string *sound_name, possibly_unused bool streaming)
{
	if (!sound_name || !sound_name->text[0])
		return false;
	struct kiwi_slot *slot = kiwi_find_slot(id, true);
	if (slot->pool_ch >= 0) {
		bgm_unprepare(slot->pool_ch);
		slot->pool_ch = -1;
	}

	int ch = bgm_get_unused_channel();
	enum asset_type atype = ASSET_SOUND;
	int data_id = -1;
	struct archive_data *dfile = kiwi_get_asset(sound_name->text, &atype, &data_id);
	bool ok = false;
	if (dfile) {
		ok = bgm_prepare_from_archive_data(ch, AUDIO_NO_METADATA, dfile);
	} else {
		char *path = unix_path(sound_name->text);
		ok = bgm_prepare_from_file(ch, path);
		free(path);
	}
	if (!ok) {
		WARNING("KiwiSoundEngine.Prepare failed for '%s'", display_sjis0(sound_name->text));
		slot->prepared = false;
		return false;
	}
	slot->pool_ch = ch;
	slot->group_num = (atype == ASSET_VOICE) ? 2 : 0;
	slot->prepared = true;
	return true;
}

static bool KiwiSoundEngine_Unprepare(int id)
{
	kiwi_free_slot(id);
	return true;
}

static bool KiwiSoundEngine_Play(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_play(slot->pool_ch);
}

static bool KiwiSoundEngine_Stop(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_stop(slot->pool_ch);
}

static bool KiwiSoundEngine_IsPlay(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return bgm_is_playing(slot->pool_ch);
}

static bool KiwiSoundEngine_SetLoopCount(int id, int count)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_set_loop_count(slot->pool_ch, count);
}

static int KiwiSoundEngine_GetLoopCount(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return 0;
	return bgm_get_loop_count(slot->pool_ch);
}

static bool KiwiSoundEngine_Pause(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_pause(slot->pool_ch);
}

static bool KiwiSoundEngine_Restart(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_restart(slot->pool_ch);
}

static bool KiwiSoundEngine_IsPause(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return bgm_is_paused(slot->pool_ch);
}

static bool KiwiSoundEngine_Fade(int id, int time, float f_volume, bool stop, possibly_unused int fade_type)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	int vol = (f_volume <= 1.0f) ? (int)lroundf(f_volume * 100.0f) : (int)lroundf(f_volume);
	if (vol < 0) vol = 0;
	if (vol > 100) vol = 100;
	return !!bgm_fade(slot->pool_ch, time, vol, stop);
}

static bool KiwiSoundEngine_StopFade(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_stop_fade(slot->pool_ch);
}

static bool KiwiSoundEngine_IsFade(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return bgm_is_fading(slot->pool_ch);
}

static bool KiwiSoundEngine_Seek(int id, int millisec)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return false;
	return !!bgm_seek(slot->pool_ch, millisec);
}

static int KiwiSoundEngine_GetPos(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return 0;
	return bgm_get_pos(slot->pool_ch);
}

static int KiwiSoundEngine_GetLength(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	if (!slot || slot->pool_ch < 0)
		return 0;
	return bgm_get_length(slot->pool_ch);
}

static int KiwiSoundEngine_GetGroupNum(int id)
{
	struct kiwi_slot *slot = kiwi_find_slot(id, false);
	return slot ? slot->group_num : 0;
}

static bool KiwiSoundEngine_IsExistFile(struct string *sound_name)
{
	return sound_name ? kiwi_asset_exists(sound_name->text) : false;
}

static int KiwiSoundEngine_GetLengthFromFile(struct string *sound_name)
{
	if (!sound_name || !sound_name->text[0])
		return 0;
	int ch = bgm_get_unused_channel();
	struct archive_data *dfile = kiwi_get_asset(sound_name->text, NULL, NULL);
	bool ok = false;
	if (dfile) {
		ok = bgm_prepare_from_archive_data(ch, AUDIO_NO_METADATA, dfile);
	} else {
		char *path = unix_path(sound_name->text);
		ok = bgm_prepare_from_file(ch, path);
		free(path);
	}
	if (!ok)
		return 0;
	int len = bgm_get_time_length(ch);
	bgm_unprepare(ch);
	return len;
}

static int KiwiSoundEngine_GetGroupNumFromFile(struct string *sound_name)
{
	if (!sound_name || !sound_name->text[0])
		return 0;
	if (asset_exists_by_name(ASSET_VOICE, sound_name->text, NULL))
		return 2;
	return 1;
}

static float KiwiSoundEngine_GetGroupVolume(int group_num)
{
	int vol = 100;
	if (!mixer_get_volume(group_num, &vol))
		return 1.0f;
	return (float)vol / 100.0f;
}

static int KiwiSoundEngine_MillisecondsToSamples(int millisec, int samples_per_sec)
{
	return (int)(((int64_t)millisec * samples_per_sec) / 1000);
}

static int KiwiSoundEngine_GetSoundFileName(int num, struct string **file_name)
{
	struct archive_data *dfile = asset_get(ASSET_SOUND, num);
	if (!dfile)
		dfile = asset_get(ASSET_BGM, num);
	if (!dfile)
		dfile = asset_get(ASSET_VOICE, num);
	if (!dfile)
		return 0;
	if (*file_name)
		free_string(*file_name);
	*file_name = dfile->name ? cstr_to_string(dfile->name) : make_string("", 0);
	archive_free_data(dfile);
	return 1;
}

static int KiwiSoundEngine_GetMasterGroup(void)
{
	return 0;
}

static int KiwiSoundEngine_GetBGMGroup(void)
{
	return 0;
}

static int KiwiSoundEngine_GetSEGroup(void)
{
	return 0;
}

static int KiwiSoundEngine_GetVoiceGroup(void)
{
	return 0;
}

static int KiwiSoundEngine_GetGimicSEGroup(void)
{
	return 0;
}

static int KiwiSoundEngine_GetBackVoiceGroup(void)
{
	return 0;
}

static bool rance9_bgm_exists(int num)
{
	char name[16];
	snprintf(name, sizeof(name), "%05d", num);
	return asset_exists_by_name(ASSET_BGM, name, NULL);
}

static int rance9_bgm_prepare(int ch, int num)
{
	char name[16];
	snprintf(name, sizeof(name), "%05d", num);
	struct archive_data *dfile = asset_get_by_name(ASSET_BGM, name, NULL);
	if (!dfile)
		return 0;
	return bgm_prepare_from_archive_data(ch, num, dfile);
}

static bool rance9_wav_exists(int num)
{
	char name[16];
	snprintf(name, sizeof(name), "%05d", num);
	return asset_exists_by_name(ASSET_SOUND, name, NULL);
}

static int rance9_wav_prepare(int ch, int num)
{
	char name[16];
	snprintf(name, sizeof(name), "%05d", num);
	struct archive_data *dfile = asset_get_by_name(ASSET_SOUND, name, NULL);
	if (!dfile)
		return 0;
	return wav_prepare_from_archive_data(ch, num, dfile);
}

static void KiwiSoundEngine_PreLink(void);

HLL_LIBRARY(KiwiSoundEngine,
	    HLL_EXPORT(_PreLink, KiwiSoundEngine_PreLink),
	    HLL_EXPORT(SetGlobalFocus, KiwiSoundEngine_SetGlobalFocus),
	    HLL_EXPORT(Music_IsExist, bgm_exists),
	    HLL_EXPORT(Music_Prepare, bgm_prepare),
	    HLL_EXPORT(Music_Unprepare, bgm_unprepare),
	    HLL_EXPORT(Music_Play, bgm_play),
	    HLL_EXPORT(Music_Stop, bgm_stop),
	    HLL_EXPORT(Music_IsPlay, bgm_is_playing),
	    HLL_EXPORT(Music_SetLoopCount, bgm_set_loop_count),
	    HLL_EXPORT(Music_GetLoopCount, bgm_get_loop_count),
	    HLL_EXPORT(Music_SetLoopStartPos, bgm_set_loop_start_pos),
	    HLL_EXPORT(Music_SetLoopEndPos, bgm_set_loop_end_pos),
	    HLL_EXPORT(Music_Fade, bgm_fade),
	    HLL_EXPORT(Music_StopFade, bgm_stop_fade),
	    HLL_EXPORT(Music_IsFade, bgm_is_fading),
	    HLL_EXPORT(Music_Pause, bgm_pause),
	    HLL_EXPORT(Music_Restart, bgm_restart),
	    HLL_EXPORT(Music_IsPause, bgm_is_paused),
	    HLL_EXPORT(Music_GetPos, bgm_get_pos),
	    HLL_EXPORT(Music_GetLength, bgm_get_length),
	    HLL_EXPORT(Music_GetSamplePos, bgm_get_sample_pos),
	    HLL_EXPORT(Music_GetSampleLength, bgm_get_sample_length),
	    HLL_EXPORT(Music_Seek, bgm_seek),
	    //HLL_EXPORT(Music_MillisecondsToSamples, KiwiSoundEngine_Music_MillisecondsToSamples),
	    //HLL_EXPORT(Music_GetFormat, KiwiSoundEngine_Music_GetFormat),
	    HLL_EXPORT(Sound_IsExist, wav_exists),
	    HLL_EXPORT(Sound_Prepare, wav_prepare),
	    HLL_EXPORT(Sound_Unprepare, wav_unprepare),
	    HLL_EXPORT(Sound_Play, wav_play),
	    HLL_EXPORT(Sound_Stop, wav_stop),
	    HLL_EXPORT(Sound_IsPlay, wav_is_playing),
	    HLL_EXPORT(Sound_Fade, wav_fade),
	    HLL_EXPORT(Sound_StopFade, wav_stop_fade),
	    HLL_EXPORT(Sound_IsFade, wav_is_fading),
	    HLL_EXPORT(Sound_GetTimeLength, wav_get_time_length),
	    HLL_EXPORT(Sound_GetGroupNum, wav_get_group_num),
	    HLL_EXPORT(Sound_GetGroupNumFromDataNum, wav_get_group_num_from_data_num),
	    HLL_EXPORT(Sound_PrepareFromFile, kiwi_sound_prepare_from_file),
	    HLL_EXPORT(Sound_GetDataLength, wav_get_data_length),
	    HLL_EXPORT(GetMasterGroup, KiwiSoundEngine_GetMasterGroup),
	    HLL_EXPORT(GetBGMGroup, KiwiSoundEngine_GetBGMGroup),
	    HLL_EXPORT(GetSEGroup, KiwiSoundEngine_GetSEGroup),
	    HLL_EXPORT(GetVoiceGroup, KiwiSoundEngine_GetVoiceGroup),
	    HLL_EXPORT(GetGimicSEGroup, KiwiSoundEngine_GetGimicSEGroup),
	    HLL_EXPORT(GetBackVoiceGroup, KiwiSoundEngine_GetBackVoiceGroup),
	    HLL_EXPORT(GetFreeSeID, KiwiSoundEngine_GetFreeSeID),
	    HLL_EXPORT(IsExistSeID, KiwiSoundEngine_IsExistSeID),
	    HLL_EXPORT(SetSeParam, KiwiSoundEngine_SetSeParam),
	    HLL_EXPORT(PlaySe, KiwiSoundEngine_PlaySe),
	    HLL_EXPORT(StopSe, KiwiSoundEngine_StopSe),
	    HLL_EXPORT(IsPlaySe, KiwiSoundEngine_IsPlaySe),
	    HLL_EXPORT(GetFreeID, KiwiSoundEngine_GetFreeID),
	    HLL_EXPORT(IsExistID, KiwiSoundEngine_IsExistID),
	    HLL_EXPORT(Prepare, KiwiSoundEngine_Prepare),
	    HLL_EXPORT(Unprepare, KiwiSoundEngine_Unprepare),
	    HLL_EXPORT(Play, KiwiSoundEngine_Play),
	    HLL_EXPORT(Stop, KiwiSoundEngine_Stop),
	    HLL_EXPORT(IsPlay, KiwiSoundEngine_IsPlay),
	    HLL_EXPORT(SetLoopCount, KiwiSoundEngine_SetLoopCount),
	    HLL_EXPORT(GetLoopCount, KiwiSoundEngine_GetLoopCount),
	    HLL_EXPORT(Pause, KiwiSoundEngine_Pause),
	    HLL_EXPORT(Restart, KiwiSoundEngine_Restart),
	    HLL_EXPORT(IsPause, KiwiSoundEngine_IsPause),
	    HLL_EXPORT(Fade, KiwiSoundEngine_Fade),
	    HLL_EXPORT(StopFade, KiwiSoundEngine_StopFade),
	    HLL_EXPORT(IsFade, KiwiSoundEngine_IsFade),
	    HLL_EXPORT(Seek, KiwiSoundEngine_Seek),
	    HLL_EXPORT(GetPos, KiwiSoundEngine_GetPos),
	    HLL_EXPORT(GetLength, KiwiSoundEngine_GetLength),
	    HLL_EXPORT(GetGroupNum, KiwiSoundEngine_GetGroupNum),
	    HLL_EXPORT(IsExistFile, KiwiSoundEngine_IsExistFile),
	    HLL_EXPORT(GetLengthFromFile, KiwiSoundEngine_GetLengthFromFile),
	    HLL_EXPORT(GetGroupNumFromFile, KiwiSoundEngine_GetGroupNumFromFile),
	    HLL_EXPORT(GetGroupVolume, KiwiSoundEngine_GetGroupVolume),
	    HLL_EXPORT(MillisecondsToSamples, KiwiSoundEngine_MillisecondsToSamples),
	    HLL_EXPORT(GetSoundFileName, KiwiSoundEngine_GetSoundFileName)
	);

static void KiwiSoundEngine_PreLink(void)
{
	int libno = ain_get_library(ain, "KiwiSoundEngine");
	if (libno < 0)
		return;
	if (ain_get_library_function(ain, libno, "Sound_Seek") >= 0) {
		static_library_replace(&lib_KiwiSoundEngine, "Music_IsExist", rance9_bgm_exists);
		static_library_replace(&lib_KiwiSoundEngine, "Music_Prepare", rance9_bgm_prepare);
		static_library_replace(&lib_KiwiSoundEngine, "Sound_IsExist", rance9_wav_exists);
		static_library_replace(&lib_KiwiSoundEngine, "Sound_Prepare", rance9_wav_prepare);
	}
}
