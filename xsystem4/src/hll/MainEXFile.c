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

#include <string.h>

#include "system4/ain.h"
#include "system4/ex.h"
#include "system4/string.h"

#include "vm.h"
#include "xsystem4.h"
#include "hll.h"

#include "system4/utfsjis.h"

static struct ex *ex;
static struct ex_value **handles = NULL;
static unsigned nr_handles = 0;

static int set_indices(struct ex_value *val, int id)
{
	val->id = id++;

	switch (val->type) {
	case EX_INT:
	case EX_FLOAT:
	case EX_STRING:
		break;
	case EX_TABLE:
		for (unsigned row = 0; row < val->t->nr_rows; row++) {
			for (unsigned col = 0; col < val->t->nr_columns; col++) {
				id = set_indices(&val->t->rows[row][col], id);
			}
		}
		break;
	case EX_LIST:
		for (unsigned i = 0; i < val->list->nr_items; i++) {
			id = set_indices(&val->list->items[i].value, id);
		}
		break;
	case EX_TREE:
		if (val->tree->is_leaf) {
			id = set_indices(&val->tree->leaf.value, id);
		} else {
			for (unsigned i = 0; i < val->tree->nr_children; i++) {
				id = set_indices(&val->tree->_children[i], id);
			}
		}
		break;
	}

	return id;
}

static void map_handles(struct ex_value *val)
{
	handles[val->id] = val;

	switch (val->type) {
	case EX_INT:
	case EX_FLOAT:
	case EX_STRING:
		break;
	case EX_TABLE:
		for (unsigned row = 0; row < val->t->nr_rows; row++) {
			for (unsigned col = 0; col < val->t->nr_columns; col++) {
				map_handles(&val->t->rows[row][col]);
			}
		}
		break;
	case EX_LIST:
		for (unsigned i = 0; i < val->list->nr_items; i++) {
			map_handles(&val->list->items[i].value);
		}
		break;
	case EX_TREE:
		if (val->tree->is_leaf) {
			map_handles(&val->tree->leaf.value);
		} else {
			for (unsigned i = 0; i < val->tree->nr_children; i++) {
				map_handles(&val->tree->_children[i]);
			}
		}
		break;
	}
}

static void MainEXFile_ModuleInit(void)
{
	// load .ex file
	if (!config.ex_path || !(ex = ex_read_file(config.ex_path)))
		ERROR("Failed to load .ex file: %s", display_utf0(config.ex_path));

	// assign IDs to each ex_value
	int id = 1;
	for (unsigned i = 0; i < ex->nr_blocks; i++) {
		id = set_indices(&ex->blocks[i].val, id);
	}

	// create index mapping IDs to ex_values
	nr_handles = id;
	handles = xcalloc(nr_handles, sizeof(struct ex_value*));
	for (unsigned i = 0; i < ex->nr_blocks; i++) {
		map_handles(&ex->blocks[i].val);
	}
}

static void MainEXFile_ModuleFini(void)
{
	ex_free(ex);
	ex = NULL;
	free(handles);
	handles = NULL;
	nr_handles = 0;
}

HLL_WARN_UNIMPLEMENTED(false, bool, MainEXFile, ReloadDebugEXFile, void);

static struct ex_value *handle_to_value(int handle)
{
	if (handle <= 0 || (unsigned)handle >= nr_handles)
		return NULL;
	return handles[handle];
}

static struct ex_value *name_to_value(struct string *name)
{
	if (!ex || !name)
		return NULL;
	return ex_get(ex, name->text);
}

static struct ex_table *val_to_table(struct ex_value *v)
{
	if (!v)
		return NULL;
	if (v->type != EX_TABLE) {
		WARNING("Value is not a table");
		return NULL;
	}
	return v->t;
}

static struct ex_list *val_to_list(struct ex_value *v)
{
	if (!v)
		return NULL;
	if (v->type != EX_LIST) {
		WARNING("Value is not a list");
		return NULL;
	}
	return v->list;
}

/*
 * Get handle for top-level value.
 */
