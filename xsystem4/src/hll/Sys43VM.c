#include "system4/ain.h"
#include "system4/string.h"
#include "vm/heap.h"
#include "vm/page.h"
#include "hll.h"

static bool Sys43VM_GetFunctionNameList(struct page **out)
{
	if (!out || !ain)
		return false;
	union vm_value dim = { .i = ain->nr_functions };
	struct page *page = alloc_array(1, &dim, AIN_ARRAY_STRING, 0, false);
	for (int i = 0; i < ain->nr_functions; i++) {
		page->values[i].i = heap_alloc_string(cstr_to_string(ain->functions[i].name));
	}
	if (*out) {
		delete_page_vars(*out);
		free_page(*out);
	}
	*out = page;
	return true;
}

HLL_QUIET_UNIMPLEMENTED(true, bool, Sys43VM, BeginProfiler);
HLL_QUIET_UNIMPLEMENTED(true, bool, Sys43VM, EndProfiler);
HLL_QUIET_UNIMPLEMENTED(0, int, Sys43VM, GetActualNumofPage);
HLL_QUIET_UNIMPLEMENTED(0, int, Sys43VM, GetActualMemorySize);

HLL_LIBRARY(Sys43VM,
	    HLL_EXPORT(GetFunctionNameList, Sys43VM_GetFunctionNameList),
	    HLL_EXPORT(BeginProfiler, Sys43VM_BeginProfiler),
	    HLL_EXPORT(EndProfiler, Sys43VM_EndProfiler),
	    HLL_EXPORT(GetActualNumofPage, Sys43VM_GetActualNumofPage),
	    HLL_EXPORT(GetActualMemorySize, Sys43VM_GetActualMemorySize)
	    );
