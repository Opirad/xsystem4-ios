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
#include <math.h>

#include "system4.h"
#include "system4/ain.h"
#include "system4/buffer.h"
#include "system4/instructions.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "gfx/gfx.h"
#include "input.h"
#include "xsystem4.h"

#include "hll/hll.h"

bool game_daibanchou_en = false;
bool game_rance02_mg = false;
bool game_rance03 = false;
bool game_rance6_mg = false;
bool game_rance7_mg = false;
bool game_rance8 = false;
bool game_rance8_mg = false;
bool game_dungeons_and_dolls = false;

static void write_instruction0(struct buffer *out, enum opcode op)
{
	buffer_write_int16(out, op);
}

static void write_instruction1(struct buffer *out, enum opcode op, int32_t arg)
{
	buffer_write_int16(out, op);
	buffer_write_int32(out, arg);
}

static void write_instruction3(struct buffer *out, enum opcode op, int32_t arg0, int32_t arg1,
		int32_t arg2)
{
	buffer_write_int16(out, op);
	buffer_write_int32(out, arg0);
	buffer_write_int32(out, arg1);
	buffer_write_int32(out, arg2);
}

void set_msgskip_delay(struct ain *ain, unsigned ms)
{
	int orig_fno = ain_get_function(ain, "A");
	if (orig_fno <= 0) {
		WARNING("No 'A' function when applying msgskip delay");
		return;
	}

	int new_fno = ain_dup_function(ain, orig_fno);
	struct ain_function *override_f = &ain->functions[orig_fno];

	// override void A(void) {
	//     super();
	//     if (key_is_down(VK_CONTROL))
	//         System.sleep(ms);
	// }
	struct buffer out;
	buffer_init(&out, NULL, 0);
	write_instruction1(&out, FUNC, orig_fno);
	write_instruction1(&out, CALLFUNC, new_fno);
	write_instruction1(&out, PUSH, VK_CONTROL);
	write_instruction1(&out, CALLSYS, VM_XSYS_KEY_IS_DOWN);
	uint32_t ifz_addr = out.index;
	write_instruction1(&out, IFZ, 0);
	write_instruction1(&out, PUSH, ms);
	write_instruction1(&out, CALLSYS, SYS_SLEEP);
	buffer_write_int32_at(&out, ifz_addr + 2, ain->code_size + out.index);
	write_instruction0(&out, RETURN);
	write_instruction1(&out, ENDFUNC, orig_fno);

	override_f->address = ain->code_size + 6;
	ain->code = xrealloc(ain->code, ain->code_size + out.index);
	memcpy(ain->code + ain->code_size, out.buf, out.index);
	ain->code_size += out.index;
}

// Rance 02 (MangaGamer version)
// -----------------------------
// Uses a custom proportional font implementation which makes assumptions
// about the font. We replace the _CalculateWidth function with a font-generic
// implementation.
//
// '^' character is mapped to 'é' (Rosé)
// '}' character is mapped to double-width dash
static void apply_rance02_hacks(struct ain *ain)
{
	int fno = ain_get_function(ain, "_CalculateWidth");
	if (fno <= 0) {
		WARNING("No '_CalculateWidth' function when applying Rance 02 compatibility hack");
		return;
	}
	struct ain_function *f = &ain->functions[fno];

	// Reduce the text scale if it wasn't set by the user
	if (!config.manual_text_x_scale) {
		config.text_x_scale = 0.9375;
	}

	// rewrite function
	struct buffer out;
	buffer_init(&out, ain->code, ain->code_size);
	buffer_seek(&out, f->address);

	// _CalculateWidth(ref string str, int nFontSize, int nWeightSize) {
	//     if (str[0] > 255 || str[0] == '}')
	//         return nFontSize + nWeightSize;
	//     return nFontSize / 2 + nWeightSize;
	// }

	// if (str[0] > 255 || str[0] == '}')
	write_instruction1(&out, SH_LOCALREF, 0);
	write_instruction1(&out, PUSH, 0);
	write_instruction0(&out, C_REF);
	write_instruction0(&out, DUP);
	write_instruction1(&out, PUSH, 255);
	write_instruction0(&out, GT);
	write_instruction0(&out, SWAP);
	write_instruction1(&out, PUSH, '}');
	write_instruction0(&out, EQUALE);
	write_instruction0(&out, OR);
	int ifz_addr = out.index;
	write_instruction1(&out, IFZ, 0);

	// return nFontSize + nWeightSize
	write_instruction1(&out, SH_LOCALREF, 1);
	write_instruction1(&out, SH_LOCALREF, 2);
	write_instruction0(&out, ADD);
	int jump_addr = out.index;
	write_instruction1(&out, JUMP, 0);

	// return nFontSize / 2 + nWeightSize;
	buffer_write_int32_at(&out, ifz_addr + 2, out.index);
	write_instruction1(&out, SH_LOCALREF, 1);
	write_instruction1(&out, PUSH, 2);
	write_instruction0(&out, DIV);
	write_instruction1(&out, SH_LOCALREF, 2);
	write_instruction0(&out, ADD);

	// multiply by config.text_x_scale (if not 1.0)
	buffer_write_int32_at(&out, jump_addr + 2, out.index);
	if (fabsf(1.0f - config.text_x_scale) > 0.01) {
		union { int32_t i; float f; } cast = { .f = config.text_x_scale };
		write_instruction0(&out, ITOF);
		write_instruction1(&out, F_PUSH, cast.i);
		write_instruction0(&out, F_MUL);
		write_instruction0(&out, FTOI);
	}

	write_instruction0(&out, RETURN);
	write_instruction1(&out, ENDFUNC, fno);

	game_rance02_mg = true;
}