static int MainEXFile_Handle(struct string *name)
{
	struct ex_value *v = name_to_value(name);
	return v ? v->id : 0;
}

static int MainEXFile_AHandle(int handle, int index)
{
	struct ex_list *list = val_to_list(handle_to_value(handle));
	if (!list)
		return 0;
	struct ex_value *v = ex_list_get(list, index);
	return v ? v->id : 0;
}

static int MainEXFile_A2Handle(int handle, int row, int col)
{
	struct ex_table *t = val_to_table(handle_to_value(handle));
	if (!t)
		return 0;
	struct ex_value *v = ex_table_get(t, row, col);
	return v ? v->id : 0;
}

static struct ex_value *val_ia2(struct ex_value *v, int key, struct string *format_name)
{
	struct ex_table *t = val_to_table(v);
	if (!t || !format_name)
		return NULL;
	int row = ex_row_at_int_key(t, key);
	if (row < 0)
		return NULL;
	int col = ex_col_from_name(t, format_name->text);
	if (col < 0)
		return NULL;
	return &t->rows[row][col];
}

static struct ex_value *val_sa2(struct ex_value *v, struct string *key, struct string *format_name)
{
	struct ex_table *t = val_to_table(v);
	if (!t || !key || !format_name)
		return NULL;
	int row = ex_row_at_string_key(t, key->text);
	if (row < 0)
		return NULL;
	int col = ex_col_from_name(t, format_name->text);
	if (col < 0)
		return NULL;
	return &t->rows[row][col];
}

static struct ex_value *val_ra2(struct ex_value *v, int row, struct string *format_name)
{
	struct ex_table *t = val_to_table(v);
	if (!t || !format_name)
		return NULL;
	if (row < 0 || (unsigned)row >= t->nr_rows)
		return NULL;
	int col = ex_col_from_name(t, format_name->text);
	if (col < 0)
		return NULL;
	return &t->rows[row][col];
}

static int MainEXFile_IA2Handle(int handle, int key, struct string *format_name)
{
	struct ex_value *v = val_ia2(handle_to_value(handle), key, format_name);
	return v ? v->id : 0;
}

static int MainEXFile_SA2Handle(int handle, struct string *key, struct string *format_name)
{
	struct ex_value *v = val_sa2(handle_to_value(handle), key, format_name);
	return v ? v->id : 0;
}

static int MainEXFile_RA2Handle(int handle, int row, struct string *format_name)
{
	struct ex_value *v = val_ra2(handle_to_value(handle), row, format_name);
	return v ? v->id : 0;
}

static int exval_row(struct ex_value *v)
{
	struct ex_table *t = val_to_table(v);
	return t ? t->nr_rows : 0;
}

static int exval_col(struct ex_value *v)
{
	if (v && v->type == EX_LIST)
		return v->list->nr_items;
	struct ex_table *t = val_to_table(v);
	return t ? t->nr_columns : 0;
}

static int exval_type(struct ex_value *v)
{
	return v ? v->type : 0;
}

static int exval_atype(struct ex_value *v, int index)
{
	struct ex_list *list = val_to_list(v);
	struct ex_value *item = list ? ex_list_get(list, index) : NULL;
	return item ? item->type : 0;
}

static int exval_a2type(struct ex_value *v, int row, int col)
{
	struct ex_table *t = val_to_table(v);
	struct ex_value *cell = t ? ex_table_get(t, row, col) : NULL;
	return cell ? cell->type : 0;
}

static bool exval_aexists(struct ex_value *v, int index)
{
	struct ex_list *list = val_to_list(v);
	return list ? !!ex_list_get(list, index) : false;
}

static bool exval_a2exists(struct ex_value *v, int row, int col)
{
	struct ex_table *t = val_to_table(v);
	return t ? !!ex_table_get(t, row, col) : false;
}

static bool exval_int(struct ex_value *v, int *data)
{
	if (!v)
		return false;
	if (v->type != EX_INT) {
		WARNING("Value is not an integer");
		return false;
	}
	*data = v->i;
	return true;
}

