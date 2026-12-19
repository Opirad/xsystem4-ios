/* Copyright (C) 2026 xsystem4-android contributors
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
#include <string.h>

#include "system4.h"
#include "system4/archive.h"
#include "system4/ex.h"
#include "system4/hashtable.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "asset_manager.h"
#include "parts.h"
#include "parts_internal.h"
#include "vm/page.h"
#include "xsystem4.h"

struct pe_act_part {
	char *name;
	int parts_no;
};

struct pe_act_intent_dest {
	char *key;
	char *dest;
};

struct pe_act_intent_data {
	char *key;
	int type;
};

struct pe_activity {
	char *name;
	struct pe_act_part *parts;
	size_t nr_parts;
	size_t cap_parts;
	int *end_keys;
	size_t nr_end_keys;
	char **close_parts;
	size_t nr_close_parts;
	struct pe_act_intent_data *intents;
	size_t nr_intents;
	struct pe_act_intent_dest *intent_dests;
	size_t nr_intent_dests;
	struct pe_activity *next;
};

struct pe_ui_state {
	int parts_no;
	int type; // 0=button, 1=checkbox, 2=vscroll, 3=hscroll
	bool checked;
	bool initialized;
	bool enabled;
	char *cg_base; // SJIS base CG name for button/checkbox
	int v_total, v_view, v_pos, v_move;
	float v_rate;
	int h_total, h_view, h_pos, h_move;
	float h_rate;
	int sb_w, sb_h;
	bool sb_drawn;
	float sb_drawn_rate;
};

static struct pe_activity *activities = NULL;
static struct hash_table *ui_states = NULL;

static void update_scrollbar_visual(struct pe_ui_state *st)
{
	if (!st || st->sb_w <= 0 || st->sb_h <= 0)
		return;
	float rate = (st->type == 2) ? st->v_rate : st->h_rate;
	if (rate < 0.0f) rate = 0.0f;
	if (rate > 1.0f) rate = 1.0f;
	if (st->sb_drawn && fabsf(st->sb_drawn_rate - rate) < 0.001f)
		return;
	st->sb_drawn = true;
	st->sb_drawn_rate = rate;

	int bw = st->sb_w;
	int bh = st->sb_h;
	PE_ClearPartsConstructionProcess(st->parts_no, 1);
	PE_AddCreateToPartsConstructionProcess(st->parts_no, bw, bh, 1);
	if (st->type == 3) {
		int ty = max(0, (bh - 8) / 2);
		PE_AddFillWithAlphaToPartsConstructionProcess(st->parts_no, 0, ty, bw, min(8, bh), 80, 60, 60, 140, 1);
		PE_AddDrawRectToPartsConstructionProcess(st->parts_no, 0, ty, bw, min(8, bh), 180, 150, 140, 1);
		int tw = min(bw, max(14, bh));
		int th = max(8, bh);
		int tx = (int)lroundf(rate * max(0, bw - tw));
		PE_AddFillWithAlphaToPartsConstructionProcess(st->parts_no, tx, 0, tw, th, 235, 195, 45, 255, 1);
		PE_AddDrawRectToPartsConstructionProcess(st->parts_no, tx, 0, tw, th, 120, 80, 20, 1);
	} else {
		int tx = max(0, (bw - 8) / 2);
		PE_AddFillWithAlphaToPartsConstructionProcess(st->parts_no, tx, 0, min(8, bw), bh, 80, 60, 60, 140, 1);
		PE_AddDrawRectToPartsConstructionProcess(st->parts_no, tx, 0, min(8, bw), bh, 180, 150, 140, 1);
		int tw = max(8, bw);
		int th = min(bh, max(14, bw));
		int ty = (int)lroundf(rate * max(0, bh - th));
		PE_AddFillWithAlphaToPartsConstructionProcess(st->parts_no, 0, ty, tw, th, 235, 195, 45, 255, 1);
		PE_AddDrawRectToPartsConstructionProcess(st->parts_no, 0, ty, tw, th, 120, 80, 20, 1);
	}
	PE_BuildPartsConstructionProcess(st->parts_no, 1);
}

static struct pe_ui_state *get_ui_state(int parts_no, bool create)
{
	if (!ui_states) {
		if (!create)
			return NULL;
		ui_states = ht_create(256);
	}
	struct ht_slot *slot = ht_put_int(ui_states, parts_no, NULL);
	if (slot->value)
		return slot->value;
	if (!create)
		return NULL;
	struct pe_ui_state *st = xcalloc(1, sizeof(struct pe_ui_state));
	st->parts_no = parts_no;
	st->enabled = true;
	st->v_move = 1;
	st->h_move = 1;
	slot->value = st;
	return st;
}

void PE_activity_reset_all(void)
{
	while (activities) {
		struct pe_activity *act = activities;
		activities = act->next;
		for (size_t i = 0; i < act->nr_parts; i++)
			free(act->parts[i].name);
		free(act->parts);
		free(act->end_keys);
		for (size_t i = 0; i < act->nr_close_parts; i++)
			free(act->close_parts[i]);
		free(act->close_parts);
		for (size_t i = 0; i < act->nr_intents; i++)
			free(act->intents[i].key);
		free(act->intents);
		for (size_t i = 0; i < act->nr_intent_dests; i++) {
			free(act->intent_dests[i].key);
			free(act->intent_dests[i].dest);
		}
		free(act->intent_dests);
		free(act->name);
		free(act);
	}
	if (ui_states) {
		// Values are small; ht_free_int not needed if we clear on reset
		// Leak-free cleanup via ht_foreach_value would be nice; keep simple:
		ht_free(ui_states);
		ui_states = NULL;
	}
}

static struct pe_activity *find_activity(const char *name)
{
	if (!name)
		return NULL;
	for (struct pe_activity *a = activities; a; a = a->next) {
		if (!strcmp(a->name, name))
			return a;
	}
	return NULL;
}

static struct pe_activity *create_activity(const char *name)
{
	struct pe_activity *a = find_activity(name);
	if (a)
		return a;
	a = xcalloc(1, sizeof(struct pe_activity));
	a->name = xstrdup(name ? name : "");
	a->next = activities;
	activities = a;
	return a;
}

static bool valid_utf8(const char *s)
{
	const unsigned char *p = (const unsigned char *)s;
	while (*p) {
		int n;
		if (*p < 0x80) {
			p++;
			continue;
		} else if ((*p & 0xE0) == 0xC0) {
			n = 2;
		} else if ((*p & 0xF0) == 0xE0) {
			n = 3;
		} else if ((*p & 0xF8) == 0xF0) {
			n = 4;
		} else {
			return false;
		}
		for (int i = 1; i < n; i++) {
			if ((p[i] & 0xC0) != 0x80)
				return false;
		}
		p += n;
	}
	return true;
}

static char *normalize_part_name(const char *name)
{
	if (!name)
		return NULL;
	if (valid_utf8(name))
		return xstrdup(name);
	return sjis2utf(name, 0);
}

static void activity_add_part(struct pe_activity *a, const char *name, int parts_no)
{
	if (!a || !name)
		return;
	char *utf = normalize_part_name(name);
	if (!utf)
		return;
	for (size_t i = 0; i < a->nr_parts; i++) {
		if (!strcmp(a->parts[i].name, utf)) {
			a->parts[i].parts_no = parts_no;
			free(utf);
			return;
		}
	}
	if (a->nr_parts >= a->cap_parts) {
		a->cap_parts = a->cap_parts ? a->cap_parts * 2 : 32;
		a->parts = xrealloc_array(a->parts, a->nr_parts, a->cap_parts, sizeof(struct pe_act_part));
	}
	a->parts[a->nr_parts].name = utf;
	a->parts[a->nr_parts].parts_no = parts_no;
	a->nr_parts++;
}

static void activity_add_close_part_utf(struct pe_activity *a, const char *utf)
{
	if (!a || !utf || !*utf)
		return;
	for (size_t i = 0; i < a->nr_close_parts; i++) {
		if (!strcmp(a->close_parts[i], utf))
			return;
	}
	a->close_parts = xrealloc_array(a->close_parts, a->nr_close_parts, a->nr_close_parts + 1, sizeof(char *));
	a->close_parts[a->nr_close_parts++] = xstrdup(utf);
}

static void activity_set_intent_type_utf(struct pe_activity *a, const char *key_utf, int type)
{
	if (!a || !key_utf || !*key_utf)
		return;
	for (size_t i = 0; i < a->nr_intents; i++) {
		if (!strcmp(a->intents[i].key, key_utf)) {
			a->intents[i].type = type;
			return;
		}
	}
	a->intents = xrealloc_array(a->intents, a->nr_intents, a->nr_intents + 1, sizeof(struct pe_act_intent_data));
	a->intents[a->nr_intents].key = xstrdup(key_utf);
	a->intents[a->nr_intents].type = type;
	a->nr_intents++;
}

static void activity_add_intent_dest_utf(struct pe_activity *a, const char *key_utf, const char *dest_utf)
{
	if (!a || !key_utf || !*key_utf || !dest_utf || !*dest_utf)
		return;
	a->intent_dests = xrealloc_array(a->intent_dests, a->nr_intent_dests, a->nr_intent_dests + 1, sizeof(struct pe_act_intent_dest));
	a->intent_dests[a->nr_intent_dests].key = xstrdup(key_utf);
	a->intent_dests[a->nr_intent_dests].dest = xstrdup(dest_utf);
	a->nr_intent_dests++;
}

static int activity_find_part(struct pe_activity *a, const char *name)
{
	if (!a || !name)
		return -1;
	char *utf = normalize_part_name(name);
	if (!utf)
		return -1;
	for (size_t i = 0; i < a->nr_parts; i++) {
		if (!strcmp(a->parts[i].name, utf)) {
			free(utf);
			return a->parts[i].parts_no;
		}
	}
	free(utf);
	return -1;
}

static struct archive_data *open_pact_file(const char *file_name)
{
	if (!file_name || !*file_name)
		return NULL;
	struct archive_data *d = asset_get_by_name(ASSET_PACT, file_name, NULL);
	if (d)
		return d;
	size_t len = strlen(file_name);
	char *with_ext = xmalloc(len + 8);
	snprintf(with_ext, len + 8, "%s.pactex", file_name);
	d = asset_get_by_name(ASSET_PACT, with_ext, NULL);
	free(with_ext);
	return d;
}

bool PE_IsExistActivityFile(struct string *file_name)
{
	if (!file_name)
		return false;
	if (asset_exists_by_name(ASSET_PACT, file_name->text, NULL))
		return true;
	size_t len = strlen(file_name->text);
	char *with_ext = xmalloc(len + 8);
	snprintf(with_ext, len + 8, "%s.pactex", file_name->text);
	bool ok = asset_exists_by_name(ASSET_PACT, with_ext, NULL);
	free(with_ext);
	return ok;
}

// --- EX Tree Helpers ---
static void trim_trailing_spaces(char *s)
{
	if (!s)
		return;
	size_t len = strlen(s);
	while (len > 0) {
		unsigned char c = (unsigned char)s[len - 1];
		if (c <= 0x20) {
			s[--len] = '\0';
		} else if (len >= 3 && (unsigned char)s[len - 3] == 0xE3 &&
				(unsigned char)s[len - 2] == 0x80 && (unsigned char)s[len - 1] == 0x80) {
			len -= 3;
			s[len] = '\0';
		} else if (len >= 2 && (unsigned char)s[len - 2] == 0xC2 && (unsigned char)s[len - 1] == 0xA0) {
			len -= 2;
			s[len] = '\0';
		} else {
			break;
		}
	}
}

static struct ex_tree *tree_child(struct ex_tree *t, const char *name)
{
	if (!t || t->is_leaf)
		return NULL;
	char *want = normalize_part_name(name);
	if (!want)
		return NULL;
	trim_trailing_spaces(want);
	for (uint32_t i = 0; i < t->nr_children; i++) {
		if (!t->children[i].name)
			continue;
		char *have = normalize_part_name(t->children[i].name->text);
		trim_trailing_spaces(have);
		if (have && !strcmp(have, want)) {
			free(have);
			free(want);
			return &t->children[i];
		}
		free(have);
	}
	free(want);
	return NULL;
}

static int tree_int(struct ex_tree *t, const char *name, int def)
{
	struct ex_tree *c = tree_child(t, name);
	if (!c || !c->is_leaf)
		return def;
	if (c->leaf.value.type == EX_INT)
		return c->leaf.value.i;
	if (c->leaf.value.type == EX_FLOAT)
		return (int)c->leaf.value.f;
	return def;
}

static float tree_float(struct ex_tree *t, const char *name, float def)
{
	struct ex_tree *c = tree_child(t, name);
	if (!c || !c->is_leaf)
		return def;
	if (c->leaf.value.type == EX_FLOAT)
		return c->leaf.value.f;
	if (c->leaf.value.type == EX_INT)
		return (float)c->leaf.value.i;
	return def;
}

static struct string *tree_str(struct ex_tree *t, const char *name)
{
	struct ex_tree *c = tree_child(t, name);
	if (!c || !c->is_leaf || c->leaf.value.type != EX_STRING)
		return NULL;
	return c->leaf.value.s;
}

static struct ex_list *tree_list(struct ex_tree *t, const char *name)
{
	struct ex_tree *c = tree_child(t, name);
	if (!c || !c->is_leaf || c->leaf.value.type != EX_LIST)
		return NULL;
	return c->leaf.value.list;
}

static int list_int(struct ex_list *l, unsigned idx, int def)
{
	if (!l || idx >= l->nr_items)
		return def;
	if (l->items[idx].value.type == EX_INT)
		return l->items[idx].value.i;
	if (l->items[idx].value.type == EX_FLOAT)
		return (int)l->items[idx].value.f;
	return def;
}

static float list_float(struct ex_list *l, unsigned idx, float def)
{
	if (!l || idx >= l->nr_items)
		return def;
	if (l->items[idx].value.type == EX_FLOAT)
		return l->items[idx].value.f;
	if (l->items[idx].value.type == EX_INT)
		return (float)l->items[idx].value.i;
	return def;
}

static void apply_text_font(int parts_no, struct ex_tree *t, int state)
{
	struct ex_tree *deco = tree_child(t, "テキスト装飾");
	struct ex_tree *src = deco ? deco : t;
	int font_type = tree_int(src, "フォントタイプ", tree_int(t, "フォントタイプ", 0));
	int font_size = tree_int(src, "フォントサイズ", tree_int(t, "フォントサイズ", 16));
	float bold_w = tree_float(src, "フォント太さ", tree_float(t, "フォント太さ", 0.0f));
	float edge_w = tree_float(src, "フォント縁取り", tree_float(t, "フォント縁取り", 0.0f));
	int char_sp = tree_child(src, "字間隔") ? tree_int(src, "字間隔", 0)
			: (tree_child(src, "文字間隔") ? tree_int(src, "文字間隔", 0)
			: (tree_child(t, "字間隔") ? tree_int(t, "字間隔", 0) : tree_int(t, "文字間隔", 0)));
	int line_sp = tree_int(src, "行間隔", tree_int(t, "行間隔", 0));

	PE_SetPartsFontType(parts_no, font_type, state);
	PE_SetPartsFontSize(parts_no, font_size, state);
	PE_SetPartsFontBoldWeight(parts_no, bold_w, state);
	PE_SetPartsFontEdgeWeight(parts_no, edge_w, state);
	PE_SetTextCharSpace(parts_no, char_sp, state);
	PE_SetTextLineSpace(parts_no, line_sp, state);

	struct ex_list *fc = tree_list(src, "フォント色");
	if (!fc)
		fc = tree_list(t, "フォント色");
	if (fc && fc->nr_items >= 3) {
		PE_SetPartsFontColor(parts_no, list_int(fc, 0, 255), list_int(fc, 1, 255), list_int(fc, 2, 255), state);
	}
	struct ex_list *ec = tree_list(src, "フォント縁取り色");
	if (!ec)
		ec = tree_list(t, "フォント縁取り色");
	if (ec && ec->nr_items >= 3) {
		PE_SetPartsFontEdgeColor(parts_no, list_int(ec, 0, 0), list_int(ec, 1, 0), list_int(ec, 2, 0), state);
	}
}

static struct string *make_sjis_suffix(const char *base_sjis, const char *utf8_suffix)
{
	char *suf_sjis = utf2sjis(utf8_suffix, 0);
	if (!suf_sjis)
		return NULL;
	size_t b_len = strlen(base_sjis);
	size_t s_len = strlen(suf_sjis);
	char *buf = xmalloc(b_len + s_len + 1);
	memcpy(buf, base_sjis, b_len);
	memcpy(buf + b_len, suf_sjis, s_len + 1);
	struct string *out = make_string(buf, b_len + s_len);
	free(buf);
	free(suf_sjis);
	return out;
}

static bool try_set_cg_with_suffix(int parts_no, const char *base_sjis, const char *utf8_suffix, int state)
{
	struct string *cand = make_sjis_suffix(base_sjis, utf8_suffix);
	if (!cand)
		return false;
	bool ok = asset_exists_by_name(ASSET_CG, cand->text, NULL) && PE_SetPartsCG(parts_no, cand, 0, state);
	free_string(cand);
	return ok;
}

static void apply_button_or_checkbox_cgs(int parts_no, const char *base_sjis, bool is_checkbox, bool checked)
{
	if (!base_sjis || !*base_sjis)
		return;
	if (asset_exists_by_name(ASSET_CG, base_sjis, NULL)) {
		struct string *s = make_string(base_sjis, strlen(base_sjis));
		PE_SetPartsCG(parts_no, s, 0, 1);
		free_string(s);
		return;
	}
	static const char *const state_sufs[3] = { "／通常", "／オン", "／ダウン" };
	static const char *const chk_sufs[3] = { "／チェック／通常", "／チェック／オン", "／チェック／ダウン" };
	for (int st = 1; st <= 3; st++) {
		if (is_checkbox && checked && try_set_cg_with_suffix(parts_no, base_sjis, chk_sufs[st - 1], st))
			continue;
		if (!try_set_cg_with_suffix(parts_no, base_sjis, state_sufs[st - 1], st) && st > 1) {
			try_set_cg_with_suffix(parts_no, base_sjis, is_checkbox && checked ? chk_sufs[0] : state_sufs[0], st);
		}
	}
}

static struct string *to_sjis_str(struct string *s)
{
	if (!s || !s->size)
		return NULL;
	char *sjis = utf2sjis(s->text, s->size);
	if (!sjis)
		return string_dup(s);
	struct string *out = make_string(sjis, strlen(sjis));
	free(sjis);
	return out;
}

static void apply_state_info(int parts_no, struct ex_tree *st, int state)
{
	if (!st || st->is_leaf)
		return;
	int ptype = tree_int(st, "パーツタイプ", -1);
	switch (ptype) {
	case 11: { // CG
		struct string *cg = tree_str(st, "ＣＧ名");
		int deform = tree_int(st, "変形", 0);
		if (cg && cg->size > 0) {
			struct string *sjis = to_sjis_str(cg);
			PE_SetPartsCG(parts_no, sjis, deform, state);
			free_string(sjis);
		}
		struct ex_list *sa = tree_list(st, "サーフェイスエリア");
		if (sa && sa->nr_items >= 4) {
			int sx = list_int(sa, 0, 0), sy = list_int(sa, 1, 0);
			int sw = list_int(sa, 2, 0), sh = list_int(sa, 3, 0);
			if (sw > 0 && sh > 0)
				PE_SetPartsCGSurfaceArea(parts_no, sx, sy, sw, sh, state);
		}
		break;
	}
	case 12: // Text
	case 13: { // Multi-line Text
		apply_text_font(parts_no, st, state);
		struct string *txt = tree_str(st, "テキスト");
		if (txt && txt->size > 0) {
			struct string *sjis = to_sjis_str(txt);
			PE_SetText(parts_no, sjis, state);
			free_string(sjis);
		}
		break;
	}
	case 17: { // RectDetection
		int w = tree_int(st, "幅", 0);
		int h = tree_int(st, "高さ", 0);
		if (w > 0 && h > 0)
			PE_SetPartsRectangleDetectionSize(parts_no, w, h, state);
		break;
	}
	case 19: { // ConstructionProcess
		struct ex_tree *procs = tree_child(st, "手順リスト");
		if (procs && !procs->is_leaf) {
			PE_ClearPartsConstructionProcess(parts_no, state);
			for (uint32_t i = 0; i < procs->nr_children; i++) {
				struct ex_tree *op = &procs->children[i];
				int cmd = tree_int(op, "コマンド", -1);
				int dx = tree_int(op, "描画先Ｘ", 0);
				int dy = tree_int(op, "描画先Ｙ", 0);
				int dw = tree_int(op, "描画先幅", 0);
				int dh = tree_int(op, "描画先高さ", 0);
				struct ex_list *col = tree_list(op, "色");
				int r = list_int(col, 0, 0);
				int g = list_int(col, 1, 0);
				int b = list_int(col, 2, 0);
				int a = list_int(col, 3, 255);
				if (cmd == 0) PE_AddCreateToPartsConstructionProcess(parts_no, dw, dh, state);
				else if (cmd == 1) PE_AddCreatePixelOnlyToPartsConstructionProcess(parts_no, dw, dh, state);
				else if (cmd == 2) {
					struct string *cg = tree_str(op, "ＣＧ名");
					if (cg) {
						struct string *sjis = to_sjis_str(cg);
						PE_AddCreateCGToProcess(parts_no, sjis, state);
						free_string(sjis);
					}
				} else if (cmd == 3) PE_AddFillToPartsConstructionProcess(parts_no, dx, dy, dw, dh, r, g, b, state);
				else if (cmd == 4) PE_AddFillAlphaColorToPartsConstructionProcess(parts_no, dx, dy, dw, dh, r, g, b, a, state);
				else if (cmd == 6) PE_AddFillWithAlphaToPartsConstructionProcess(parts_no, dx, dy, dw, dh, r, g, b, a, state);
				else if (cmd == 10) PE_AddDrawRectToPartsConstructionProcess(parts_no, dx, dy, dw, dh, r, g, b, state);
			}
			PE_BuildPartsConstructionProcess(parts_no, state);
		}
		break;
	}
	case 21: { // Flat
		struct string *fl = tree_str(st, "フラット名");
		if (fl && fl->size > 0) {
			struct string *sjis = to_sjis_str(fl);
			PE_SetPartsFlat(parts_no, sjis, state);
			free_string(sjis);
		}
		break;
	}
	default:
		break;
	}
}

struct link_fixup {
	int parts_no;
	char *alpha_clipper;
	char *on_cursor_link;
};

static void load_part_tree(struct pe_activity *act, struct ex_tree *node, int parent_no,
		struct link_fixup **fixups, size_t *nr_fixups)
{
	if (!node || node->is_leaf || !node->name)
		return;

	int parts_no = PE_GetFreeNumber();
	activity_add_part(act, node->name->text, parts_no);
	if (parent_no > 0)
		PE_SetParentPartsNumber(parts_no, parent_no);

	struct ex_list *pos = tree_list(node, "座標");
	if (pos) {
		PE_SetPos(parts_no, list_int(pos, 0, 0), list_int(pos, 1, 0));
		PE_SetZ(parts_no, list_int(pos, 2, 1));
	}
	PE_SetPartsOriginPosMode(parts_no, tree_int(node, "原点座標モード", 1));
	PE_SetShow(parts_no, tree_int(node, "表示", 1) != 0);
	PE_SetPartsMessageWindowShowLink(parts_no, tree_int(node, "メッセージウィンドウ表示連動", 0) != 0);
	PE_SetAlpha(parts_no, tree_int(node, "アルファ", 255));

	struct ex_list *addc = tree_list(node, "加算色");
	if (addc) PE_SetAddColor(parts_no, list_int(addc, 0, 0), list_int(addc, 1, 0), list_int(addc, 2, 0));
	struct ex_list *mulc = tree_list(node, "乗算色");
	if (mulc) PE_SetMultiplyColor(parts_no, list_int(mulc, 0, 255), list_int(mulc, 1, 255), list_int(mulc, 2, 255));

	PE_SetPartsDrawFilter(parts_no, tree_int(node, "描画フィルタ", 0));

	struct ex_list *mag = tree_list(node, "拡大縮小");
	if (mag) {
		PE_SetPartsMagX(parts_no, list_float(mag, 0, 1.0f));
		PE_SetPartsMagY(parts_no, list_float(mag, 1, 1.0f));
	}
	struct ex_list *rot = tree_list(node, "回転");
	if (rot) {
		PE_SetPartsRotateX(parts_no, list_float(rot, 0, 0.0f));
		PE_SetPartsRotateY(parts_no, list_float(rot, 1, 0.0f));
		PE_SetPartsRotateZ(parts_no, list_float(rot, 2, 0.0f));
	}
	struct ex_list *margin = tree_list(node, "マージン");
	if (margin) {
		PE_SetComponentMargin(parts_no,
			list_int(margin, 0, 0), list_int(margin, 1, 0),
			list_int(margin, 2, 0), list_int(margin, 3, 0));
	}

	PE_SetClickable(parts_no, tree_int(node, "クリック許可", 0) != 0);
	PE_SetPassCursor(parts_no, tree_int(node, "オンカーソル透過", 0) != 0);
	PE_SetDrag(parts_no, tree_int(node, "ドラッグ", 0) != 0);
	PE_SetPartsPixelDecide(parts_no, tree_int(node, "マウスカーソルピクセル判定", 0) != 0);

	struct string *ac = tree_str(node, "アルファクリッパー");
	struct string *ocl = tree_str(node, "オンカーソル表示連動");
	if ((ac && ac->size > 0) || (ocl && ocl->size > 0)) {
		*fixups = xrealloc_array(*fixups, *nr_fixups, *nr_fixups + 1, sizeof(struct link_fixup));
		(*fixups)[*nr_fixups].parts_no = parts_no;
		(*fixups)[*nr_fixups].alpha_clipper = (ac && ac->size > 0) ? xstrdup(ac->text) : NULL;
		(*fixups)[*nr_fixups].on_cursor_link = (ocl && ocl->size > 0) ? xstrdup(ocl->text) : NULL;
		(*nr_fixups)++;
	}

	if (tree_int(node, "閉じている", 0) != 0) {
		char *key_utf = normalize_part_name(node->name->text);
		activity_add_close_part_utf(act, key_utf);
		free(key_utf);
	}
	int intent_type = tree_int(node, "遷移方法", 0);
	struct ex_tree *dest_node = tree_child(node, "遷移先");
	bool has_dest = false;
	char *key_utf = normalize_part_name(node->name->text);
	if (key_utf && dest_node && dest_node->is_leaf) {
		if (dest_node->leaf.value.type == EX_STRING && dest_node->leaf.value.s && dest_node->leaf.value.s->size > 0) {
			char *dest_utf = normalize_part_name(dest_node->leaf.value.s->text);
			if (dest_utf && *dest_utf) {
				activity_add_intent_dest_utf(act, key_utf, dest_utf);
				has_dest = true;
			}
			free(dest_utf);
		} else if (dest_node->leaf.value.type == EX_LIST && dest_node->leaf.value.list) {
			struct ex_list *dl = dest_node->leaf.value.list;
			for (uint32_t k = 0; k < dl->nr_items; k++) {
				if (dl->items[k].value.type == EX_STRING && dl->items[k].value.s && dl->items[k].value.s->size > 0) {
					char *dest_utf = normalize_part_name(dl->items[k].value.s->text);
					if (dest_utf && *dest_utf) {
						activity_add_intent_dest_utf(act, key_utf, dest_utf);
						has_dest = true;
					}
					free(dest_utf);
				}
			}
		}
	}
	if (key_utf && (intent_type != 0 || has_dest))
		activity_set_intent_type_utf(act, key_utf, intent_type);
	free(key_utf);

	struct ex_tree *tinfo = tree_child(node, "種類別情報");
	if (tinfo && !tinfo->is_leaf) {
		int ptype = tree_int(tinfo, "パーツタイプ", 10);
		if (ptype == 10) {
			apply_state_info(parts_no, tree_child(tinfo, "通常状態"), 1);
			apply_state_info(parts_no, tree_child(tinfo, "オンカーソル状態"), 2);
			apply_state_info(parts_no, tree_child(tinfo, "キーダウン状態"), 3);
		} else if (ptype == 0 || ptype == 1) { // Button or CheckBox
			struct pe_ui_state *st = get_ui_state(parts_no, true);
			st->type = ptype;
			if (ptype == 1)
				st->checked = tree_int(tinfo, "チェック状態", 0) != 0;
			else
				st->enabled = tree_int(tinfo, "有効", 1) != 0;
			if (ptype == 1 || st->enabled)
				PE_SetClickable(parts_no, true);

			struct string *cg = tree_str(tinfo, "ＣＧ名");
			struct string *txt = tree_str(tinfo, "テキスト");
			struct ex_list *sz = tree_list(tinfo, "サイズ");
			int w = list_int(sz, 0, 0);
			int h = list_int(sz, 1, 0);
			if (cg && cg->size > 0) {
				struct string *sjis = to_sjis_str(cg);
				free(st->cg_base);
				st->cg_base = xstrdup(sjis->text);
				apply_button_or_checkbox_cgs(parts_no, st->cg_base, ptype == 1, st->checked);
				free_string(sjis);
				if (txt && txt->size > 0) {
					int tno = PE_GetFreeNumber();
					PE_SetParentPartsNumber(tno, parts_no);
					int bw = PE_GetPartsWidth(parts_no, 1);
					int bh = PE_GetPartsHeight(parts_no, 1);
					if (bw <= 0) bw = w;
					if (bh <= 0) bh = h;
					int omode = tree_int(node, "原点座標モード", 1);
					int ox = (omode == 2 || omode == 5 || omode == 8) ? -(bw / 2)
						: (omode == 3 || omode == 6 || omode == 9) ? -bw : 0;
					int oy = (omode == 4 || omode == 5 || omode == 6) ? -(bh / 2)
						: (omode == 7 || omode == 8 || omode == 9) ? -bh : 0;
					if (ptype == 0 && bw > 0 && bh > 0) {
						PE_SetPartsOriginPosMode(tno, 5);
						PE_SetPos(tno, ox + bw / 2, oy + bh / 2);
					} else {
						int tx = ox + ((ptype == 1) ? 36 : 4);
						int ty = oy + max(0, (bh > 0 ? (bh - tree_int(tinfo, "フォントサイズ", 16)) / 2 : 6));
						PE_SetPos(tno, tx, ty);
					}
					PE_SetZ(tno, 1);
					PE_SetPassCursor(tno, true);
					apply_text_font(tno, tinfo, 1);
					struct string *tsjis = to_sjis_str(txt);
					PE_SetText(tno, tsjis, 1);
					free_string(tsjis);
				}
			} else if (w > 0 && h > 0) {
				struct ex_list *bc = tree_list(tinfo, "ボタンの色");
				int r = list_int(bc, 0, 64), g = list_int(bc, 1, 64), b = list_int(bc, 2, 80);
				PE_ClearPartsConstructionProcess(parts_no, 1);
				PE_AddCreateToPartsConstructionProcess(parts_no, w, h, 1);
				PE_AddFillWithAlphaToPartsConstructionProcess(parts_no, 0, 0, w, h, r, g, b, 200, 1);
				PE_AddDrawRectToPartsConstructionProcess(parts_no, 0, 0, w, h, 200, 200, 220, 1);
				if (txt && txt->size > 0) {
					int fs = tree_int(tinfo, "フォントサイズ", 16);
					struct ex_list *fc = tree_list(tinfo, "フォント色");
					struct string *sjis = to_sjis_str(txt);
					PE_AddDrawTextToPartsConstructionProcess(parts_no, 4, max(0, (h - fs) / 2), sjis,
						tree_int(tinfo, "フォントタイプ", 0), fs,
						list_int(fc, 0, 255), list_int(fc, 1, 255), list_int(fc, 2, 255),
						tree_float(tinfo, "フォント太さ", 0.0f),
						0, 0, 0, tree_float(tinfo, "フォント縁取り", 0.0f),
						tree_int(tinfo, "文字間隔", 0), tree_int(tinfo, "行間隔", 0), 1);
					free_string(sjis);
				}
				PE_BuildPartsConstructionProcess(parts_no, 1);
			} else if (txt && txt->size > 0) {
				apply_text_font(parts_no, tinfo, 1);
				struct string *sjis = to_sjis_str(txt);
				PE_SetText(parts_no, sjis, 1);
				free_string(sjis);
			}
			PE_SetClickable(parts_no, true);
		} else if (ptype == 2 || ptype == 3) { // VScrollbar / HScrollbar
			struct pe_ui_state *st = get_ui_state(parts_no, true);
			st->type = ptype;
			int w = tree_int(tinfo, "幅", 16);
			int len = tree_int(tinfo, "長さ", 100);
			int total = tree_int(tinfo, "全体スクロール量", 0);
			int view = tree_int(tinfo, "表示量", 0);
			int spos = tree_int(tinfo, "スクロール位置", 0);
			float srate = tree_float(tinfo, "スクロールレート", 0.0f);
			int move = tree_int(tinfo, "ボタンクリック移動量", 1);
			NOTICE("LOG_SB_INIT parts=%d w=%d len=%d total=%d view=%d spos=%d move=%d",
			       parts_no, w, len, total, view, spos, move);
			if (ptype == 2) {
				st->v_total = total; st->v_view = view; st->v_pos = spos; st->v_rate = srate; st->v_move = move;
			} else {
				st->h_total = total; st->h_view = view; st->h_pos = spos; st->h_rate = srate; st->h_move = move;
			}
			int bw = (ptype == 2) ? w : len;
			int bh = (ptype == 2) ? len : w;
			st->sb_w = bw;
			st->sb_h = bh;
			st->sb_drawn = false;
			update_scrollbar_visual(st);
			PE_SetClickable(parts_no, true);
		} else if (ptype == 7) { // MultiTextBox
			if (tree_int(node, "クリック許可", 0) == 0)
				PE_SetPassCursor(parts_no, true);
			apply_text_font(parts_no, tinfo, 1);
			struct string *txt = tree_str(tinfo, "テキスト");
			if (txt && txt->size > 0) {
				struct string *sjis = to_sjis_str(txt);
				PE_SetText(parts_no, sjis, 1);
				free_string(sjis);
			}
		} else if (ptype == 8) { // LayoutBox
			PE_SetLayoutBoxLayoutType(parts_no, tree_int(tinfo, "レイアウトタイプ", 0));
			PE_SetLayoutBoxAlign(parts_no, tree_int(tinfo, "配置", 0));
			PE_SetLayoutBoxReturn(parts_no, tree_int(tinfo, "折り返し許可", 0) != 0, tree_int(tinfo, "折り返しサイズ", 0));
			struct ex_list *pad = tree_list(tinfo, "パディング");
			if (pad) {
				PE_set_layoutbox_padding(parts_no,
					list_int(pad, 0, 0), list_int(pad, 1, 0),
					list_int(pad, 2, 0), list_int(pad, 3, 0));
			}
		}
	}

	struct ex_tree *children = tree_child(node, "子パーツ");
	if (children && !children->is_leaf) {
		for (uint32_t i = 0; i < children->nr_children; i++) {
			load_part_tree(act, &children->children[i], parts_no, fixups, nr_fixups);
		}
	}
}

bool PE_IsExistActivity(struct string *name)
{
	return name && find_activity(name->text) != NULL;
}

bool PE_CreateActivity(struct string *name)
{
	if (!name)
		return false;
	create_activity(name->text);
	return true;
}

static struct string *pact_conv_str(const char *s, size_t len)
{
	char *utf = sjis2utf(s, len);
	struct string *out = cstr_to_string(utf);
	free(utf);
	return out;
}

bool PE_ReadActivityFile(struct string *activity_name, struct string *file_name)
{
	if (!activity_name || !file_name)
		return false;
	struct archive_data *dfile = open_pact_file(file_name->text);
	if (!dfile) {
		WARNING("Activity file not found: %s", file_name->text);
		return false;
	}
	struct ex *ex = ex_read_conv(dfile->data, dfile->size, pact_conv_str);
	archive_free_data(dfile);
	if (!ex) {
		WARNING("Failed to parse activity EX file: %s", file_name->text);
		return false;
	}

	struct pe_activity *act = create_activity(activity_name->text);
	struct ex_value *act_val = ex_get(ex, "アクティビティ");
	struct link_fixup *fixups = NULL;
	size_t nr_fixups = 0;

	if (act_val && act_val->type == EX_TREE && !act_val->tree->is_leaf) {
		for (uint32_t i = 0; i < act_val->tree->nr_children; i++) {
			load_part_tree(act, &act_val->tree->children[i], 0, &fixups, &nr_fixups);
		}
	}
	Point root = parts_get_global_pos();
	sys_dump_event("Activity: %s parts=%zu root=%d,%d controller=%d",
			file_name->text, act->nr_parts, root.x, root.y, PE_get_active_controller());

	for (size_t i = 0; i < nr_fixups; i++) {
		if (fixups[i].alpha_clipper) {
			int target = activity_find_part(act, fixups[i].alpha_clipper);
			if (target > 0)
				PE_SetPartsAlphaClipperPartsNumber(fixups[i].parts_no, target);
			free(fixups[i].alpha_clipper);
		}
		if (fixups[i].on_cursor_link) {
			int target = activity_find_part(act, fixups[i].on_cursor_link);
			if (target > 0)
				PE_SetOnCursorShowLinkPartsNumber(fixups[i].parts_no, target);
			free(fixups[i].on_cursor_link);
		}
	}
	free(fixups);

	struct ex_value *end_keys = ex_get(ex, "終了キー");
	if (end_keys && end_keys->type == EX_LIST) {
		free(act->end_keys);
		act->nr_end_keys = end_keys->list->nr_items;
		act->end_keys = xcalloc(act->nr_end_keys, sizeof(int));
		for (size_t i = 0; i < act->nr_end_keys; i++) {
			act->end_keys[i] = list_int(end_keys->list, i, 0);
		}
	}

	for (uint32_t i = 0; i < ex->nr_blocks; i++) {
		(void)i;
	}
	ex_free(ex);
	parts_set_global_pos((Point){ 0, 0 });
	PE_UpdateComponent(0);
	parts_engine_dirty();
	scene_dirty();
	return true;
}

bool PE_ReleaseActivity(struct string *name, struct page **erase_number_list)
{
	if (!name)
		return false;
	struct pe_activity **prev = &activities;
	struct pe_activity *act = activities;
	while (act) {
		if (!strcmp(act->name, name->text)) {
			*prev = act->next;
			for (size_t i = 0; i < act->nr_parts; i++) {
				int no = act->parts[i].parts_no;
				if (erase_number_list) {
					*erase_number_list = array_pushback(*erase_number_list,
						(union vm_value){ .i = no }, AIN_ARRAY_INT, -1);
				}
				PE_ReleaseParts(no);
				free(act->parts[i].name);
			}
			free(act->parts);
			free(act->end_keys);
			for (size_t i = 0; i < act->nr_close_parts; i++)
				free(act->close_parts[i]);
			free(act->close_parts);
			for (size_t i = 0; i < act->nr_intents; i++)
				free(act->intents[i].key);
			free(act->intents);
			for (size_t i = 0; i < act->nr_intent_dests; i++) {
				free(act->intent_dests[i].key);
				free(act->intent_dests[i].dest);
			}
			free(act->intent_dests);
			free(act->name);
			free(act);
			return true;
		}
		prev = &act->next;
		act = act->next;
	}
	return false;
}

bool PE_AddActivityParts(struct string *act_name, struct string *parts_name, int parts_no)
{
	if (!act_name || !parts_name)
		return false;
	activity_add_part(create_activity(act_name->text), parts_name->text, parts_no);
	return true;
}

bool PE_RemoveActivityParts(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return false;
	for (size_t i = 0; i < a->nr_parts; i++) {
		if (!strcmp(a->parts[i].name, parts_name->text)) {
			free(a->parts[i].name);
			a->parts[i] = a->parts[--a->nr_parts];
			return true;
		}
	}
	return false;
}

bool PE_RemoveAllActivityParts(struct string *act_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a)
		return false;
	for (size_t i = 0; i < a->nr_parts; i++)
		free(a->parts[i].name);
	a->nr_parts = 0;
	return true;
}

int PE_NumofActivityParts(struct string *act_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	return a ? (int)a->nr_parts : 0;
}

bool PE_GetActivityParts(int index, struct string *act_name, struct string **parts_name, int *parts_no)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || index < 0 || (size_t)index >= a->nr_parts)
		return false;
	if (parts_name) {
		if (*parts_name)
			free_string(*parts_name);
		char *sjis = utf2sjis(a->parts[index].name, strlen(a->parts[index].name));
		*parts_name = cstr_to_string(sjis);
		free(sjis);
	}
	if (parts_no)
		*parts_no = a->parts[index].parts_no;
	return true;
}

bool PE_IsExistActivityPartsByName(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	return a && parts_name && activity_find_part(a, parts_name->text) >= 0;
}

bool PE_IsExistActivityPartsByNumber(struct string *act_name, int parts_no)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a)
		return false;
	for (size_t i = 0; i < a->nr_parts; i++) {
		if (a->parts[i].parts_no == parts_no)
			return true;
	}
	return false;
}

int PE_GetActivityPartsNumber(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	int no = (a && parts_name) ? activity_find_part(a, parts_name->text) : -1;
	return no > 0 ? no : 0;
}

void PE_GetActivityPartsName(struct string **out, struct string *act_name, int parts_no)
{
	if (!out)
		return;
	if (*out)
		free_string(*out);
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (a) {
		for (size_t i = 0; i < a->nr_parts; i++) {
			if (a->parts[i].parts_no == parts_no) {
				if (parts_no == 1000001013 || parts_no == 1000001020)
					WARNING("GET_PART_NAME parts=%d name=%s", parts_no, a->parts[i].name);
				char *sjis = utf2sjis(a->parts[i].name, strlen(a->parts[i].name));
				*out = cstr_to_string(sjis);
				free(sjis);
				return;
			}
		}
	}
	*out = make_string("", 0);
}

void PE_AddActivityCloseParts(struct string *act_name, struct string *parts_name)
{
	if (!act_name || !parts_name)
		return;
	struct pe_activity *a = create_activity(act_name->text);
	char *norm = normalize_part_name(parts_name->text);
	if (!norm)
		return;
	WARNING("ADD_CLOSE act=%s name=%s", act_name->text, norm);
	a->close_parts = xrealloc_array(a->close_parts, a->nr_close_parts, a->nr_close_parts + 1, sizeof(char *));
	a->close_parts[a->nr_close_parts++] = norm;
}

void PE_RemoveActivityCloseParts(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return;
	char *norm = normalize_part_name(parts_name->text);
	if (!norm)
		return;
	for (size_t i = 0; i < a->nr_close_parts; i++) {
		if (!strcmp(a->close_parts[i], norm)) {
			free(a->close_parts[i]);
			a->close_parts[i] = a->close_parts[--a->nr_close_parts];
			free(norm);
			return;
		}
	}
	free(norm);
}

void PE_RemoveAllActivityCloseParts(struct string *act_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a)
		return;
	for (size_t i = 0; i < a->nr_close_parts; i++)
		free(a->close_parts[i]);
	a->nr_close_parts = 0;
}

bool PE_IsExistActivityCloseParts(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return false;
	char *norm = normalize_part_name(parts_name->text);
	if (!norm)
		return false;
	for (size_t i = 0; i < a->nr_close_parts; i++) {
		if (!strcmp(a->close_parts[i], norm)) {
			free(norm);
			return true;
		}
	}
	return false;
}

void PE_SetActivityIntentData(struct string *act_name, struct string *parts_name, struct string *dest, int type)
{
	if (!act_name || !parts_name)
		return;
	struct pe_activity *a = create_activity(act_name->text);
	char *key_utf = normalize_part_name(parts_name->text);
	activity_set_intent_type_utf(a, key_utf, type);
	if (dest && dest->size > 0) {
		char *dest_utf = normalize_part_name(dest->text);
		activity_add_intent_dest_utf(a, key_utf, dest_utf);
		free(dest_utf);
	}
	free(key_utf);
}

void PE_AddActivityIntentDataDestination(struct string *act_name, struct string *parts_name, struct string *dest)
{
	if (!act_name || !parts_name || !dest || dest->size == 0)
		return;
	struct pe_activity *a = create_activity(act_name->text);
	char *key_utf = normalize_part_name(parts_name->text);
	char *dest_utf = normalize_part_name(dest->text);
	activity_add_intent_dest_utf(a, key_utf, dest_utf);
	free(dest_utf);
	free(key_utf);
}

bool PE_IsExistActivityIntentData(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return false;
	char *key_utf = normalize_part_name(parts_name->text);
	if (!key_utf)
		return false;
	for (size_t i = 0; i < a->nr_intents; i++) {
		if (!strcmp(a->intents[i].key, key_utf)) {
			free(key_utf);
			return true;
		}
	}
	for (size_t i = 0; i < a->nr_intent_dests; i++) {
		if (!strcmp(a->intent_dests[i].key, key_utf)) {
			free(key_utf);
			return true;
		}
	}
	free(key_utf);
	return false;
}

int PE_NumofActivityIntentDataDestination(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return 0;
	char *key_utf = normalize_part_name(parts_name->text);
	if (!key_utf)
		return 0;
	int count = 0;
	for (size_t i = 0; i < a->nr_intent_dests; i++) {
		if (!strcmp(a->intent_dests[i].key, key_utf))
			count++;
	}
	free(key_utf);
	return count;
}

void PE_GetActivityIntentDataDestination(struct string **out, int index, struct string *act_name, struct string *parts_name)
{
	if (!out)
		return;
	if (*out)
		free_string(*out);
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (a && parts_name && index >= 0) {
		char *key_utf = normalize_part_name(parts_name->text);
		if (key_utf) {
			int cur = 0;
			for (size_t i = 0; i < a->nr_intent_dests; i++) {
				if (!strcmp(a->intent_dests[i].key, key_utf)) {
					if (cur == index) {
						char *sjis = utf2sjis(a->intent_dests[i].dest, strlen(a->intent_dests[i].dest));
						*out = cstr_to_string(sjis);
						free(sjis);
						free(key_utf);
						return;
					}
					cur++;
				}
			}
			free(key_utf);
		}
	}
	*out = make_string("", 0);
}

int PE_GetActivityIntentDataType(struct string *act_name, struct string *parts_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || !parts_name)
		return 0;
	char *key_utf = normalize_part_name(parts_name->text);
	if (!key_utf)
		return 0;
	for (size_t i = 0; i < a->nr_intents; i++) {
		if (!strcmp(a->intents[i].key, key_utf)) {
			free(key_utf);
			return a->intents[i].type;
		}
	}
	free(key_utf);
	return 0;
}

void PE_SetActivityEndKey(struct string *act_name, int key)
{
	if (!act_name)
		return;
	struct pe_activity *a = create_activity(act_name->text);
	for (size_t i = 0; i < a->nr_end_keys; i++) {
		if (a->end_keys[i] == key)
			return;
	}
	a->end_keys = xrealloc_array(a->end_keys, a->nr_end_keys, a->nr_end_keys + 1, sizeof(int));
	a->end_keys[a->nr_end_keys++] = key;
}

void PE_EraseActivityEndKey(struct string *act_name, int key)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a)
		return;
	for (size_t i = 0; i < a->nr_end_keys; i++) {
		if (a->end_keys[i] == key) {
			a->end_keys[i] = a->end_keys[--a->nr_end_keys];
			return;
		}
	}
}

bool PE_IsExistActivityEndKey(struct string *act_name, int key)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a)
		return false;
	for (size_t i = 0; i < a->nr_end_keys; i++) {
		if (a->end_keys[i] == key)
			return true;
	}
	return false;
}

int PE_NumofActivityEndKey(struct string *act_name)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	return a ? (int)a->nr_end_keys : 0;
}

int PE_GetActivityEndKey(struct string *act_name, int index)
{
	struct pe_activity *a = act_name ? find_activity(act_name->text) : NULL;
	if (!a || index < 0 || (size_t)index >= a->nr_end_keys)
		return 0;
	return a->end_keys[index];
}

static void push_scroll_msg(int parts_no, int pos)
{
	struct parts *parts = parts_try_get(parts_no);
	if (parts)
		parts_msg_push(parts, 18, "ii", parts_no, pos);
}

static void set_scrollbar_pos(struct pe_ui_state *st, int *cur_pos, float *cur_rate,
		int total, int view, int req_pos)
{
	int max_pos = max(0, total - view);
	int pos = req_pos;
	if (pos < 0) pos = 0;
	if (pos > max_pos) pos = max_pos;
	bool notify = (*cur_pos != pos || pos != req_pos);
	*cur_pos = pos;
	*cur_rate = (max_pos > 0) ? (float)pos / (float)max_pos : 0.0f;
	update_scrollbar_visual(st);
	if (notify)
		push_scroll_msg(st->parts_no, pos);
}

static void set_scrollbar_rate(struct pe_ui_state *st, int *cur_pos, float *cur_rate,
		int total, int view, float rate, bool notify)
{
	if (rate < 0.0f) rate = 0.0f;
	if (rate > 1.0f) rate = 1.0f;
	int max_pos = max(0, total - view);
	int pos = (int)lroundf(rate * max_pos);
	bool changed = (*cur_pos != pos || fabsf(*cur_rate - rate) > 0.001f);
	*cur_rate = rate;
	*cur_pos = pos;
	update_scrollbar_visual(st);
	if (notify && changed)
		push_scroll_msg(st->parts_no, pos);
}

// --- Scrollbar / CheckBox / Text Property Getters & Setters ---
void PE_SetVScrollbarTotalSize(int parts_no, int total) { extern int g_trace_hll_count; g_trace_hll_count = 80; NOTICE("LOG_SB SetTotal(%d, %d)", parts_no, total); get_ui_state(parts_no, true)->v_total = total; }
void PE_SetVScrollbarViewSize(int parts_no, int view) { NOTICE("LOG_SB SetView(%d, %d)", parts_no, view); get_ui_state(parts_no, true)->v_view = view; }
void PE_SetVScrollbarScrollPos(int parts_no, int pos)
{
	NOTICE("LOG_SB SetPos(%d, %d)", parts_no, pos);
	struct pe_ui_state *st = get_ui_state(parts_no, true);
	set_scrollbar_pos(st, &st->v_pos, &st->v_rate, st->v_total, st->v_view, pos);
}
void PE_SetVScrollbarScrollRate(int parts_no, float rate)
{
	struct pe_ui_state *st = get_ui_state(parts_no, true);
	set_scrollbar_rate(st, &st->v_pos, &st->v_rate, st->v_total, st->v_view, rate, false);
}
void PE_SetVScrollbarMoveSizeByButton(int parts_no, int move) { get_ui_state(parts_no, true)->v_move = move; }
int PE_GetVScrollbarTotalSize(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); int v = st ? st->v_total : 0; if (parts_no >= 1000001134) NOTICE("LOG_SB GetTotal(%d)->%d", parts_no, v); return v; }
int PE_GetVScrollbarViewSize(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); int v = st ? st->v_view : 0; if (parts_no >= 1000001134) NOTICE("LOG_SB GetView(%d)->%d", parts_no, v); return v; }
int PE_GetVScrollbarScrollPos(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); int v = st ? st->v_pos : 0; NOTICE("LOG_SB GetPos(%d) -> %d", parts_no, v); return v; }
float PE_GetVScrollbarScrollRate(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); float v = st ? st->v_rate : 0.0f; if (parts_no >= 1000001134) NOTICE("LOG_SB GetRate(%d)->%f", parts_no, v); return v; }
int PE_GetVScrollbarMoveSizeByButton(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->v_move : 1; }

void PE_SetHScrollbarTotalSize(int parts_no, int total) { get_ui_state(parts_no, true)->h_total = total; }
void PE_SetHScrollbarViewSize(int parts_no, int view) { get_ui_state(parts_no, true)->h_view = view; }
void PE_SetHScrollbarScrollPos(int parts_no, int pos)
{
	struct pe_ui_state *st = get_ui_state(parts_no, true);
	set_scrollbar_pos(st, &st->h_pos, &st->h_rate, st->h_total, st->h_view, pos);
}
void PE_SetHScrollbarScrollRate(int parts_no, float rate)
{
	struct pe_ui_state *st = get_ui_state(parts_no, true);
	set_scrollbar_rate(st, &st->h_pos, &st->h_rate, st->h_total, st->h_view, rate, false);
}
void PE_SetHScrollbarMoveSizeByButton(int parts_no, int move) { get_ui_state(parts_no, true)->h_move = move; }
int PE_GetHScrollbarTotalSize(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->h_total : 0; }
int PE_GetHScrollbarViewSize(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->h_view : 0; }
int PE_GetHScrollbarScrollPos(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->h_pos : 0; }
float PE_GetHScrollbarScrollRate(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->h_rate : 0.0f; }
int PE_GetHScrollbarMoveSizeByButton(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->h_move : 1; }

void PE_activity_on_click(int parts_no)
{
	struct pe_ui_state *st = get_ui_state(parts_no, false);
	if (!st)
		return;
	if (st->type == 1) { // CheckBox
		PE_CheckBoxChecked(parts_no, !st->checked);
		struct parts *parts = parts_try_get(parts_no);
		if (parts)
			parts_msg_push(parts, 18, "b", st->checked);
	}
}

bool PE_activity_on_scrollbar_drag(int parts_no, int cur_x, int cur_y)
{
	struct pe_ui_state *st = get_ui_state(parts_no, false);
	if (!st || (st->type != 2 && st->type != 3))
		return false;
	struct parts *parts = parts_try_get(parts_no);
	if (!parts)
		return false;
	struct parts_common *c = &parts->states[parts->state].common;
	int ox = parts->global.pos.x + c->origin_offset.x;
	int oy = parts->global.pos.y + c->origin_offset.y;
	if (st->type == 3) { // HScrollbar
		int bw = st->sb_w > 0 ? st->sb_w : c->w;
		int bh = st->sb_h > 0 ? st->sb_h : c->h;
		int tw = min(bw, max(14, bh));
		float rate = (bw > tw) ? (float)(cur_x - ox - tw / 2) / (float)(bw - tw) : 0.0f;
		set_scrollbar_rate(st, &st->h_pos, &st->h_rate, st->h_total, st->h_view, rate, true);
	} else { // VScrollbar
		int bw = st->sb_w > 0 ? st->sb_w : c->w;
		int bh = st->sb_h > 0 ? st->sb_h : c->h;
		int th = min(bh, max(14, bw));
		float rate = (bh > th) ? (float)(cur_y - oy - th / 2) / (float)(bh - th) : 0.0f;
		set_scrollbar_rate(st, &st->v_pos, &st->v_rate, st->v_total, st->v_view, rate, true);
	}
	return true;
}

void PE_CheckBoxChecked(int parts_no, bool checked)
{
	if (parts_no <= 0)
		return;
	struct pe_ui_state *st = get_ui_state(parts_no, true);
	if (st->checked == checked && st->initialized)
		return;
	st->checked = checked;
	st->initialized = true;
	if (st->cg_base)
		apply_button_or_checkbox_cgs(parts_no, st->cg_base, true, checked);
}
bool PE_IsCheckBoxChecked(int parts_no) { struct pe_ui_state *st = get_ui_state(parts_no, false); return st ? st->checked : false; }

void PE_GetPartsTextFontProperty(int parts_no, int *type, int *size,
		int *r, int *g, int *b, float *bold_weight,
		int *edge_r, int *edge_g, int *edge_b, float *edge_weight, int state)
{
	struct parts *parts = parts_try_get(parts_no);
	if (!parts || !parts_state_valid(--state) || parts->states[state].type != PARTS_TEXT)
		return;
	struct parts_text *t = &parts->states[state].text;
	if (type) *type = t->ts.face;
	if (size) *size = (int)t->ts.size;
	if (r) *r = t->ts.color.r;
	if (g) *g = t->ts.color.g;
	if (b) *b = t->ts.color.b;
	if (bold_weight) *bold_weight = t->ts.bold_width;
	if (edge_r) *edge_r = t->ts.edge_color.r;
	if (edge_g) *edge_g = t->ts.edge_color.g;
	if (edge_b) *edge_b = t->ts.edge_color.b;
	if (edge_weight) *edge_weight = text_style_edge_width(&t->ts);
}

int PE_Parts_GetTextCharSpace(int parts_no, int state)
{
	struct parts *parts = parts_try_get(parts_no);
	if (!parts || !parts_state_valid(--state) || parts->states[state].type != PARTS_TEXT)
		return 0;
	return (int)parts->states[state].text.ts.font_spacing;
}

int PE_Parts_GetTextLineSpace(int parts_no, int state)
{
	struct parts *parts = parts_try_get(parts_no);
	if (!parts || !parts_state_valid(--state) || parts->states[state].type != PARTS_TEXT)
		return 0;
	return parts->states[state].text.line_space;
}