// Rance VI (MangaGamer version)
// -----------------------------
// 'ﾉ' character is mapped to 'é' (Rosé)
static void apply_rance6_hacks(struct ain *ain)
{
	if (ain_get_function(ain, "GetTextWidth") < 0)
		return;
	game_rance6_mg = true;
}

// Rance IX
// --------
// T_PartsNo class is implemented in an extremely inefficient way, which
// causes noticable performance issues when using the UI (e.g. when loading
// the items screen).
// We rewrite this class to improve performance.
static void apply_rance9_hacks(struct ain *ain)
{
	int add_fno = ain_get_function(ain, "T_PartsNo@add");
	int erase_fno = ain_get_function(ain, "T_PartsNo@erase");
	if (add_fno < 0 || erase_fno < 0) {
		WARNING("Couldn't location T_PartsNo@add or T_PartsNo@erase");
		return;
	}

	struct buffer out;
	buffer_init(&out, ain->code, ain->code_size);

	// bool T_PartsNo::add(int nNo)
	// {
	//     if (nNo < 10000 || nNo > 999999)
	//         return false;
	//     int idx = nNo - 10000;
	//     if (this.m_abUsed[idx])
	//         return false;
	//     return (this.m_abUsed[idx] = true);
	// }
	int32_t return_false_addr[3];
	struct ain_function *f = &ain->functions[add_fno];
	buffer_seek(&out, f->address);
	// if (nNo < 10000 || nNo > 999999) return false;
	write_instruction3(&out, SH_IF_LOC_LT_IMM, 0, 10000, 0);
	return_false_addr[0] = out.index - 4;
	write_instruction3(&out, SH_IF_LOC_GT_IMM, 0, 999999, 0);
	return_false_addr[1] = out.index - 4;
	// int idx = nNo - 10000;
	write_instruction0(&out, PUSHLOCALPAGE);
	write_instruction1(&out, PUSH, 1);
	write_instruction1(&out, SH_LOCALREF, 0);
	write_instruction1(&out, PUSH, 10000);
	write_instruction0(&out, SUB);
	write_instruction0(&out, ASSIGN);
	write_instruction0(&out, POP);
	// if (this.m_abUsed[idx]) return false;
	write_instruction1(&out, SH_STRUCTREF, 1);
	write_instruction1(&out, SH_LOCALREF, 1);
	write_instruction0(&out, REF);
	write_instruction1(&out, IFNZ, 0);
	return_false_addr[2] = out.index - 4;
	// return (this.m_abUsed[idx] = true);
	write_instruction1(&out, SH_STRUCTREF, 1);
	write_instruction1(&out, SH_LOCALREF, 1);
	write_instruction1(&out, PUSH, 1);
	write_instruction0(&out, ASSIGN);
	write_instruction0(&out, RETURN);
	// [return false]
	buffer_write_int32_at(&out, return_false_addr[0], out.index);
	buffer_write_int32_at(&out, return_false_addr[1], out.index);
	buffer_write_int32_at(&out, return_false_addr[2], out.index);
	write_instruction1(&out, PUSH, 0);
	write_instruction0(&out, RETURN);

	// bool T_PartsNo::erase(int nNo)
	// {
	//     if (nNo < 10000 || nNo > 999999)
	//         return false;
	//     this.m_abUsed[nNo - 10000] = false;
	//     return true;
	// }
	f = &ain->functions[erase_fno];
	buffer_seek(&out, f->address);
	// if (nNo < 10000 || nNo > 999999) return false;
	write_instruction3(&out, SH_IF_LOC_LT_IMM, 0, 10000, 0);
	return_false_addr[0] = out.index - 4;
	write_instruction3(&out, SH_IF_LOC_GT_IMM, 0, 999999, 0);
	return_false_addr[1] = out.index - 4;
	// this.m_abUsed[nNo - 10000] = false;
	write_instruction1(&out, SH_STRUCTREF, 1);
	write_instruction1(&out, SH_LOCALREF, 0);
	write_instruction1(&out, PUSH, 10000);
	write_instruction0(&out, SUB);
	write_instruction1(&out, PUSH, 0);
	write_instruction0(&out, ASSIGN);
	write_instruction0(&out, POP);
	// return true;
	write_instruction1(&out, PUSH, 1);
	write_instruction0(&out, RETURN);
	// [return false]
	buffer_write_int32_at(&out, return_false_addr[0], out.index);
	buffer_write_int32_at(&out, return_false_addr[1], out.index);
	write_instruction1(&out, PUSH, 0);
	write_instruction0(&out, RETURN);
}