static bool exval_float(struct ex_value *v, float *data)
{
	if (!v)
		return false;
	if (v->type != EX_FLOAT) {
		WARNING("Value is not a float");
		return false;
	}
	*data = v->f;
	return true;
}

static bool exval_string(struct ex_value *v, struct string **data)
{
	if (!v)
		return false;
	if (v->type != EX_STRING) {
		WARNING("Value is not a string");
		return false;
	}
	if (*data)
		free_string(*data);
	*data = string_ref(v->s);
	return true;
}

static bool exval_aint(struct ex_value *v, int index, int *data)
{
	struct ex_list *list = val_to_list(v);
	return list ? exval_int(ex_list_get(list, index), data) : false;
}

static bool exval_afloat(struct ex_value *v, int index, float *data)
{
	struct ex_list *list = val_to_list(v);
	return list ? exval_float(ex_list_get(list, index), data) : false;
}

static bool exval_astring(struct ex_value *v, int index, struct string **data)
{
	struct ex_list *list = val_to_list(v);
	return list ? exval_string(ex_list_get(list, index), data) : false;
}

static bool exval_a2int(struct ex_value *v, int row, int col, int *data)
{
	struct ex_table *t = val_to_table(v);
	return t ? exval_int(ex_table_get(t, row, col), data) : false;
}

static bool exval_a2float(struct ex_value *v, int row, int col, float *data)
{
	struct ex_table *t = val_to_table(v);
	return t ? exval_float(ex_table_get(t, row, col), data) : false;
}

static bool exval_a2string(struct ex_value *v, int row, int col, struct string **data)
{
	struct ex_table *t = val_to_table(v);
	return t ? exval_string(ex_table_get(t, row, col), data) : false;
}

static int exval_get_row_at_int_key(struct ex_value *v, int key)
{
	struct ex_table *t = val_to_table(v);
	return t ? ex_row_at_int_key(t, key) : -1;
}

static int exval_get_row_at_string_key(struct ex_value *v, struct string *key)
{
	struct ex_table *t = val_to_table(v);
	return (t && key) ? ex_row_at_string_key(t, key->text) : -1;
}

