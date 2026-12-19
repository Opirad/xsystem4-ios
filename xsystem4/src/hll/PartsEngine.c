/* Copyright (C) 2023 Nunuhara Cabbage <nunuhara@haniwa.technology>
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

#include <assert.h>
#include <math.h>

#include "system4/ain.h"
#include "system4/string.h"

#include "gfx/gfx.h"
#include "vm/heap.h"
#include "vm/page.h"
#include "asset_manager.h"
#include "parts.h"
#include "hll.h"

static void PartsEngine_ModuleInit(void)
{
	PE_Init();
}

static void PartsEngine_ModuleFini(void)
{
	PE_Reset();
}

static void PartsEngine_Update(int passed_time, bool is_skip, bool message_window_show)
{
	PE_Update(passed_time, message_window_show);
}

static void PartsEngine_Update_Pascha3PC(struct string *xxx1, struct string *xxx2, int passed_time, bool is_skip, bool message_window_show)
{
	PE_Update(passed_time, message_window_show);
}

// Oyako Rankan
static bool PartsEngine_AddDrawCutCGToPartsConstructionProcess_old(int parts_no,
		struct string *cg_name, int dx, int dy, int sx, int sy, int w, int h,
		int state)
{
	return PE_AddDrawCutCGToPartsConstructionProcess(parts_no, cg_name, dx, dy, w, h,
			sx, sy, w, h, 0, state);
}

// Oyako Rankan
static bool PartsEngine_AddCopyCutCGToPartsConstructionProcess_old(int parts_no,
		struct string *cg_name, int dx, int dy, int sx, int sy, int w, int h,
		int state)
{
	return PE_AddCopyCutCGToPartsConstructionProcess(parts_no, cg_name, dx, dy, w, h,
			sx, sy, w, h, 0, state);
}

// Rance 9: argument types changed from int to float
static void PartsEngine_SetComponentPos(int parts_no, float x, float y)
{
	PE_SetPos(parts_no, x, y);
}

// Rance 9: return type changed from int to float
static float PartsEngine_Parts_GetPartsUpperLeftPosX(int parts_no, int state)
{
	return PE_GetPartsUpperLeftPosX(parts_no, state);
}

static float PartsEngine_Parts_GetPartsUpperLeftPosY(int parts_no, int state)
{
	return PE_GetPartsUpperLeftPosY(parts_no, state);
}

// Rance 9: return type changed from int to float
static float PartsEngine_Parts_GetComponentPosX(int parts_no)
{
	return PE_GetPartsX(parts_no);
}

static float PartsEngine_GetComponentPosY(int parts_no)
{
	return PE_GetPartsY(parts_no);
}

// Rance 9: X/Y coordinate types changed from int to float
static void PartsEngine_AddComponentMotionPos(int parts_no, float begin_x, float begin_y,
		float end_x, float end_y, int begin_t, int end_t,
		struct string *curve_name)
{
	PE_AddMotionPos_curve(parts_no, begin_x, begin_y, end_x, end_y,
			begin_t, end_t, curve_name);
}

static bool add_fill_gradation_horizon(int parts_no, int x, int y, int w, int h,
		int r1, int g1, int b1, int r2, int g2, int b2, int state)
{
	if (w <= 0 || h <= 0)
		return false;
	if (r1 == r2 && g1 == g2 && b1 == b2)
		return PE_AddFillToPartsConstructionProcess(parts_no, x, y, w, h, r1, g1, b1, state);
	int steps = min(w, 16);
	for (int i = 0; i < steps; i++) {
		int x0 = x + (i * w) / steps;
		int x1 = x + ((i + 1) * w) / steps;
		if (x1 <= x0)
			continue;
		int r = r1 + ((r2 - r1) * i) / max(1, steps - 1);
		int g = g1 + ((g2 - g1) * i) / max(1, steps - 1);
		int b = b1 + ((b2 - b1) * i) / max(1, steps - 1);
		if (!PE_AddFillToPartsConstructionProcess(parts_no, x0, y, x1 - x0, h, r, g, b, state))
			return false;
	}
	return true;
}

static void PartsEngine_add_construction_process(union vm_value *ints,
		union vm_value *floats, union vm_value *strings)
{
	int parts_no    = ints[0].i;
	int state       = ints[1].i;
	int command     = ints[2].i;
	int interp_type = ints[3].i;
	int sx          = ints[4].i;
	int sy          = ints[5].i;
	int sw          = ints[6].i;
	int sh          = ints[7].i;
	int dx          = ints[8].i;
	int dy          = ints[9].i;
	int dw          = ints[12].i;
	int dh          = ints[13].i;
	int r           = ints[14].i;
	int g           = ints[15].i;
	int b           = ints[16].i;
	int a           = ints[17].i;
	int r2          = ints[18].i;
	int g2          = ints[19].i;
	int b2          = ints[20].i;
	int char_space  = ints[21].i;
	int line_space  = ints[22].i;
	int font_type   = ints[23].i;
	int font_size   = ints[24].i;
	int font_r      = ints[25].i;
	int font_g      = ints[26].i;
	int font_b      = ints[27].i;
	int edge_r      = ints[28].i;
	int edge_g      = ints[29].i;
	int edge_b      = ints[30].i;
	int full_size   = ints[31].i;
	float bold_weight = floats[0].f;
	float edge_weight = floats[1].f;
	struct string *text    = heap_get_string(strings[0].i);
	struct string *cg_name = heap_get_string(strings[1].i);

	switch (command) {
	case 0:  // CASConstructionProcess::SetCreate
		PE_AddCreateToPartsConstructionProcess(parts_no, dw, dh, state);
		break;
	case 1:  // CASConstructionProcess::SetCreatePixelOnly
		PE_AddCreatePixelOnlyToPartsConstructionProcess(parts_no, dw, dh, state);
		break;
	case 2:  // CASConstructionProcess::SetCreateCG
		PE_AddCreateCGToProcess(parts_no, cg_name, state);
		break;
	case 3:  // CASConstructionProcess::SetFill
		PE_AddFillToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, r, g, b, state);
		break;
	case 4:  // CASConstructionProcess::SetFillAlphaColor
		PE_AddFillAlphaColorToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, r, g, b, a, state);
		break;
	case 5:  // CASConstructionProcess::SetFillAMap
		PE_AddFillAMapToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, a, state);
		break;
	case 6:  // CASConstructionProcess::SetFillWithAlpha
		PE_AddFillWithAlphaToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, r, g, b, a, state);
		break;
	case 7:  // CASConstructionProcess::SetDrawText
		PE_AddDrawTextToPartsConstructionProcess(parts_no,
				dx, dy, text, font_type, font_size,
				font_r, font_g, font_b, bold_weight,
				edge_r, edge_g, edge_b, edge_weight,
				char_space, line_space, state);
		break;
	case 8:  // CASConstructionProcess::SetCopyText
		PE_AddCopyTextToPartsConstructionProcess(parts_no,
				dx, dy, text, font_type, font_size,
				font_r, font_g, font_b, bold_weight,
				edge_r, edge_g, edge_b, edge_weight,
				char_space, line_space, state);
		break;
	case 9:  // CASConstructionProcess::SetFillGradationHorizon
		add_fill_gradation_horizon(parts_no, dx, dy, dw, dh, r, g, b, r2, g2, b2, state);
		break;
	case 10:  // CASConstructionProcess::SetDrawRect
		PE_AddDrawRectToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, r, g, b, state);
		break;
	case 11:  // CASConstructionProcess::SetCutCGBlend (equal scale)
		PE_AddDrawCutCGToPartsConstructionProcess(parts_no, cg_name,
				dx, dy, dw, dh, sx, sy, dw, dh,
				interp_type, state);
		break;
	case 12:  // CASConstructionProcess::SetCutCGCopy (equal scale)
		PE_AddCopyCutCGToPartsConstructionProcess(parts_no, cg_name,
				dx, dy, dw, dh, sx, sy, dw, dh,
				interp_type, state);
		break;
	case 13:  // CASConstructionProcess::SetCutCGScaleBlend
		PE_AddDrawCutCGToPartsConstructionProcess(parts_no, cg_name,
				dx, dy, dw, dh, sx, sy, sw, sh,
				interp_type, state);
		break;
	case 14:  // CASConstructionProcess::SetCutCGScaleCopy
		PE_AddCopyCutCGToPartsConstructionProcess(parts_no, cg_name,
				dx, dy, dw, dh, sx, sy, sw, sh,
				interp_type, state);
		break;
	case 15:  // CASConstructionProcess::SetGrayFilter
		PE_AddGrayFilterToPartsConstructionProcess(parts_no,
				dx, dy, dw, dh, full_size, state);
		break;
	case 16:  // CASConstructionProcess::SetAddFilter
		WARNING("AddConstructProcess: AddFilter unimplemented");
		break;
	case 17:  // CASConstructionProcess::SetMulFilter
		WARNING("AddConstructProcess: MulFilter unimplemented");
		break;
	case 18:  // CASConstructionProcess::SetDrawLine
		WARNING("AddConstructProcess: DrawLine unimplemented");
		break;
	default:
		WARNING("AddConstructProcess: unknown command %d", command);
		break;
	}
}

// Rance9 predates the layer functions at func_id 3-5.  Use the numbering from
// later PartsEngine versions as canonical and adjust Rance9's ids to match.
static bool parts_func_uses_rance9_ids;

// Generic dispatch function for PartsEngine operations.
// func_id selects the operation; arguments and return values are passed
// through three typed arrays (int/bool, float, string).
//
// Calling convention (from game script):
//   1. Push input values into the appropriate arrays.
//   2. Push a placeholder (0 or "") for each output slot.
//   3. Call PartsFunc; outputs are written back into the placeholder slots.
static int PartsEngine_PartsFunc(int func_id, struct page **array_int,
		struct page **array_float, struct page **array_string)
{
	int nr_ints = (array_int && *array_int) ? (*array_int)->nr_vars : 0;
	union vm_value *ints = nr_ints ? (*array_int)->values : NULL;
	int nr_floats = (array_float && *array_float) ? (*array_float)->nr_vars : 0;
	union vm_value *floats = nr_floats ? (*array_float)->values : NULL;
	int nr_strings = (array_string && *array_string) ? (*array_string)->nr_vars : 0;
	union vm_value *strings = nr_strings ? (*array_string)->values : NULL;

#define REQUIRE_INTS(n) \
	if (nr_ints != (n)) VM_ERROR("Invalid arguments for PartsFunc %d: expected %d ints, got %d", func_id, (n), nr_ints)
#define REQUIRE_FLOATS(n) \
	if (nr_floats < (n)) VM_ERROR("Invalid arguments for PartsFunc %d: expected %d floats, got %d", func_id, (n), nr_floats)
#define REQUIRE_STRINGS(n) \
	if (nr_strings < (n)) VM_ERROR("Invalid arguments for PartsFunc %d: expected %d strings, got %d", func_id, (n), nr_strings)

	int canonical_func_id = func_id;
	if (parts_func_uses_rance9_ids && canonical_func_id > 2)
		canonical_func_id += 3;

	switch (canonical_func_id) {
	case 0:  // void SetActiveLayer(int layer)
		REQUIRE_INTS(1);
		PE_set_active_controller(ints[0].i);
		return 1;
	case 1:  // int GetActiveLayer()
		REQUIRE_INTS(1);
		ints[0].i = PE_get_active_controller();
		return 1;
	case 2:  // int GetSystemOverlayLayer()
		REQUIRE_INTS(1);
		ints[0].i = PE_get_system_controller();
		return 1;
	// Layers are identified by their index in the controller stack, so the
	// layer id and index conversions are identity functions.
	case 3:  // int GetLayerIndex(int layer_id)
	case 4:  // int GetLayerID(int layer_index)
		REQUIRE_INTS(2);
		ints[1].i = ints[0].i;
		return 1;
	case 5:  // int NumofLayer()
		REQUIRE_INTS(1);
		ints[0].i = PE_get_nr_controllers();
		return 1;
	case 6:  // void PauseMotion(bool pause)
		REQUIRE_INTS(1);
		PE_PauseMotion(!!ints[0].i);
		return 1;
	case 7:  // void SetWantSave(int parts_no, bool want_save)
		REQUIRE_INTS(2);
		PE_parts_set_want_save(ints[0].i, !!ints[1].i);
		return 1;
	case 9:  // bool SaveThumbnail(string filename, int reduction_factor)
		REQUIRE_INTS(2);
		REQUIRE_STRINGS(1);
		ints[1].i = PE_save_thumbnail(heap_get_string(strings[0].i), ints[0].i);
		return 1;
	case 43:  // float PARTS_GetAbsoluteX(int number)
		REQUIRE_INTS(1);
		REQUIRE_FLOATS(1);
		floats[0].f = PE_parts_get_absolute_x(ints[0].i);
		return 1;
	case 44:  // float PARTS_GetAbsoluteY(int number)
		REQUIRE_INTS(1);
		REQUIRE_FLOATS(1);
		floats[0].f = PE_parts_get_absolute_y(ints[0].i);
		return 1;
	case 45:  // int PARTS_GetAbsoluteZ(int number)
		REQUIRE_INTS(2);
		ints[1].i = PE_parts_get_absolute_z(ints[0].i);
		return 1;
	case 48:  // void PARTS_SetLockInputState(int number, bool lock)
		REQUIRE_INTS(2);
		PE_parts_set_lock_input_state(ints[0].i, !!ints[1].i);
		return 1;
	case 60:  // void AppendChild(int number, int child_number)
		REQUIRE_INTS(2);
		PE_SetParentPartsNumber(ints[1].i, ints[0].i);
		return 1;
	case 94:  // void SetLayoutBoxPadding(int parts_no, int top, int bottom, int left, int right)
		REQUIRE_INTS(5);
		PE_set_layoutbox_padding(ints[0].i, ints[1].i, ints[2].i, ints[3].i, ints[4].i);
		return 1;
	case 95:  // int GetLayoutBoxPaddingTop(int parts_no)
		REQUIRE_INTS(2);
		ints[1].i = PE_get_layoutbox_padding_top(ints[0].i);
		return 1;
	case 96:  // int GetLayoutBoxPaddingBottom(int parts_no)
		REQUIRE_INTS(2);
		ints[1].i = PE_get_layoutbox_padding_bottom(ints[0].i);
		return 1;
	case 97:  // int GetLayoutBoxPaddingLeft(int parts_no)
		REQUIRE_INTS(2);
		ints[1].i = PE_get_layoutbox_padding_left(ints[0].i);
		return 1;
	case 98:  // int GetLayoutBoxPaddingRight(int parts_no)
		REQUIRE_INTS(2);
		ints[1].i = PE_get_layoutbox_padding_right(ints[0].i);
		return 1;
	case 106:  // void GetPartsCGSurfaceArea(int parts_no, int *x, int *y, int *w, int *h, int state)
		REQUIRE_INTS(6);
		PE_GetPartsCGSurfaceArea(ints[0].i, &ints[1].i, &ints[2].i, &ints[3].i, &ints[4].i, ints[5].i);
		return 1;
	case 112: {  // string GetText(int parts_no, int state)
		REQUIRE_INTS(2);
		REQUIRE_STRINGS(1);
		struct string *text = PE_GetText(ints[0].i, ints[1].i);
		if (text) {
			heap_string_assign(strings[0].i, text);
			free_string(text);
		}
		return 1;
	}
	case 162:  // AddConstructProcess(ArrayInt[32], ArrayFloat[2], ArrayString[2])
		REQUIRE_INTS(32);
		REQUIRE_FLOATS(2);
		REQUIRE_STRINGS(2);
		PartsEngine_add_construction_process(ints, floats, strings);
		return 1;
	case 165:  // bool InitPartsMovie(int parts_no, int width, int height, int bg_r, int bg_g, int bg_b, int state)
		REQUIRE_INTS(8);
		ints[7].i = PE_init_parts_movie(ints[0].i, ints[1].i, ints[2].i, ints[3].i, ints[4].i, ints[5].i, ints[6].i);
		return 1;
	case 166:  // int GetMovieSprite(int parts_no, int state)
		REQUIRE_INTS(3);
		ints[2].i = PE_get_movie_sprite(ints[0].i, ints[1].i);
		return 1;
	default:
		WARNING("Unknown func_id: %d", func_id);
		return 0;
	}
#undef REQUIRE_INTS
}

HLL_QUIET_UNIMPLEMENTED(, void, PartsEngine, StopSoundWithoutSystemSound);

static int PartsEngine_GetControllerIndex(int id)
{
	return id;
}

static int PartsEngine_GetControllerID(int index)
{
	return index;
}

static bool PartsEngine_SaveThumbnail(struct string *filename, int width_or_factor)
{
	int factor = width_or_factor;
	if (width_or_factor > 16) {
		Texture *src = gfx_main_surface();
		factor = (src && width_or_factor > 0) ? max(1, (int)lroundf((float)src->w / width_or_factor)) : 1;
	}
	return PE_save_thumbnail(filename, factor);
}

static void PartsEngine_AddChild(int number, int child_number)
{
	PE_SetParentPartsNumber(child_number, number);
}

static void PartsEngine_GetTextPartsText(struct string **out, int number, int state)
{
	struct string *text = PE_GetText(number, state);
	if (!out) {
		if (text)
			free_string(text);
		return;
	}
	if (*out)
		free_string(*out);
	*out = text ? text : make_string("", 0);
}

static void PartsEngine_AddPartsConstructionProcess(struct page **array_int,
		struct page **array_float, struct page **array_string)
{
	if (!array_int || !*array_int || (*array_int)->nr_vars < 32)
		return;
	if (!array_float || !*array_float || (*array_float)->nr_vars < 2)
		return;
	if (!array_string || !*array_string || (*array_string)->nr_vars < 2)
		return;
	PartsEngine_add_construction_process((*array_int)->values,
			(*array_float)->values, (*array_string)->values);
}

static int PartsEngine_GetComponentWidth(int number)
{
	return PE_GetPartsWidth(number, 1);
}

static int PartsEngine_GetComponentHeight(int number)
{
	return PE_GetPartsHeight(number, 1);
}

static int PartsEngine_GetComponentAddColorR(int number)
{
	int r = 0, g = 0, b = 0;
	PE_GetAddColor(number, &r, &g, &b);
	return r;
}

static int PartsEngine_GetComponentAddColorG(int number)
{
	int r = 0, g = 0, b = 0;
	PE_GetAddColor(number, &r, &g, &b);
	return g;
}

static int PartsEngine_GetComponentAddColorB(int number)
{
	int r = 0, g = 0, b = 0;
	PE_GetAddColor(number, &r, &g, &b);
	return b;
}

static int PartsEngine_GetComponentMulColorR(int number)
{
	int r = 255, g = 255, b = 255;
	PE_GetMultiplyColor(number, &r, &g, &b);
	return r;
}

static int PartsEngine_GetComponentMulColorG(int number)
{
	int r = 255, g = 255, b = 255;
	PE_GetMultiplyColor(number, &r, &g, &b);
	return g;
}

static int PartsEngine_GetComponentMulColorB(int number)
{
	int r = 255, g = 255, b = 255;
	PE_GetMultiplyColor(number, &r, &g, &b);
	return b;
}

static void PartsEngine_PreLink(void);


/* Auto-generated safe stubs for Rance 03 PartsEngine compatibility */
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetNumeralFont, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10, int a11);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetFocus, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsFocus, int a0);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, GetComponentRotateX, int a0);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, GetComponentRotateY, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentAlphaClipper, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentTextureFilterType, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentTextureFilterType, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentMipmap, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsComponentMipmap, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, AddComponentMotionCG, int a0, struct string * a1, int a2, int a3, int a4, int a5, struct string * a6);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, AddComponentMotionCGTermination, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SuspendBuildView, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SuspendBuildViewAt, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ResumeBuildView, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonEnable, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsButtonEnable, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetButtonFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetButtonCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonText, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetButtonText, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetCheckBoxFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetCheckBoxCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxText, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetCheckBoxText, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetVScrollbarSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetVScrollbarUpHeight, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetVScrollbarDownHeight, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetVScrollbarUpHeight, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetVScrollbarDownHeight, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetVScrollbarCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetVScrollbarCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetHScrollbarSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetHScrollbarLeftWidth, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetHScrollbarRightWidth, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetHScrollbarLeftWidth, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetHScrollbarRightWidth, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetHScrollbarCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetHScrollbarCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetTextBoxFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxText, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetTextBoxText, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxMaxTextLength, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxMaxTextLength, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxSelectColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxSelectR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxSelectG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxSelectB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetTextBoxCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxLineHeight, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxLineHeight, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxMargin, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxWidthMargin, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxHeightMargin, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetListBoxCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxScrollPos, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxScrollPos, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, AddListBoxItem, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, InsertListBoxItem, int a0, int a1, struct string * a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxItem, int a0, int a1, struct string * a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxItemCount, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetListBoxItem, int a0, int a1, struct string ** a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, EraseListBoxItem, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ClearListBoxItem, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxOnCursorItemIndex, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetListBoxOnCursorItem, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetListBoxFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxSelectIndex, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxSelectIndex, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxTextMargin, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComboBoxTextWidthMargin, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComboBoxTextHeightMargin, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetComboBoxCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxText, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetComboBoxText, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetComboBoxFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxSize, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxFontProperty, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetMultiTextBoxFontProperty, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxText, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetMultiTextBoxText, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxMaxTextLength, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxMaxTextLength, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxSelectColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxSelectR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxSelectG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxSelectB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxCGName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetMultiTextBoxCGName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_DeletePartsTopTextLine, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetPartsTextHighlight, int a0, int a1, int a2, int a3, int a4, int a5, int a6);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_AddPartsTextHighlight, int a0, int a1, int a2, int a3, int a4, int a5, int a6);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_ClearPartsTextHighlight, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetPartsTextCountReturn, int a0, bool a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_GetPartsTextCountReturn, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_SetPartsRectangleDetectionSurfaceArea, int a0, int a1, int a2, int a3, int a4, int a5);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_SetPartsCGDetectionSurfaceArea, int a0, int a1, int a2, int a3, int a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetPartsFlatDataInfo, int a0, struct string ** a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_ChangeFlatSound, int a0, struct string * a1, struct string * a2, int a3);
static bool PartsEngine_Parts_AddFillGradationHorizonToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r1, int g1, int b1, int r2, int g2, int b2, int state)
{
	return add_fill_gradation_horizon(parts_no, x, y, w, h, r1, g1, b1, r2, g2, b2, state);
}
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_AddAddFilterToPartsConstructionProcess, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, bool a8, int a9);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_AddMulFilterToPartsConstructionProcess, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, bool a8, int a9);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_AddDrawLineToPartsConstructionProcess, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetResetTimerByChangeInputStatus, int a0, bool a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_GetResetTimerByChangeInputStatus, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_GetPartsDrag, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_IsPartsPixelDecide, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, SaveParts, int a0, struct page ** a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, LoadParts, int a0, struct page ** a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetActiveParts);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetClickMissSoundName, struct string * a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetClickMissSoundName, struct string ** a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, SaveActivityEXText, struct string ** a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, LoadActivityEXText, struct string * a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, WriteActivityFile, struct string * a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetComponentAbsolutePos, int a0, float * a1, float * a2, float * a3, float * a4, float * a5, float * a6, float * a7, float * a8, int a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentScrollPosXLinkNumber, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentScrollPosYLinkNumber, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentScrollPosXLinkNumber, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentScrollPosYLinkNumber, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentScrollAlphaLinkNumber, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentScrollAlphaLinkNumber, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComponentCheckBoxShowLinkNumber, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComponentCheckBoxShowLinkNumber, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsExistChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ClearChild, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, InsertChild, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, RemoveChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, NumofChild, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetChildIndex, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, AddComponentMotionAddColor, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, struct string * a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, AddComponentMotionMulColor, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, struct string * a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetSoundName, int a0, struct string * a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetSoundName, int a0, struct string ** a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetPosForRate, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_IsPosForRate, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonFlatName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetButtonFlatName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonTextOriginPosMode, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonTextOriginPosMode, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetButtonLineSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetButtonLineSpace, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxButtonWidth, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxButtonHeight, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxFlatName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetCheckBoxFlatName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxTextOriginPosMode, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxTextOriginPosMode, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxButtonMode, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsCheckBoxButtonMode, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetCheckBoxLineSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetCheckBoxLineSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetVScrollbarFlatName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetVScrollbarFlatName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetHScrollbarFlatName, int a0, struct string * a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetHScrollbarFlatName, int a0, struct string ** a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxReadOnly, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsTextBoxReadOnly, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxBGColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxBGR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxBGG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxBGB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxReadOnlyBGColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxReadOnlyBGR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxReadOnlyBGG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxReadOnlyBGB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxFrameColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxFrameR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxFrameG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxFrameB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetTextBoxCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetTextBoxCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetOpenTextBoxIME, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsOpenTextBoxIME, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SelectTextBoxAll, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetListBoxCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetListBoxCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetComboBoxCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetComboBoxCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxReadOnly, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsMultiTextBoxReadOnly, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxBGColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxBGR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxBGG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxBGB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxReadOnlyBGColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxReadOnlyBGR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxReadOnlyBGG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxReadOnlyBGB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxFrameColor, int a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxFrameR, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxFrameG, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxFrameB, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxCharSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetMultiTextBoxLineSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetMultiTextBoxLineSpace, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetLayoutBoxReturnSizeForRate, int a0, bool a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsLayoutBoxReturnSizeForRate, int a0);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsRadioButtonBoxExistGUI, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ClearRadioButtonBoxChild, int a0);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, AddRadioButtonBoxChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, RemoveRadioButtonBoxChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, NumofRadioButtonBoxChild, int a0);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetRadioButtonBoxChild, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetPartsCGDeform, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetLoopCGSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetLoopCGCGName, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetLoopCGStartNo, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetLoopCGNumofCG, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetLoopCGTimeParCG, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetPartsTextSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetTextShowTime, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetTextShowTime, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetTextPos, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetTextPos, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetTextEnableTag, int a0, bool a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_IsTextEnableTag, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetRubyFont, int a0, int a1, int a2, int a3, int a4, int a5, float a6, int a7, int a8, int a9, float a10, int a11);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetRubyFont, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10, int a11);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_SetRubyCharSpace, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetRubyCharSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetHGaugeCG, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, Parts_GetHGaugeNumerator, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, Parts_GetHGaugeDenominator, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetHGaugeSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetVGaugeCG, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, Parts_GetVGaugeNumerator, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, Parts_GetVGaugeDenominator, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetVGaugeSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetNumeralCGName, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetNumeralCGNumberWidthList, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, int * a6, int * a7, int * a8, int * a9, int * a10, int * a11, int * a12, int a13);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetNumeralFont, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, float * a6, int * a7, int * a8, int * a9, float * a10, int a11);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetNumeralFullPitch, int a0, bool a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsNumerarlFullPitch, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetNumeralNumber, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_IsNumeralShowComma, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetNumeralSpace, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetNumeralLength, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetNumeralSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetNumeralShowType, int a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetNumeralCGType, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetNumeralShowPadding, int a0, bool a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, IsNumeralShowPadding, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetRectangleDetectionPoint, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetRectangleDetectionPoint, int a0, int * a1, int * a2, int * a3, int * a4, int * a5, int * a6, int * a7, int * a8, int a9);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetRectangleDetectionSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetPartsCGDetectionCGName, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetCGDetectionSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_GetPartsFlatName, struct string ** a0, int a1, int a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, Parts_IsPartsFlatStop, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_JumpFlatLabel, int a0, struct string * a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetFlatSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, NumofFlatCG, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetFlatCGName, struct string ** a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetProxyFlatCGName, struct string ** a0, int a1, struct string * a2, int a3);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ReturnChangeFlatCG, int a0, struct string * a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ClearChangeFlatCG, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, NumofFlatSound, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetFlatSoundName, struct string ** a0, int a1, int a2, int a3);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetProxyFlatSound, struct string ** a0, int a1, struct string * a2, int a3);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ReturnChangeFlatSound, int a0, struct string * a1, int a2);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, ClearChangeFlatSound, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, SetFlatFPSRate, int a0, float a1, int a2);
HLL_QUIET_UNIMPLEMENTED(0.0f, float, PartsEngine, GetFlatFPSRate, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, GetFlatFPS, int a0, int a1);
// Parts_AddAlphaBlendTextToPartsConstructionProcess implemented via PE_AddDrawTextToPartsConstructionProcess
// Parts_AddOnlyAlphaTextToPartsConstructionProcess implemented via PE_AddCopyTextToPartsConstructionProcess
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetConstructionSurfaceArea, int a0, int * a1, int * a2, int * a3, int * a4, int a5);
HLL_QUIET_UNIMPLEMENTED(0, int, PartsEngine, Parts_GetPartsConstructionProcessCount, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, GetPartsConstructionProcess, struct page ** a0, struct page ** a1, struct page ** a2);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, CreatePartsMovie, int a0, struct string * a1, int a2, int a3, int a4, int a5, int a6, int a7);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, ReleasePartsMovie, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(false, bool, PartsEngine, PlayPartsMovie, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED(true, bool, PartsEngine, IsEndPartsMovie, int a0, int a1);
HLL_QUIET_UNIMPLEMENTED( , void, PartsEngine, Parts_PlaySound, int a0, int a1);

HLL_LIBRARY(PartsEngine,
	    HLL_EXPORT(_PreLink, PartsEngine_PreLink),
	    // for versions without PartsEngine.Init
	    HLL_EXPORT(_ModuleInit, PartsEngine_ModuleInit),
	    HLL_EXPORT(_ModuleFini, PartsEngine_ModuleFini),
	    // Oyako Rankan
	    HLL_EXPORT(Init, PE_Init),
	    HLL_EXPORT(Update, PartsEngine_Update),
	    HLL_TODO_EXPORT(UpdateGUIController, PartsEngine_UpdateGUIController),
	    HLL_EXPORT(GetFreeSystemPartsNumber, PE_GetFreeNumber),
	    // FIXME: what is the difference?
	    HLL_EXPORT(GetFreeSystemPartsNumberNotSaved, PE_GetFreeNumber),
	    HLL_EXPORT(IsExistParts, PE_IsExist),
	    HLL_EXPORT(SetPartsCG, PE_SetPartsCG),
	    HLL_EXPORT(GetPartsCGName, PE_GetPartsCGName),
	    HLL_EXPORT(SetPartsCGSurfaceArea, PE_SetPartsCGSurfaceArea),
	    HLL_EXPORT(SetLoopCG, PE_SetLoopCG),
	    HLL_EXPORT(SetLoopCGSurfaceArea, PE_SetLoopCGSurfaceArea),
	    HLL_EXPORT(SetText, PE_SetText),
	    HLL_EXPORT(AddPartsText, PE_AddPartsText),
	    HLL_TODO_EXPORT(DeletePartsTopTextLine, PartsEngine_DeletePartsTopTextLine),
	    HLL_EXPORT(SetPartsTextSurfaceArea, PE_SetPartsTextSurfaceArea),
	    HLL_TODO_EXPORT(SetPartsTextHighlight, PartsEngine_SetPartsTextHighlight),
	    HLL_TODO_EXPORT(AddPartsTextHighlight, PartsEngine_AddPartsTextHighlight),
	    HLL_TODO_EXPORT(ClearPartsTextHighlight, PartsEngine_ClearPartsTextHighlight),
	    HLL_TODO_EXPORT(SetPartsTextCountReturn, PartsEngine_SetPartsTextCountReturn),
	    HLL_TODO_EXPORT(GetPartsTextCountReturn, PartsEngine_GetPartsTextCountReturn),
	    HLL_EXPORT(SetFont, PE_SetFont),
	    HLL_EXPORT(SetPartsFontType, PE_SetPartsFontType),
	    HLL_EXPORT(SetPartsFontSize, PE_SetPartsFontSize),
	    HLL_EXPORT(SetPartsFontColor, PE_SetPartsFontColor),
	    HLL_EXPORT(SetPartsFontBoldWeight, PE_SetPartsFontBoldWeight),
	    HLL_EXPORT(SetPartsFontEdgeColor, PE_SetPartsFontEdgeColor),
	    HLL_EXPORT(SetPartsFontEdgeWeight, PE_SetPartsFontEdgeWeight),
	    HLL_EXPORT(SetTextCharSpace, PE_SetTextCharSpace),
	    HLL_EXPORT(SetTextLineSpace, PE_SetTextLineSpace),
	    HLL_EXPORT(SetHGaugeCG, PE_SetHGaugeCG),
	    HLL_EXPORT(SetHGaugeRate, PE_SetHGaugeRate_int),
	    HLL_EXPORT(SetVGaugeCG, PE_SetVGaugeCG),
	    HLL_EXPORT(SetVGaugeRate, PE_SetVGaugeRate_int),
	    HLL_EXPORT(SetHGaugeSurfaceArea, PE_SetHGaugeSurfaceArea),
	    HLL_EXPORT(SetVGaugeSurfaceArea, PE_SetVGaugeSurfaceArea),
	    HLL_EXPORT(SetNumeralCG, PE_SetNumeralCG),
	    HLL_EXPORT(SetNumeralLinkedCGNumberWidthWidthList, PE_SetNumeralLinkedCGNumberWidthWidthList),
	    HLL_EXPORT(SetNumeralFont, PartsEngine_SetNumeralFont),
	    HLL_EXPORT(SetNumeralNumber, PE_SetNumeralNumber),
	    HLL_EXPORT(SetNumeralShowComma, PE_SetNumeralShowComma),
	    HLL_EXPORT(SetNumeralSpace, PE_SetNumeralSpace),
	    HLL_EXPORT(SetNumeralLength, PE_SetNumeralLength),
	    HLL_EXPORT(SetNumeralSurfaceArea, PE_SetNumeralSurfaceArea),
	    HLL_EXPORT(SetPartsRectangleDetectionSize, PE_SetPartsRectangleDetectionSize),
	    HLL_TODO_EXPORT(SetPartsRectangleDetectionSurfaceArea, PartsEngine_SetPartsRectangleDetectionSurfaceArea),
	    HLL_EXPORT(SetPartsCGDetectionSize, PE_SetPartsCGDetectionSize),
	    HLL_TODO_EXPORT(SetPartsCGDetectionSurfaceArea, PartsEngine_SetPartsCGDetectionSurfaceArea),
	    HLL_EXPORT(SetPartsFlash, PE_SetPartsFlash),
	    HLL_EXPORT(IsPartsFlashEnd, PE_IsPartsFlashEnd),
	    HLL_EXPORT(GetPartsFlashCurrentFrameNumber, PE_GetPartsFlashCurrentFrameNumber),
	    HLL_EXPORT(BackPartsFlashBeginFrame, PE_BackPartsFlashBeginFrame),
	    HLL_EXPORT(StepPartsFlashFinalFrame, PE_StepPartsFlashFinalFrame),
	    HLL_TODO_EXPORT(SetPartsFlashSurfaceArea, PE_SetPartsFlashSurfaceArea),
	    HLL_EXPORT(SetPartsFlashAndStop, PE_SetPartsFlashAndStop),
	    HLL_EXPORT(StopPartsFlash, PE_StopPartsFlash),
	    HLL_EXPORT(StartPartsFlash, PE_StartPartsFlash),
	    HLL_EXPORT(GoFramePartsFlash, PE_GoFramePartsFlash),
	    HLL_EXPORT(GetPartsFlashEndFrame, PE_GetPartsFlashEndFrame),
	    HLL_EXPORT(ExistsFlashFile, PE_ExistsFlashFile),
	    HLL_EXPORT(ClearPartsConstructionProcess, PE_ClearPartsConstructionProcess),
	    HLL_EXPORT(AddCreateToPartsConstructionProcess, PE_AddCreateToPartsConstructionProcess),
	    HLL_EXPORT(AddCreatePixelOnlyToPartsConstructionProcess, PE_AddCreatePixelOnlyToPartsConstructionProcess),
	    HLL_EXPORT(AddCreateCGToProcess, PE_AddCreateCGToProcess),
	    HLL_EXPORT(AddFillToPartsConstructionProcess, PE_AddFillToPartsConstructionProcess),
	    HLL_EXPORT(AddFillAlphaColorToPartsConstructionProcess, PE_AddFillAlphaColorToPartsConstructionProcess),
	    HLL_EXPORT(AddFillAMapToPartsConstructionProcess, PE_AddFillAMapToPartsConstructionProcess),
	    HLL_EXPORT(AddFillWithAlphaToPartsConstructionProcess, PE_AddFillWithAlphaToPartsConstructionProcess),
	    HLL_TODO_EXPORT(AddFillGradationHorizonToPartsConstructionProcess, PartsEngine_AddFillGradationHorizonToPartsConstructionProcess),
	    HLL_EXPORT(AddDrawRectToPartsConstructionProcess, PE_AddDrawRectToPartsConstructionProcess),
	    HLL_EXPORT(AddDrawCutCGToPartsConstructionProcess, PartsEngine_AddDrawCutCGToPartsConstructionProcess_old),
	    HLL_EXPORT(AddCopyCutCGToPartsConstructionProcess, PartsEngine_AddCopyCutCGToPartsConstructionProcess_old),
	    HLL_EXPORT(AddGrayFilterToPartsConstructionProcess, PE_AddGrayFilterToPartsConstructionProcess),
	    HLL_TODO_EXPORT(AddAddFilterToPartsConstructionProcess, PartsEngine_AddAddFilterToPartsConstructionProcess),
	    HLL_TODO_EXPORT(AddMulFilterToPartsConstructionProcess, PartsEngine_AddMulFilterToPartsConstructionProcess),
	    HLL_EXPORT(BuildPartsConstructionProcess, PE_BuildPartsConstructionProcess),
	    HLL_EXPORT(AddDrawTextToPartsConstructionProcess, PE_AddDrawTextToPartsConstructionProcess),
	    HLL_EXPORT(AddCopyTextToPartsConstructionProcess, PE_AddCopyTextToPartsConstructionProcess),
	    HLL_EXPORT(SetPartsConstructionSurfaceArea, PE_SetPartsConstructionSurfaceArea),
	    HLL_EXPORT(ReleaseParts, PE_ReleaseParts),
	    HLL_EXPORT(ReleaseAllParts, PE_ReleaseAllParts),
	    HLL_EXPORT(ReleaseAllPartsWithoutSystem, PE_ReleaseAllPartsWithoutSystem),
	    HLL_EXPORT(SetPos, PE_SetPos),
	    HLL_EXPORT(SetZ, PE_SetZ),
	    HLL_EXPORT(SetShow, PE_SetShow),
	    HLL_EXPORT(SetAlpha, PE_SetAlpha),
	    HLL_EXPORT(SetPartsDrawFilter, PE_SetPartsDrawFilter),
	    HLL_EXPORT(SetAddColor, PE_SetAddColor),
	    HLL_EXPORT(SetMultiplyColor, PE_SetMultiplyColor),
	    HLL_EXPORT(SetPassCursor, PE_SetPassCursor),
	    HLL_EXPORT(SetClickable, PE_SetClickable),
	    HLL_EXPORT(SetSpeedupRateByMessageSkip, PE_SetSpeedupRateByMessageSkip),
	    HLL_TODO_EXPORT(SetResetTimerByChangeInputStatus, PartsEngine_SetResetTimerByChangeInputStatus),
	    HLL_EXPORT(GetPartsX, PE_GetPartsX),
	    HLL_EXPORT(GetPartsY, PE_GetPartsY),
	    HLL_EXPORT(GetPartsZ, PE_GetPartsZ),
	    HLL_EXPORT(GetPartsShow, PE_GetPartsShow),
	    HLL_EXPORT(GetPartsAlpha, PE_GetPartsAlpha),
	    HLL_EXPORT(GetAddColor, PE_GetAddColor),
	    HLL_EXPORT(GetMultiplyColor, PE_GetMultiplyColor),
	    HLL_EXPORT(GetPartsPassCursor, PE_GetPartsPassCursor),
	    HLL_EXPORT(GetPartsClickable, PE_GetPartsClickable),
	    HLL_EXPORT(GetPartsSpeedupRateByMessageSkip, PE_GetSpeedupRateByMessageSkip),
	    HLL_TODO_EXPORT(GetResetTimerByChangeInputStatus, PartsEngine_GetResetTimerByChangeInputStatus),
	    HLL_EXPORT(GetPartsUpperLeftPosX, PE_GetPartsUpperLeftPosX),
	    HLL_EXPORT(GetPartsUpperLeftPosY, PE_GetPartsUpperLeftPosY),
	    HLL_EXPORT(GetPartsWidth, PE_GetPartsWidth),
	    HLL_EXPORT(GetPartsHeight, PE_GetPartsHeight),
	    HLL_EXPORT(SetInputState, PE_SetInputState),
	    HLL_EXPORT(GetInputState, PE_GetInputState),
	    HLL_EXPORT(SetPartsOriginPosMode, PE_SetPartsOriginPosMode),
	    HLL_EXPORT(GetPartsOriginPosMode, PE_GetPartsOriginPosMode),
	    HLL_EXPORT(SetParentPartsNumber, PE_SetParentPartsNumber),
	    HLL_EXPORT(SetPartsGroupNumber, PE_SetPartsGroupNumber),
	    HLL_EXPORT(SetPartsGroupDecideOnCursor, PE_SetPartsGroupDecideOnCursor),
	    HLL_EXPORT(SetPartsGroupDecideClick, PE_SetPartsGroupDecideClick),
	    HLL_EXPORT(SetOnCursorShowLinkPartsNumber, PE_SetOnCursorShowLinkPartsNumber),
	    HLL_EXPORT(SetPartsMessageWindowShowLink, PE_SetPartsMessageWindowShowLink),
	    HLL_EXPORT(GetPartsMessageWindowShowLink, PE_GetPartsMessageWindowShowLink),
	    HLL_EXPORT(AddMotionPos, PE_AddMotionPos_curve),
	    HLL_EXPORT(AddMotionAlpha, PE_AddMotionAlpha_curve),
	    HLL_TODO_EXPORT(AddMotionCG, PartsEngine_AddMotionCG),
	    HLL_EXPORT(AddMotionHGaugeRate, PE_AddMotionHGaugeRate_curve),
	    HLL_EXPORT(AddMotionVGaugeRate, PE_AddMotionVGaugeRate_curve),
	    HLL_EXPORT(AddMotionNumeralNumber, PE_AddMotionNumeralNumber_curve),
	    HLL_EXPORT(AddMotionMagX, PE_AddMotionMagX_curve),
	    HLL_EXPORT(AddMotionMagY, PE_AddMotionMagY_curve),
	    HLL_EXPORT(AddMotionRotateX, PE_AddMotionRotateX_curve),
	    HLL_EXPORT(AddMotionRotateY, PE_AddMotionRotateY_curve),
	    HLL_EXPORT(AddMotionRotateZ, PE_AddMotionRotateZ_curve),
	    HLL_EXPORT(AddMotionVibrationSize, PE_AddMotionVibrationSize),
	    HLL_EXPORT(AddWholeMotionVibrationSize, PE_AddWholeMotionVibrationSize),
	    HLL_EXPORT(AddMotionSound, PE_AddMotionSound),
	    HLL_TODO_EXPORT(SetSoundNumber, PartsEngine_SetSoundNumber),
	    HLL_TODO_EXPORT(GetSoundNumber, PartsEngine_GetSoundNumber),
	    HLL_EXPORT(SetClickMissSoundNumber, PE_SetClickMissSoundNumber),
	    HLL_TODO_EXPORT(GetClickMissSoundNumber, PartsEngine_GetClickMissSoundNumber),
	    HLL_EXPORT(BeginMotion, PE_BeginMotion),
	    HLL_EXPORT(EndMotion, PE_EndMotion),
	    HLL_EXPORT(IsMotion, PE_IsMotion),
	    HLL_EXPORT(SeekEndMotion, PE_SeekEndMotion),
	    HLL_EXPORT(UpdateMotionTime, PE_UpdateMotionTime),
	    HLL_EXPORT(BeginInput, PE_BeginInput),
	    HLL_EXPORT(EndInput, PE_EndInput),
	    HLL_EXPORT(GetClickPartsNumber, PE_GetClickPartsNumber),
	    HLL_TODO_EXPORT(GetFocusPartsNumber, PartsEngine_GetFocusPartsNumber),
	    HLL_TODO_EXPORT(SetFocusPartsNumber, PartsEngine_SetFocusPartsNumber),
	    HLL_TODO_EXPORT(PushGUIController, PartsEngine_PushGUIController),
	    HLL_TODO_EXPORT(PopGUIController, PartsEngine_PopGUIController),
	    HLL_EXPORT(SetPartsMagX, PE_SetPartsMagX),
	    HLL_EXPORT(SetPartsMagY, PE_SetPartsMagY),
	    HLL_EXPORT(SetPartsRotateX, PE_SetPartsRotateX),
	    HLL_EXPORT(SetPartsRotateY, PE_SetPartsRotateY),
	    HLL_EXPORT(SetPartsRotateZ, PE_SetPartsRotateZ),
	    HLL_EXPORT(SetPartsAlphaClipperPartsNumber, PE_SetPartsAlphaClipperPartsNumber),
	    HLL_EXPORT(SetPartsPixelDecide, PE_SetPartsPixelDecide),
	    HLL_EXPORT(IsCursorIn, PE_IsCursorIn),
	    HLL_EXPORT(SetThumbnailReductionSize, PE_SetThumbnailReductionSize),
	    HLL_EXPORT(SetThumbnailMode, PE_SetThumbnailMode),
	    HLL_EXPORT(Save, PE_Save),
	    HLL_EXPORT(SaveWithoutHideParts, PE_SaveWithoutHideParts),
	    HLL_EXPORT(Load, PE_Load),
	    // Rance 9
	    HLL_EXPORT(PartsFunc, PartsEngine_PartsFunc),
	    HLL_EXPORT(Release, PE_ReleaseParts),
	    HLL_EXPORT(ReleaseAll, PE_ReleaseAllParts),
	    HLL_EXPORT(ReleaseAllWithoutSystem, PE_ReleaseAllWithoutSystem),
	    HLL_EXPORT(GetFreeNumber, PE_GetFreeNumber),
	    HLL_EXPORT(IsExist, PE_IsExist),
	    HLL_EXPORT(AddController, PE_AddController),
	    HLL_EXPORT(RemoveController, PE_RemoveController),
	    HLL_EXPORT(SetActiveController, PE_set_active_controller),
	    HLL_EXPORT(GetActiveController, PE_get_active_controller),
	    HLL_EXPORT(GetControllerIndex, PartsEngine_GetControllerIndex),
	    HLL_EXPORT(GetControllerID, PartsEngine_GetControllerID),
	    HLL_EXPORT(GetControllerLength, PE_get_nr_controllers),
	    HLL_EXPORT(GetSystemOverlayController, PE_get_system_controller),
	    HLL_EXPORT(PauseMotion, PE_PauseMotion),
	    HLL_EXPORT(SaveThumbnail, PartsEngine_SaveThumbnail),
	    HLL_EXPORT(SetWantSaveBackScene, PE_parts_set_want_save_back_scene),
	    HLL_EXPORT(IsWantSaveBackScene, PE_parts_is_want_save_back_scene),
	    HLL_EXPORT(ClearBackScene, PE_ClearBackScene),
	    HLL_EXPORT(SaveBackScene, PE_SaveBackScene),
	    HLL_EXPORT(LoadBackScene, PE_LoadBackScene),
	    HLL_EXPORT(SetShowForBackScene, PE_SetShowForBackScene),
	    HLL_EXPORT(SetAlphaForBackScene, PE_SetAlphaForBackScene),
	    HLL_EXPORT(SetMulColorForBackScene, PE_SetMulColorForBackScene),
	    HLL_EXPORT(SetFontColorForBackScene, PE_SetFontColorForBackScene),
	    HLL_EXPORT(GetComponentAbsolutePosX, PE_parts_get_absolute_x),
	    HLL_EXPORT(GetComponentAbsolutePosY, PE_parts_get_absolute_y),
	    HLL_EXPORT(GetComponentAbsolutePosZ, PE_parts_get_absolute_z),
	    HLL_EXPORT(GetComponentAbsoluteMaxPosZ, PE_parts_get_absolute_z),
	    HLL_EXPORT(SetLockInputState, PE_parts_set_lock_input_state),
	    HLL_EXPORT(IsLockInputState, PE_parts_is_lock_input_state),
	    HLL_EXPORT(AddChild, PartsEngine_AddChild),
	    HLL_EXPORT(SetLayoutBoxPadding, PE_set_layoutbox_padding),
	    HLL_EXPORT(GetLayoutBoxPaddingTop, PE_get_layoutbox_padding_top),
	    HLL_EXPORT(GetLayoutBoxPaddingBottom, PE_get_layoutbox_padding_bottom),
	    HLL_EXPORT(GetLayoutBoxPaddingLeft, PE_get_layoutbox_padding_left),
	    HLL_EXPORT(GetLayoutBoxPaddingRight, PE_get_layoutbox_padding_right),
	    HLL_EXPORT(GetPartsCGSurfaceArea, PE_GetPartsCGSurfaceArea),
	    HLL_EXPORT(AddPartsConstructionProcess, PartsEngine_AddPartsConstructionProcess),
	    HLL_EXPORT(GetTextPartsText, PartsEngine_GetTextPartsText),
	    HLL_EXPORT(Parts_GetParentPartsNumber, PE_GetParentPartsNumber),
	    HLL_EXPORT(Parts_GetOnCursorShowLinkPartsNumber, PE_GetOnCursorShowLinkPartsNumber),
	    HLL_EXPORT(GetComponentWidth, PartsEngine_GetComponentWidth),
	    HLL_EXPORT(GetComponentHeight, PartsEngine_GetComponentHeight),
	    HLL_EXPORT(GetComponentAddColorR, PartsEngine_GetComponentAddColorR),
	    HLL_EXPORT(GetComponentAddColorG, PartsEngine_GetComponentAddColorG),
	    HLL_EXPORT(GetComponentAddColorB, PartsEngine_GetComponentAddColorB),
	    HLL_EXPORT(GetComponentMulColorR, PartsEngine_GetComponentMulColorR),
	    HLL_EXPORT(GetComponentMulColorG, PartsEngine_GetComponentMulColorG),
	    HLL_EXPORT(GetComponentMulColorB, PartsEngine_GetComponentMulColorB),
	    HLL_EXPORT(GetComponentDrawFilter, PE_GetPartsDrawFilter),
	    HLL_EXPORT(GetComponentMagX, PE_GetPartsMagX),
	    HLL_EXPORT(GetComponentMagY, PE_GetPartsMagY),
	    HLL_EXPORT(UpdateComponent, PartsEngine_Update),
	    HLL_EXPORT(Parts_SetThumbnailReductionSize, PE_SetThumbnailReductionSize),
	    HLL_EXPORT(Parts_SetThumbnailMode, PE_SetThumbnailMode),
	    HLL_EXPORT(GetClickNumber, PE_GetClickPartsNumber),
	    HLL_EXPORT(StopSoundWithoutSystemSound, PartsEngine_StopSoundWithoutSystemSound),
	    HLL_EXPORT(ReleaseActivity, PE_ReleaseActivity),
	    HLL_TODO_EXPORT(CrateActivityBinary, PartsEngine_CrateActivityBinary),
	    HLL_TODO_EXPORT(ReadActivityBinary, PartsEngine_ReadActivityBinary),
	    HLL_EXPORT(ReleaseMessage, PE_ReleaseMessage),
	    HLL_EXPORT(PopMessage, PE_PopMessage),
	    HLL_EXPORT(GetMessagePartsNumber, PE_GetMessagePartsNumber),
	    HLL_EXPORT(GetMessageDelegateIndex, PE_GetMessageDelegateIndex),
	    HLL_EXPORT(GetDelegateIndex, PE_GetDelegateIndex),
	    HLL_EXPORT(GetMessageType, PE_GetMessageType),
	    HLL_EXPORT(GetMessageVariableCount, PE_GetMessageVariableCount),
	    HLL_EXPORT(GetMessageVariableType, PE_GetMessageVariableType),
	    HLL_EXPORT(GetMessageVariableInt, PE_GetMessageVariableInt),
	    HLL_EXPORT(GetMessageVariableFloat, PE_GetMessageVariableFloat),
	    HLL_EXPORT(GetMessageVariableBool, PE_GetMessageVariableBool),
	    HLL_EXPORT(GetMessageVariableString, PE_GetMessageVariableString),
	    HLL_EXPORT(SetDelegateIndex, PE_SetDelegateIndex),
	    HLL_EXPORT(SetFocus, PartsEngine_SetFocus),
	    HLL_EXPORT(IsFocus, PartsEngine_IsFocus),
	    HLL_EXPORT(SetComponentType, PE_SetComponentType),
	    HLL_EXPORT(GetComponentType, PE_GetComponentType),
	    HLL_EXPORT(SetComponentPos, PartsEngine_SetComponentPos),
	    HLL_EXPORT(SetComponentPosZ, PE_SetZ),
	    HLL_EXPORT(GetComponentPosX, PartsEngine_Parts_GetComponentPosX),
	    HLL_EXPORT(GetComponentPosY, PartsEngine_GetComponentPosY),
	    HLL_EXPORT(GetComponentPosZ, PE_GetPartsZ),
	    HLL_EXPORT(Parts_GetPartsUpperLeftPosX, PartsEngine_Parts_GetPartsUpperLeftPosX),
	    HLL_EXPORT(Parts_GetPartsUpperLeftPosY, PartsEngine_Parts_GetPartsUpperLeftPosY),
	    HLL_EXPORT(SetComponentOriginPosMode, PE_SetPartsOriginPosMode),
	    HLL_EXPORT(GetComponentOriginPosMode, PE_GetPartsOriginPosMode),
	    HLL_EXPORT(Parts_GetPartsWidth, PE_GetPartsWidth),
	    HLL_EXPORT(Parts_GetPartsHeight, PE_GetPartsHeight),
	    HLL_EXPORT(SetComponentShow, PE_SetShow),
	    HLL_EXPORT(IsComponentShow, PE_GetPartsShow),
	    HLL_EXPORT(SetComponentMessageWindowShowLink, PE_SetPartsMessageWindowShowLink),
	    HLL_EXPORT(IsComponentMessageWindowShowLink, PE_GetPartsMessageWindowShowLink),
	    HLL_EXPORT(SetComponentAlpha, PE_SetAlpha),
	    HLL_EXPORT(GetComponentAlpha, PE_GetPartsAlpha),
	    HLL_EXPORT(SetComponentAddColor, PE_SetAddColor),
	    HLL_EXPORT(SetComponentMulColor, PE_SetMultiplyColor),
	    HLL_EXPORT(SetComponentDrawFilter, PE_SetPartsDrawFilter),
	    HLL_EXPORT(SetComponentMagX, PE_SetPartsMagX),
	    HLL_EXPORT(SetComponentMagY, PE_SetPartsMagY),
	    HLL_EXPORT(SetComponentRotateX, PE_SetPartsRotateX),
	    HLL_EXPORT(SetComponentRotateY, PE_SetPartsRotateY),
	    HLL_EXPORT(SetComponentRotateZ, PE_SetPartsRotateZ),
	    HLL_EXPORT(GetComponentRotateX, PartsEngine_GetComponentRotateX),
	    HLL_EXPORT(GetComponentRotateY, PartsEngine_GetComponentRotateY),
	    HLL_EXPORT(GetComponentRotateZ, PE_GetPartsRotateZ),
	    HLL_EXPORT(SetComponentMargin, PE_SetComponentMargin),
	    HLL_EXPORT(GetComponentMarginTop, PE_GetComponentMarginTop),
	    HLL_EXPORT(GetComponentMarginBottom, PE_GetComponentMarginBottom),
	    HLL_EXPORT(GetComponentMarginLeft, PE_GetComponentMarginLeft),
	    HLL_EXPORT(GetComponentMarginRight, PE_GetComponentMarginRight),
	    HLL_EXPORT(SetComponentAlphaClipper, PE_SetPartsAlphaClipperPartsNumber),
	    HLL_EXPORT(GetComponentAlphaClipper, PartsEngine_GetComponentAlphaClipper),
	    HLL_EXPORT(SetComponentTextureFilterType, PartsEngine_SetComponentTextureFilterType),
	    HLL_EXPORT(GetComponentTextureFilterType, PartsEngine_GetComponentTextureFilterType),
	    HLL_EXPORT(SetComponentMipmap, PartsEngine_SetComponentMipmap),
	    HLL_EXPORT(IsComponentMipmap, PartsEngine_IsComponentMipmap),
	    HLL_EXPORT(SetComponentSpeedupRateByMessageSkip, PE_SetSpeedupRateByMessageSkip),
	    HLL_EXPORT(GetComponentSpeedupRateByMessageSkip, PE_GetSpeedupRateByMessageSkip),
	    HLL_EXPORT(AddComponentMotionPos, PartsEngine_AddComponentMotionPos),
	    HLL_EXPORT(AddComponentMotionAlpha, PE_AddMotionAlpha_curve),
	    HLL_EXPORT(AddComponentMotionCG, PartsEngine_AddComponentMotionCG),
	    HLL_EXPORT(AddComponentMotionCGTermination, PartsEngine_AddComponentMotionCGTermination),
	    HLL_EXPORT(AddComponentMotionHGaugeRate, PE_AddMotionHGaugeRate_curve),
	    HLL_EXPORT(AddComponentMotionVGaugeRate, PE_AddMotionVGaugeRate_curve),
	    HLL_EXPORT(AddComponentMotionNumeralNumber, PE_AddMotionNumeralNumber_curve),
	    HLL_EXPORT(AddComponentMotionMagX, PE_AddMotionMagX_curve),
	    HLL_EXPORT(AddComponentMotionMagY, PE_AddMotionMagY_curve),
	    HLL_EXPORT(AddComponentMotionRotateX, PE_AddMotionRotateX_curve),
	    HLL_EXPORT(AddComponentMotionRotateY, PE_AddMotionRotateY_curve),
	    HLL_EXPORT(AddComponentMotionRotateZ, PE_AddMotionRotateZ_curve),
	    HLL_EXPORT(AddComponentMotionVibrationSize, PE_AddMotionVibrationSize),
	    HLL_EXPORT(SuspendBuildView, PartsEngine_SuspendBuildView),
	    HLL_EXPORT(SuspendBuildViewAt, PartsEngine_SuspendBuildViewAt),
	    HLL_EXPORT(ResumeBuildView, PartsEngine_ResumeBuildView),
	    HLL_EXPORT(SetButtonSize, PartsEngine_SetButtonSize),
	    HLL_TODO_EXPORT(SetButtonDrag, PartsEngine_SetButtonDrag),
	    HLL_TODO_EXPORT(IsButtonDrag, PartsEngine_IsButtonDrag),
	    HLL_EXPORT(SetButtonEnable, PartsEngine_SetButtonEnable),
	    HLL_EXPORT(IsButtonEnable, PartsEngine_IsButtonEnable),
	    HLL_TODO_EXPORT(SetButtonPixelDecide, PartsEngine_SetButtonPixelDecide),
	    HLL_TODO_EXPORT(IsButtonPixelDecide, PartsEngine_IsButtonPixelDecide),
	    HLL_EXPORT(SetButtonColor, PartsEngine_SetButtonColor),
	    HLL_EXPORT(GetButtonR, PartsEngine_GetButtonR),
	    HLL_EXPORT(GetButtonG, PartsEngine_GetButtonG),
	    HLL_EXPORT(GetButtonB, PartsEngine_GetButtonB),
	    HLL_EXPORT(SetButtonFontProperty, PartsEngine_SetButtonFontProperty),
	    HLL_EXPORT(GetButtonFontProperty, PartsEngine_GetButtonFontProperty),
	    HLL_TODO_EXPORT(SetButtonOnCursorSoundNumber, PartsEngine_SetButtonOnCursorSoundNumber),
	    HLL_TODO_EXPORT(SetButtonClickSoundNumber, PartsEngine_SetButtonClickSoundNumber),
	    HLL_TODO_EXPORT(GetButtonOnCursorSoundNumber, PartsEngine_GetButtonOnCursorSoundNumber),
	    HLL_TODO_EXPORT(GetButtonClickSoundNumber, PartsEngine_GetButtonClickSoundNumber),
	    HLL_EXPORT(SetButtonCGName, PartsEngine_SetButtonCGName),
	    HLL_EXPORT(GetButtonCGName, PartsEngine_GetButtonCGName),
	    HLL_EXPORT(SetButtonText, PartsEngine_SetButtonText),
	    HLL_EXPORT(GetButtonText, PartsEngine_GetButtonText),
	    HLL_EXPORT(SetCheckBoxSize, PartsEngine_SetCheckBoxSize),
	    HLL_TODO_EXPORT(SetCheckBoxDrag, PartsEngine_SetCheckBoxDrag),
	    HLL_TODO_EXPORT(IsCheckBoxDrag, PartsEngine_IsCheckBoxDrag),
	    HLL_EXPORT(CheckBoxChecked, PE_CheckBoxChecked),
	    HLL_EXPORT(IsCheckBoxChecked, PE_IsCheckBoxChecked),
	    HLL_EXPORT(SetCheckBoxColor, PartsEngine_SetCheckBoxColor),
	    HLL_EXPORT(GetCheckBoxR, PartsEngine_GetCheckBoxR),
	    HLL_EXPORT(GetCheckBoxG, PartsEngine_GetCheckBoxG),
	    HLL_EXPORT(GetCheckBoxB, PartsEngine_GetCheckBoxB),
	    HLL_EXPORT(SetCheckBoxFontProperty, PartsEngine_SetCheckBoxFontProperty),
	    HLL_EXPORT(GetCheckBoxFontProperty, PartsEngine_GetCheckBoxFontProperty),
	    HLL_TODO_EXPORT(SetCheckBoxOnCursorSoundNumber, PartsEngine_SetCheckBoxOnCursorSoundNumber),
	    HLL_TODO_EXPORT(SetCheckBoxClickSoundNumber, PartsEngine_SetCheckBoxClickSoundNumber),
	    HLL_TODO_EXPORT(GetCheckBoxOnCursorSoundNumber, PartsEngine_GetCheckBoxOnCursorSoundNumber),
	    HLL_TODO_EXPORT(GetCheckBoxClickSoundNumber, PartsEngine_GetCheckBoxClickSoundNumber),
	    HLL_EXPORT(SetCheckBoxCGName, PartsEngine_SetCheckBoxCGName),
	    HLL_EXPORT(GetCheckBoxCGName, PartsEngine_GetCheckBoxCGName),
	    HLL_EXPORT(SetCheckBoxText, PartsEngine_SetCheckBoxText),
	    HLL_EXPORT(GetCheckBoxText, PartsEngine_GetCheckBoxText),
	    HLL_TODO_EXPORT(SetVScrollbarOnCursorSoundNumber, PartsEngine_SetVScrollbarOnCursorSoundNumber),
	    HLL_TODO_EXPORT(SetVScrollbarClickSoundNumber, PartsEngine_SetVScrollbarClickSoundNumber),
	    HLL_TODO_EXPORT(GetVScrollbarOnCursorSoundNumber, PartsEngine_GetVScrollbarOnCursorSoundNumber),
	    HLL_TODO_EXPORT(GetVScrollbarClickSoundNumber, PartsEngine_GetVScrollbarClickSoundNumber),
	    HLL_EXPORT(SetVScrollbarSize, PartsEngine_SetVScrollbarSize),
	    HLL_EXPORT(SetVScrollbarUpHeight, PartsEngine_SetVScrollbarUpHeight),
	    HLL_EXPORT(SetVScrollbarDownHeight, PartsEngine_SetVScrollbarDownHeight),
	    HLL_EXPORT(GetVScrollbarUpHeight, PartsEngine_GetVScrollbarUpHeight),
	    HLL_EXPORT(GetVScrollbarDownHeight, PartsEngine_GetVScrollbarDownHeight),
	    HLL_EXPORT(SetVScrollbarTotalSize, PE_SetVScrollbarTotalSize),
	    HLL_EXPORT(SetVScrollbarViewSize, PE_SetVScrollbarViewSize),
	    HLL_EXPORT(SetVScrollbarScrollPos, PE_SetVScrollbarScrollPos),
	    HLL_EXPORT(SetVScrollbarScrollRate, PE_SetVScrollbarScrollRate),
	    HLL_EXPORT(SetVScrollbarMoveSizeByButton, PE_SetVScrollbarMoveSizeByButton),
	    HLL_EXPORT(GetVScrollbarTotalSize, PE_GetVScrollbarTotalSize),
	    HLL_EXPORT(GetVScrollbarViewSize, PE_GetVScrollbarViewSize),
	    HLL_EXPORT(GetVScrollbarScrollPos, PE_GetVScrollbarScrollPos),
	    HLL_EXPORT(GetVScrollbarScrollRate, PE_GetVScrollbarScrollRate),
	    HLL_EXPORT(GetVScrollbarMoveSizeByButton, PE_GetVScrollbarMoveSizeByButton),
	    HLL_EXPORT(SetVScrollbarCGName, PartsEngine_SetVScrollbarCGName),
	    HLL_EXPORT(GetVScrollbarCGName, PartsEngine_GetVScrollbarCGName),
	    HLL_TODO_EXPORT(SetHScrollbarOnCursorSoundNumber, PartsEngine_SetHScrollbarOnCursorSoundNumber),
	    HLL_TODO_EXPORT(SetHScrollbarClickSoundNumber, PartsEngine_SetHScrollbarClickSoundNumber),
	    HLL_TODO_EXPORT(GetHScrollbarOnCursorSoundNumber, PartsEngine_GetHScrollbarOnCursorSoundNumber),
	    HLL_TODO_EXPORT(GetHScrollbarClickSoundNumber, PartsEngine_GetHScrollbarClickSoundNumber),
	    HLL_EXPORT(SetHScrollbarSize, PartsEngine_SetHScrollbarSize),
	    HLL_EXPORT(SetHScrollbarLeftWidth, PartsEngine_SetHScrollbarLeftWidth),
	    HLL_EXPORT(SetHScrollbarRightWidth, PartsEngine_SetHScrollbarRightWidth),
	    HLL_EXPORT(GetHScrollbarLeftWidth, PartsEngine_GetHScrollbarLeftWidth),
	    HLL_EXPORT(GetHScrollbarRightWidth, PartsEngine_GetHScrollbarRightWidth),
	    HLL_EXPORT(SetHScrollbarTotalSize, PE_SetHScrollbarTotalSize),
	    HLL_EXPORT(SetHScrollbarViewSize, PE_SetHScrollbarViewSize),
	    HLL_EXPORT(SetHScrollbarScrollPos, PE_SetHScrollbarScrollPos),
	    HLL_EXPORT(SetHScrollbarScrollRate, PE_SetHScrollbarScrollRate),
	    HLL_EXPORT(SetHScrollbarMoveSizeByButton, PE_SetHScrollbarMoveSizeByButton),
	    HLL_EXPORT(GetHScrollbarTotalSize, PE_GetHScrollbarTotalSize),
	    HLL_EXPORT(GetHScrollbarViewSize, PE_GetHScrollbarViewSize),
	    HLL_EXPORT(GetHScrollbarScrollPos, PE_GetHScrollbarScrollPos),
	    HLL_EXPORT(GetHScrollbarScrollRate, PE_GetHScrollbarScrollRate),
	    HLL_EXPORT(GetHScrollbarMoveSizeByButton, PE_GetHScrollbarMoveSizeByButton),
	    HLL_EXPORT(SetHScrollbarCGName, PartsEngine_SetHScrollbarCGName),
	    HLL_EXPORT(GetHScrollbarCGName, PartsEngine_GetHScrollbarCGName),
	    HLL_EXPORT(SetTextBoxSize, PartsEngine_SetTextBoxSize),
	    HLL_EXPORT(SetTextBoxFontProperty, PartsEngine_SetTextBoxFontProperty),
	    HLL_EXPORT(GetTextBoxFontProperty, PartsEngine_GetTextBoxFontProperty),
	    HLL_EXPORT(SetTextBoxText, PartsEngine_SetTextBoxText),
	    HLL_EXPORT(GetTextBoxText, PartsEngine_GetTextBoxText),
	    HLL_EXPORT(SetTextBoxMaxTextLength, PartsEngine_SetTextBoxMaxTextLength),
	    HLL_EXPORT(GetTextBoxMaxTextLength, PartsEngine_GetTextBoxMaxTextLength),
	    HLL_EXPORT(SetTextBoxSelectColor, PartsEngine_SetTextBoxSelectColor),
	    HLL_EXPORT(GetTextBoxSelectR, PartsEngine_GetTextBoxSelectR),
	    HLL_EXPORT(GetTextBoxSelectG, PartsEngine_GetTextBoxSelectG),
	    HLL_EXPORT(GetTextBoxSelectB, PartsEngine_GetTextBoxSelectB),
	    HLL_EXPORT(SetTextBoxCGName, PartsEngine_SetTextBoxCGName),
	    HLL_EXPORT(GetTextBoxCGName, PartsEngine_GetTextBoxCGName),
	    HLL_TODO_EXPORT(OpenTextBoxIME, PartsEngine_OpenTextBoxIME),
	    HLL_TODO_EXPORT(CloseTextBoxIME, PartsEngine_CloseTextBoxIME),
	    HLL_EXPORT(SetListBoxSize, PartsEngine_SetListBoxSize),
	    HLL_EXPORT(SetListBoxLineHeight, PartsEngine_SetListBoxLineHeight),
	    HLL_EXPORT(GetListBoxLineHeight, PartsEngine_GetListBoxLineHeight),
	    HLL_EXPORT(SetListBoxMargin, PartsEngine_SetListBoxMargin),
	    HLL_EXPORT(GetListBoxWidthMargin, PartsEngine_GetListBoxWidthMargin),
	    HLL_EXPORT(GetListBoxHeightMargin, PartsEngine_GetListBoxHeightMargin),
	    HLL_EXPORT(SetListBoxCGName, PartsEngine_SetListBoxCGName),
	    HLL_EXPORT(GetListBoxCGName, PartsEngine_GetListBoxCGName),
	    HLL_EXPORT(SetListBoxScrollPos, PartsEngine_SetListBoxScrollPos),
	    HLL_EXPORT(GetListBoxScrollPos, PartsEngine_GetListBoxScrollPos),
	    HLL_EXPORT(AddListBoxItem, PartsEngine_AddListBoxItem),
	    HLL_EXPORT(InsertListBoxItem, PartsEngine_InsertListBoxItem),
	    HLL_EXPORT(SetListBoxItem, PartsEngine_SetListBoxItem),
	    HLL_EXPORT(GetListBoxItemCount, PartsEngine_GetListBoxItemCount),
	    HLL_EXPORT(GetListBoxItem, PartsEngine_GetListBoxItem),
	    HLL_EXPORT(EraseListBoxItem, PartsEngine_EraseListBoxItem),
	    HLL_EXPORT(ClearListBoxItem, PartsEngine_ClearListBoxItem),
	    HLL_EXPORT(GetListBoxOnCursorItemIndex, PartsEngine_GetListBoxOnCursorItemIndex),
	    HLL_EXPORT(GetListBoxOnCursorItem, PartsEngine_GetListBoxOnCursorItem),
	    HLL_EXPORT(SetListBoxFontProperty, PartsEngine_SetListBoxFontProperty),
	    HLL_EXPORT(GetListBoxFontProperty, PartsEngine_GetListBoxFontProperty),
	    HLL_EXPORT(SetListBoxSelectIndex, PartsEngine_SetListBoxSelectIndex),
	    HLL_EXPORT(GetListBoxSelectIndex, PartsEngine_GetListBoxSelectIndex),
	    HLL_EXPORT(SetComboBoxSize, PartsEngine_SetComboBoxSize),
	    HLL_EXPORT(SetComboBoxTextMargin, PartsEngine_SetComboBoxTextMargin),
	    HLL_EXPORT(GetComboBoxTextWidthMargin, PartsEngine_GetComboBoxTextWidthMargin),
	    HLL_EXPORT(GetComboBoxTextHeightMargin, PartsEngine_GetComboBoxTextHeightMargin),
	    HLL_EXPORT(SetComboBoxCGName, PartsEngine_SetComboBoxCGName),
	    HLL_EXPORT(GetComboBoxCGName, PartsEngine_GetComboBoxCGName),
	    HLL_EXPORT(SetComboBoxText, PartsEngine_SetComboBoxText),
	    HLL_EXPORT(GetComboBoxText, PartsEngine_GetComboBoxText),
	    HLL_EXPORT(SetComboBoxFontProperty, PartsEngine_SetComboBoxFontProperty),
	    HLL_EXPORT(GetComboBoxFontProperty, PartsEngine_GetComboBoxFontProperty),
	    HLL_EXPORT(SetMultiTextBoxSize, PartsEngine_SetMultiTextBoxSize),
	    HLL_EXPORT(SetMultiTextBoxFontProperty, PartsEngine_SetMultiTextBoxFontProperty),
	    HLL_EXPORT(GetMultiTextBoxFontProperty, PartsEngine_GetMultiTextBoxFontProperty),
	    HLL_EXPORT(SetMultiTextBoxText, PartsEngine_SetMultiTextBoxText),
	    HLL_EXPORT(GetMultiTextBoxText, PartsEngine_GetMultiTextBoxText),
	    HLL_EXPORT(SetMultiTextBoxMaxTextLength, PartsEngine_SetMultiTextBoxMaxTextLength),
	    HLL_EXPORT(GetMultiTextBoxMaxTextLength, PartsEngine_GetMultiTextBoxMaxTextLength),
	    HLL_EXPORT(SetMultiTextBoxSelectColor, PartsEngine_SetMultiTextBoxSelectColor),
	    HLL_EXPORT(GetMultiTextBoxSelectR, PartsEngine_GetMultiTextBoxSelectR),
	    HLL_EXPORT(GetMultiTextBoxSelectG, PartsEngine_GetMultiTextBoxSelectG),
	    HLL_EXPORT(GetMultiTextBoxSelectB, PartsEngine_GetMultiTextBoxSelectB),
	    HLL_EXPORT(SetMultiTextBoxCGName, PartsEngine_SetMultiTextBoxCGName),
	    HLL_EXPORT(GetMultiTextBoxCGName, PartsEngine_GetMultiTextBoxCGName),
	    HLL_EXPORT(SetLayoutBoxLayoutType, PE_SetLayoutBoxLayoutType),
	    HLL_EXPORT(GetLayoutBoxLayoutType, PE_GetLayoutBoxLayoutType),
	    HLL_EXPORT(SetLayoutBoxReturn, PE_SetLayoutBoxReturn),
	    HLL_EXPORT(IsLayoutBoxReturn, PE_IsLayoutBoxReturn),
	    HLL_EXPORT(GetLayoutBoxReturnSize, PE_GetLayoutBoxReturnSize),
	    HLL_EXPORT(SetLayoutBoxAlign, PE_SetLayoutBoxAlign),
	    HLL_EXPORT(GetLayoutBoxAlign, PE_GetLayoutBoxAlign),
	    HLL_EXPORT(Parts_SetPartsCG, PE_SetPartsCG),
	    HLL_EXPORT(Parts_GetPartsCGName, PE_GetPartsCGName),
	    HLL_EXPORT(Parts_SetPartsCGSurfaceArea, PE_SetPartsCGSurfaceArea),
	    HLL_EXPORT(Parts_SetLoopCG, PE_SetLoopCG),
	    HLL_EXPORT(Parts_SetLoopCGSurfaceArea, PE_SetLoopCGSurfaceArea),
	    HLL_EXPORT(Parts_SetText, PE_SetText),
	    HLL_EXPORT(Parts_AddPartsText, PE_AddPartsText),
	    HLL_EXPORT(Parts_DeletePartsTopTextLine, PartsEngine_Parts_DeletePartsTopTextLine),
	    HLL_EXPORT(Parts_SetPartsTextSurfaceArea, PE_SetPartsTextSurfaceArea),
	    HLL_EXPORT(Parts_SetPartsTextHighlight, PartsEngine_Parts_SetPartsTextHighlight),
	    HLL_EXPORT(Parts_AddPartsTextHighlight, PartsEngine_Parts_AddPartsTextHighlight),
	    HLL_EXPORT(Parts_ClearPartsTextHighlight, PartsEngine_Parts_ClearPartsTextHighlight),
	    HLL_EXPORT(Parts_SetPartsTextCountReturn, PartsEngine_Parts_SetPartsTextCountReturn),
	    HLL_EXPORT(Parts_GetPartsTextCountReturn, PartsEngine_Parts_GetPartsTextCountReturn),
	    HLL_EXPORT(Parts_SetFont, PE_SetFont),
	    HLL_EXPORT(Parts_SetPartsFontType, PE_SetPartsFontType),
	    HLL_EXPORT(Parts_SetPartsFontSize, PE_SetPartsFontSize),
	    HLL_EXPORT(Parts_SetPartsFontColor, PE_SetPartsFontColor),
	    HLL_EXPORT(Parts_SetPartsFontBoldWeight, PE_SetPartsFontBoldWeight),
	    HLL_EXPORT(Parts_SetPartsFontEdgeColor, PE_SetPartsFontEdgeColor),
	    HLL_EXPORT(Parts_SetPartsFontEdgeWeight, PE_SetPartsFontEdgeWeight),
	    HLL_EXPORT(Parts_SetTextCharSpace, PE_SetTextCharSpace),
	    HLL_EXPORT(Parts_SetTextLineSpace, PE_SetTextLineSpace),
	    HLL_EXPORT(Parts_SetHGaugeCG, PE_SetHGaugeCG),
	    HLL_EXPORT(Parts_SetHGaugeRate, PE_SetHGaugeRate),
	    HLL_EXPORT(Parts_SetVGaugeCG, PE_SetVGaugeCG),
	    HLL_EXPORT(Parts_SetVGaugeRate, PE_SetVGaugeRate),
	    HLL_EXPORT(Parts_SetHGaugeSurfaceArea, PE_SetHGaugeSurfaceArea),
	    HLL_EXPORT(Parts_SetVGaugeSurfaceArea, PE_SetVGaugeSurfaceArea),
	    HLL_EXPORT(Parts_SetNumeralCG, PE_SetNumeralCG),
	    HLL_EXPORT(Parts_SetNumeralLinkedCGNumberWidthWidthList, PE_SetNumeralLinkedCGNumberWidthWidthList),
	    HLL_TODO_EXPORT(Parts_SetNumeralFont, PartsEngine_Parts_SetNumeralFont),
	    HLL_EXPORT(Parts_SetNumeralNumber, PE_SetNumeralNumber),
	    HLL_EXPORT(Parts_SetNumeralShowComma, PE_SetNumeralShowComma),
	    HLL_EXPORT(Parts_SetNumeralSpace, PE_SetNumeralSpace),
	    HLL_EXPORT(Parts_SetNumeralLength, PE_SetNumeralLength),
	    HLL_EXPORT(Parts_SetNumeralSurfaceArea, PE_SetNumeralSurfaceArea),
	    HLL_EXPORT(Parts_SetPartsRectangleDetectionSize, PE_SetPartsRectangleDetectionSize),
	    HLL_EXPORT(Parts_SetPartsRectangleDetectionSurfaceArea, PartsEngine_Parts_SetPartsRectangleDetectionSurfaceArea),
	    HLL_EXPORT(Parts_SetPartsCGDetectionSize, PE_SetPartsCGDetectionSize),
	    HLL_EXPORT(Parts_SetPartsCGDetectionSurfaceArea, PartsEngine_Parts_SetPartsCGDetectionSurfaceArea),
	    HLL_EXPORT(Parts_SetPartsFlat, PE_SetPartsFlat),
	    HLL_EXPORT(Parts_IsPartsFlatEnd, PE_IsPartsFlatEnd),
	    HLL_EXPORT(Parts_GetPartsFlatCurrentFrameNumber, PE_GetPartsFlatCurrentFrameNumber),
	    HLL_EXPORT(Parts_BackPartsFlatBeginFrame, PE_BackPartsFlatBeginFrame),
	    HLL_EXPORT(Parts_StepPartsFlatFinalFrame, PE_StepPartsFlatFinalFrame),
	    HLL_EXPORT(Parts_SetPartsFlatSurfaceArea, PE_SetPartsFlatSurfaceArea),
	    HLL_EXPORT(Parts_SetPartsFlatAndStop, PE_SetPartsFlatAndStop),
	    HLL_EXPORT(Parts_StopPartsFlat, PE_StopPartsFlat),
	    HLL_EXPORT(Parts_StartPartsFlat, PE_StartPartsFlat),
	    HLL_EXPORT(Parts_GoFramePartsFlat, PE_GoFramePartsFlat),
	    HLL_EXPORT(Parts_GetPartsFlatEndFrame, PE_GetPartsFlatEndFrame),
	    HLL_EXPORT(Parts_ExistsFlatFile, PE_ExistsFlatFile),
	    HLL_EXPORT(Parts_GetPartsFlatDataInfo, PartsEngine_Parts_GetPartsFlatDataInfo),
	    HLL_EXPORT(Parts_ChangeFlatCG, PE_Parts_ChangeFlatCG),
	    HLL_EXPORT(Parts_ChangeFlatSound, PartsEngine_Parts_ChangeFlatSound),
	    HLL_EXPORT(Parts_ClearPartsConstructionProcess, PE_ClearPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddCreateToPartsConstructionProcess, PE_AddCreateToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddCreatePixelOnlyToPartsConstructionProcess, PE_AddCreatePixelOnlyToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddCreateCGToProcess, PE_AddCreateCGToProcess),
	    HLL_EXPORT(Parts_AddFillToPartsConstructionProcess, PE_AddFillToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddFillAlphaColorToPartsConstructionProcess, PE_AddFillAlphaColorToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddFillAMapToPartsConstructionProcess, PE_AddFillAMapToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddFillWithAlphaToPartsConstructionProcess, PE_AddFillWithAlphaToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddFillGradationHorizonToPartsConstructionProcess, PartsEngine_Parts_AddFillGradationHorizonToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddDrawRectToPartsConstructionProcess, PE_AddDrawRectToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddDrawCutCGToPartsConstructionProcess, PE_AddDrawCutCGToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddCopyCutCGToPartsConstructionProcess, PE_AddCopyCutCGToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddGrayFilterToPartsConstructionProcess, PE_AddGrayFilterToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddAddFilterToPartsConstructionProcess, PartsEngine_Parts_AddAddFilterToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddMulFilterToPartsConstructionProcess, PartsEngine_Parts_AddMulFilterToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddDrawLineToPartsConstructionProcess, PartsEngine_Parts_AddDrawLineToPartsConstructionProcess),
	    HLL_EXPORT(Parts_BuildPartsConstructionProcess, PE_BuildPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddDrawTextToPartsConstructionProcess, PE_AddDrawTextToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddCopyTextToPartsConstructionProcess, PE_AddCopyTextToPartsConstructionProcess),
	    HLL_EXPORT(Parts_SetPartsConstructionSurfaceArea, PE_SetPartsConstructionSurfaceArea),
	    HLL_EXPORT(Parts_CreateParts3DLayerPluginID, PE_CreateParts3DLayerPluginID),
	    HLL_EXPORT(Parts_GetParts3DLayerPluginID, PE_GetParts3DLayerPluginID),
	    HLL_EXPORT(Parts_ReleaseParts3DLayerPluginID, PE_ReleaseParts3DLayerPluginID),
	    HLL_EXPORT(Parts_SetPassCursor, PE_SetPassCursor),
	    HLL_EXPORT(Parts_SetClickable, PE_SetClickable),
	    HLL_EXPORT(Parts_SetResetTimerByChangeInputStatus, PartsEngine_Parts_SetResetTimerByChangeInputStatus),
	    HLL_EXPORT(Parts_SetDrag, PE_SetDrag),
	    HLL_EXPORT(Parts_SetParentPartsNumber, PE_SetParentPartsNumber),
	    HLL_EXPORT(Parts_SetInputState, PE_SetInputState),
	    HLL_EXPORT(Parts_SetOnCursorShowLinkPartsNumber, PE_SetOnCursorShowLinkPartsNumber),
	    HLL_TODO_EXPORT(Parts_SetSoundNumber, PartsEngine_Parts_SetSoundNumber),
	    HLL_EXPORT(Parts_SetPartsPixelDecide, PE_SetPartsPixelDecide),
	    HLL_EXPORT(Parts_GetPartsPassCursor, PE_GetPartsPassCursor),
	    HLL_EXPORT(Parts_GetPartsClickable, PE_GetPartsClickable),
	    HLL_EXPORT(Parts_GetResetTimerByChangeInputStatus, PartsEngine_Parts_GetResetTimerByChangeInputStatus),
	    HLL_EXPORT(Parts_GetPartsDrag, PartsEngine_Parts_GetPartsDrag),
	    HLL_EXPORT(Parts_GetInputState, PE_GetInputState),
	    HLL_TODO_EXPORT(Parts_GetSoundNumber, PartsEngine_Parts_GetSoundNumber),
	    HLL_EXPORT(Parts_IsPartsPixelDecide, PartsEngine_Parts_IsPartsPixelDecide),
	    HLL_EXPORT(Parts_IsCursorIn, PE_IsCursorIn),
	    HLL_EXPORT(SaveParts, PartsEngine_SaveParts),
	    HLL_EXPORT(LoadParts, PartsEngine_LoadParts),
	    HLL_EXPORT(GetActiveParts, PartsEngine_GetActiveParts),
	    HLL_EXPORT(SetClickMissSoundName, PartsEngine_SetClickMissSoundName),
	    HLL_EXPORT(GetClickMissSoundName, PartsEngine_GetClickMissSoundName),
	    HLL_EXPORT(IsExistActivity, PE_IsExistActivity),
	    HLL_EXPORT(CreateActivity, PE_CreateActivity),
	    HLL_EXPORT(SaveActivityEXText, PartsEngine_SaveActivityEXText),
	    HLL_EXPORT(LoadActivityEXText, PartsEngine_LoadActivityEXText),
	    HLL_EXPORT(ReadActivityFile, PE_ReadActivityFile),
	    HLL_EXPORT(WriteActivityFile, PartsEngine_WriteActivityFile),
	    HLL_EXPORT(IsExistActivityFile, PE_IsExistActivityFile),
	    HLL_EXPORT(AddActivityParts, PE_AddActivityParts),
	    HLL_EXPORT(RemoveActivityParts, PE_RemoveActivityParts),
	    HLL_EXPORT(RemoveAllActivityParts, PE_RemoveAllActivityParts),
	    HLL_EXPORT(NumofActivityParts, PE_NumofActivityParts),
	    HLL_EXPORT(GetActivityParts, PE_GetActivityParts),
	    HLL_EXPORT(IsExistActivityPartsByName, PE_IsExistActivityPartsByName),
	    HLL_EXPORT(IsExistActivityPartsByNumber, PE_IsExistActivityPartsByNumber),
	    HLL_EXPORT(GetActivityPartsNumber, PE_GetActivityPartsNumber),
	    HLL_EXPORT(GetActivityPartsName, PE_GetActivityPartsName),
	    HLL_EXPORT(AddActivityCloseParts, PE_AddActivityCloseParts),
	    HLL_EXPORT(RemoveActivityCloseParts, PE_RemoveActivityCloseParts),
	    HLL_EXPORT(RemoveAllActivityCloseParts, PE_RemoveAllActivityCloseParts),
	    HLL_EXPORT(IsExistActivityCloseParts, PE_IsExistActivityCloseParts),
	    HLL_EXPORT(SetActivityIntentData, PE_SetActivityIntentData),
	    HLL_EXPORT(AddActivityIntentDataDestination, PE_AddActivityIntentDataDestination),
	    HLL_EXPORT(IsExistActivityIntentData, PE_IsExistActivityIntentData),
	    HLL_EXPORT(NumofActivityIntentDataDestination, PE_NumofActivityIntentDataDestination),
	    HLL_EXPORT(GetActivityIntentDataDestination, PE_GetActivityIntentDataDestination),
	    HLL_EXPORT(GetActivityIntentDataType, PE_GetActivityIntentDataType),
	    HLL_EXPORT(SetActivityEndKey, PE_SetActivityEndKey),
	    HLL_EXPORT(EraseActivityEndKey, PE_EraseActivityEndKey),
	    HLL_EXPORT(IsExistActivityEndKey, PE_IsExistActivityEndKey),
	    HLL_EXPORT(NumofActivityEndKey, PE_NumofActivityEndKey),
	    HLL_EXPORT(GetActivityEndKey, PE_GetActivityEndKey),
	    HLL_EXPORT(GetComponentAbsolutePos, PartsEngine_GetComponentAbsolutePos),
	    HLL_EXPORT(SetComponentScrollPosXLinkNumber, PartsEngine_SetComponentScrollPosXLinkNumber),
	    HLL_EXPORT(SetComponentScrollPosYLinkNumber, PartsEngine_SetComponentScrollPosYLinkNumber),
	    HLL_EXPORT(GetComponentScrollPosXLinkNumber, PartsEngine_GetComponentScrollPosXLinkNumber),
	    HLL_EXPORT(GetComponentScrollPosYLinkNumber, PartsEngine_GetComponentScrollPosYLinkNumber),
	    HLL_EXPORT(SetComponentScrollAlphaLinkNumber, PartsEngine_SetComponentScrollAlphaLinkNumber),
	    HLL_EXPORT(GetComponentScrollAlphaLinkNumber, PartsEngine_GetComponentScrollAlphaLinkNumber),
	    HLL_EXPORT(SetComponentCheckBoxShowLinkNumber, PartsEngine_SetComponentCheckBoxShowLinkNumber),
	    HLL_EXPORT(GetComponentCheckBoxShowLinkNumber, PartsEngine_GetComponentCheckBoxShowLinkNumber),
	    HLL_EXPORT(IsExistChild, PartsEngine_IsExistChild),
	    HLL_EXPORT(ClearChild, PartsEngine_ClearChild),
	    HLL_EXPORT(InsertChild, PartsEngine_InsertChild),
	    HLL_EXPORT(RemoveChild, PartsEngine_RemoveChild),
	    HLL_EXPORT(NumofChild, PartsEngine_NumofChild),
	    HLL_EXPORT(GetChildIndex, PartsEngine_GetChildIndex),
	    HLL_EXPORT(GetChild, PartsEngine_GetChild),
	    HLL_EXPORT(AddComponentMotionAddColor, PartsEngine_AddComponentMotionAddColor),
	    HLL_EXPORT(AddComponentMotionMulColor, PartsEngine_AddComponentMotionMulColor),
	    HLL_EXPORT(Parts_SetSoundName, PartsEngine_Parts_SetSoundName),
	    HLL_EXPORT(Parts_GetSoundName, PartsEngine_Parts_GetSoundName),
	    HLL_EXPORT(Parts_SetPosForRate, PartsEngine_Parts_SetPosForRate),
	    HLL_EXPORT(Parts_IsPosForRate, PartsEngine_Parts_IsPosForRate),
	    HLL_EXPORT(SetButtonFlatName, PartsEngine_SetButtonFlatName),
	    HLL_EXPORT(GetButtonFlatName, PartsEngine_GetButtonFlatName),
	    HLL_EXPORT(SetButtonTextOriginPosMode, PartsEngine_SetButtonTextOriginPosMode),
	    HLL_EXPORT(GetButtonTextOriginPosMode, PartsEngine_GetButtonTextOriginPosMode),
	    HLL_EXPORT(SetButtonCharSpace, PartsEngine_SetButtonCharSpace),
	    HLL_EXPORT(GetButtonCharSpace, PartsEngine_GetButtonCharSpace),
	    HLL_EXPORT(SetButtonLineSpace, PartsEngine_SetButtonLineSpace),
	    HLL_EXPORT(GetButtonLineSpace, PartsEngine_GetButtonLineSpace),
	    HLL_EXPORT(GetCheckBoxButtonWidth, PartsEngine_GetCheckBoxButtonWidth),
	    HLL_EXPORT(GetCheckBoxButtonHeight, PartsEngine_GetCheckBoxButtonHeight),
	    HLL_EXPORT(SetCheckBoxFlatName, PartsEngine_SetCheckBoxFlatName),
	    HLL_EXPORT(GetCheckBoxFlatName, PartsEngine_GetCheckBoxFlatName),
	    HLL_EXPORT(SetCheckBoxTextOriginPosMode, PartsEngine_SetCheckBoxTextOriginPosMode),
	    HLL_EXPORT(GetCheckBoxTextOriginPosMode, PartsEngine_GetCheckBoxTextOriginPosMode),
	    HLL_EXPORT(SetCheckBoxButtonMode, PartsEngine_SetCheckBoxButtonMode),
	    HLL_EXPORT(IsCheckBoxButtonMode, PartsEngine_IsCheckBoxButtonMode),
	    HLL_EXPORT(SetCheckBoxCharSpace, PartsEngine_SetCheckBoxCharSpace),
	    HLL_EXPORT(GetCheckBoxCharSpace, PartsEngine_GetCheckBoxCharSpace),
	    HLL_EXPORT(SetCheckBoxLineSpace, PartsEngine_SetCheckBoxLineSpace),
	    HLL_EXPORT(GetCheckBoxLineSpace, PartsEngine_GetCheckBoxLineSpace),
	    HLL_EXPORT(SetVScrollbarFlatName, PartsEngine_SetVScrollbarFlatName),
	    HLL_EXPORT(GetVScrollbarFlatName, PartsEngine_GetVScrollbarFlatName),
	    HLL_EXPORT(SetHScrollbarFlatName, PartsEngine_SetHScrollbarFlatName),
	    HLL_EXPORT(GetHScrollbarFlatName, PartsEngine_GetHScrollbarFlatName),
	    HLL_EXPORT(SetTextBoxReadOnly, PartsEngine_SetTextBoxReadOnly),
	    HLL_EXPORT(IsTextBoxReadOnly, PartsEngine_IsTextBoxReadOnly),
	    HLL_EXPORT(SetTextBoxBGColor, PartsEngine_SetTextBoxBGColor),
	    HLL_EXPORT(GetTextBoxBGR, PartsEngine_GetTextBoxBGR),
	    HLL_EXPORT(GetTextBoxBGG, PartsEngine_GetTextBoxBGG),
	    HLL_EXPORT(GetTextBoxBGB, PartsEngine_GetTextBoxBGB),
	    HLL_EXPORT(SetTextBoxReadOnlyBGColor, PartsEngine_SetTextBoxReadOnlyBGColor),
	    HLL_EXPORT(GetTextBoxReadOnlyBGR, PartsEngine_GetTextBoxReadOnlyBGR),
	    HLL_EXPORT(GetTextBoxReadOnlyBGG, PartsEngine_GetTextBoxReadOnlyBGG),
	    HLL_EXPORT(GetTextBoxReadOnlyBGB, PartsEngine_GetTextBoxReadOnlyBGB),
	    HLL_EXPORT(SetTextBoxFrameColor, PartsEngine_SetTextBoxFrameColor),
	    HLL_EXPORT(GetTextBoxFrameR, PartsEngine_GetTextBoxFrameR),
	    HLL_EXPORT(GetTextBoxFrameG, PartsEngine_GetTextBoxFrameG),
	    HLL_EXPORT(GetTextBoxFrameB, PartsEngine_GetTextBoxFrameB),
	    HLL_EXPORT(SetTextBoxCharSpace, PartsEngine_SetTextBoxCharSpace),
	    HLL_EXPORT(GetTextBoxCharSpace, PartsEngine_GetTextBoxCharSpace),
	    HLL_EXPORT(SetOpenTextBoxIME, PartsEngine_SetOpenTextBoxIME),
	    HLL_EXPORT(IsOpenTextBoxIME, PartsEngine_IsOpenTextBoxIME),
	    HLL_EXPORT(SelectTextBoxAll, PartsEngine_SelectTextBoxAll),
	    HLL_EXPORT(SetListBoxCharSpace, PartsEngine_SetListBoxCharSpace),
	    HLL_EXPORT(GetListBoxCharSpace, PartsEngine_GetListBoxCharSpace),
	    HLL_EXPORT(SetComboBoxCharSpace, PartsEngine_SetComboBoxCharSpace),
	    HLL_EXPORT(GetComboBoxCharSpace, PartsEngine_GetComboBoxCharSpace),
	    HLL_EXPORT(SetMultiTextBoxReadOnly, PartsEngine_SetMultiTextBoxReadOnly),
	    HLL_EXPORT(IsMultiTextBoxReadOnly, PartsEngine_IsMultiTextBoxReadOnly),
	    HLL_EXPORT(SetMultiTextBoxBGColor, PartsEngine_SetMultiTextBoxBGColor),
	    HLL_EXPORT(GetMultiTextBoxBGR, PartsEngine_GetMultiTextBoxBGR),
	    HLL_EXPORT(GetMultiTextBoxBGG, PartsEngine_GetMultiTextBoxBGG),
	    HLL_EXPORT(GetMultiTextBoxBGB, PartsEngine_GetMultiTextBoxBGB),
	    HLL_EXPORT(SetMultiTextBoxReadOnlyBGColor, PartsEngine_SetMultiTextBoxReadOnlyBGColor),
	    HLL_EXPORT(GetMultiTextBoxReadOnlyBGR, PartsEngine_GetMultiTextBoxReadOnlyBGR),
	    HLL_EXPORT(GetMultiTextBoxReadOnlyBGG, PartsEngine_GetMultiTextBoxReadOnlyBGG),
	    HLL_EXPORT(GetMultiTextBoxReadOnlyBGB, PartsEngine_GetMultiTextBoxReadOnlyBGB),
	    HLL_EXPORT(SetMultiTextBoxFrameColor, PartsEngine_SetMultiTextBoxFrameColor),
	    HLL_EXPORT(GetMultiTextBoxFrameR, PartsEngine_GetMultiTextBoxFrameR),
	    HLL_EXPORT(GetMultiTextBoxFrameG, PartsEngine_GetMultiTextBoxFrameG),
	    HLL_EXPORT(GetMultiTextBoxFrameB, PartsEngine_GetMultiTextBoxFrameB),
	    HLL_EXPORT(SetMultiTextBoxCharSpace, PartsEngine_SetMultiTextBoxCharSpace),
	    HLL_EXPORT(GetMultiTextBoxCharSpace, PartsEngine_GetMultiTextBoxCharSpace),
	    HLL_EXPORT(SetMultiTextBoxLineSpace, PartsEngine_SetMultiTextBoxLineSpace),
	    HLL_EXPORT(GetMultiTextBoxLineSpace, PartsEngine_GetMultiTextBoxLineSpace),
	    HLL_EXPORT(SetLayoutBoxReturnSizeForRate, PartsEngine_SetLayoutBoxReturnSizeForRate),
	    HLL_EXPORT(IsLayoutBoxReturnSizeForRate, PartsEngine_IsLayoutBoxReturnSizeForRate),
	    HLL_EXPORT(IsRadioButtonBoxExistGUI, PartsEngine_IsRadioButtonBoxExistGUI),
	    HLL_EXPORT(ClearRadioButtonBoxChild, PartsEngine_ClearRadioButtonBoxChild),
	    HLL_EXPORT(AddRadioButtonBoxChild, PartsEngine_AddRadioButtonBoxChild),
	    HLL_EXPORT(RemoveRadioButtonBoxChild, PartsEngine_RemoveRadioButtonBoxChild),
	    HLL_EXPORT(NumofRadioButtonBoxChild, PartsEngine_NumofRadioButtonBoxChild),
	    HLL_EXPORT(GetRadioButtonBoxChild, PartsEngine_GetRadioButtonBoxChild),
	    HLL_EXPORT(Parts_GetPartsCGDeform, PartsEngine_Parts_GetPartsCGDeform),
	    HLL_EXPORT(GetLoopCGSurfaceArea, PartsEngine_GetLoopCGSurfaceArea),
	    HLL_EXPORT(GetLoopCGCGName, PartsEngine_GetLoopCGCGName),
	    HLL_EXPORT(GetLoopCGStartNo, PartsEngine_GetLoopCGStartNo),
	    HLL_EXPORT(GetLoopCGNumofCG, PartsEngine_GetLoopCGNumofCG),
	    HLL_EXPORT(Parts_GetLoopCGTimeParCG, PartsEngine_Parts_GetLoopCGTimeParCG),
	    HLL_EXPORT(GetPartsTextSurfaceArea, PartsEngine_GetPartsTextSurfaceArea),
	    HLL_EXPORT(Parts_SetTextShowTime, PartsEngine_Parts_SetTextShowTime),
	    HLL_EXPORT(Parts_GetTextShowTime, PartsEngine_Parts_GetTextShowTime),
	    HLL_EXPORT(Parts_SetTextPos, PartsEngine_Parts_SetTextPos),
	    HLL_EXPORT(Parts_GetTextPos, PartsEngine_Parts_GetTextPos),
	    HLL_EXPORT(Parts_SetTextEnableTag, PartsEngine_Parts_SetTextEnableTag),
	    HLL_EXPORT(Parts_IsTextEnableTag, PartsEngine_Parts_IsTextEnableTag),
	    HLL_EXPORT(GetPartsTextFontProperty, PE_GetPartsTextFontProperty),
	    HLL_EXPORT(Parts_GetTextCharSpace, PE_Parts_GetTextCharSpace),
	    HLL_EXPORT(Parts_GetTextLineSpace, PE_Parts_GetTextLineSpace),
	    HLL_EXPORT(Parts_SetRubyFont, PartsEngine_Parts_SetRubyFont),
	    HLL_EXPORT(Parts_GetRubyFont, PartsEngine_Parts_GetRubyFont),
	    HLL_EXPORT(Parts_SetRubyCharSpace, PartsEngine_Parts_SetRubyCharSpace),
	    HLL_EXPORT(Parts_GetRubyCharSpace, PartsEngine_Parts_GetRubyCharSpace),
	    HLL_EXPORT(Parts_GetHGaugeCG, PartsEngine_Parts_GetHGaugeCG),
	    HLL_EXPORT(Parts_GetHGaugeNumerator, PartsEngine_Parts_GetHGaugeNumerator),
	    HLL_EXPORT(Parts_GetHGaugeDenominator, PartsEngine_Parts_GetHGaugeDenominator),
	    HLL_EXPORT(GetHGaugeSurfaceArea, PartsEngine_GetHGaugeSurfaceArea),
	    HLL_EXPORT(Parts_GetVGaugeCG, PartsEngine_Parts_GetVGaugeCG),
	    HLL_EXPORT(Parts_GetVGaugeNumerator, PartsEngine_Parts_GetVGaugeNumerator),
	    HLL_EXPORT(Parts_GetVGaugeDenominator, PartsEngine_Parts_GetVGaugeDenominator),
	    HLL_EXPORT(GetVGaugeSurfaceArea, PartsEngine_GetVGaugeSurfaceArea),
	    HLL_EXPORT(Parts_GetNumeralCGName, PartsEngine_Parts_GetNumeralCGName),
	    HLL_EXPORT(GetNumeralCGNumberWidthList, PartsEngine_GetNumeralCGNumberWidthList),
	    HLL_EXPORT(GetNumeralFont, PartsEngine_GetNumeralFont),
	    HLL_EXPORT(SetNumeralFullPitch, PartsEngine_SetNumeralFullPitch),
	    HLL_EXPORT(IsNumerarlFullPitch, PartsEngine_IsNumerarlFullPitch),
	    HLL_EXPORT(Parts_GetNumeralNumber, PartsEngine_Parts_GetNumeralNumber),
	    HLL_EXPORT(Parts_IsNumeralShowComma, PartsEngine_Parts_IsNumeralShowComma),
	    HLL_EXPORT(Parts_GetNumeralSpace, PartsEngine_Parts_GetNumeralSpace),
	    HLL_EXPORT(GetNumeralLength, PartsEngine_GetNumeralLength),
	    HLL_EXPORT(GetNumeralSurfaceArea, PartsEngine_GetNumeralSurfaceArea),
	    HLL_EXPORT(SetNumeralShowType, PartsEngine_SetNumeralShowType),
	    HLL_EXPORT(Parts_GetNumeralCGType, PartsEngine_Parts_GetNumeralCGType),
	    HLL_EXPORT(SetNumeralShowPadding, PartsEngine_SetNumeralShowPadding),
	    HLL_EXPORT(IsNumeralShowPadding, PartsEngine_IsNumeralShowPadding),
	    HLL_EXPORT(SetRectangleDetectionPoint, PartsEngine_SetRectangleDetectionPoint),
	    HLL_EXPORT(GetRectangleDetectionPoint, PartsEngine_GetRectangleDetectionPoint),
	    HLL_EXPORT(GetRectangleDetectionSurfaceArea, PartsEngine_GetRectangleDetectionSurfaceArea),
	    HLL_EXPORT(Parts_GetPartsCGDetectionCGName, PartsEngine_Parts_GetPartsCGDetectionCGName),
	    HLL_EXPORT(GetCGDetectionSurfaceArea, PartsEngine_GetCGDetectionSurfaceArea),
	    HLL_EXPORT(Parts_GetPartsFlatName, PartsEngine_Parts_GetPartsFlatName),
	    HLL_EXPORT(Parts_IsPartsFlatStop, PartsEngine_Parts_IsPartsFlatStop),
	    HLL_EXPORT(Parts_JumpFlatLabel, PartsEngine_Parts_JumpFlatLabel),
	    HLL_EXPORT(GetFlatSurfaceArea, PartsEngine_GetFlatSurfaceArea),
	    HLL_EXPORT(NumofFlatCG, PartsEngine_NumofFlatCG),
	    HLL_EXPORT(GetFlatCGName, PartsEngine_GetFlatCGName),
	    HLL_EXPORT(GetProxyFlatCGName, PartsEngine_GetProxyFlatCGName),
	    HLL_EXPORT(ReturnChangeFlatCG, PartsEngine_ReturnChangeFlatCG),
	    HLL_EXPORT(ClearChangeFlatCG, PartsEngine_ClearChangeFlatCG),
	    HLL_EXPORT(NumofFlatSound, PartsEngine_NumofFlatSound),
	    HLL_EXPORT(GetFlatSoundName, PartsEngine_GetFlatSoundName),
	    HLL_EXPORT(GetProxyFlatSound, PartsEngine_GetProxyFlatSound),
	    HLL_EXPORT(ReturnChangeFlatSound, PartsEngine_ReturnChangeFlatSound),
	    HLL_EXPORT(ClearChangeFlatSound, PartsEngine_ClearChangeFlatSound),
	    HLL_EXPORT(SetFlatFPSRate, PartsEngine_SetFlatFPSRate),
	    HLL_EXPORT(GetFlatFPSRate, PartsEngine_GetFlatFPSRate),
	    HLL_EXPORT(GetFlatFPS, PartsEngine_GetFlatFPS),
	    HLL_EXPORT(Parts_AddAlphaBlendTextToPartsConstructionProcess, PE_AddDrawTextToPartsConstructionProcess),
	    HLL_EXPORT(Parts_AddOnlyAlphaTextToPartsConstructionProcess, PE_AddCopyTextToPartsConstructionProcess),
	    HLL_EXPORT(GetConstructionSurfaceArea, PartsEngine_GetConstructionSurfaceArea),
	    HLL_EXPORT(Parts_GetPartsConstructionProcessCount, PartsEngine_Parts_GetPartsConstructionProcessCount),
	    HLL_EXPORT(GetPartsConstructionProcess, PartsEngine_GetPartsConstructionProcess),
	    HLL_EXPORT(CreatePartsMovie, PartsEngine_CreatePartsMovie),
	    HLL_EXPORT(ReleasePartsMovie, PartsEngine_ReleasePartsMovie),
	    HLL_EXPORT(PlayPartsMovie, PartsEngine_PlayPartsMovie),
	    HLL_EXPORT(IsEndPartsMovie, PartsEngine_IsEndPartsMovie),
	    HLL_EXPORT(Parts_PlaySound, PartsEngine_Parts_PlaySound)
	    );

static struct ain_hll_function *get_fun(int libno, const char *name)
{
	int fno = ain_get_library_function(ain, libno, name);
	return fno >= 0 ? &ain->libraries[libno].functions[fno] : NULL;
}

static void PartsEngine_AddMotionSound_str(struct string *sound_name, int begin_t)
{
	int sound_no = -1;
	if (sound_name && asset_exists_by_name(ASSET_SOUND, sound_name->text, &sound_no)) {
		PE_AddMotionSound(sound_no, begin_t);
	}
}

static void PartsEngine_SetLayoutBoxReturn_f(int parts_no, bool return_flag, float return_size)
{
	PE_SetLayoutBoxReturn(parts_no, return_flag, (int)lroundf(return_size));
}

static float PartsEngine_GetLayoutBoxReturnSize_f(int parts_no)
{
	return (float)PE_GetLayoutBoxReturnSize(parts_no);
}

static void PartsEngine_PreLink(void)
{
	struct ain_hll_function *fun;
	int libno = ain_get_library(ain, "PartsEngine");
	assert(libno >= 0);

	fun = get_fun(libno, "AddDrawCutCGToPartsConstructionProcess");
	if (fun && fun->nr_arguments == 12) {
		static_library_replace(&lib_PartsEngine, "AddDrawCutCGToPartsConstructionProcess",
				PE_AddDrawCutCGToPartsConstructionProcess);
	}
	fun = get_fun(libno, "AddCopyCutCGToPartsConstructionProcess");
	if (fun && fun->nr_arguments == 12) {
		static_library_replace(&lib_PartsEngine, "AddCopyCutCGToPartsConstructionProcess",
				PE_AddCopyCutCGToPartsConstructionProcess);
	}
	fun = get_fun(libno, "Update");
	if (fun && fun->nr_arguments == 5) {
		static_library_replace(&lib_PartsEngine, "Update",
				PartsEngine_Update_Pascha3PC);
	}
	fun = get_fun(libno, "AddMotionSound");
	if (fun && fun->nr_arguments >= 2 && fun->arguments[0].type.data == AIN_STRING) {
		static_library_replace(&lib_PartsEngine, "AddMotionSound", PartsEngine_AddMotionSound_str);
	}
	fun = get_fun(libno, "SetLayoutBoxReturn");
	if (fun && fun->nr_arguments >= 3 && fun->arguments[2].type.data == AIN_FLOAT) {
		static_library_replace(&lib_PartsEngine, "SetLayoutBoxReturn", PartsEngine_SetLayoutBoxReturn_f);
	}
	fun = get_fun(libno, "GetLayoutBoxReturnSize");
	if (fun && fun->return_type.data == AIN_FLOAT) {
		static_library_replace(&lib_PartsEngine, "GetLayoutBoxReturnSize", PartsEngine_GetLayoutBoxReturnSize_f);
	}
	if (get_fun(libno, "AddController")) {
		PE_enable_multi_controller();
	}
	parts_func_uses_rance9_ids = ain_get_function(ain, "PARTS_GetLayerIndex") < 0;
}