// Daibanchou (English fan translation)
// ------------------------------------
// Gpx2Plus.CopyStretchReduceAMap behaves differently in order to work around
// text rendering issues caused by how the game calculates text width in
// StructRegionalSelect::DrawMenuItem.
static void apply_daibanchou_hacks(struct ain *ain)
{
	if (ain->nr_strings > 2 && !strcmp(ain->strings[2]->text, "Seijou Academy")) {
		game_daibanchou_en = true;
	}
}

static void apply_rance03_hacks(struct ain *ain)
{
	game_rance03 = true;
	if (!config.manual_text_x_scale)
		config.text_x_scale = 0.90f;

	// Center battle skill cooldown flat ('システム／戦闘／クールタイム.flat', 90x90)
	// on skill card (width 118, cooldown numeral at x=59): change setPos(-30.0f, 18.0f) to (14.0f, 18.0f).
	static const uint8_t cd_pos_expected[20] = {
		0x02, 0x00,
		0x40, 0x00, 0x00, 0x00, 0xf0, 0xc1, // F_PUSH -30.0f
		0x40, 0x00, 0x00, 0x00, 0x90, 0x41, // F_PUSH  18.0f
		0x5c, 0x00, 0x90, 0x1e, 0x00, 0x00  // CALLMETHOD Parts@setPos
	};
	for (size_t i = 0; i + sizeof(cd_pos_expected) <= ain->code_size; i++) {
		if (!memcmp(ain->code + i, cd_pos_expected, sizeof(cd_pos_expected))) {
			static const uint8_t cd_x_14[4] = { 0x00, 0x00, 0x60, 0x41 }; // 14.0f
			memcpy(ain->code + i + 4, cd_x_14, 4);
			break;
		}
	}

	// Guard WrapSingleLine (0x00146cc6) against infinite loop / oscillation when
	// local[0x1f] = local[0x22] - 1 becomes <= 0 or fails to decrease.
	static const uint8_t wrap_loop_expected[6] = {
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00
	};
	static const uint8_t wrap_tail_expected[36] = {
		0x05, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00,
		0x05, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00,
		0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
		0x0a, 0x00, 0x19, 0x00, 0x01, 0x00, 0x2c, 0x00,
		0xc2, 0x74, 0x14, 0x00
	};
	uint32_t patch_addr = 0;
	bool tail_found = false;
	for (size_t i = 0; i + sizeof(wrap_tail_expected) <= ain->code_size; i++) {
		if (!memcmp(ain->code + i, wrap_tail_expected, sizeof(wrap_tail_expected))) {
			patch_addr = i;
			tail_found = true;
			break;
		}
	}
	if (!tail_found) {
		WARNING("Rance03: WrapSingleLine guard pattern not found");
		return;
	}

	uint32_t loop_start = 0;
	memcpy(&loop_start, ain->code + patch_addr + sizeof(wrap_tail_expected) - 4, 4);
	uint32_t loop_exit = patch_addr + sizeof(wrap_tail_expected);
	if (loop_start + sizeof(wrap_loop_expected) > ain->code_size ||
			memcmp(ain->code + loop_start, wrap_loop_expected, sizeof(wrap_loop_expected)) != 0) {
		WARNING("Rance03: WrapSingleLine guard loop pattern not found");
		return;
	}

	{
		struct buffer stub_start;
		buffer_init(&stub_start, NULL, 0);

		write_instruction1(&stub_start, SH_LOCALREF, 0x1f);
		write_instruction1(&stub_start, PUSH, 1);
		write_instruction0(&stub_start, LTE);
		write_instruction1(&stub_start, IFNZ, loop_exit);
		write_instruction1(&stub_start, PUSH, 1);
		write_instruction1(&stub_start, JUMP, loop_start + 6);

		struct buffer stub;
		buffer_init(&stub, NULL, 0);

		// if (local[0x22] <= 1) goto loop_exit;
		write_instruction1(&stub, SH_LOCALREF, 0x22);
		write_instruction1(&stub, PUSH, 1);
		write_instruction0(&stub, LTE);
		write_instruction1(&stub, IFNZ, loop_exit);

		// if (local[0x22] - 1 >= local[0x1f]) goto loop_exit;
		write_instruction1(&stub, SH_LOCALREF, 0x22);
		write_instruction1(&stub, PUSH, 1);
		write_instruction0(&stub, SUB);
		write_instruction1(&stub, SH_LOCALREF, 0x1f);
		write_instruction0(&stub, GTE);
		write_instruction1(&stub, IFNZ, loop_exit);

		// local[0x1f] = local[0x22] - 1; goto loop_start;
		write_instruction0(&stub, PUSHLOCALPAGE);
		write_instruction1(&stub, PUSH, 0x1f);
		write_instruction1(&stub, SH_LOCALREF, 0x22);
		write_instruction1(&stub, PUSH, 1);
		write_instruction0(&stub, SUB);
		write_instruction0(&stub, ASSIGN);
		write_instruction0(&stub, POP);
		write_instruction1(&stub, JUMP, loop_start);

		uint32_t start_addr = ain->code_size;
		uint32_t stub_addr = start_addr + stub_start.index;
		ain->code = xrealloc(ain->code, ain->code_size + stub_start.index + stub.index);
		memcpy(ain->code + start_addr, stub_start.buf, stub_start.index);
		memcpy(ain->code + stub_addr, stub.buf, stub.index);
		ain->code_size += stub_start.index + stub.index;
		free(stub_start.buf);
		free(stub.buf);

		struct buffer patch;
		buffer_init(&patch, ain->code, ain->code_size);
		buffer_seek(&patch, loop_start);
		write_instruction1(&patch, JUMP, start_addr);
		buffer_seek(&patch, patch_addr);
		write_instruction1(&patch, JUMP, stub_addr);
	}
}