/* Handle-based MainEXFile interface */
static int MainEXFile_Row(int handle) { return exval_row(handle_to_value(handle)); }
static int MainEXFile_Col(int handle) { return exval_col(handle_to_value(handle)); }
static int MainEXFile_Type(int handle) { return exval_type(handle_to_value(handle)); }
static int MainEXFile_AType(int handle, int index) { return exval_atype(handle_to_value(handle), index); }
static int MainEXFile_A2Type(int handle, int row, int col) { return exval_a2type(handle_to_value(handle), row, col); }
static int MainEXFile_IA2Type(int handle, int key, struct string *fmt) { return exval_type(val_ia2(handle_to_value(handle), key, fmt)); }
static int MainEXFile_SA2Type(int handle, struct string *key, struct string *fmt) { return exval_type(val_sa2(handle_to_value(handle), key, fmt)); }
static int MainEXFile_RA2Type(int handle, int row, struct string *fmt) { return exval_type(val_ra2(handle_to_value(handle), row, fmt)); }
static bool MainEXFile_Exists(int handle) { return handle > 0 && (unsigned)handle < nr_handles; }
static bool MainEXFile_AExists(int handle, int index) { return exval_aexists(handle_to_value(handle), index); }
static bool MainEXFile_A2Exists(int handle, int row, int col) { return exval_a2exists(handle_to_value(handle), row, col); }
static bool MainEXFile_IA2Exists(int handle, int key, struct string *fmt) { return !!val_ia2(handle_to_value(handle), key, fmt); }
static bool MainEXFile_SA2Exists(int handle, struct string *key, struct string *fmt) { return !!val_sa2(handle_to_value(handle), key, fmt); }
static bool MainEXFile_RA2Exists(int handle, int row, struct string *fmt) { return !!val_ra2(handle_to_value(handle), row, fmt); }
static bool MainEXFile_Int(int handle, int *data) { return exval_int(handle_to_value(handle), data); }
static bool MainEXFile_Float(int handle, float *data) { return exval_float(handle_to_value(handle), data); }
static bool MainEXFile_String(int handle, struct string **data) { return exval_string(handle_to_value(handle), data); }
static bool MainEXFile_AInt(int handle, int index, int *data) { return exval_aint(handle_to_value(handle), index, data); }
static bool MainEXFile_AFloat(int handle, int index, float *data) { return exval_afloat(handle_to_value(handle), index, data); }
static bool MainEXFile_AString(int handle, int index, struct string **data) { return exval_astring(handle_to_value(handle), index, data); }
static bool MainEXFile_A2Int(int handle, int row, int col, int *data) { return exval_a2int(handle_to_value(handle), row, col, data); }
static bool MainEXFile_A2Float(int handle, int row, int col, float *data) { return exval_a2float(handle_to_value(handle), row, col, data); }
static bool MainEXFile_A2String(int handle, int row, int col, struct string **data) { return exval_a2string(handle_to_value(handle), row, col, data); }
static int MainEXFile_GetRowAtIntKey(int handle, int key) { return exval_get_row_at_int_key(handle_to_value(handle), key); }
static int MainEXFile_GetRowAtStringKey(int handle, struct string *key) { return exval_get_row_at_string_key(handle_to_value(handle), key); }
static bool MainEXFile_IA2Int(int handle, int key, struct string *fmt, int *data) { return exval_int(val_ia2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_IA2Float(int handle, int key, struct string *fmt, float *data) { return exval_float(val_ia2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_IA2String(int handle, int key, struct string *fmt, struct string **data) { return exval_string(val_ia2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_SA2Int(int handle, struct string *key, struct string *fmt, int *data) { return exval_int(val_sa2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_SA2Float(int handle, struct string *key, struct string *fmt, float *data) { return exval_float(val_sa2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_SA2String(int handle, struct string *key, struct string *fmt, struct string **data) { return exval_string(val_sa2(handle_to_value(handle), key, fmt), data); }
static bool MainEXFile_RA2Int(int handle, int row, struct string *fmt, int *data) { return exval_int(val_ra2(handle_to_value(handle), row, fmt), data); }
static bool MainEXFile_RA2Float(int handle, int row, struct string *fmt, float *data) { return exval_float(val_ra2(handle_to_value(handle), row, fmt), data); }
static bool MainEXFile_RA2String(int handle, int row, struct string *fmt, struct string **data) { return exval_string(val_ra2(handle_to_value(handle), row, fmt), data); }

/* Name-based MainEXFile interface (System 4.3 / Rance 03+) */
static int MainEXFile_str_Row(struct string *name) { return exval_row(name_to_value(name)); }
static int MainEXFile_str_Col(struct string *name) { return exval_col(name_to_value(name)); }
static int MainEXFile_str_Type(struct string *name) { return exval_type(name_to_value(name)); }
static int MainEXFile_str_AType(struct string *name, int index) { return exval_atype(name_to_value(name), index); }
static int MainEXFile_str_A2Type(struct string *name, int row, int col) { return exval_a2type(name_to_value(name), row, col); }
static int MainEXFile_str_IA2Type(struct string *name, int key, struct string *fmt) { return exval_type(val_ia2(name_to_value(name), key, fmt)); }
static int MainEXFile_str_SA2Type(struct string *name, struct string *key, struct string *fmt) { return exval_type(val_sa2(name_to_value(name), key, fmt)); }
static int MainEXFile_str_RA2Type(struct string *name, int row, struct string *fmt) { return exval_type(val_ra2(name_to_value(name), row, fmt)); }
static bool MainEXFile_str_Exists(struct string *name) { return !!name_to_value(name); }
static bool MainEXFile_str_AExists(struct string *name, int index) { return exval_aexists(name_to_value(name), index); }
static bool MainEXFile_str_A2Exists(struct string *name, int row, int col) { return exval_a2exists(name_to_value(name), row, col); }
static bool MainEXFile_str_IA2Exists(struct string *name, int key, struct string *fmt) { return !!val_ia2(name_to_value(name), key, fmt); }
static bool MainEXFile_str_SA2Exists(struct string *name, struct string *key, struct string *fmt) { return !!val_sa2(name_to_value(name), key, fmt); }
static bool MainEXFile_str_RA2Exists(struct string *name, int row, struct string *fmt) { return !!val_ra2(name_to_value(name), row, fmt); }
static bool MainEXFile_str_Int(struct string *name, int *data) { return exval_int(name_to_value(name), data); }
static bool MainEXFile_str_Float(struct string *name, float *data) { return exval_float(name_to_value(name), data); }
static bool MainEXFile_str_String(struct string *name, struct string **data) { return exval_string(name_to_value(name), data); }
static bool MainEXFile_str_AInt(struct string *name, int index, int *data) { return exval_aint(name_to_value(name), index, data); }
static bool MainEXFile_str_AFloat(struct string *name, int index, float *data) { return exval_afloat(name_to_value(name), index, data); }
static bool MainEXFile_str_AString(struct string *name, int index, struct string **data) { return exval_astring(name_to_value(name), index, data); }
static bool MainEXFile_str_A2Int(struct string *name, int row, int col, int *data) { return exval_a2int(name_to_value(name), row, col, data); }
static bool MainEXFile_str_A2Float(struct string *name, int row, int col, float *data) { return exval_a2float(name_to_value(name), row, col, data); }
static bool MainEXFile_str_A2String(struct string *name, int row, int col, struct string **data) { return exval_a2string(name_to_value(name), row, col, data); }
static int MainEXFile_str_GetRowAtIntKey(struct string *name, int key) { return exval_get_row_at_int_key(name_to_value(name), key); }
static int MainEXFile_str_GetRowAtStringKey(struct string *name, struct string *key) { return exval_get_row_at_string_key(name_to_value(name), key); }
static bool MainEXFile_str_IA2Int(struct string *name, int key, struct string *fmt, int *data) { return exval_int(val_ia2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_IA2Float(struct string *name, int key, struct string *fmt, float *data) { return exval_float(val_ia2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_IA2String(struct string *name, int key, struct string *fmt, struct string **data) { return exval_string(val_ia2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_SA2Int(struct string *name, struct string *key, struct string *fmt, int *data) { return exval_int(val_sa2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_SA2Float(struct string *name, struct string *key, struct string *fmt, float *data) { return exval_float(val_sa2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_SA2String(struct string *name, struct string *key, struct string *fmt, struct string **data) { return exval_string(val_sa2(name_to_value(name), key, fmt), data); }
static bool MainEXFile_str_RA2Int(struct string *name, int row, struct string *fmt, int *data) { return exval_int(val_ra2(name_to_value(name), row, fmt), data); }
static bool MainEXFile_str_RA2Float(struct string *name, int row, struct string *fmt, float *data) { return exval_float(val_ra2(name_to_value(name), row, fmt), data); }
static bool MainEXFile_str_RA2String(struct string *name, int row, struct string *fmt, struct string **data) { return exval_string(val_ra2(name_to_value(name), row, fmt), data); }

static int MainEXFile_GetNodeNameCount(struct string *tree_path)
{
	struct ex_value *v = ex_get(ex, tree_path->text);
	if (!v || v->type != EX_TREE || v->tree->is_leaf)
		return 0;

	int count = 0;
	for (unsigned i = 0; i < v->tree->nr_children; i++) {
		if (!v->tree->children[i].is_leaf)
			count++;
	}
	return count;
}

static int MainEXFile_GetEXNameCount(struct string *tree_path)
{
	struct ex_value *v = ex_get(ex, tree_path->text);
	if (!v || v->type != EX_TREE || v->tree->is_leaf)
		return 0;

	int count = 0;
	for (unsigned i = 0; i < v->tree->nr_children; i++) {
		if (v->tree->children[i].is_leaf)
			count++;
	}
	return count;
}

static bool MainEXFile_GetNodeName(struct string *tree_path, int index, struct string **node_name)
{
	struct ex_value *v = ex_get(ex, tree_path->text);
	if (!v || v->type != EX_TREE || v->tree->is_leaf)
		return false;
	if (index < 0 || (unsigned)index >= v->tree->nr_children)
		return false;

	for (unsigned i = 0, count = 0; i < v->tree->nr_children; i++) {
		if (v->tree->children[i].is_leaf)
			continue;
		if (count == (unsigned)index) {
			if (*node_name)
				free_string(*node_name);
			*node_name = string_ref(v->tree->children[i].name);
			return true;
		}
		count++;
	}

	return false;
}

static bool MainEXFile_GetEXName(struct string *tree_path, int index, struct string **ex_name)
{
	struct ex_value *v = ex_get(ex, tree_path->text);
	if (!v || v->type != EX_TREE || v->tree->is_leaf)
		return false;
	if (index < 0 || (unsigned)index >= v->tree->nr_children)
		return false;

	for (unsigned i = 0, count = 0; i < v->tree->nr_children; i++) {
		if (!v->tree->children[i].is_leaf)
			continue;
		if (count == (unsigned)index) {
			if (*ex_name)
				free_string(*ex_name);
			*ex_name = string_ref(v->tree->children[i].leaf.name);
			return true;
		}
		count++;
	}

	return false;
}

HLL_WARN_UNIMPLEMENTED(false, bool, MainEXFile, AddEXText, struct string *FilePath);

static void MainEXFile_PreLink(void);

HLL_LIBRARY(MainEXFile,
	    HLL_EXPORT(_PreLink, MainEXFile_PreLink),
	    HLL_EXPORT(_ModuleInit, MainEXFile_ModuleInit),
	    HLL_EXPORT(_ModuleFini, MainEXFile_ModuleFini),
	    HLL_EXPORT(ReloadDebugEXFile, MainEXFile_ReloadDebugEXFile),
	    HLL_EXPORT(AddEXText, MainEXFile_AddEXText),
	    HLL_EXPORT(Handle, MainEXFile_Handle),
	    HLL_EXPORT(AHandle, MainEXFile_AHandle),
	    HLL_EXPORT(A2Handle, MainEXFile_A2Handle),
	    HLL_EXPORT(IA2Handle, MainEXFile_IA2Handle),
	    HLL_EXPORT(SA2Handle, MainEXFile_SA2Handle),
	    HLL_EXPORT(RA2Handle, MainEXFile_RA2Handle),
	    HLL_EXPORT(Row, MainEXFile_Row),
	    HLL_EXPORT(Col, MainEXFile_Col),
	    HLL_EXPORT(Type, MainEXFile_Type),
	    HLL_EXPORT(AType, MainEXFile_AType),
	    HLL_EXPORT(A2Type, MainEXFile_A2Type),
	    HLL_EXPORT(IA2Type, MainEXFile_IA2Type),
	    HLL_EXPORT(SA2Type, MainEXFile_SA2Type),
	    HLL_EXPORT(RA2Type, MainEXFile_RA2Type),
	    HLL_EXPORT(Exists, MainEXFile_Exists),
	    HLL_EXPORT(AExists, MainEXFile_AExists),
	    HLL_EXPORT(A2Exists, MainEXFile_A2Exists),
	    HLL_EXPORT(IA2Exists, MainEXFile_IA2Exists),
	    HLL_EXPORT(SA2Exists, MainEXFile_SA2Exists),
	    HLL_EXPORT(RA2Exists, MainEXFile_RA2Exists),
	    HLL_EXPORT(Int, MainEXFile_Int),
	    HLL_EXPORT(Float, MainEXFile_Float),
	    HLL_EXPORT(String, MainEXFile_String),
	    HLL_EXPORT(AInt, MainEXFile_AInt),
	    HLL_EXPORT(AFloat, MainEXFile_AFloat),
	    HLL_EXPORT(AString, MainEXFile_AString),
	    HLL_EXPORT(A2Int, MainEXFile_A2Int),
	    HLL_EXPORT(A2Float, MainEXFile_A2Float),
	    HLL_EXPORT(A2String, MainEXFile_A2String),
	    HLL_EXPORT(GetRowAtIntKey, MainEXFile_GetRowAtIntKey),
	    HLL_EXPORT(GetRowAtStringKey, MainEXFile_GetRowAtStringKey),
	    HLL_EXPORT(IA2Int, MainEXFile_IA2Int),
	    HLL_EXPORT(IA2Float, MainEXFile_IA2Float),
	    HLL_EXPORT(IA2String, MainEXFile_IA2String),
	    HLL_EXPORT(SA2Int, MainEXFile_SA2Int),
	    HLL_EXPORT(SA2Float, MainEXFile_SA2Float),
	    HLL_EXPORT(SA2String, MainEXFile_SA2String),
	    HLL_EXPORT(RA2Int, MainEXFile_RA2Int),
	    HLL_EXPORT(RA2Float, MainEXFile_RA2Float),
	    HLL_EXPORT(RA2String, MainEXFile_RA2String),
	    HLL_EXPORT(GetNodeNameCount, MainEXFile_GetNodeNameCount),
	    HLL_EXPORT(GetEXNameCount, MainEXFile_GetEXNameCount),
	    HLL_EXPORT(GetNodeName, MainEXFile_GetNodeName),
	    HLL_EXPORT(GetEXName, MainEXFile_GetEXName));

static void MainEXFile_PreLink(void)
{
	int libno = ain_get_library(ain, "MainEXFile");
	if (libno < 0)
		return;
	int row_fno = ain_get_library_function(ain, libno, "Row");
	if (row_fno < 0 || ain->libraries[libno].functions[row_fno].nr_arguments < 1 ||
	    ain->libraries[libno].functions[row_fno].arguments[0].type.data != AIN_STRING)
		return;

	static const struct {
		const char *name;
		void *fun;
	} str_funcs[] = {
		{ "Row", MainEXFile_str_Row },
		{ "Col", MainEXFile_str_Col },
		{ "Type", MainEXFile_str_Type },
		{ "AType", MainEXFile_str_AType },
		{ "A2Type", MainEXFile_str_A2Type },
		{ "IA2Type", MainEXFile_str_IA2Type },
		{ "SA2Type", MainEXFile_str_SA2Type },
		{ "RA2Type", MainEXFile_str_RA2Type },
		{ "Exists", MainEXFile_str_Exists },
		{ "AExists", MainEXFile_str_AExists },
		{ "A2Exists", MainEXFile_str_A2Exists },
		{ "IA2Exists", MainEXFile_str_IA2Exists },
		{ "SA2Exists", MainEXFile_str_SA2Exists },
		{ "RA2Exists", MainEXFile_str_RA2Exists },
		{ "Int", MainEXFile_str_Int },
		{ "Float", MainEXFile_str_Float },
		{ "String", MainEXFile_str_String },
		{ "AInt", MainEXFile_str_AInt },
		{ "AFloat", MainEXFile_str_AFloat },
		{ "AString", MainEXFile_str_AString },
		{ "A2Int", MainEXFile_str_A2Int },
		{ "A2Float", MainEXFile_str_A2Float },
		{ "A2String", MainEXFile_str_A2String },
		{ "GetRowAtIntKey", MainEXFile_str_GetRowAtIntKey },
		{ "GetRowAtStringKey", MainEXFile_str_GetRowAtStringKey },
		{ "IA2Int", MainEXFile_str_IA2Int },
		{ "IA2Float", MainEXFile_str_IA2Float },
		{ "IA2String", MainEXFile_str_IA2String },
		{ "SA2Int", MainEXFile_str_SA2Int },
		{ "SA2Float", MainEXFile_str_SA2Float },
		{ "SA2String", MainEXFile_str_SA2String },
		{ "RA2Int", MainEXFile_str_RA2Int },
		{ "RA2Float", MainEXFile_str_RA2Float },
		{ "RA2String", MainEXFile_str_RA2String },
	};
	for (unsigned i = 0; i < sizeof(str_funcs) / sizeof(*str_funcs); i++) {
		if (ain_get_library_function(ain, libno, str_funcs[i].name) >= 0) {
			static_library_replace(&lib_MainEXFile, str_funcs[i].name, str_funcs[i].fun);
		}
	}
}
