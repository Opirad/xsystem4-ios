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

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "system4.h"
#include "system4/hashtable.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "cJSON.h"
#include "savedata.h"
#include "hll.h"

static struct string *save_path = NULL;
static cJSON *csd_json = NULL;

union csd_datum {
	void *p;
	intptr_t i;
	float f;
	struct string *s;
};

static struct hash_table *csd_table(void)
{
	static struct hash_table *table = NULL;
	if (!table) {
		table = ht_create(64);
	}
	return table;
}

static void csd_ensure_json(void)
{
	if (!csd_json)
		csd_json = cJSON_CreateObject();
}

static void csd_save(void)
{
	if (csd_json)
		save_json("CommonSystemData.json", csd_json);
}

static void csd_put_datum(struct string *name, union csd_datum datum)
{
	struct ht_slot *slot = ht_put(csd_table(), name->text, NULL);
	slot->value = datum.p;
}

static bool csd_get_datum(struct string *name, union csd_datum *out)
{
	return _ht_get(csd_table(), name->text, &out->p);
}

static void CommonSystemData_SetFullPathSaveFileName(struct string *filename)
{
	if (save_path)
		free_string(save_path);
	save_path = string_dup(filename);
}

static bool CommonSystemData_LoadAtStartup(void)
{
	cJSON *loaded = load_json("CommonSystemData.json");
	if (!loaded)
		return false;
	if (csd_json)
		cJSON_Delete(csd_json);
	csd_json = loaded;

	cJSON *item = NULL;
	cJSON_ArrayForEach(item, csd_json) {
		if (!item->string)
			continue;
		char *k_sjis = utf2sjis(item->string, 0);
		if (cJSON_IsBool(item)) {
			union csd_datum d = { .i = cJSON_IsTrue(item) ? 1 : 0 };
			struct ht_slot *slot = ht_put(csd_table(), k_sjis, NULL);
			slot->value = d.p;
		} else if (cJSON_IsNumber(item)) {
			cJSON *t = cJSON_GetObjectItemCaseSensitive(csd_json, item->string);
			(void)t;
			union csd_datum d;
			if (item->valuedouble == (double)item->valueint)
				d.i = (intptr_t)item->valueint;
			else
				d.f = (float)item->valuedouble;
			struct ht_slot *slot = ht_put(csd_table(), k_sjis, NULL);
			slot->value = d.p;
		} else if (cJSON_IsString(item) && item->valuestring) {
			char *v_sjis = utf2sjis(item->valuestring, 0);
			union csd_datum d = { .s = cstr_to_string(v_sjis) };
			free(v_sjis);
			struct ht_slot *slot = ht_put(csd_table(), k_sjis, NULL);
			slot->value = d.p;
		} else if (cJSON_IsObject(item)) {
			cJSON *tp = cJSON_GetObjectItem(item, "t");
			cJSON *vv = cJSON_GetObjectItem(item, "v");
			if (tp && vv && cJSON_IsString(tp)) {
				if (!strcmp(tp->valuestring, "f") && cJSON_IsNumber(vv)) {
					union csd_datum d = { .f = (float)vv->valuedouble };
					struct ht_slot *slot = ht_put(csd_table(), k_sjis, NULL);
					slot->value = d.p;
				} else if (!strcmp(tp->valuestring, "i") && cJSON_IsNumber(vv)) {
					union csd_datum d = { .i = (intptr_t)vv->valueint };
					struct ht_slot *slot = ht_put(csd_table(), k_sjis, NULL);
					slot->value = d.p;
				}
			}
		}
		free(k_sjis);
	}
	return true;
}

static bool CommonSystemData_SetDataInt(struct string *name, int value)
{
	csd_put_datum(name, (union csd_datum) { .i = value });
	csd_ensure_json();
	char *k_utf = sjis2utf(name->text, 0);
	cJSON_DeleteItemFromObject(csd_json, k_utf);
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddStringToObject(obj, "t", "i");
	cJSON_AddNumberToObject(obj, "v", value);
	cJSON_AddItemToObject(csd_json, k_utf, obj);
	free(k_utf);
	csd_save();
	return true;
}

static bool CommonSystemData_SetDataFloat(struct string *name, float value)
{
	csd_put_datum(name, (union csd_datum) { .f = value });
	csd_ensure_json();
	char *k_utf = sjis2utf(name->text, 0);
	cJSON_DeleteItemFromObject(csd_json, k_utf);
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddStringToObject(obj, "t", "f");
	cJSON_AddNumberToObject(obj, "v", value);
	cJSON_AddItemToObject(csd_json, k_utf, obj);
	free(k_utf);
	csd_save();
	return true;
}

static bool CommonSystemData_SetDataString(struct string *name, struct string *value)
{
	union csd_datum datum = { .s = string_dup(value) };
	struct ht_slot *slot = ht_put(csd_table(), name->text, NULL);
	if (slot->value)
		free_string(slot->value);
	slot->value = datum.p;
	csd_ensure_json();
	char *k_utf = sjis2utf(name->text, 0);
	char *v_utf = sjis2utf(value ? value->text : "", 0);
	cJSON_DeleteItemFromObject(csd_json, k_utf);
	cJSON_AddStringToObject(csd_json, k_utf, v_utf);
	free(k_utf);
	free(v_utf);
	csd_save();
	return true;
}

static bool CommonSystemData_SetDataBool(struct string *name, bool value)
{
	csd_put_datum(name, (union csd_datum) { .i = value });
	csd_ensure_json();
	char *k_utf = sjis2utf(name->text, 0);
	cJSON_DeleteItemFromObject(csd_json, k_utf);
	cJSON_AddBoolToObject(csd_json, k_utf, value);
	free(k_utf);
	csd_save();
	return true;
}

static bool CommonSystemData_GetDataInt(struct string *name, int *value)
{
	union csd_datum datum;
	if (csd_get_datum(name, &datum)) {
		*value = datum.i;
		return true;
	}
	return false;
}

static bool CommonSystemData_GetDataFloat(struct string *name, float *value)
{
	union csd_datum datum;
	if (csd_get_datum(name, &datum)) {
		*value = datum.f;
		return true;
	}
	return false;
}

static bool CommonSystemData_GetDataString(struct string *name, struct string **value)
{
	union csd_datum datum;
	if (csd_get_datum(name, &datum)) {
		if (*value)
			free_string(*value);
		*value = string_dup(datum.s);
		return true;
	}
	return false;
}

static bool CommonSystemData_GetDataBool(struct string *name, bool *value)
{
	union csd_datum datum;
	if (csd_get_datum(name, &datum)) {
		*value = datum.i;
		return true;
	}
	return false;
}

HLL_LIBRARY(CommonSystemData,
	    HLL_EXPORT(SetFullPathSaveFileName, CommonSystemData_SetFullPathSaveFileName),
	    HLL_EXPORT(LoadAtStartup, CommonSystemData_LoadAtStartup),
	    HLL_EXPORT(SetDataInt, CommonSystemData_SetDataInt),
	    HLL_EXPORT(SetDataFloat, CommonSystemData_SetDataFloat),
	    HLL_EXPORT(SetDataString, CommonSystemData_SetDataString),
	    HLL_EXPORT(SetDataBool, CommonSystemData_SetDataBool),
	    HLL_EXPORT(GetDataInt, CommonSystemData_GetDataInt),
	    HLL_EXPORT(GetDataFloat, CommonSystemData_GetDataFloat),
	    HLL_EXPORT(GetDataString, CommonSystemData_GetDataString),
	    HLL_EXPORT(GetDataBool, CommonSystemData_GetDataBool));