void apply_game_specific_hacks(struct ain *ain)
{
	char *game_name = sjis2utf(config.game_name, 0);
	if (!strcmp(game_name, "大番長")) {
		apply_daibanchou_hacks(ain);
	} else if (!strcmp(game_name, "Rance 02")) {
		apply_rance02_hacks(ain);
	} else if (!strcmp(game_name, "Rance6")) {
		apply_rance6_hacks(ain);
	} else if (!strcmp(game_name, "ランス・クエスト")) {
		game_rance8 = true;
	} else if (!strcmp(game_name, "Rance Quest")) {
		game_rance8 = true;
		game_rance8_mg = true;
	} else if (!strcmp(game_name, "ＤＵＮＧＥＯＮＳ＆ＤＯＬＬＳ")) {
		game_dungeons_and_dolls = true;
	} else if (!strcmp(game_name, "ランス９")
			|| !strcmp(game_name, "Rance 9 - The Helmanian Revolution")) {
		apply_rance9_hacks(ain);
	}
	free(game_name);

	// XXX: we don't rely on game_name because mods change it
	if (ain_get_library(ain, "SengokuRanceFont") >= 0)
		game_rance7_mg = true;

	if ((config.ain_filename && strstr(config.ain_filename, "Rance03"))
			|| ain_get_function(ain, "CASPartsLayer@AddTopLayer") >= 0) {
		apply_rance03_hacks(ain);
	}
}
